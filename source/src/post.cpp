// The mod's own passes on the scene: ambient occlusion, TAA, SMAA, the scene's size, sharpness and lens.
#include "gfx.h"
#include "post_hlsl.h"
#include "smaa/smaa_hlsl.h"
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <math.h>
#define REL(x) do { if (x) { (x)->Release(); (x) = nullptr; } } while (0)
void CapNote(const char* t); TexInfo* TexOf(ID3D11Resource* r);
typedef ID3D11DeviceContext Ctx;

// ------------------------------------------------------------------ compiling, with the results kept on the disk
static HRESULT (WINAPI* s_compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
static HRESULT (WINAPI* s_blob)(SIZE_T, ID3DBlob**);
struct Blob : ID3DBlob { LONG n = 1; std::vector<uint8_t> d; HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&n); } ULONG STDMETHODCALLTYPE Release() override { const LONG k = InterlockedDecrement(&n); if (!k) delete this; return k; } void* STDMETHODCALLTYPE GetBufferPointer() override { return d.data(); } SIZE_T STDMETHODCALLTYPE GetBufferSize() override { return d.size(); } virtual ~Blob() {} };
extern "C" HRESULT WINAPI BsrCompile(const char* src, size_t n, const char* entry, const char* target, const D3D_SHADER_MACRO* m, ID3DBlob** out, std::string* err) {
    uint64_t h = 1469598103934665603ull; auto add = [&](const char* p, size_t k) { while (k--) h = (h ^ (uint8_t)*p++) * 1099511628211ull; }; add(src, n); add(entry, strlen(entry)); add(target, strlen(target)); for (auto* q = m; q && q->Name; ++q) { add(q->Name, strlen(q->Name)); add(q->Definition, strlen(q->Definition)); }
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%lscache\\%08x%08x.cso", g_modDir.c_str(), (unsigned)(h >> 32), (unsigned)h);
    if (FILE* f = _wfopen(p, L"rb")) { auto* b = new Blob(); fseek(f, 0, SEEK_END); b->d.resize(ftell(f)); fseek(f, 0, SEEK_SET); const bool ok = fread(b->d.data(), 1, b->d.size(), f) == b->d.size() && b->d.size() > 32 && !memcmp(b->d.data(), "DXBC", 4); fclose(f); if (ok) { *out = b; return S_OK; } b->Release(); }
    if (!s_compile) for (const wchar_t* d : {L"d3dcompiler_47.dll", L"d3dcompiler_43.dll"}) if (HMODULE k = LoadLibraryW(d)) if ((s_compile = (decltype(s_compile))GetProcAddress(k, "D3DCompile"))) break;
    if (!s_compile) { if (err) *err = "no d3dcompiler"; return E_FAIL; }
    ID3DBlob* e = nullptr; const HRESULT hr = s_compile(src, n, nullptr, m, nullptr, entry, target, (1u << 15) | (1u << 12), 0, out, &e);
    if (FAILED(hr) && err) *err = e ? std::string((const char*)e->GetBufferPointer(), e->GetBufferSize()) : "?"; if (e) e->Release();
    if (SUCCEEDED(hr)) { CreateDirectoryW((g_modDir + L"cache").c_str(), nullptr); if (FILE* f = _wfopen(p, L"wb")) { fwrite((*out)->GetBufferPointer(), 1, (*out)->GetBufferSize(), f); fclose(f); } }
    return hr;
}
ID3D11PixelShader* g_shadowPs = nullptr;
enum Pass { P_COPY, P_SMAAIN, P_EDGE, P_WEIGHT, P_TAA, P_SMAABLEND, P_AO, P_AOBLUR, P_AOAPPLY, P_RESIZE, P_FINAL, P_BRIGHT, P_BLUR, P_MOTION, P_SSR, P_SSRPUT, P_RAYS, P_METER, P_AOZ, P_FILL, P_CURVE, P_N };
static ID3D11PixelShader* s_ps[P_N]; static ID3D11VertexShader* s_vs; static volatile LONG s_shadersReady = 0; static ID3D11Device* s_dev = nullptr;
static const char* kSmaaDefs = "#define SMAA_CUSTOM_SL\n#define SMAA_RT_METRICS float4(cS.zw, cS.xy)\n#define SMAA_PRESET_ULTRA\n#define SMAA_INCLUDE_VS 1\n#define SMAA_INCLUDE_PS 1\n#define SMAATexture2D(tex) Texture2D tex\n#define SMAATexturePass2D(tex) tex\n"
    "#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(sL, coord, 0)\n#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(sP, coord, 0)\n#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(sL, coord, 0, offset)\n#define SMAASample(tex, coord) tex.SampleLevel(sL, coord, 0)\n"
    "#define SMAASamplePoint(tex, coord) tex.SampleLevel(sP, coord, 0)\n#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(sL, coord, 0, offset)\n#define SMAA_FLATTEN [flatten]\n#define SMAA_BRANCH [branch]\n";
static DWORD WINAPI CompileAll(LPVOID d) {
    ID3D11Device* dev = (ID3D11Device*)d; const DWORD t0 = GetTickCount(); int bad = 0; g_mine = g_mine;
    auto make = [&](int i, const std::string& src) { ID3DBlob* b = nullptr; std::string e; if (FAILED(BsrCompile(src.c_str(), src.size(), "main", "ps_5_0", nullptr, &b, &e))) { Log("Shader %d: %s", i, e.c_str()); ++bad; return; } if (FAILED(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &s_ps[i]))) ++bad; b->Release(); };
    { ID3DBlob* b = nullptr; std::string e; if (SUCCEEDED(BsrCompile(kVs, sizeof kVs - 1, "main", "vs_5_0", nullptr, &b, &e))) { dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &s_vs); b->Release(); } else { Log("Vertex shader: %s", e.c_str()); ++bad; } }
    const std::string C = kCommon, S = C + kSmaaDefs + kSmaaLib;
    make(P_COPY, C + kCopy); make(P_SMAAIN, C + kSmaaIn); make(P_TAA, C + kTaa); make(P_SMAABLEND, C + kSmaaBlend); make(P_AO, C + kAo); make(P_AOZ, C + kAoZ); make(P_FILL, C + "float4 main(V i) : SV_Target { return cP; }"); make(P_CURVE, C + "Texture2D t0 : register(t0); float4 main(V i) : SV_Target { float4 c = t0.Load(int3(i.p.xy, 0)); return float4(saturate(pow(max(c.rgb, 0), cP.x) * cP.y + cP.z), c.a); }"); make(P_AOBLUR, C + kAoBlur); make(P_AOAPPLY, C + kAoApply); make(P_RESIZE, C + kResize); make(P_FINAL, C + kFinal); make(P_BRIGHT, C + kBright); make(P_BLUR, C + kBlur); make(P_MOTION, C + kMotion); make(P_SSR, C + kSsr); make(P_SSRPUT, C + kSsrPut); make(P_RAYS, C + kRays); make(P_METER, C + kMeter); { ID3DBlob* b = nullptr; std::string e; if (SUCCEEDED(BsrCompile(kShadow, sizeof kShadow - 1, "main", "ps_5_0", nullptr, &b, &e))) { dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_shadowPs); b->Release(); } else Log("Shadow filter: %s", e.c_str()); }
    make(P_EDGE, S + "\nTexture2D t0 : register(t0);\nfloat4 main(V i) : SV_Target { float4 o[3]; SMAAEdgeDetectionVS(i.uv, o); return float4(SMAAColorEdgeDetectionPS(i.uv, o, t0), 0, 0); }\n");
    make(P_WEIGHT, S + "\nTexture2D t0 : register(t0); Texture2D t1 : register(t1); Texture2D t2 : register(t2);\nfloat4 main(V i) : SV_Target { float2 px; float4 o[3]; SMAABlendingWeightCalculationVS(i.uv, px, o); return SMAABlendingWeightCalculationPS(i.uv, px, o, t0, t1, t2, 0); }\n");
    if (!bad) InterlockedExchange(&s_shadersReady, 1); Log("The mod's shaders: %s after %lu ms", bad ? "some failed" : "ready", GetTickCount() - t0); return 0;
}

// ------------------------------------------------------------------ what the passes draw into
struct Rt { ID3D11Texture2D* t; ID3D11RenderTargetView* r; ID3D11ShaderResourceView* s; UINT w, h; DXGI_FORMAT f; };
static Rt s_cur, s_hist[2], s_thenZ[2], s_vel, s_sIn, s_edge, s_weight, s_ao[2], s_native, s_pic, s_q, s_n[2], s_wide[2], s_refl, s_rays, s_eye[2]; static Rt* const kAll[] = {&s_eye[0], &s_eye[1], &s_refl, &s_rays, &s_cur, &s_hist[0], &s_hist[1], &s_thenZ[0], &s_thenZ[1], &s_vel, &s_sIn, &s_edge, &s_weight, &s_ao[0], &s_ao[1], &s_native, &s_pic, &s_q, &s_n[0], &s_n[1], &s_wide[0], &s_wide[1]};
static ID3D11Texture2D* s_depth; static ID3D11ShaderResourceView* s_depthS; static UINT s_dw, s_dh;
static ID3D11ShaderResourceView *s_area, *s_search, *s_dust; static ID3D11SamplerState* s_sm[2]; static ID3D11Buffer* s_cb; static ID3D11BlendState* s_mul; static ID3D11DepthStencilState* s_noZ; static ID3D11RasterizerState* s_rs;
static ID3D11RenderTargetView* s_hdrR; static ID3D11Texture2D* s_hdrT; static ID3D11RenderTargetView* s_backR; static ID3D11Texture2D* s_backT;
static Mat s_moM; static bool s_moOk = false; static bool s_fresh = true; static int s_hi = 0, s_sinceLost = 0; static Mat s_prevVp; static bool s_prevOk = false; static bool s_smaaDone = false;
struct Consts { float M[16], S[4], J[4], Z[4], P[4], Q[4], R[4], O[4], N[16]; } s_c;
static void Drop(Rt& r) { REL(r.r); REL(r.s); REL(r.t); r.w = r.h = 0; }
static bool Need(Rt& r, UINT w, UINT h, DXGI_FORMAT f) {
    if (r.t && r.w == w && r.h == h && r.f == f) return true; Drop(r); D3D11_TEXTURE2D_DESC d = {w, h, 1, 1, f, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    if (FAILED(s_dev->CreateTexture2D(&d, nullptr, &r.t)) || FAILED(s_dev->CreateRenderTargetView(r.t, nullptr, &r.r)) || FAILED(s_dev->CreateShaderResourceView(r.t, nullptr, &r.s))) { Log("No room for a picture of %ux%u (format %d)", w, h, (int)f); Drop(r); return false; }
    r.w = w; r.h = h; r.f = f; return true;
}
static void FarDrop();
void PostLost() { FarDrop(); for (Rt* r : kAll) Drop(*r); REL(s_depthS); REL(s_depth); REL(s_hdrR); REL(s_backR); s_hdrT = s_backT = nullptr; s_dw = s_dh = 0; s_fresh = true; s_prevOk = false; }
static ID3D11ShaderResourceView* Picture(const void* d, UINT w, UINT h, UINT pitch, DXGI_FORMAT f) { D3D11_TEXTURE2D_DESC q = {w, h, 1, 1, f, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0}; D3D11_SUBRESOURCE_DATA i = {d, pitch, 0}; ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* s = nullptr; if (SUCCEEDED(s_dev->CreateTexture2D(&q, &i, &t))) { s_dev->CreateShaderResourceView(t, nullptr, &s); t->Release(); } return s; }
static bool Start() {
    if (s_dev == g_dev) return s_shadersReady != 0; if (s_dev) return false;
    s_dev = g_dev; const bool was = g_mine; g_mine = true;
    D3D11_SAMPLER_DESC s = {}; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; s.MaxLOD = D3D11_FLOAT32_MAX; s.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; s_dev->CreateSamplerState(&s, &s_sm[0]); s.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; s_dev->CreateSamplerState(&s, &s_sm[1]);
    D3D11_BUFFER_DESC b = {(sizeof(Consts) + 15) & ~15u, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0}; s_dev->CreateBuffer(&b, nullptr, &s_cb);
    D3D11_BLEND_DESC bl = {}; auto& q = bl.RenderTarget[0]; q.BlendEnable = TRUE; q.SrcBlend = D3D11_BLEND_ZERO; q.DestBlend = D3D11_BLEND_SRC_COLOR; q.BlendOp = q.BlendOpAlpha = D3D11_BLEND_OP_ADD; q.SrcBlendAlpha = D3D11_BLEND_ZERO; q.DestBlendAlpha = D3D11_BLEND_ONE; q.RenderTargetWriteMask = 7; s_dev->CreateBlendState(&bl, &s_mul);
    D3D11_DEPTH_STENCIL_DESC d = {}; d.DepthFunc = D3D11_COMPARISON_ALWAYS; s_dev->CreateDepthStencilState(&d, &s_noZ); D3D11_RASTERIZER_DESC r = {}; r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; r.DepthClipEnable = TRUE; s_dev->CreateRasterizerState(&r, &s_rs);
    s_area = Picture(areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, AREATEX_PITCH, DXGI_FORMAT_R8G8_UNORM); s_search = Picture(searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, SEARCHTEX_PITCH, DXGI_FORMAT_R8_UNORM);
    {   // dust for the lens, always the same: soft discs, small specks, a few smears
        const int W = 512, H = 288; std::vector<float> v(W * H, 0.f); uint32_t k = 0x4e56; auto R = [&]() { k = k * 1664525u + 1013904223u; return (k >> 8) / 16777216.f; };
        for (int i = 0; i < 420; ++i) { const float x = R() * W, y = R() * H, e = R(), z = i < 60 ? 9.f + 20.f * e : i < 200 ? 3.f + 6.f * e : 0.8f + 1.6f * e, a = i < 60 ? 0.10f + 0.14f * R() : i < 200 ? 0.14f + 0.2f * R() : 0.25f + 0.4f * R(), sx = i % 7 ? 1.f : 0.35f;
            for (int yy = std::max(0, (int)(y - z - 2)); yy <= std::min(H - 1, (int)(y + z + 2)); ++yy) for (int xx = std::max(0, (int)(x - z / sx - 2)); xx <= std::min(W - 1, (int)(x + z / sx + 2)); ++xx) { const float t = sqrtf((xx - x) * (xx - x) * sx * sx + (yy - y) * (yy - y)) / z; if (t > 1.f) continue; float& o = v[yy * W + xx]; o = 1.f - (1.f - o) * (1.f - a * std::min(1.f, (1.f - t) * std::max(1.5f, z * 0.35f)) * (i < 200 ? 0.6f + 0.4f * t : 1.f)); } }
        std::vector<uint8_t> u(W * H); for (int i = 0; i < W * H; ++i) u[i] = (uint8_t)(255.f * std::min(1.f, v[i])); s_dust = Picture(u.data(), W, H, W, DXGI_FORMAT_R8_UNORM); }
    g_mine = was; CreateThread(nullptr, 0, CompileAll, s_dev, 0, nullptr); return false;
}
static ID3D11RenderTargetView* HdrView() { TexInfo* t = g_tex[TR_HDR]; if (!t) return nullptr; if (s_hdrT != t->tex) { REL(s_hdrR); s_dev->CreateRenderTargetView(t->tex, nullptr, &s_hdrR); s_hdrT = t->tex; } return s_hdrR; }
static ID3D11RenderTargetView* BackView() { TexInfo* t = g_tex[TR_BACK]; if (!t) return nullptr; if (s_backT != t->tex) { REL(s_backR); s_dev->CreateRenderTargetView(t->tex, nullptr, &s_backR); s_backT = t->tex; } return s_backR; }
static bool DepthNow(Ctx* c) {      // the scene's depth, readable
    TexInfo* t = g_tex[TR_DEPTH]; if (!t) return false;
    if (!s_depth || s_dw != t->rw || s_dh != t->rh) { REL(s_depthS); REL(s_depth); D3D11_TEXTURE2D_DESC d = {t->rw, t->rh, 1, 1, DXGI_FORMAT_R24G8_TYPELESS, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0}; D3D11_SHADER_RESOURCE_VIEW_DESC v = {}; v.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MipLevels = 1;
        if (FAILED(s_dev->CreateTexture2D(&d, nullptr, &s_depth)) || FAILED(s_dev->CreateShaderResourceView(s_depth, &v, &s_depthS))) { REL(s_depth); return false; } s_dw = t->rw; s_dh = t->rh; }
    c->CopyResource(s_depth, t->tex); return true;
}
static void Set(Ctx* c) { D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(c->Map(s_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, &s_c, sizeof s_c); c->Unmap(s_cb, 0); } }
static void Common(Ctx* c) { c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(s_vs, nullptr, 0); c->PSSetConstantBuffers(0, 1, &s_cb); c->PSSetSamplers(0, 2, s_sm); c->OMSetDepthStencilState(s_noZ, 0); c->RSSetState(s_rs); c->OMSetBlendState(nullptr, nullptr, ~0u); }
void GpuMark(Ctx* c, const char* name);
static void Go(Ctx* c, Pass p, std::initializer_list<ID3D11RenderTargetView*> out, UINT w, UINT h, std::initializer_list<ID3D11ShaderResourceView*> in) {
    static const char* const kPass[] = {"P_COPY", "P_SMAAIN", "P_EDGE", "P_WEIGHT", "P_TAA", "P_SMAABLEND", "P_AO", "P_AOBLUR", "P_AOAPPLY", "P_RESIZE", "P_FINAL", "P_BRIGHT", "P_BLUR", "P_MOTION", "P_SSR", "P_SSRPUT", "P_RAYS", "P_METER", "P_AOZ", "P_FILL", "P_CURVE"}; GpuMark(c, kPass[p]);
    ID3D11ShaderResourceView* none[8] = {}; c->PSSetShaderResources(0, 8, none); ID3D11RenderTargetView* r[4] = {}; int n = 0; for (auto* x : out) r[n++] = x; c->OMSetRenderTargets(n, r, nullptr); ID3D11ShaderResourceView* s[8] = {}; int k = 0; for (auto* x : in) s[k++] = x; c->PSSetShaderResources(0, 8, s);
    D3D11_VIEWPORT v = {0, 0, (float)w, (float)h, 0, 1}; c->RSSetViewports(1, &v); c->PSSetShader(s_ps[p], nullptr, 0); s_c.O[0] = (float)w; s_c.O[1] = (float)h; s_c.O[2] = 1.f / w; s_c.O[3] = 1.f / h; Set(c); c->Draw(3, 0);
}
static void SceneConsts() {
    s_c.S[0] = (float)g_rW; s_c.S[1] = (float)g_rH; s_c.S[2] = 1.f / g_rW; s_c.S[3] = 1.f / g_rH;
    // the projection's part of the camera: row 3 (w) is the way it looks, row 2 (z) the same times A, plus B
    const Mat& v = g_f.vp; double l2 = 0, a = 0, x = 0, y = 0; for (int j = 0; j < 3; ++j) { l2 += v.m[3][j] * v.m[3][j]; a += v.m[2][j] * v.m[3][j]; x += v.m[0][j] * v.m[0][j]; y += v.m[1][j] * v.m[1][j]; } a /= l2 > 0 ? l2 : 1;
    s_c.Z[0] = (float)a; s_c.Z[1] = (float)(v.m[2][3] - a * v.m[3][3]); s_c.Z[2] = (float)(1 / sqrt(std::max(1e-9, x))); s_c.Z[3] = (float)(1 / sqrt(std::max(1e-9, y)));
}
static ID3D11BlendState* Over() { static ID3D11BlendState* b = nullptr; if (!b) { D3D11_BLEND_DESC d = {}; auto& q = d.RenderTarget[0]; q.BlendEnable = TRUE; q.SrcBlend = D3D11_BLEND_ONE; q.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; q.BlendOp = q.BlendOpAlpha = D3D11_BLEND_OP_ADD; q.SrcBlendAlpha = D3D11_BLEND_ZERO; q.DestBlendAlpha = D3D11_BLEND_ONE; q.RenderTargetWriteMask = 7; s_dev->CreateBlendState(&d, &b); } return b; }
static void Mirrors(Ctx* c) {      // floors mirror what is on the screen. Everything here is made at full size: nothing small is stretched into the picture
    Mat inv; if (!MatInv(g_f.vp, inv)) return; const UINT w = g_rW, h = g_rH; if (!Need(s_refl, w, h, DXGI_FORMAT_R16G16B16A16_FLOAT) || !Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt)) return; c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex);
    for (int i = 0; i < 16; ++i) { s_c.M[i] = (float)inv.m[i / 4][i % 4]; s_c.N[i] = (float)g_f.vp.m[i / 4][i % 4]; } const double k = inv.m[3][2]; for (int i = 0; i < 3; ++i) s_c.R[i] = (float)(k != 0 ? inv.m[i][2] / k : 0);      // where every line of sight meets
    s_c.P[0] = std::max(0.f, std::min(1.f, g_cfg.ssrStrength)); Go(c, P_SSR, {s_refl.r}, w, h, {s_cur.s, s_depthS}); s_c.S[2] = 1.f / w; s_c.S[3] = 1.f / h; c->OMSetBlendState(Over(), nullptr, ~0u); Go(c, P_SSRPUT, {HdrView()}, g_rW, g_rH, {s_refl.s}); c->OMSetBlendState(nullptr, nullptr, ~0u); }
// The scene's distances at a half, a quarter ... of its size, in one picture with five levels
static ID3D11Texture2D* s_farT; static ID3D11ShaderResourceView *s_farS, *s_farIn[5]; static ID3D11RenderTargetView* s_farR[5]; static UINT s_farW, s_farH;
static void FarDrop() { REL(s_farS); for (auto& x : s_farIn) REL(x); for (auto& x : s_farR) REL(x); REL(s_farT); s_farW = s_farH = 0; }
static bool Far(Ctx* c, UINT w, UINT h) {
    if (!s_farT || s_farW != w || s_farH != h) { FarDrop(); D3D11_TEXTURE2D_DESC d = {std::max(16u, w / 2), std::max(16u, h / 2), 5, 1, DXGI_FORMAT_R32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0}; bool ok = SUCCEEDED(s_dev->CreateTexture2D(&d, nullptr, &s_farT)) && SUCCEEDED(s_dev->CreateShaderResourceView(s_farT, nullptr, &s_farS));
        for (UINT i = 0; ok && i < 5; ++i) { D3D11_RENDER_TARGET_VIEW_DESC r = {}; r.Format = d.Format; r.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; r.Texture2D.MipSlice = i; D3D11_SHADER_RESOURCE_VIEW_DESC v = {}; v.Format = d.Format; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MostDetailedMip = i; v.Texture2D.MipLevels = 1; ok = SUCCEEDED(s_dev->CreateRenderTargetView(s_farT, &r, &s_farR[i])) && SUCCEEDED(s_dev->CreateShaderResourceView(s_farT, &v, &s_farIn[i])); }
        if (!ok) { FarDrop(); return false; } s_farW = w; s_farH = h; }
    UINT a = w, b = h; for (int i = 0; i < 5; ++i) { s_c.P[0] = (float)a; s_c.P[1] = (float)b; s_c.P[2] = i ? 0.f : 1.f; a = std::max(1u, i ? a / 2 : std::max(16u, w / 2)); b = std::max(1u, i ? b / 2 : std::max(16u, h / 2)); Go(c, P_AOZ, {s_farR[i]}, a, b, {i ? s_farIn[i - 1] : s_depthS}); }
    return true; }
static bool AoOn() { return g_cfg.ao > 0; }
static int s_aoAt = -1;      // the picture for which s_cur and the distances were made
void PostAo(Ctx* c) {
    if (g_cfg.ssr && g_f.camOk && Start()) { StateKeep k(c); CapNote("the mod: reflections"); ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr); if (HdrView() && DepthNow(c)) { Common(c); SceneConsts(); s_c.Q[1] = g_cfg.aaMode == 3 ? (float)(g_f.index % 8) : 0.f; Mirrors(c); } }
    if (!AoOn() || !g_f.camOk || !Start()) return; StateKeep k(c); CapNote("the mod: ambient occlusion"); const UINT w = g_rW, h = g_rH; if (!HdrView() || !Need(s_ao[0], w, h, DXGI_FORMAT_R16G16_FLOAT) || !Need(s_ao[1], w, h, DXGI_FORMAT_R16G16_FLOAT) || !Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt)) return;
    ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr); if (!DepthNow(c)) return; Common(c); SceneConsts(); if (!Far(c, w, h)) return;
    s_c.P[0] = 48.f; s_c.P[2] = 6000.f; s_c.Q[3] = g_cfg.dbgAo & 2 ? 1.f : 0.f; s_c.Q[1] = g_cfg.aaMode == 3 ? (float)(g_f.index % 8) : 0.f; Go(c, P_AO, {s_ao[0].r}, w, h, {s_depthS, s_farS});
    s_c.P[0] = (float)w; s_c.P[1] = (float)h; s_c.P[2] = 1; s_c.P[3] = 0; Go(c, P_AOBLUR, {s_ao[1].r}, w, h, {s_ao[0].s}); s_c.P[2] = 0; s_c.P[3] = 1; Go(c, P_AOBLUR, {s_ao[0].r}, w, h, {s_ao[1].s});
    c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex); s_aoAt = g_f.index;
    s_c.P[2] = 4000.f; s_c.P[3] = 2000.f; s_c.Q[0] = std::max(0.f, std::min(2.f, g_cfg.aoStrength)); s_c.Q[2] = g_cfg.dbgAo & 1 ? 1.f : 0.f; if (!(g_cfg.dbgAo & 1)) c->OMSetBlendState(s_mul, nullptr, ~0u); Go(c, P_AOAPPLY, {HdrView()}, g_rW, g_rH, {s_ao[0].s, s_cur.s});
}
const char* PostCommon() { return kCommon; }
// what the water looks at: the light and the distances of everything solid, once a picture, and the camera (water.cpp)
bool PostWaterSource(Ctx* c, ID3D11ShaderResourceView*& light, ID3D11ShaderResourceView*& depth, ID3D11Buffer*& consts, ID3D11SamplerState** sm) {
    static int at = -1; static ID3D11Buffer* cb = nullptr; static ID3D11Device* of = nullptr; if (!Start() || !g_tex[TR_HDR]) return false; if (of != s_dev) { of = s_dev; REL(cb); D3D11_BUFFER_DESC b = {(sizeof(Consts) + 15) & ~15u, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0}; s_dev->CreateBuffer(&b, nullptr, &cb); } if (!cb) return false;
    if (at != g_f.index || !s_cur.t || !s_depthS || s_cur.w != (UINT)g_rW || s_cur.h != (UINT)g_rH) {
        if (s_aoAt != g_f.index || !s_cur.t) { if (!Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt) || !DepthNow(c)) return false; c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex); }
        Mat inv; if (!MatInv(g_f.vp, inv)) return false; const Consts keep = s_c; SceneConsts(); for (int i = 0; i < 16; ++i) { s_c.M[i] = (float)inv.m[i / 4][i % 4]; s_c.N[i] = (float)g_f.vp.m[i / 4][i % 4]; } const double k = inv.m[3][2]; for (int i = 0; i < 3; ++i) s_c.R[i] = (float)(k != 0 ? inv.m[i][2] / k : 0);
        s_c.P[0] = std::max(0.f, std::min(4.f, g_cfg.waterStrength)); s_c.Q[1] = g_cfg.aaMode == 3 ? (float)(g_f.index % 8) : 0.f; s_c.Q[2] = 1.f; D3D11_MAPPED_SUBRESOURCE m; const bool ok = SUCCEEDED(c->Map(cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); if (ok) { memcpy(m.pData, &s_c, sizeof s_c); c->Unmap(cb, 0); } s_c = keep; if (!ok) return false; at = g_f.index; }
    light = s_cur.s; depth = s_depthS; consts = cb; sm[0] = s_sm[0]; sm[1] = s_sm[1]; return true; }
static bool SmaaWeights(Ctx* c) {
    if (!Need(s_sIn, g_rW, g_rH, DXGI_FORMAT_R8G8B8A8_UNORM) || !Need(s_edge, g_rW, g_rH, DXGI_FORMAT_R8G8_UNORM) || !Need(s_weight, g_rW, g_rH, DXGI_FORMAT_R8G8B8A8_UNORM)) return false; const float z[4] = {};
    Go(c, P_SMAAIN, {s_sIn.r}, g_rW, g_rH, {s_cur.s}); c->ClearRenderTargetView(s_edge.r, z); Go(c, P_EDGE, {s_edge.r}, g_rW, g_rH, {s_sIn.s}); c->ClearRenderTargetView(s_weight.r, z); Go(c, P_WEIGHT, {s_weight.r}, g_rW, g_rH, {s_edge.s, s_area, s_search}); return true;
}
bool TaaWanted() { return g_cfg.aaMode == 3; }
static void Shutter(Ctx* c, bool have);
void PostScene(Ctx* c) {
    s_smaaDone = false; if (!Start()) return; const bool taa = TaaWanted() && g_f.camOk, smaa = g_cfg.aaMode == 2 || (TaaWanted() && !g_f.camOk), size = g_rW != g_bbW || g_rH != g_bbH, blur = g_cfg.motionBlur && g_f.camOk; if (!taa && !smaa && !size && !blur) return;
    StateKeep k(c); CapNote("the mod: the scene is whole"); if (!HdrView() || !Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt)) return; ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr); Common(c);
    s_c.S[0] = (float)g_rW; s_c.S[1] = (float)g_rH; s_c.S[2] = 1.f / g_rW; s_c.S[3] = 1.f / g_rH;
    if (taa || smaa) c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex);
    if (smaa && SmaaWeights(c)) Go(c, P_SMAABLEND, {HdrView()}, g_rW, g_rH, {s_cur.s, s_weight.s});
    if (taa && DepthNow(c)) {
        SceneConsts(); const DXGI_FORMAT H = DXGI_FORMAT_R16G16B16A16_FLOAT; bool ok = Need(s_hist[0], g_rW, g_rH, H) && Need(s_hist[1], g_rW, g_rH, H) && Need(s_thenZ[0], g_rW, g_rH, DXGI_FORMAT_R32_FLOAT) && Need(s_thenZ[1], g_rW, g_rH, DXGI_FORMAT_R32_FLOAT) && Need(s_vel, g_rW, g_rH, DXGI_FORMAT_R16G16_FLOAT);
        if (ok) {
            const bool edges = g_cfg.taaSmaa && SmaaWeights(c); const float far_[4] = {1000, 1000, 0, 0}; c->ClearRenderTargetView(s_vel.r, far_); Mat inv; const bool past = s_prevOk && !s_fresh && MatInv(g_f.vp, inv);
            if (past) { c->OMSetRenderTargets(1, &s_vel.r, k.dsv && g_b.ds && g_b.ds->role == TR_DEPTH ? k.dsv : nullptr); extern ID3D11DepthStencilView* g_sceneDsv; if (g_sceneDsv) { c->OMSetRenderTargets(1, &s_vel.r, g_sceneDsv); D3D11_VIEWPORT v = {g_f.jx, g_f.jy, (float)g_rW, (float)g_rH, 0, 1}; c->RSSetViewports(1, &v); MotionRender(c, s_vel.r, g_f.vp, s_prevVp); Common(c); }
                const Mat M = MatMul(s_prevVp, inv); for (int i = 0; i < 16; ++i) s_c.M[i] = (float)M.m[i / 4][i % 4]; } else for (int i = 0; i < 16; ++i) s_c.M[i] = i % 5 == 0;
            s_c.J[0] = g_f.jx; s_c.J[1] = g_f.jy; s_c.J[2] = past ? 0.f : 1.f; s_c.J[3] = 24.f; s_c.P[0] = 1.25f; s_c.P[1] = 1.0f; s_c.P[2] = 3.f; s_c.P[3] = edges ? 1.f : 0.f; s_c.Q[0] = (float)g_cfg.dbgTaa;
            s_moM = MatMul(s_prevVp, inv); s_moOk = past; const int n = s_hi ^ 1; Go(c, P_TAA, {s_hist[n].r, HdrView(), s_thenZ[n].r}, g_rW, g_rH, {s_cur.s, s_depthS, s_hist[s_hi].s, s_vel.s, s_thenZ[s_hi].s, edges ? s_weight.s : nullptr}); s_hi = n; s_prevVp = g_f.vp; s_prevOk = true; s_fresh = false; s_sinceLost = 0;
        }
    }
    if (blur) Shutter(c, taa); if (!taa) { s_prevVp = g_f.vp; s_prevOk = g_f.camOk; }
    if (size && Need(s_native, g_bbW, g_bbH, DXGI_FORMAT_R16G16B16A16_FLOAT)) { if (Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt)) { ID3D11RenderTargetView* z = nullptr; c->OMSetRenderTargets(1, &z, nullptr); c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex); Go(c, P_RESIZE, {s_native.r}, g_bbW, g_bbH, {s_cur.s}); s_smaaDone = true; } }
}
static void Shutter(Ctx* c, bool have) {      // have: TAA has drawn the ways already
    static LARGE_INTEGER f, last; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); const double dt = last.QuadPart ? (t.QuadPart - last.QuadPart) / (double)f.QuadPart : 0; last = t; if (dt <= 0 || dt > 0.2) return;
    if (!have) { Mat inv; s_moOk = s_prevOk && MatInv(g_f.vp, inv); if (!s_moOk || !DepthNow(c) || !Need(s_vel, g_rW, g_rH, DXGI_FORMAT_R16G16_FLOAT)) return; s_moM = MatMul(s_prevVp, inv); const float far_[4] = {1000, 1000, 0, 0}; c->ClearRenderTargetView(s_vel.r, far_); extern ID3D11DepthStencilView* g_sceneDsv; if (g_sceneDsv) { c->OMSetRenderTargets(1, &s_vel.r, g_sceneDsv); D3D11_VIEWPORT v = {0, 0, (float)g_rW, (float)g_rH, 0, 1}; c->RSSetViewports(1, &v); MotionRender(c, s_vel.r, g_f.vp, s_prevVp); Common(c); } }
    if (!s_moOk || !Need(s_cur, g_rW, g_rH, g_tex[TR_HDR]->fmt)) return; ID3D11RenderTargetView* z = nullptr; c->OMSetRenderTargets(1, &z, nullptr); c->CopyResource(s_cur.t, g_tex[TR_HDR]->tex); for (int i = 0; i < 16; ++i) s_c.M[i] = (float)s_moM.m[i / 4][i % 4];
    s_c.P[0] = (float)std::min(4.0, std::max(0.f, g_cfg.motionBlurAmount) / 60. / dt); s_c.P[1] = g_rW * 0.03f; Go(c, P_MOTION, {HdrView()}, g_rW, g_rH, {s_cur.s, s_depthS, s_vel.s}); }
ID3D11ShaderResourceView* PostToneInput() { return s_smaaDone && (g_rW != g_bbW || g_rH != g_bbH) ? s_native.s : nullptr; }
void PostToned(Ctx*) {}
void PostFinal(Ctx* c) {
    const Settings& q = g_cfg; const float ts = q.aaMode == 3 ? std::max(0.f, q.taaSharp) : 0.f; const bool rays = q.godRays || q.glare, lens = q.halo || q.flare || q.lensDirt || rays;
    if (!(ts > 0 || q.sharpen > 0 || q.vignetteOn || q.chromaOn || q.grainOn || lens || q.lensBend || q.exposure || (q.grading ? q.contrast : 1.f) != 1 || (q.grading ? q.saturation : 1.f) != 1 || (q.grading ? q.vibrance : 0.f) != 0 || (q.grading ? q.gamma : 1.f) != 1 || (q.grading ? q.temperature : 0.f) != 0 || (q.grading ? q.brightness : 0.f) != 0)) return;
    if (!Start() || !BackView()) return; StateKeep k(c); CapNote("the mod: the finished picture"); TexInfo* t = g_tex[TR_BACK]; if (!Need(s_pic, t->w, t->h, t->fmt)) return; ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr); Common(c); c->CopyResource(s_pic.t, t->tex);
    if (lens) { const DXGI_FORMAT F = DXGI_FORMAT_R16G16B16A16_FLOAT; const UINT w = t->w, h = t->h; if (Need(s_q, w / 4, h / 4, F) && Need(s_n[0], w / 8, h / 8, F) && Need(s_n[1], w / 8, h / 8, F) && Need(s_wide[0], w / 16, h / 16, F) && Need(s_wide[1], w / 16, h / 16, F)) {
        s_c.S[2] = 1.f / w; s_c.S[3] = 1.f / h; Go(c, P_BRIGHT, {s_q.r}, w / 4, h / 4, {s_pic.s}); auto blur = [&](Rt& to, Rt& from, float x, float y) { s_c.P[0] = x / to.w; s_c.P[1] = y / to.h; Go(c, P_BLUR, {to.r}, to.w, to.h, {from.s}); };
        blur(s_n[0], s_q, 1, 0); blur(s_n[1], s_n[0], 0, 1); blur(s_wide[0], s_n[1], 1.5f, 0); blur(s_wide[1], s_wide[0], 0, 1.5f); blur(s_wide[0], s_wide[1], 3, 0); blur(s_wide[1], s_wide[0], 0, 3); if (rays && Need(s_rays, w, h, F)) { s_c.P[0] = q.godRays ? q.godRaysAmount * 1.4f : 0; s_c.P[1] = q.glare ? 1.f : 0; Go(c, P_RAYS, {s_rays.r}, w, h, {s_n[1].s, s_q.s}); } } }
    static int eye = 0; bool sees = false; if (q.exposure && Need(s_eye[0], 1, 1, DXGI_FORMAT_R16G16B16A16_FLOAT) && Need(s_eye[1], 1, 1, DXGI_FORMAT_R16G16B16A16_FLOAT)) { sees = true; static DWORD last = 0; const DWORD now = GetTickCount(); static double had = 0; static LARGE_INTEGER f, was; LARGE_INTEGER t0; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); had = std::min(0.1, (t0.QuadPart - was.QuadPart) / (double)f.QuadPart); was = t0;
        if (now - last > 1000) { const float z[4] = {}; c->ClearRenderTargetView(s_eye[eye].r, z); } last = now; s_c.P[0] = (float)(1 - exp(-had * 0.9)); s_c.P[1] = (float)(1 - exp(-had * 2.2)); Go(c, P_METER, {s_eye[eye ^ 1].r}, 1, 1, {s_pic.s, s_eye[eye].s}); eye ^= 1; }      // dark to bright is quicker than bright to dark
    s_c.J[2] = sees ? 1.f : 0.f; s_c.P[0] = ts; s_c.P[1] = q.sharpen; s_c.P[2] = q.vignetteOn ? q.vignette : 0; s_c.P[3] = q.chromaOn ? q.chroma : 0; s_c.Q[0] = q.grainOn ? q.grain : 0; s_c.Q[1] = q.halo ? 0.6f : 0; s_c.Q[2] = q.flare ? 0.5f : 0; s_c.Q[3] = q.lensDirt ? 1.2f : 0; s_c.R[0] = q.lensBend ? 0.12f : 0; s_c.R[1] = (q.grading ? q.contrast : 1.f); s_c.R[2] = (q.grading ? q.saturation : 1.f); s_c.R[3] = (q.grading ? q.vibrance : 0.f); s_c.M[0] = std::max(0.3f, (q.grading ? q.gamma : 1.f)); s_c.M[1] = (q.grading ? q.temperature : 0.f); s_c.M[2] = (q.grading ? q.brightness : 0.f); s_c.M[3] = (float)(g_frameNo % 997) * 0.137f; s_c.J[3] = rays ? 1.f : 0;
    Go(c, P_FINAL, {BackView()}, t->w, t->h, {s_pic.s, lens ? s_n[1].s : nullptr, lens ? s_wide[1].s : nullptr, s_dust, rays ? s_rays.s : nullptr, sees ? s_eye[eye].s : nullptr});
}
// What is around a menu that does not fill the picture gets as dark as what is behind the menu
void PostDim(Ctx* c, int x, int y, int w, int h, float level) {
    if (!c || !Start() || (w >= g_bbW && h >= g_bbH)) return; StateKeep k(c); ID3D11RenderTargetView* b = BackView(); if (!b) return; Common(c); ID3D11ShaderResourceView* none[8] = {}; c->PSSetShaderResources(0, 8, none); c->OMSetRenderTargets(1, &b, nullptr); c->OMSetBlendState(s_mul, nullptr, ~0u); c->PSSetShader(s_ps[P_FILL], nullptr, 0); for (float& v : s_c.P) v = level; Set(c);
    const int r[2][4] = {{0, 0, w < g_bbW ? x : g_bbW, h < g_bbH ? y : g_bbH}, {w < g_bbW ? x + w : 0, h < g_bbH ? y + h : 0, g_bbW, g_bbH}}; for (auto& q : r) { D3D11_VIEWPORT v = {(float)q[0], (float)q[1], (float)(q[2] - q[0]), (float)(q[3] - q[1]), 0, 1}; if (v.Width < 1 || v.Height < 1) continue; c->RSSetViewports(1, &v); c->Draw(3, 0); } }
// The game's own brightness setting. The game sends it to the screen as a table of colors, which Windows only takes from a program that has the screen for itself, and since Windows 10 often not even then:
// the slider moved, and nothing happened. The same curve is laid over the finished picture instead, menus and films included, in every display mode. In the middle, where the game comes with it, nothing changes.
static float* s_client = nullptr;      // brightness, contrast, gamma, as the game keeps them
static bool ReadClient(float* v) { return s_client && ReadMem((uint32_t)(uintptr_t)s_client, v, 12) && v[0] >= 0 && v[0] <= 1 && v[1] >= 0 && v[1] <= 1 && v[2] >= .2f && v[2] <= 5; }
static void (__fastcall* o_Gamma)(void*, void*, uint8_t*);
static void __fastcall Hk_Gamma(void* dev, void* e, uint8_t* view) { extern bool DisplayManaged(); uint8_t* c = view ? *(uint8_t**)(view + 0x1c) : nullptr; if (c) s_client = (float*)(c + 0x98); if (!DisplayManaged()) o_Gamma(dev, e, view); else if (float v[3]; ReadClient(v)) { static float was[3]; if (memcmp(was, v, 12)) { memcpy(was, v, 12); Log("The game's brightness %.3f, contrast %.3f, gamma %.3f", v[0], v[1], v[2]); } } }
void PostCurveEarly() { GameCodeHook(G(0x10de6f30), (void*)&Hk_Gamma, (void**)&o_Gamma, "the game's brightness"); }
void PostCurve(Ctx* c) {
    float v[3]; if (!c || !ReadClient(v)) return; if (fabsf(v[0] - .5f) < .002f && fabsf(v[1] - .5f) < .002f && fabsf(v[2] - 1) < .002f) return; if (!Start() || !BackView()) return; StateKeep k(c); TexInfo* t = g_tex[TR_BACK]; if (!Need(s_pic, t->w, t->h, t->fmt)) return; ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr); Common(c); c->CopyResource(s_pic.t, t->tex);
    s_c.P[0] = 1 / v[2]; s_c.P[1] = v[1] + .5f; s_c.P[2] = (v[0] - .5f) * .5f - v[1] * .5f + .25f; Go(c, P_CURVE, {BackView()}, t->w, t->h, {s_pic.s}); }
void PostFrame() { if (++s_sinceLost > 3) s_fresh = true; }
bool PostJitter(float& x, float& y) {
    if (!TaaWanted() || !s_shadersReady || !g_cfg.taaJitter) return false; auto hal = [](int i, int b) { float f = 1, r = 0; while (i > 0) { f /= b; r += f * (i % b); i /= b; } return r; }; const int i = g_f.index % 16 + 1; x = hal(i, 2) - 0.5f; y = hal(i, 3) - 0.5f; return true; }
void PostInit() {}
