// Water that mirrors the room. Most water of the game shows a fixed picture (a cube of six) of some other place in its waves. Here such water is drawn a second time, with the
// game's own points and waves and a shader of the mod's: it follows each line of sight from the wave on through the picture's depths, and where that meets something, the light seen
// there takes the place of the fixed picture. Where it meets nothing (it would lie outside the screen) the fixed picture stays. No file of the game is changed, and any number of pools can be in sight.
#include "gfx.h"
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <string.h>
extern const char* PostCommon(); bool PostWaterSource(ID3D11DeviceContext* c, ID3D11ShaderResourceView*& light, ID3D11ShaderResourceView*& depth, ID3D11Buffer*& consts, ID3D11SamplerState** sm);
static const char kWater[] = R"(
cbuffer G : register(b0) { float4 g[80]; };      // the game's own constants for this water
Texture2D tWave : register(t0); SamplerState sWave : register(SWAVE); TextureCube tCube : register(TCUBE); SamplerState sCube : register(SCUBE);
#ifdef TRIP
Texture2D tRip : register(TRIP);
#endif
#ifdef TMASK
Texture2D tMask : register(TMASK); SamplerState sMask : register(SMASK);
#endif
#ifdef TTOP
Texture2D tTop : register(TTOP); Texture2D tBottom : register(TBOTTOM);
#endif
Texture2D tLight : register(t20); Texture2D<float> tDepth : register(t21);
float3 World(float2 uv, float d) { float4 q = mul(cM, float4(uv.x * 2 - 1, 1 - uv.y * 2, d, 1)); return q.xyz / q.w; }
bool At(float3 p, out float2 s, out float w) { float4 q = mul(cN, float4(p, 1)); w = q.w; s = q.xy / max(q.w, 1e-3) * float2(0.5, -0.5) + 0.5; return q.w > 1 && all(s > 0) && all(s < 1); }
float4 main(I i) : SV_Target {
    float2 uv = i.TEXCOORD6.xy / i.TEXCOORD6.w; float w = i.TEXCOORD6.w; float3 eye = cR.xyz, p = World(uv, cZ.x + cZ.y / w), v = normalize(p - eye);
    // the waves as the game has them
    float3 n = (tWave.Sample(sWave, i.TEXCOORD0.xy).xyz + tWave.Sample(sWave, i.TEXCOORD0.zw).xyz) * 2 - 2;
#ifdef TRIP
    n.xy += tRip.SampleLevel(sL, uv, 0).xy * RIPPLES;
#endif
    n.xy *= WAVES; float mask = 1;
#ifdef TMASK
    mask = tMask.Sample(sMask, i.TEXCOORD1.xy).x;
#endif
#ifdef TTOP
    { float2 at = float2(i.TEXCOORD1.z, WATERROW); mask *= saturate(saturate((i.TEXCOORD1.w - tBottom.SampleLevel(sL, at, 0).x) * 1e7) + saturate((tTop.SampleLevel(sL, at, 0).x - i.TEXCOORD1.w) * 1e7)); }
#endif
#ifdef SHORE
    { float dd = tDepth.SampleLevel(sP, uv, 0); mask *= Hand(dd) ? 0 : saturate((Dist(dd) - w) / max(0, 0.001)); }
#endif
    if (mask <= 0.002) return 0;
    n.xy *= mask; n = normalize(n);
    float3 X = i.TEXCOORD3.xyz, Y = i.TEXCOORD4.xyz, Z = i.TEXCOORD5.xyz; float3 t = i.TEXCOORD7.xyz; t = normalize(t); float3 tr = 2 * dot(t, n) * n - t; float3 cubeAt = tr.x * X + tr.y * Y + tr.z * Z;      // what the game looks up in its picture
    float face = 1 - dot(n, t), f5 = abs(face); f5 = f5 * f5 * f5 * f5 * f5; float f = saturate(FRESNEL.y * f5 + FRESNEL.x);
    float3 own = TINT * f * mask; float4 cube = tCube.SampleLevel(sCube, cubeAt, 40 / (POWER + 50)); float3 fixedLight = cube.rgb * pow(abs(cube.a * 16 + 1), 2.2) * own * CUBE * SCALE;
    // the same way on through the room. The surface's own way up comes from the points themselves
    float3 up = normalize(cross(ddx(p), ddy(p))); if (dot(up, v) > 0) up = -up; float3 wn = normalize(X * n.x + Y * n.y + Z * n.z); if (dot(wn, up) < 0) wn = -wn; wn = normalize(lerp(up, wn, cQ.z)); float3 r = reflect(v, wn); float lift = dot(r, up); if (lift < 0.03) r = normalize(r + up * (0.03 - lift));
    float noise = frac(52.9829189 * frac(dot(uv * cS.xy + 5.588238 * cQ.y, float2(0.06711056, 0.00583715)))), len = 3 + w * 0.012, a = 0, e = len * (0.4 + noise); float2 s, hit = -1; float sw; bool met = false;
    [loop] for (int k = 0; k < 44; ++k) { if (!At(p + r * e, s, sw)) break; float sd = tDepth.SampleLevel(sP, s, 0); float over = sw - Dist(sd); if (!Hand(sd) && over > 0.2 && over < len * 1.5 + 5) { met = true; hit = s; break; } a = e; e += len; len *= 1.115; }
    [unroll] for (int j = 0; j < 5; ++j) if (met) { float m = (a + e) * 0.5; At(p + r * m, s, sw); if (sw > Dist(tDepth.SampleLevel(sP, s, 0))) { e = m; hit = s; } else a = m; }
    float2 edge = saturate((0.5 - abs(hit - 0.5)) * 9); float sure = met ? edge.x * edge.y : 0;
    float bright = max(TINT.x, max(TINT.y, TINT.z)); float3 seen = min(tLight.SampleLevel(sL, hit, 0).rgb, 40) * f * cP.x * mask * (bright > 0 ? TINT / bright : 1);
#ifdef SHOW
    return float4(SHOW, 0);
#endif
    // (a way that leaves the screen finds nothing: there the fixed picture stays, but not brighter than the real light beside it)
    return float4((seen * sure - fixedLight * lerp(0.5, 1, sure)) * PRE, 0);
}
)";
namespace {
struct Job { ShaderInfo* i; bool pre; }; struct Shader { ID3D11PixelShader* ps[2] = {}; bool asked[2] = {}, bad = false; };
std::unordered_map<ShaderInfo*, Shader> s_all; std::mutex s_m; std::deque<Job> s_jobs; HANDLE s_more = nullptr; ID3D11BlendState* s_add = nullptr; int s_n = 0, s_draws = 0, s_last = 0; std::string s_show; volatile LONG s_gen = 0;
struct In { std::string name; UINT index, sys, reg; uint8_t mask; };
std::vector<In> Inputs(const std::vector<uint8_t>& b) {
    std::vector<In> r; auto u = [&](size_t o) { uint32_t v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; }; if (b.size() < 36) return r;
    for (uint32_t k = 0, c = u(28); k < c && k < 16; ++k) { const uint32_t o = u(32 + 4 * k); if (o + 16 > b.size() || memcmp(&b[o], "ISGN", 4)) continue; const uint32_t d = o + 8, n = u(d); for (uint32_t j = 0; j < n && j < 32; ++j) { const uint32_t a = d + 8 + 24 * j; if (a + 24 > b.size()) break; const uint32_t s = d + u(a); In i; for (uint32_t x = s; x < b.size() && b[x]; ++x) i.name += (char)b[x]; i.index = u(a + 4); i.sys = u(a + 8); i.reg = u(a + 16); i.mask = (uint8_t)(u(a + 20) & 15); r.push_back(i); } }
    return r; }
int Smp(const ShaderInfo* i, const char* n) { for (auto& r : i->res) if (r.type == 3 && !strcmp(r.name, n)) return r.slot; return -1; }
std::string Source(ShaderInfo* i, bool pre) {
    char b[200]; std::string s; auto def = [&](const char* n, char k, int v) { snprintf(b, sizeof b, "#define %s %c%d\n", n, k, v); s += b; };
    const char* wave = nullptr; for (auto& r : i->res) if (r.type == 2 && !r.slot) wave = r.name; if (!wave || strncmp(wave, "mtbSample", 9)) return "";
    int sw = Smp(i, wave), sc = Smp(i, "s_specular_cubemap"), tc = i->Tex("s_specular_cubemap"); if (sw < 0 || sc < 0 || tc < 0) return ""; def("SWAVE", 's', sw); def("TCUBE", 't', tc); def("SCUBE", 's', sc);
    const char* mask = !strcmp(wave, "mtbSampleSlot1") ? "mtbSampleSlot2" : "mtbSampleSlot3"; const int tm = i->Tex(mask), sm = Smp(i, mask); if (tm > 0 && sm >= 0) { def("TMASK", 't', tm); def("SMASK", 's', sm); }
    if (i->Tex("s_ripple_map") >= 0) def("TRIP", 't', i->Tex("s_ripple_map")); if (i->Tex("s_top_water_depth_mask") >= 0 && i->Tex("s_bottom_water_depth_mask") >= 0) { def("TTOP", 't', i->Tex("s_top_water_depth_mask")); def("TBOTTOM", 't', i->Tex("s_bottom_water_depth_mask")); }
    if (i->Var("alphaFadeZbias") >= 0) s += "#define SHORE\n"; s += pre ? "#define PRE 1\n" : "#define PRE i.TEXCOORD7.w * OPACITY\n"; if (!s_show.empty()) s += "#define SHOW " + s_show + "\n";
    // where the game's own numbers for this water lie: the shader says it by name
    static const struct { const char *mine, *game; int n; } kReg[] = {{"RIPPLES", "rippleStrength", 1}, {"WAVES", "normalMapStrength", 1}, {"WATERROW", "water_row_sample", 1}, {"FRESNEL", "specularReflectivityConst", 2}, {"POWER", "specularPower", 1}, {"TINT", "specularColor", 3}, {"CUBE", "specularCubeMapBrightness", 1}, {"SCALE", "globalScale", 1}, {"OPACITY", "globalOpacity", 1}};
    for (auto& q : kReg) { const int o = i->Var(q.game, false); if (o < 0 && strcmp(q.game, "water_row_sample")) return ""; if (o >= 0) { snprintf(b, sizeof b, "#define %s g[%d].%.*s\n", q.mine, o / 16, q.n, &"xyzw"[o % 16 / 4]); s += b; } }
    std::string c = PostCommon(); auto put = [&](const char* a, const char* w) { const size_t k = c.find(a); if (k != std::string::npos) c.replace(k, strlen(a), w); }; put("register(b0)", "register(b2)"); put("register(s0)", "register(s14)"); put("register(s1)", "register(s15)"); s += c;
    s += "struct I {\n"; bool has[8] = {}; for (auto& q : Inputs(i->code)) { const int n = q.mask == 15 ? 4 : q.mask == 7 ? 3 : q.mask == 3 ? 2 : q.mask == 1 ? 1 : 0; if (!n) return ""; if (q.sys == 1) snprintf(b, sizeof b, "    float4 %s%u : SV_Position;\n", q.name.c_str(), q.index); else snprintf(b, sizeof b, "    float%d %s%u : %s%u;\n", n, q.name.c_str(), q.index, q.name.c_str(), q.index); s += b; if (q.name == "TEXCOORD" && q.index < 8) has[q.index] = true; }
    s += "};\n"; for (int k : {0, 3, 4, 5, 6, 7}) if (!has[k]) return ""; return s + kWater; }
DWORD WINAPI Work(LPVOID) {
    for (;;) { WaitForSingleObject(s_more, INFINITE); for (;;) { Job j; { std::lock_guard<std::mutex> l(s_m); if (s_jobs.empty()) break; j = s_jobs.front(); s_jobs.pop_front(); }
            const LONG gen = s_gen; const std::string src = Source(j.i, j.pre); ID3D11PixelShader* p = nullptr; ID3DBlob* b = nullptr; std::string e; if (src.empty()) e = "another kind of water"; else if (SUCCEEDED(BsrCompile(src.c_str(), src.size(), "main", "ps_5_0", nullptr, &b, &e))) {
                // the inputs have to lie where the game's own shader has them
                std::vector<uint8_t> mine((uint8_t*)b->GetBufferPointer(), (uint8_t*)b->GetBufferPointer() + b->GetBufferSize()); auto A = Inputs(mine), B = Inputs(j.i->code); bool ok = A.size() == B.size(); for (size_t k = 0; ok && k < A.size(); ++k) ok = A[k].index == B[k].index && A[k].reg == B[k].reg && A[k].mask == B[k].mask; if (!ok) e = "its inputs lie elsewhere"; else g_dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &p); }
            if (b) b->Release(); if (!p) Log("Water %s: %s", j.i->name, e.c_str()); std::lock_guard<std::mutex> l(s_m); if (gen != s_gen) { if (p) p->Release(); continue; } auto& s = s_all[j.i]; if (p) { s.ps[j.pre] = p; ++s_n; } else s.bad = true; } } }
}
bool WaterIs(const ShaderInfo* i) { return i && i->stage == 1 && (i->kind == SK_BASE || i->kind == SK_LAYER) && i->Tex("s_specular_cubemap") >= 0 && (i->Var("waterDiffuseColor") >= 0 || i->Tex("s_ripple_map") >= 0 || i->Tex("s_top_water_depth_mask") >= 0); }
// after the game has drawn this water: true if the mod's shader is set and the same is to be drawn once more
bool WaterBegin(ID3D11DeviceContext* c) {
    ShaderInfo* i = g_b.ps; if (!g_cfg.water || !i || !i->water || !g_b.rt0 || g_b.rt0->role != TR_HDR || !g_b.ds || g_b.ds->role != TR_DEPTH || g_f.resolved || !g_f.camOk || !g_b.pscbo) return false;
    const D3D11_RENDER_TARGET_BLEND_DESC* q = g_b.blend ? &g_b.blend->RenderTarget[0] : nullptr; const bool pre = !q || !q->BlendEnable || q->SrcBlend == D3D11_BLEND_ONE; if (!pre && q->SrcBlend != D3D11_BLEND_SRC_ALPHA) return false;
    ID3D11PixelShader* p = nullptr; { std::lock_guard<std::mutex> l(s_m); if (!s_more) { s_more = CreateEventW(nullptr, FALSE, FALSE, nullptr); CreateThread(nullptr, 0, Work, nullptr, 0, nullptr); } auto& s = s_all[i]; if (s.bad) return false; p = s.ps[pre]; if (!p && !s.asked[pre]) { s.asked[pre] = true; s_jobs.push_back({i, pre}); SetEvent(s_more); } } if (!p) return false;
    ID3D11ShaderResourceView* in[2]; ID3D11Buffer* cb; ID3D11SamplerState* sm[2]; g_mine = true; bool ok = PostWaterSource(c, in[0], in[1], cb, sm);
    if (ok && !s_add) { D3D11_BLEND_DESC d = {}; auto& r = d.RenderTarget[0]; r.BlendEnable = TRUE; r.SrcBlend = r.DestBlend = D3D11_BLEND_ONE; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.SrcBlendAlpha = D3D11_BLEND_ZERO; r.DestBlendAlpha = D3D11_BLEND_ONE; r.RenderTargetWriteMask = 7; g_dev->CreateBlendState(&d, &s_add); }
    if (ok) { c->PSSetShader(p, nullptr, 0); c->PSSetShaderResources(20, 2, in); c->PSSetConstantBuffers(2, 1, &cb); c->PSSetSamplers(14, 2, sm); } g_mine = false; if (!ok) return false; ++s_draws; return true; }
ID3D11BlendState* WaterBlend() { return s_add; }
// tests: how many points of the picture are such water
int g_waterPix = 0; static ID3D11Query* s_q[128]; static uint32_t s_qi = 0, s_qo = 0; static int s_sum = 0;
void WaterCount(ID3D11DeviceContext* c, bool begin) { if (s_qi - s_qo >= 128) return; auto*& q = s_q[s_qi & 127]; if (!q) { D3D11_QUERY_DESC d = {D3D11_QUERY_OCCLUSION, 0}; g_dev->CreateQuery(&d, &q); } if (!q) return; if (begin) c->Begin(q); else { c->End(q); ++s_qi; } }
void WaterCounted(ID3D11DeviceContext* c) { static int quiet = 0; int n = 0; while (s_qo != s_qi) { UINT64 v = 0; if (c->GetData(s_q[s_qo & 127], &v, sizeof v, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) break; ++s_qo; s_sum += (int)v; ++n; } if (n) { g_waterPix = s_sum; s_sum = 0; quiet = 0; } else if (++quiet > 8) g_waterPix = 0; }
void WaterFrame() { s_last = s_draws; s_draws = 0; }
void WaterLost() { std::lock_guard<std::mutex> l(s_m); InterlockedIncrement(&s_gen); for (auto& s : s_all) for (auto*& p : s.second.ps) if (p) p->Release(); s_all.clear(); s_jobs.clear(); s_n = 0; }
void WaterShow(const std::string& what) { s_show = what; WaterLost(); }      // tests: "water <an expression>" shows it in place of the light
void WaterNote(FILE* f) { std::lock_guard<std::mutex> l(s_m); fprintf(f, "%d kinds of water ready, %d drawn again in the last picture\n", s_n, s_last); for (auto& s : s_all) fprintf(f, " %s%s%s%s\n", s.first->name, s.second.ps[0] ? " alpha" : "", s.second.ps[1] ? " one" : "", s.second.bad ? " (not this one)" : ""); }
