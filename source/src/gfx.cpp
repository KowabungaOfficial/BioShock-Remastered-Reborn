#include <d3d10.h>
#include <map>
// The device and its context: which texture is which, the size the scene is drawn at, the camera's small steps for TAA, and
// the places in a frame where the mod's own passes go (post.cpp).
#include "gfx.h"
#include <unordered_map>
#include <algorithm>
#include <math.h>
HWND g_hwnd; ID3D11Device* g_dev; ID3D11DeviceContext* g_ctx; IDXGISwapChain* g_swap; volatile LONG g_frameNo = 0;
ID3D11DepthStencilView* g_sceneDsv = nullptr; Bound g_b; bool g_mine = false; int g_bbW = 0, g_bbH = 0, g_rW = 0, g_rH = 0; TexInfo* g_tex[TR_COUNT]; FrameState g_f;
void RendererShowsPictures(); bool SaveTexture(ID3D11Resource* res, const wchar_t* path, UINT maxW, const RECT* crop);
typedef ID3D11Device Dev; typedef ID3D11DeviceContext Ctx;
#define SM STDMETHODCALLTYPE

// ------------------------------------------------------------------ what is what. Every texture, view and buffer the game makes
// comes past here, so an address that is used anew is always known as what it is now.
template <class T> struct Known { SRWLOCK l = SRWLOCK_INIT; std::unordered_map<void*, T*> m;
    T* Get(void* p) { if (!p) return nullptr; AcquireSRWLockShared(&l); auto i = m.find(p); T* r = i == m.end() ? nullptr : i->second; ReleaseSRWLockShared(&l); return r; }
    void Set(void* p, T* v) { AcquireSRWLockExclusive(&l); if (v) m[p] = v; else m.erase(p); ReleaseSRWLockExclusive(&l); } };
static Known<ShaderInfo> s_shaders; static Known<TexInfo> s_texs, s_views; static Known<BufInfo> s_bufs; static Known<D3D11_BLEND_DESC> s_blends; static Known<D3D11_DEPTH_STENCIL_DESC> s_depths;
ShaderInfo* ShaderOf(void* p) { return s_shaders.Get(p); }
TexInfo* TexOf(ID3D11Resource* r) { return s_texs.Get(r); }
TexInfo* ViewTex(ID3D11View* v) { return s_views.Get(v); }
BufInfo* BufOf(ID3D11Buffer* b) { return s_bufs.Get(b); }

// The engine's two functions that make its render targets are called from one place for each: the place says which one it is.
static uint32_t s_where = 0;
static void* (__fastcall* o_NewTarget)(void*, void*, int, int, int, int, int, int); static void* (__fastcall* o_NewDepth)(void*, void*, int, int, int, int, int, int);
static void* __fastcall Hk_NewTarget(void* t, void* e, int a, int w, int h, int f, int x, int y) { const uint32_t was = s_where; s_where = (uint32_t)(uintptr_t)__builtin_return_address(0) - g_delta; void* r = o_NewTarget(t, e, a, w, h, f, x, y); s_where = was; return r; }
static void* __fastcall Hk_NewDepth(void* t, void* e, int a, int w, int h, int f, int x, int y) { const uint32_t was = s_where; s_where = (uint32_t)(uintptr_t)__builtin_return_address(0) - g_delta; void* r = o_NewDepth(t, e, a, w, h, f, x, y); s_where = was; return r; }
static TexRole RoleOf(uint32_t at, UINT bind) {
    switch (at) {
    case 0x10e0bf57 + 5: return TR_HDR; case 0x10e0c01a + 5: return TR_SUB; case 0x10e0c06c + 5: case 0x10e0c164 + 5: return TR_SMALL; case 0x10e0c0be + 5: return TR_DISTORT; case 0x10e0c109 + 5: return TR_BLOOM;
    case 0x10e0c1af + 5: return TR_TRANS; case 0x10e0c1f8 + 5: return TR_SUBCOPY; case 0x10e0c2cb + 5: return TR_MASK; case 0x10e0c3ff + 5: return TR_SHADOW; case 0x10e0c44d + 5: return TR_EDGE;
    case 0x10e0c26c + 5: case 0x10e0c497 + 5: return TR_BACKCOPY;
    case 0x10de5ab6 + 5: case 0x10de66ce + 5: return bind & D3D11_BIND_DEPTH_STENCIL ? TR_DEPTH : TR_DEPTHCOPY; case 0x10e0bfd3 + 5: return bind & D3D11_BIND_DEPTH_STENCIL ? TR_SUBDEPTH : TR_SUBDEPTHCOPY; case 0x10e0c316 + 5: return bind & D3D11_BIND_DEPTH_STENCIL ? TR_SHADOWDEPTH : TR_NONE; }
    return TR_NONE;
}
static bool Scaled(TexRole r) { return r >= TR_HDR && r <= TR_MASK; }
static float SceneScale() { return std::max(50, std::min(200, g_cfg.renderScale)) / 100.f; }      // the world only: menus, HUD and text always have the picture's own size

// ------------------------------------------------------------------ the functions as they were
static HRESULT (SM *o_CreateBuffer)(Dev*, const D3D11_BUFFER_DESC*, const D3D11_SUBRESOURCE_DATA*, ID3D11Buffer**);
static HRESULT (SM *o_CreateTex)(Dev*, const D3D11_TEXTURE2D_DESC*, const D3D11_SUBRESOURCE_DATA*, ID3D11Texture2D**);
static HRESULT (SM *o_CreateSRV)(Dev*, ID3D11Resource*, const D3D11_SHADER_RESOURCE_VIEW_DESC*, ID3D11ShaderResourceView**);
static HRESULT (SM *o_CreateRTV)(Dev*, ID3D11Resource*, const D3D11_RENDER_TARGET_VIEW_DESC*, ID3D11RenderTargetView**);
static HRESULT (SM *o_CreateDSV)(Dev*, ID3D11Resource*, const D3D11_DEPTH_STENCIL_VIEW_DESC*, ID3D11DepthStencilView**);
static HRESULT (SM *o_CreateIL)(Dev*, const D3D11_INPUT_ELEMENT_DESC*, UINT, const void*, SIZE_T, ID3D11InputLayout**);
static HRESULT (SM *o_CreateVS)(Dev*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11VertexShader**);
static HRESULT (SM *o_CreatePS)(Dev*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
static HRESULT (SM *o_CreateBS)(Dev*, const D3D11_BLEND_DESC*, ID3D11BlendState**);
static HRESULT (SM *o_CreateDS)(Dev*, const D3D11_DEPTH_STENCIL_DESC*, ID3D11DepthStencilState**);
static HRESULT (SM *o_CreateSampler)(Dev*, const D3D11_SAMPLER_DESC*, ID3D11SamplerState**);
static void (SM *o_VSSetCB)(Ctx*, UINT, UINT, ID3D11Buffer* const*); static void (SM *o_PSSetCB)(Ctx*, UINT, UINT, ID3D11Buffer* const*);
static void (SM *o_PSSetSRV)(Ctx*, UINT, UINT, ID3D11ShaderResourceView* const*);
static void (SM *o_PSSetShader)(Ctx*, ID3D11PixelShader*, ID3D11ClassInstance* const*, UINT); static void (SM *o_VSSetShader)(Ctx*, ID3D11VertexShader*, ID3D11ClassInstance* const*, UINT);
static void (SM *o_DrawIndexed)(Ctx*, UINT, UINT, INT); static void (SM *o_Draw)(Ctx*, UINT, UINT);
static HRESULT (SM *o_Map)(Ctx*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*); static void (SM *o_Unmap)(Ctx*, ID3D11Resource*, UINT);
static void (SM *o_IASetIL)(Ctx*, ID3D11InputLayout*); static void (SM *o_IASetVB)(Ctx*, UINT, UINT, ID3D11Buffer* const*, const UINT*, const UINT*); static void (SM *o_IASetIB)(Ctx*, ID3D11Buffer*, DXGI_FORMAT, UINT);
static void (SM *o_OMSet)(Ctx*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
static void (SM *o_OMSetBlend)(Ctx*, ID3D11BlendState*, const FLOAT*, UINT); static void (SM *o_OMSetDepth)(Ctx*, ID3D11DepthStencilState*, UINT);
static void (SM *o_SetVP)(Ctx*, UINT, const D3D11_VIEWPORT*); static void (SM *o_SetSc)(Ctx*, UINT, const D3D11_RECT*);
static void (SM *o_ClearRTV)(Ctx*, ID3D11RenderTargetView*, const FLOAT*); static void (SM *o_ClearDSV)(Ctx*, ID3D11DepthStencilView*, UINT, FLOAT, UINT8);
static void (SM *o_CopyRes)(Ctx*, ID3D11Resource*, ID3D11Resource*); static void (SM *o_CopySub)(Ctx*, ID3D11Resource*, UINT, UINT, UINT, UINT, ID3D11Resource*, UINT, const D3D11_BOX*);
static HRESULT (SM *o_Present)(IDXGISwapChain*, UINT, UINT); static HRESULT (SM *o_Resize)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
static HRESULT (SM *o_SetFull)(IDXGISwapChain*, BOOL, IDXGIOutput*); static HRESULT (SM *o_ResizeTarget)(IDXGISwapChain*, const DXGI_MODE_DESC*);

// ------------------------------------------------------------------ one frame written down (command "cap")
static FILE* s_cap; static int s_capDraw, s_capStop = -1, s_capConst = 0; static volatile LONG s_capWanted = 0;
struct Layout { std::vector<D3D11_INPUT_ELEMENT_DESC> e; }; static Known<Layout> s_layouts;
bool LayoutPosition(ID3D11InputLayout* il, UINT* slot, UINT* off, DXGI_FORMAT* f) {
    Layout* l = s_layouts.Get(il); if (!l) return false; UINT at[8] = {};
    for (auto& e : l->e) { UINT o = e.AlignedByteOffset; const UINT sl = e.InputSlot & 7; if (o == D3D11_APPEND_ALIGNED_ELEMENT) o = at[sl]; const UINT size = e.Format == DXGI_FORMAT_R32G32B32A32_FLOAT ? 16 : e.Format == DXGI_FORMAT_R32G32B32_FLOAT ? 12 : e.Format == DXGI_FORMAT_R32G32_FLOAT || e.Format == DXGI_FORMAT_R16G16B16A16_FLOAT ? 8 : 4; at[sl] = o + size;
        if (!_strnicmp(e.SemanticName, "POSITION", 8) && e.SemanticIndex == 0) { *slot = sl; *off = o; *f = e.Format; return true; } }
    return false;
}
static void Tex(ID3D11View* v, char* b, size_t n) {
    if (!v) { snprintf(b, n, "-"); return; }
    static const char* kN[] = {"", "hdr", "depth", "depthcopy", "sub", "subdepth", "subdepthcopy", "small", "bloom", "distort", "trans", "subcopy", "mask", "shadow", "shadowdepth", "edge", "backcopy", "back", "water"};
    ID3D11Resource* r = nullptr; v->GetResource(&r); ID3D11Texture2D* t = nullptr; D3D11_TEXTURE2D_DESC d = {}; TexInfo* i = TexOf(r);
    if (r && SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) && t) { t->GetDesc(&d); t->Release(); }
    snprintf(b, n, "%s%04x:%ux%u f%d", i ? kN[i->role] : "", (unsigned)((uintptr_t)r >> 4 & 0xffff), d.Width, d.Height, (int)d.Format); if (r) r->Release();
}
static void CapDraw(Ctx* c, const char* what, UINT n, UINT first, INT base) {
    const int i = s_capDraw++; char b[96]; D3D11_PRIMITIVE_TOPOLOGY t; c->IAGetPrimitiveTopology(&t);
    fprintf(s_cap, "#%d %s %u @%u+%d top %d  VS %s %08x  PS %s %08x\n", i, what, n, first, base, (int)t, g_b.vs ? g_b.vs->name : "-", g_b.vs ? (unsigned)g_b.vs->hash : 0, g_b.ps ? g_b.ps->name : "-", g_b.ps ? (unsigned)g_b.ps->hash : 0);
    fprintf(s_cap, "      rt"); for (int k = 0; k < 4; ++k) if (g_b.rtv[k]) { Tex(g_b.rtv[k], b, 96); fprintf(s_cap, " %s", b); } Tex(g_b.dsv, b, 96); fprintf(s_cap, " ds %s vp %g,%g %gx%g %g..%g", b, g_b.vp.TopLeftX, g_b.vp.TopLeftY, g_b.vp.Width, g_b.vp.Height, g_b.vp.MinDepth, g_b.vp.MaxDepth);
    if (g_b.blend) { auto& q = g_b.blend->RenderTarget[0]; if (q.BlendEnable) fprintf(s_cap, " blend %d,%d,%d a %d,%d,%d", q.SrcBlend, q.DestBlend, q.BlendOp, q.SrcBlendAlpha, q.DestBlendAlpha, q.BlendOpAlpha); if (q.RenderTargetWriteMask != 15) fprintf(s_cap, " mask %x", q.RenderTargetWriteMask); }
    if (g_b.depth) { fprintf(s_cap, " z%d w%d f%d", g_b.depth->DepthEnable, g_b.depth->DepthWriteMask, g_b.depth->DepthFunc); if (g_b.depth->StencilEnable) { ID3D11DepthStencilState* q; UINT m; c->OMGetDepthStencilState(&q, &m); if (q) q->Release(); fprintf(s_cap, " st ref %u r%x w%x f%d p%d", m, g_b.depth->StencilReadMask, g_b.depth->StencilWriteMask, g_b.depth->FrontFace.StencilFunc, g_b.depth->FrontFace.StencilPassOp); } }
    ID3D11RasterizerState* rs = nullptr; c->RSGetState(&rs); if (rs) { D3D11_RASTERIZER_DESC d; rs->GetDesc(&d); fprintf(s_cap, " cull%d bias %d/%g%s", d.CullMode, d.DepthBias, d.SlopeScaledDepthBias, d.ScissorEnable ? " sc" : ""); rs->Release(); }
    BufInfo* vb = BufOf(g_b.vb[0]); fprintf(s_cap, "\n      vb %p%s size %u stride %u off %u; tex", g_b.vb[0], vb && vb->dyn ? " dyn" : "", vb ? vb->size : 0, g_b.stride[0], g_b.voff[0]);
    ID3D11ShaderResourceView* v[12] = {}; c->PSGetShaderResources(0, 12, v); for (int k = 0; k < 12; ++k) if (v[k]) { Tex(v[k], b, 96); fprintf(s_cap, " %d=%s", k, b); v[k]->Release(); }
    if (s_capConst == 3) { extern void DrawnBy(FILE*); DrawnBy(s_cap); fprintf(s_cap, "\n      by"); uint32_t* sp = (uint32_t*)__builtin_frame_address(0); int k = 0; for (int i2 = 0; i2 < 900 && k < 14; ++i2) { uint32_t w; if (!ReadMem((uint32_t)(uintptr_t)(sp + i2), &w, 4)) break; const uint32_t a = w - g_delta; if (a > 0x10901005 && a < 0x114c5000) { uint8_t q3[7]; if (ReadMem(w - 7, q3, 7) && (q3[2] == 0xE8 || (q3[5] == 0xFF && (q3[6] & 0x38) == 0x10) || (q3[4] == 0xFF && (q3[5] & 0x38) == 0x10) || (q3[1] == 0xFF && (q3[2] & 0x38) == 0x10))) { fprintf(s_cap, " %08X", a); ++k; } } } }
    fprintf(s_cap, "\n");
    if (s_capConst == 1 || (s_capConst == 2 && i == s_capStop)) for (int s = 0; s < 2; ++s) { ShaderInfo* q = s ? g_b.ps : g_b.vs; BufInfo* cb = s ? g_b.pscb : g_b.vscb; if (!q || !cb || !cb->copy) continue;
        for (auto& w : q->vars) if (w.used && w.off + w.size <= (int)cb->size) { fprintf(s_cap, "        %s %s", s ? "p" : "v", w.name); for (int k = 0; k < w.size / 4 && k < 20; ++k) fprintf(s_cap, " %g", ((float*)(cb->copy + w.off))[k]); fprintf(s_cap, "\n"); } }
}
static void CapAfter(Ctx* c) {
    if (s_capDraw - 1 != s_capStop) return;
    ID3D11View* v[2] = {g_b.rtv[0], g_b.dsv}; const wchar_t* nm[2] = {L"cap_rt.bmp", L"cap_ds.bmp"};
    for (int i = 0; i < 2; ++i) if (v[i]) { ID3D11Resource* r = nullptr; v[i]->GetResource(&r); if (r) { SaveTexture(r, (g_modDir + nm[i]).c_str(), 1920, nullptr); r->Release(); } }
    ID3D11ShaderResourceView* s[4] = {}; c->PSGetShaderResources(0, 4, s); for (int i = 0; i < 4; ++i) if (s[i]) { ID3D11Resource* r = nullptr; s[i]->GetResource(&r); if (r) { SaveTexture(r, (g_modDir + L"cap_t" + std::to_wstring(i) + L".bmp").c_str(), 1920, nullptr); r->Release(); } s[i]->Release(); }
}
// ------------------------------------------------------------------ the shapes of people as they are drawn (for the tests): points, corners, pictures; every seam of a skin can be measured in them
static FILE* s_skin; static volatile LONG s_skinWanted = 0; static std::wstring s_skinTo; static std::unordered_map<uint64_t, int> s_skinSeen;
static bool CopyOut(Ctx* c, ID3D11Buffer* b, UINT at, UINT n, std::vector<uint8_t>& o) {
    D3D11_BUFFER_DESC d = {n, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0}; ID3D11Buffer* s = nullptr; if (!n || FAILED(g_dev->CreateBuffer(&d, nullptr, &s))) return false; D3D11_BOX x = {at, 0, 0, at + n, 1, 1}; c->CopySubresourceRegion(s, 0, 0, 0, 0, b, 0, &x);
    D3D11_MAPPED_SUBRESOURCE m; bool ok = false; if (SUCCEEDED(c->Map(s, 0, D3D11_MAP_READ, 0, &m))) { o.assign((uint8_t*)m.pData, (uint8_t*)m.pData + n); c->Unmap(s, 0); ok = true; } s->Release(); return ok; }
static void SkinDraw(Ctx* c, UINT n, UINT first, INT base) {
    BufInfo *vb = BufOf(g_b.vb[0]), *ib = BufOf(g_b.ib); if (!vb || !ib || !vb->dyn || vb->size < 0x200000 || g_b.ibf != DXGI_FORMAT_R16_UINT || n < 60) return; D3D11_PRIMITIVE_TOPOLOGY pt; c->IAGetPrimitiveTopology(&pt); if (pt != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) return;
    ID3D11ShaderResourceView* v[12] = {}; c->PSGetShaderResources(0, 12, v); int k = 0; for (auto x : v) k += x != nullptr; const uint64_t key = ((uint64_t)(uintptr_t)g_b.ib << 32) ^ ((uint64_t)first << 16) ^ n ^ ((uint64_t)(uint32_t)base << 8); const uint32_t id[2] = {(uint32_t)key, (uint32_t)(key >> 32)}; const bool was = g_mine; g_mine = true;
    if (k && !s_skinSeen[key]++) { std::vector<uint8_t> ix, vx; const UINT st = g_b.stride[0]; if (CopyOut(c, g_b.ib, g_b.iboff + first * 2, n * 2, ix)) { UINT a = 65535, b = 0; uint16_t* q = (uint16_t*)ix.data(); for (UINT i = 0; i < n; ++i) { a = std::min<UINT>(a, q[i]); b = std::max<UINT>(b, q[i]); } for (UINT i = 0; i < n; ++i) q[i] = (uint16_t)(q[i] - a);
            Layout* l = s_layouts.Get(g_b.il); if (l && CopyOut(c, g_b.vb[0], g_b.voff[0] + (base + a) * st, (b - a + 1) * st, vx)) { const uint32_t h[6] = {0x31575244, id[0], id[1], n, b - a + 1, st}; fwrite(h, 4, 6, s_skin); const uint32_t e = (uint32_t)l->e.size(); fwrite(&e, 4, 1, s_skin); for (auto& x : l->e) { char nm[16] = {}; snprintf(nm, 16, "%s", x.SemanticName); fwrite(nm, 1, 16, s_skin); const uint32_t w[4] = {x.SemanticIndex, (uint32_t)x.Format, x.AlignedByteOffset, x.InputSlot}; fwrite(w, 4, 4, s_skin); } fwrite(ix.data(), 1, ix.size(), s_skin); fwrite(vx.data(), 1, vx.size(), s_skin); } } }
    if (k) for (int i = 0; i < 12; ++i) if (v[i]) { ID3D11Resource* r = nullptr; v[i]->GetResource(&r); ID3D11Texture2D* t = nullptr; if (r && SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) && t) { D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); const int f = d.Format; const int bs = f >= 70 && f <= 72 ? 8 : f >= 73 && f <= 84 ? 16 : f >= 94 && f <= 99 ? 16 : 0; const uint64_t tk = key * 31 + (uintptr_t)t;
                if (bs && d.ArraySize == 1 && !s_skinSeen[tk]++) { UINT mip = 0; while (mip + 1 < d.MipLevels && (d.Width >> mip) > 1024) ++mip; const uint32_t w = d.Width >> mip, h2 = d.Height >> mip; const bool fresh = !s_skinSeen[(uint64_t)(uintptr_t)t * 977 + 5]++; uint32_t size = fresh ? (w + 3) / 4 * ((h2 + 3) / 4) * bs : 0; std::vector<uint8_t> px(size);
                    if (fresh) { D3D11_TEXTURE2D_DESC s = d; s.Width = w; s.Height = h2; s.MipLevels = 1; s.Usage = D3D11_USAGE_STAGING; s.BindFlags = 0; s.CPUAccessFlags = D3D11_CPU_ACCESS_READ; s.MiscFlags = 0; ID3D11Texture2D* z = nullptr; D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(g_dev->CreateTexture2D(&s, nullptr, &z))) { c->CopySubresourceRegion(z, 0, 0, 0, 0, t, mip, nullptr); if (SUCCEEDED(c->Map(z, 0, D3D11_MAP_READ, 0, &m))) { const UINT rb = (w + 3) / 4 * bs; for (UINT y = 0; y < (h2 + 3) / 4; ++y) memcpy(px.data() + y * rb, (uint8_t*)m.pData + y * m.RowPitch, rb); c->Unmap(z, 0); } z->Release(); } }
                    const uint32_t q[9] = {0x31584554, id[0], id[1], (uint32_t)i, (uint32_t)(uintptr_t)t, w, h2, (uint32_t)f, size}; fwrite(q, 4, 9, s_skin); fwrite(px.data(), 1, size, s_skin); } t->Release(); } if (r) r->Release(); }
    for (auto x : v) if (x) x->Release(); g_mine = was; }
bool SkinDump(const std::wstring& to) { s_skinTo = to; InterlockedExchange(&s_skinWanted, 1); for (int i = 0; i < 300 && s_skinWanted; ++i) Sleep(20); return !s_skinWanted; }
static void SkinFrame() { if (s_skinWanted == 2) { if (s_skin) fclose(s_skin); s_skin = nullptr; InterlockedExchange(&s_skinWanted, 0); } else if (s_skinWanted == 1) { s_skinSeen.clear(); s_skin = _wfopen(s_skinTo.c_str(), L"wb"); InterlockedExchange(&s_skinWanted, 2); } }
void CaptureCommand(FILE* f, const std::string& line) {        // cap [draw|-1] [constants: 1 all, 2 that draw]
    int stop = -1, k = 0; sscanf(line.c_str(), "%*s %d %d", &stop, &k); s_capStop = stop; s_capConst = k; InterlockedExchange(&s_capWanted, 1);
    for (int i = 0; i < 200 && s_capWanted; ++i) Sleep(25); fprintf(f, s_capWanted ? "no frame\n" : "written\n");
}
void CapNote(const char* t) { if (s_cap) fprintf(s_cap, "== %s\n", t); }
static void CapFrame() {
    if (s_cap) { fprintf(s_cap, "present, %d draws\n", s_capDraw); fclose(s_cap); s_cap = nullptr; InterlockedExchange(&s_capWanted, 0); }
    else if (s_capWanted) { s_capDraw = 0; s_cap = _wfopen((g_modDir + L"frame.txt").c_str(), L"wb"); if (!s_cap) InterlockedExchange(&s_capWanted, 0); }
}

// ------------------------------------------------------------------ matrices
bool MatInv(const Mat& a, Mat& o) {
    double t[4][8]; for (int i = 0; i < 4; ++i) for (int j = 0; j < 8; ++j) t[i][j] = j < 4 ? a.m[i][j] : (j - 4 == i);
    for (int c = 0; c < 4; ++c) { int p = c; for (int r = c + 1; r < 4; ++r) if (fabs(t[r][c]) > fabs(t[p][c])) p = r; if (fabs(t[p][c]) < 1e-30) return false; if (p != c) std::swap(t[p], t[c]);
        const double d = 1 / t[c][c]; for (double& x : t[c]) x *= d; for (int r = 0; r < 4; ++r) if (r != c && t[r][c] != 0) { const double k = t[r][c]; for (int j = 0; j < 8; ++j) t[r][j] -= k * t[c][j]; } }
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) o.m[i][j] = t[i][j + 4]; return true;
}
Mat MatMul(const Mat& a, const Mat& b) { Mat o; for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) { double s = 0; for (int k = 0; k < 4; ++k) s += a.m[i][k] * b.m[k][j]; o.m[i][j] = s; } return o; }

// The world's camera, from the constants of the world's own draws: what takes a model to the screen, less what takes it into the
// world. The first-person weapon has a camera of its own, so the one that most of the first draws agree on is taken.
static Mat s_vote[8]; static int s_voteN[8], s_votes = 0, s_voteDraws = 0;
static void CameraVote() {
    if (s_voteDraws >= 24 || !g_b.vs || !g_b.vscb || !g_b.vscb->copy || g_b.vs->wvp < 0 || g_b.vs->l2w < 0) return;
    const float* p = (const float*)(g_b.vscb->copy + g_b.vs->wvp); const float* l = (const float*)(g_b.vscb->copy + g_b.vs->l2w); Mat W, P, I;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) { P.m[i][j] = p[i * 4 + j]; W.m[i][j] = i < 3 ? l[j * 4 + i] : (j == 3); }
    if (!MatInv(W, I)) return; const Mat V = MatMul(P, I); ++s_voteDraws;
    for (int k = 0; k < s_votes; ++k) { double e = 0, s = 1; for (int i = 0; i < 4; ++i) for (int j = 0; j < 3; ++j) { e = std::max(e, fabs(V.m[i][j] - s_vote[k].m[i][j])); s = std::max(s, fabs(V.m[i][j])); } double t = 0; for (int i = 0; i < 4; ++i) t = std::max(t, fabs(V.m[i][3] - s_vote[k].m[i][3])); if (e < 1e-3 * s && t < 0.5) { ++s_voteN[k]; return; } }
    if (s_votes < 8) { s_vote[s_votes] = V; s_voteN[s_votes++] = 1; }
}
static void CameraCount() { int b = -1; for (int k = 0; k < s_votes; ++k) if (b < 0 || s_voteN[k] > s_voteN[b]) b = k; g_f.camOk = b >= 0; if (b >= 0) g_f.vp = s_vote[b]; }

// ------------------------------------------------------------------ before and after each draw
static ID3D11ShaderResourceView* s_toneWas = nullptr; static bool s_toneSet = false;
static D3D11_VIEWPORT s_realVP; static bool s_realOk = false;
static inline bool SceneTarget() { return g_b.ds && g_b.ds->role == TR_DEPTH && (!g_b.rt0 || g_b.rt0->role == TR_HDR || g_b.rt0->role == TR_MASK || g_b.rt0->role == TR_DISTORT); }
static void ApplyVP(Ctx* c) {
    if (!g_b.vpSet) return; const TexInfo* t = g_b.rt0 ? g_b.rt0 : g_b.ds; D3D11_VIEWPORT v = g_b.vp;
    if (t && t->w && (t->rw != t->w || t->rh != t->h)) { const float x = (float)t->rw / t->w, y = (float)t->rh / t->h; v.TopLeftX *= x; v.Width *= x; v.TopLeftY *= y; v.Height *= y; }
    if ((g_f.jx != 0 || g_f.jy != 0) && SceneTarget()) { v.TopLeftX += g_f.jx; v.TopLeftY += g_f.jy; }
    if (!s_realOk || memcmp(&v, &s_realVP, sizeof v)) { s_realVP = v; s_realOk = true; o_SetVP(c, 1, &v); }
}
static inline bool Additive(const D3D11_RENDER_TARGET_BLEND_DESC& q) { return q.SrcBlend == D3D11_BLEND_ONE && q.DestBlend == D3D11_BLEND_ONE; }
// ------------------------------------------------------------------ the switches: a constant of the engine's own shader is another one for this draw
static void Patch(Ctx* c, ID3D11Buffer* o, BufInfo* b, int off, float v) {
    if (!b || !b->copy || !o || off < 0 || off + 4 > (int)b->size) return; float& at = *(float*)(b->copy + off); if (at == v) return; const float was = at; at = v; D3D11_MAPPED_SUBRESOURCE m; g_mine = true; if (SUCCEEDED(o_Map(c, o, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, b->copy, b->size); o_Unmap(c, o, 0); } g_mine = false; (void)was; }
extern ID3D11PixelShader* g_shadowPs; static bool s_shadowSet = false;
static std::vector<D3D11_VIEWPORT> s_tiles; int g_tileMiss = 0, g_tileHit = 0;      // the parts of the shadow atlas drawn since it was cleared
extern std::map<int, int> g_tileSizes;
static void ShadowTile() { const D3D11_VIEWPORT& v = g_b.vp; if (g_cfg.dbgRemote) ++g_tileSizes[(int)v.Width]; for (auto& t : s_tiles) if (t.TopLeftX == v.TopLeftX && t.TopLeftY == v.TopLeftY && t.Width == v.Width && t.Height == v.Height) return; if (s_tiles.size() > 64) s_tiles.clear(); s_tiles.erase(std::remove_if(s_tiles.begin(), s_tiles.end(), [&](const D3D11_VIEWPORT& t) { return t.TopLeftX < v.TopLeftX + v.Width && v.TopLeftX < t.TopLeftX + t.Width && t.TopLeftY < v.TopLeftY + v.Height && v.TopLeftY < t.TopLeftY + t.Height; }), s_tiles.end()); s_tiles.push_back(v); }
std::map<int, int> g_tileSizes; void TilesNote(FILE* f) { const TexInfo* at = g_tex[TR_SHADOW]; fprintf(f, "one map of %u (%u for the engine), setting %d; its parts:", at ? at->rw : 0, at ? at->w : 0, g_cfg.shadowRes); for (auto& t : g_tileSizes) fprintf(f, " %dx%d", t.first, t.second); fprintf(f, "\n"); g_tileSizes.clear(); }      // tests: how large the parts were
static void SoftShadow(Ctx* c) {      // the mod's filter in place of the engine's
    static ID3D11Buffer* cb = nullptr; static ID3D11SamplerState* sm = nullptr; g_mine = true;
    if (!cb) { D3D11_BUFFER_DESC b = {32, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0}; o_CreateBuffer(g_dev, &b, nullptr, &cb); D3D11_SAMPLER_DESC s = {}; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; s.MaxLOD = D3D11_FLOAT32_MAX; o_CreateSampler(g_dev, &s, &sm); }
    // Each light has a part of one big map. The middle of this one's part follows from its matrix, so that no sample is taken from the light next to it.
    float v[8] = {1.5f / 1024 * std::max(0.3f, std::min(2.f, g_cfg.shadowSize)), g_cfg.aaMode == 3 ? (g_f.index % 16) * 0.61803f : 0.f, (float)g_cfg.shadowSoft, g_b.ps && g_b.ps->shadowMul ? 1.f : 0.f, 0, 0, 1, 1}; const TexInfo* at = g_tex[TR_SHADOW];
    if (g_b.pscb && g_b.pscb->copy && g_b.pscb->size >= 368 && at && g_f.camOk) { const float* m = (const float*)(g_b.pscb->copy + 272); double lx = 0, ly = 0; for (int j = 0; j < 3; ++j) { lx += g_f.vp.m[0][j] * g_f.vp.m[0][j]; ly += g_f.vp.m[1][j] * g_f.vp.m[1][j]; }      // (1 / tangent of half the view) squared
        auto dot = [&](const float* a, const float* b) { return a[0] * b[0] * lx + a[1] * b[1] * ly + a[2] * b[2]; }; const double w = dot(m + 12, m + 12), u = dot(m, m + 12) / w * at->rw, q = dot(m + 4, m + 12) / w * at->rh; const D3D11_VIEWPORT* best = nullptr; double d = 24; for (auto& t : s_tiles) { const double e = fabs(t.TopLeftX + t.Width * .5 - u) + fabs(t.TopLeftY + t.Height * .5 - q); if (e < d) { d = e; best = &t; } }
        if (best) { ++g_tileHit; v[4] = (best->TopLeftX + 1) / at->rw; v[5] = (best->TopLeftY + 1) / at->rh; v[6] = (best->TopLeftX + best->Width - 1) / at->rw; v[7] = (best->TopLeftY + best->Height - 1) / at->rh; } else ++g_tileMiss; }
    D3D11_MAPPED_SUBRESOURCE mp; if (cb && SUCCEEDED(o_Map(c, cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mp))) { memcpy(mp.pData, v, 32); o_Unmap(c, cb, 0); }
    o_PSSetCB(c, 1, 1, &cb); c->PSSetSamplers(5, 1, &sm); o_PSSetShader(c, g_shadowPs, nullptr, 0); g_mine = false; s_shadowSet = true; }
static bool LightCone() {      // a beam of light: a mesh whose sides fade with the angle, added to the picture
    ShaderInfo* p = g_b.ps; if (!p || p->coneEdge < 0 || !g_b.blend || !g_b.depth || g_b.depth->DepthWriteMask) return false; auto& q = g_b.blend->RenderTarget[0]; return q.BlendEnable && q.DestBlend == D3D11_BLEND_ONE; }
int g_seen[20];      // for tests: how often each effect was drawn. fog outside, fog inside, beams, sea rays, other cones, light meter, tone curve, distortion, soft particles, blur by distance, double picture, grey or night picture, radial blur, shadow tests, mirror passes
static void Seen() {
    extern bool FogIsIndoor(const float*); extern int BeamKind(); ShaderInfo* p = g_b.ps; if (p && p->fogT >= 0 && g_b.pscb && g_b.pscb->copy) { const float* t = (const float*)(g_b.pscb->copy + p->fogT); if (t[2] != 0 && t[0] != 0) ++g_seen[FogIsIndoor(t) ? 1 : 0]; }
    if (!p) return; const int k = BeamKind(); if (k) ++g_seen[1 + k]; else if (LightCone()) ++g_seen[4]; if (p->kind == SK_TONEMAP) { if (p->tK >= 0) ++g_seen[5]; if (p->tLut >= 0) ++g_seen[6]; } if (p->distort >= 0) ++g_seen[7]; if (p->softFade >= 0) ++g_seen[8]; if (p->post == PK_DOF) ++g_seen[9]; if (p->post == PK_DOUBLE) ++g_seen[10]; if (p->post == PK_DESAT || p->post == PK_NIGHT) ++g_seen[11]; if (p->post == PK_RADIAL) ++g_seen[12]; if (p->kind == SK_SHADOWTEST) ++g_seen[13]; if (g_b.rt0 && g_b.rt0->role == TR_SUB) ++g_seen[14]; }
static bool Switches(Ctx* c) {      // false: this draw is what a switch turns off
    ShaderInfo *v = g_b.vs, *p = g_b.ps; const Settings& q = g_cfg; if (q.dbgRemote) Seen();
    if (p && p->post) { switch (p->post) { case PK_DOF: if (!q.dof) return false; break; case PK_DOUBLE: if (!q.gaussBlur) return false; break; case PK_DESAT: case PK_NIGHT: case PK_TONE: if (!q.tint) return false; break; case PK_RADIAL: if (!q.radialBlur) return false; break; default: break; } }
    // Fog is worked out for each point of a thing, and for what lies behind the edge of a foggy place (a sheet over the edge, by the depth) in the pixel shader
    if (!q.fog || !q.indoorFog) { extern bool FogIsIndoor(const float* transform); auto off = [&](ShaderInfo* i, ID3D11Buffer* o, BufInfo* b) { if (!i || i->fogT < 0 || !b || !b->copy) return; const float* t = (const float*)(b->copy + i->fogT); if (t[2] != 0 && !(FogIsIndoor(t) ? q.indoorFog : q.fog)) Patch(c, o, b, i->fogT + 8, 0.f); }; off(v, g_b.vscbo, g_b.vscb); off(p, g_b.pscbo, g_b.pscb); }
    if (p) {
        if (p->kind == SK_SHADOWTEST && q.shadowSoft && g_shadowPs && p->Tex("t_shadowBuffer") == 2) SoftShadow(c);
        if (!q.lightShafts || !q.sunRays) { extern int BeamKind(); const int k = BeamKind(); if ((k == 1 && !q.lightShafts) || (k == 2 && !q.sunRays) || (!q.lightShafts && !k && LightCone())) return false; }
        if (!q.heatHaze && p->distort >= 0) Patch(c, g_b.pscbo, g_b.pscb, p->distort, 0.f);
        if (!q.softParticles && p->softFade >= 0) Patch(c, g_b.pscbo, g_b.pscb, p->softFade, 1000.f);
        if (p->kind == SK_TONEMAP) {
            if (!q.bloom && p->bloomA >= 0) Patch(c, g_b.pscbo, g_b.pscb, p->bloomA, 0.f);
        } }
    return true;
}
// returns false when the draw is not to be made
static void LockNote(int k); ID3D11DeviceContext* ContextForGame(ID3D11DeviceContext* c);
static bool Before(Ctx* c, UINT n, UINT first, INT base) {
    const ShaderKind pk = g_b.ps ? g_b.ps->kind : SK_OTHER; if (g_b.rt0 && g_b.rt0->role == TR_SHADOW && g_b.vpSet) ShadowTile();
    if (g_b.rt0) {
        if (g_b.rt0->role == TR_HDR && g_b.ds && g_b.ds->role == TR_DEPTH && !g_f.resolved) {
            const bool blends = g_b.blend && g_b.blend->RenderTarget[0].BlendEnable;
            if (g_b.vs && g_b.vs->kind == SK_LAYER && !blends) { ++g_f.layer; CameraVote(); }
            // the first thing that is seen through (glass, fog, smoke): everything solid is there, now the corners
            if (!g_f.ao && g_f.layer && blends && (g_b.blend->RenderTarget[0].SrcBlend == D3D11_BLEND_SRC_ALPHA || g_b.blend->RenderTarget[0].SrcBlend == D3D11_BLEND_DEST_COLOR)) { g_f.ao = true; CameraCount(); PostAo(c); }
            if ((!blends || g_b.vp.MaxDepth < 0.02f) && g_b.depth && g_b.depth->DepthWriteMask && g_b.depth->DepthEnable) MotionDraw(c, n, first, base);       // (hands that are half seen through count too)
        }
        // the scene is whole when its light is taken for the glow, or when it goes to the screen
        if (!g_f.resolved && g_f.layer && (pk == SK_BLUR || pk == SK_TONEMAP) && g_b.rt0->role != TR_EDGE) {
            ID3D11ShaderResourceView* v = nullptr; c->PSGetShaderResources(0, 1, &v); TexInfo* t = ViewTex(v); if (v) v->Release();
            if (t && t->role == TR_HDR) { g_f.resolved = true; CameraCount(); LockNote(1); PostScene(c); }
        }
    }
    if (pk == SK_TONEMAP) if (ID3D11ShaderResourceView* v = PostToneInput()) { c->PSGetShaderResources(0, 1, &s_toneWas); o_PSSetSRV(c, 0, 1, &v); s_toneSet = true; }
    if (!Switches(c)) return false;
    ApplyVP(c);
    return true;
}
bool WaterBegin(Ctx* c); ID3D11BlendState* WaterBlend(); void WaterFrame(); void WaterLost();
template <class F> static void Water(Ctx* c, F draw) {      // the same water once more, with the mod's shader (water.cpp)
    if (!g_b.ps || !g_b.ps->water || !g_cfg.water) return; if (!g_f.camOk && g_f.layer) CameraCount(); if (!WaterBegin(c)) return;
    ID3D11BlendState* b = nullptr; float f[4]; UINT m; g_mine = true; c->OMGetBlendState(&b, f, &m); c->OMSetBlendState(WaterBlend(), nullptr, ~0u); void WaterCount(Ctx*, bool); if (g_cfg.dbgRemote) WaterCount(c, true); draw(); if (g_cfg.dbgRemote) WaterCount(c, false); c->OMSetBlendState(b, f, m); if (b) b->Release(); ID3D11ShaderResourceView* none[2] = {}; c->PSSetShaderResources(20, 2, none); o_PSSetShader(c, g_b.pso, nullptr, 0); g_mine = false; }
static void After(Ctx* c) {
    if (s_shadowSet) { s_shadowSet = false; o_PSSetShader(c, g_b.pso, nullptr, 0); }
    if (s_toneSet) { o_PSSetSRV(c, 0, 1, &s_toneWas); if (s_toneWas) s_toneWas->Release(); s_toneWas = nullptr; s_toneSet = false; }
    if (g_b.ps && g_b.ps->kind == SK_TONEMAP && g_b.rt0 && g_b.rt0->role == TR_BACK && !g_f.toned) { g_f.toned = true; PostToned(c); }
}
static void Hud(Ctx* c) {       // the first thing drawn on the finished picture that is none of the scene's own passes
    if (g_f.toned && !g_f.final && g_b.rt0 && g_b.rt0->role == TR_BACK && (!g_b.ps || g_b.ps->kind == SK_OTHER)) { g_f.final = true; PostFinal(c); }
}

// ------------------------------------------------------------------ making things
static HRESULT SM Hk_CreateBuffer(Dev* d, const D3D11_BUFFER_DESC* q, const D3D11_SUBRESOURCE_DATA* i, ID3D11Buffer** o) {
    HRESULT hr = o_CreateBuffer(d, q, i, o); if (FAILED(hr) || !o || !*o || g_mine) return hr;
    BufInfo* was = s_bufs.Get(*o); if (!was) was = new BufInfo(); if (was->copy) free(was->copy);
    was->size = q->ByteWidth; was->bind = (uint8_t)q->BindFlags; was->dyn = q->Usage == D3D11_USAGE_DYNAMIC; was->mapped = nullptr; was->copy = nullptr; static uint32_t gen = 0; was->gen = ++gen;
    if (q->BindFlags & D3D11_BIND_CONSTANT_BUFFER) { was->copy = (uint8_t*)calloc(1, q->ByteWidth + 16); if (i && i->pSysMem && was->copy) memcpy(was->copy, i->pSysMem, q->ByteWidth); }
    s_bufs.Set(*o, was); return hr;
}
void ButtonTexture(ID3D11Texture2D* t, const D3D11_TEXTURE2D_DESC* q, const D3D11_SUBRESOURCE_DATA* i); void ButtonView(ID3D11Resource* t, ID3D11ShaderResourceView* v); ID3D11ShaderResourceView* ButtonSwap(ID3D11DeviceContext* c, ID3D11ShaderResourceView* v);
// A mark on every picture the scene is drawn into: when the picture goes, what is known about its place in memory goes with it. The same place can be
// another picture's a moment later. (The marks also count what is there, for tests.)
int g_live[TR_COUNT + 1]; int64_t g_liveBytes[TR_COUNT + 1];
struct Mark final : IUnknown { LONG refs = 1; int role; int64_t bytes; void* tex; Mark(int r, int64_t b, void* t) : role(r), bytes(b), tex(t) {}
    HRESULT WINAPI QueryInterface(REFIID, void** o) override { if (o) *o = nullptr; return E_NOINTERFACE; } ULONG WINAPI AddRef() override { return InterlockedIncrement(&refs); }
    ULONG WINAPI Release() override { const LONG n = InterlockedDecrement(&refs); if (!n) { InterlockedDecrement((LONG*)&g_live[role]); __atomic_fetch_sub(&g_liveBytes[role], bytes, __ATOMIC_RELAXED); if (role < TR_COUNT) { s_texs.Set(tex, nullptr); if (g_tex[role] && g_tex[role]->tex == tex) g_tex[role] = nullptr; } delete this; } return n; } };
static void MarkIt(ID3D11Texture2D* t, int role) { static const GUID kG = {0x6d0c1f52, 0x3a8e, 0x4b61, {0x9c, 0x11, 0x52, 0x65, 0x62, 0x6f, 0x72, 0x6e}}; D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); const int per = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT ? 8 : d.Format == DXGI_FORMAT_R16G16_FLOAT ? 4 : 4; const int64_t b = (int64_t)d.Width * d.Height * per * d.ArraySize;
    Mark* m = new Mark(role, b, t); InterlockedIncrement((LONG*)&g_live[role]); __atomic_fetch_add(&g_liveBytes[role], b, __ATOMIC_RELAXED); t->SetPrivateDataInterface(kG, m); m->Release(); }
void PicturesNote(FILE* f) { static const char* kN[] = {"", "hdr", "depth", "depthcopy", "sub", "subdepth", "subdepthcopy", "small", "bloom", "distort", "trans", "subcopy", "mask", "shadow", "shadowdepth", "edge", "backcopy", "back", "water", "the mod's"}; fprintf(f, "pictures:"); int64_t all = 0; for (int i = 1; i <= TR_COUNT; ++i) if (g_live[i]) { fprintf(f, " %s %d (%lld MB)", kN[i], g_live[i], (long long)(g_liveBytes[i] >> 20)); all += g_liveBytes[i]; } fprintf(f, "; %lld MB\n", (long long)(all >> 20)); }
static HRESULT SM Hk_CreateTex(Dev* d, const D3D11_TEXTURE2D_DESC* q, const D3D11_SUBRESOURCE_DATA* i, ID3D11Texture2D** o) {
    if (!q || !o || g_mine) { const HRESULT h = o_CreateTex(d, q, i, o); if (SUCCEEDED(h) && q && o && *o && (q->BindFlags & (D3D11_BIND_RENDER_TARGET | D3D11_BIND_DEPTH_STENCIL))) MarkIt(*o, TR_COUNT); return h; }
    D3D11_TEXTURE2D_DESC t = *q; const TexRole role = s_where ? RoleOf(s_where, q->BindFlags) : TR_NONE;
    if (role == TR_HDR) { g_bbW = q->Width; g_bbH = q->Height; }
    if (Scaled(role)) {
        float s = SceneScale(); if ((role == TR_SUB || role == TR_SUBDEPTH || role == TR_SUBDEPTHCOPY || role == TR_SUBCOPY) && g_cfg.reflections) s *= 2;      // mirrors at the picture's own size, not half of it
        t.Width = std::max(1u, (UINT)(q->Width * s + 0.5f)); t.Height = std::max(1u, (UINT)(q->Height * s + 0.5f));
        if (t.Format == DXGI_FORMAT_R11G11B10_FLOAT && g_cfg.deepColor && (role == TR_HDR || role == TR_TRANS)) t.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    }
    HRESULT hr = o_CreateTex(d, &t, i, o);
    if (FAILED(hr) || !*o) { static int said = 0; if (said++ < 40) Log("A texture could not be made: role %d, %ux%u, %u levels, %u of them, format %d, usage %d bind %x cpu %x misc %x, %08lx; the device: %08lx", role, t.Width, t.Height, t.MipLevels, t.ArraySize, (int)t.Format, (int)t.Usage, t.BindFlags, t.CPUAccessFlags, t.MiscFlags, hr, d->GetDeviceRemovedReason()); return hr; }
    if (role == TR_NONE) { s_texs.Set(*o, nullptr); ButtonTexture(*o, q, i); return hr; }
    auto* x = new TexInfo{role, (uint16_t)q->Width, (uint16_t)q->Height, (uint16_t)t.Width, (uint16_t)t.Height, *o, t.Format}; s_texs.Set(*o, x); g_tex[role] = x; MarkIt(*o, role);
    if (role == TR_HDR) { g_rW = t.Width; g_rH = t.Height; PostLost(); MotionLost(); Log("The scene is drawn at %ux%u for a picture of %ux%u", t.Width, t.Height, q->Width, q->Height); }
    if (role == TR_SHADOW) Log("Shadow maps: %ux%u", t.Width, t.Height);
    return hr;
}
template <class V> static HRESULT Made(HRESULT hr, ID3D11Resource* r, V** o) { if (SUCCEEDED(hr) && o && *o) s_views.Set(*o, TexOf(r)); return hr; }
static HRESULT SM Hk_CreateSRV(Dev* d, ID3D11Resource* r, const D3D11_SHADER_RESOURCE_VIEW_DESC* q, ID3D11ShaderResourceView** o) {
    TexInfo* t = TexOf(r); D3D11_SHADER_RESOURCE_VIEW_DESC x; if (t && q && q->Format == DXGI_FORMAT_R11G11B10_FLOAT && t->fmt == DXGI_FORMAT_R16G16B16A16_FLOAT) { x = *q; x.Format = t->fmt; q = &x; } const HRESULT hr = Made(o_CreateSRV(d, r, q, o), r, o); if (SUCCEEDED(hr) && o && *o && !g_mine) ButtonView(r, *o); return hr; }
static HRESULT SM Hk_CreateRTV(Dev* d, ID3D11Resource* r, const D3D11_RENDER_TARGET_VIEW_DESC* q, ID3D11RenderTargetView** o) {
    TexInfo* t = TexOf(r); D3D11_RENDER_TARGET_VIEW_DESC x; if (t && q && q->Format == DXGI_FORMAT_R11G11B10_FLOAT && t->fmt == DXGI_FORMAT_R16G16B16A16_FLOAT) { x = *q; x.Format = t->fmt; q = &x; } return Made(o_CreateRTV(d, r, q, o), r, o); }
static HRESULT SM Hk_CreateDSV(Dev* d, ID3D11Resource* r, const D3D11_DEPTH_STENCIL_VIEW_DESC* q, ID3D11DepthStencilView** o) { return Made(o_CreateDSV(d, r, q, o), r, o); }
static HRESULT SM Hk_CreateIL(Dev* d, const D3D11_INPUT_ELEMENT_DESC* e, UINT n, const void* c, SIZE_T s, ID3D11InputLayout** o) { HRESULT hr = o_CreateIL(d, e, n, c, s, o); if (SUCCEEDED(hr) && o && *o && !g_mine) { auto* l = new Layout(); l->e.assign(e, e + n); for (auto& x : l->e) x.SemanticName = _strdup(x.SemanticName); s_layouts.Set(*o, l); } return hr; }
static HRESULT SM Hk_CreateVS(Dev* d, const void* c, SIZE_T n, ID3D11ClassLinkage* l, ID3D11VertexShader** o) { HRESULT hr = o_CreateVS(d, c, n, l, o); if (SUCCEEDED(hr) && o && *o && !g_mine) s_shaders.Set(*o, ShaderRead(c, n, 0)); return hr; }
static HRESULT SM Hk_CreatePS(Dev* d, const void* c, SIZE_T n, ID3D11ClassLinkage* l, ID3D11PixelShader** o) { HRESULT hr = o_CreatePS(d, c, n, l, o); if (SUCCEEDED(hr) && o && *o && !g_mine) s_shaders.Set(*o, ShaderRead(c, n, 1)); return hr; }
static HRESULT SM Hk_CreateBS(Dev* d, const D3D11_BLEND_DESC* q, ID3D11BlendState** o) { HRESULT hr = o_CreateBS(d, q, o); if (SUCCEEDED(hr) && o && *o && !g_mine) s_blends.Set(*o, new D3D11_BLEND_DESC(*q)); return hr; }
static HRESULT SM Hk_CreateDS(Dev* d, const D3D11_DEPTH_STENCIL_DESC* q, ID3D11DepthStencilState** o) { HRESULT hr = o_CreateDS(d, q, o); if (SUCCEEDED(hr) && o && *o && !g_mine) s_depths.Set(*o, new D3D11_DEPTH_STENCIL_DESC(*q)); return hr; }
struct Samp { D3D11_SAMPLER_DESC d; float made; ID3D11SamplerState* alt; }; static Known<Samp> s_samps;
static bool Filtered(const D3D11_SAMPLER_DESC& s) { return s.ComparisonFunc != D3D11_COMPARISON_LESS_EQUAL && s.ComparisonFunc != D3D11_COMPARISON_GREATER && s.MaxLOD > 0 && (s.Filter == D3D11_FILTER_MIN_MAG_MIP_LINEAR || s.Filter == D3D11_FILTER_ANISOTROPIC || s.Filter == D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT); }
static void (SM *o_PSSetSamplers)(Ctx*, UINT, UINT, ID3D11SamplerState* const*);
static void SM Hk_PSSetSamplers(Ctx* c, UINT s, UINT n, ID3D11SamplerState* const* v) {
    const bool taa = g_cfg.aaMode == 3; if (g_mine || (g_cfg.aniso <= 1 && !taa) || !v || n > 16) { o_PSSetSamplers(c, s, n, v); return; } ID3D11SamplerState* w[16];
    for (UINT i = 0; i < n; ++i) { w[i] = v[i]; Samp* k = s_samps.Get(v[i]); if (!k) continue; const float want = g_cfg.aniso * 100.f + (taa ? 1 : 0); if (k->made != want) { D3D11_SAMPLER_DESC d = k->d; if (g_cfg.aniso > 1) { d.Filter = D3D11_FILTER_ANISOTROPIC; d.MaxAnisotropy = std::min(16, g_cfg.aniso); } if (taa) d.MipLODBias -= 1;      // TAA puts several pictures together: the textures can be one step finer
         ID3D11SamplerState* a = nullptr; if (SUCCEEDED(o_CreateSampler(g_dev, &d, &a))) { if (k->alt) k->alt->Release(); k->alt = a; k->made = want; } } if (k->alt) w[i] = k->alt; }
    o_PSSetSamplers(c, s, n, w); }
static HRESULT SM Hk_CreateSampler(Dev* d, const D3D11_SAMPLER_DESC* q, ID3D11SamplerState** o) {
    if (g_mine || !q) return o_CreateSampler(d, q, o); D3D11_SAMPLER_DESC s = *q;
    // every texture that is filtered between its sizes gets the full filter (the engine gives it to some of them only)
    const HRESULT hr = o_CreateSampler(d, &s, o); if (SUCCEEDED(hr) && o && *o && Filtered(s)) { Samp* k = s_samps.Get(*o); if (!k || memcmp(&k->d, &s, sizeof s)) s_samps.Set(*o, new Samp{s, 0, nullptr}); } return hr;
}

// ------------------------------------------------------------------ using them
static void SM Hk_VSSetCB(Ctx* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (!g_mine && !s && n && b) { g_b.vscbo = b[0]; g_b.vscb = BufOf(b[0]); } o_VSSetCB(c, s, n, b); }
static void SM Hk_PSSetCB(Ctx* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (!g_mine && !s && n && b) { g_b.pscbo = b[0]; g_b.pscb = BufOf(b[0]); } o_PSSetCB(c, s, n, b); }
static void SM Hk_PSSetSRV(Ctx* c, UINT s, UINT n, ID3D11ShaderResourceView* const* v) { if (!g_mine && !s && n == 1 && v) { ID3D11ShaderResourceView* w = ButtonSwap(c, *v); o_PSSetSRV(c, 0, 1, &w); return; } o_PSSetSRV(c, s, n, v); }
static void SM Hk_PSSetShader(Ctx* c, ID3D11PixelShader* s, ID3D11ClassInstance* const* i, UINT n) { if (!g_mine) { g_b.pso = s; g_b.ps = ShaderOf(s); } o_PSSetShader(c, s, i, n); }
static void SM Hk_VSSetShader(Ctx* c, ID3D11VertexShader* s, ID3D11ClassInstance* const* i, UINT n) { if (!g_mine) { g_b.vso = s; g_b.vs = ShaderOf(s); } o_VSSetShader(c, s, i, n); }
static void SM Hk_IASetIL(Ctx* c, ID3D11InputLayout* l) { if (!g_mine) g_b.il = l; o_IASetIL(c, l); }
static void SM Hk_IASetVB(Ctx* c, UINT s, UINT n, ID3D11Buffer* const* b, const UINT* st, const UINT* of) { if (!g_mine) for (UINT i = 0; i < n; ++i) if (s + i < 2) { g_b.vb[s + i] = b[i]; g_b.stride[s + i] = st[i]; g_b.voff[s + i] = of[i]; } o_IASetVB(c, s, n, b, st, of); }
static void SM Hk_IASetIB(Ctx* c, ID3D11Buffer* b, DXGI_FORMAT f, UINT o) { if (!g_mine) { g_b.ib = b; g_b.ibf = f; g_b.iboff = o; } o_IASetIB(c, b, f, o); }
static void SM Hk_OMSetBlend(Ctx* c, ID3D11BlendState* s, const FLOAT* f, UINT m) { if (!g_mine) g_b.blend = s_blends.Get(s); o_OMSetBlend(c, s, f, m); }
static void SM Hk_OMSetDepth(Ctx* c, ID3D11DepthStencilState* s, UINT r) { if (!g_mine) g_b.depth = s_depths.Get(s); o_OMSetDepth(c, s, r); }
static HRESULT SM Hk_Map(Ctx* c, ID3D11Resource* r, UINT s, D3D11_MAP t, UINT f, D3D11_MAPPED_SUBRESOURCE* m) {
    HRESULT hr = o_Map(c, r, s, t, f, m); if (g_mine || FAILED(hr) || t != D3D11_MAP_WRITE_DISCARD) return hr;
    BufInfo* b = s_bufs.Get(r); if (b && (b->bind & D3D11_BIND_INDEX_BUFFER)) b->gen += 0x1000000;
    if (b && b->copy) { b->mapped = m->pData; m->pData = b->copy; }      // constants: the game writes to the mod's copy, which goes on to the card
    return hr;
}
static void SM Hk_Unmap(Ctx* c, ID3D11Resource* r, UINT s) { if (!g_mine) { BufInfo* b = s_bufs.Get(r); if (b && b->mapped) { memcpy(b->mapped, b->copy, b->size); b->mapped = nullptr; } } o_Unmap(c, r, s); }
static ID3D11Texture2D* s_hudDepth; static ID3D11DepthStencilView* s_hudDsv;
static ID3D11DepthStencilView* HudDepth(ID3D11DepthStencilView* d) {     // the menus and the HUD use the depth buffer's stencil for their masks: it has to have the picture's size
    TexInfo* t = ViewTex(d); if (!t || t->role != TR_DEPTH || (t->rw == t->w && t->rh == t->h)) return d;
    if (!s_hudDsv) { D3D11_TEXTURE2D_DESC q = {t->w, t->h, 1, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, 0}; if (SUCCEEDED(o_CreateTex(g_dev, &q, nullptr, &s_hudDepth))) o_CreateDSV(g_dev, s_hudDepth, nullptr, &s_hudDsv); }
    return s_hudDsv ? s_hudDsv : d;
}
extern bool g_gpuTime; void GpuMark(Ctx* c, const char* name); void GpuFrame(Ctx* c, ID3D11Device* d);
static const char* RoleName(const TexInfo* t) { static const char* kN[] = {"other", "hdr", "depth", "depthcopy", "sub", "subdepth", "subdepthcopy", "small", "bloom", "distort", "trans", "subcopy", "mask", "shadow", "shadowdepth", "edge", "backcopy", "back", "water"}; return kN[t ? t->role : 0]; }
static void SM Hk_OMSet(Ctx* c, UINT n, ID3D11RenderTargetView* const* r, ID3D11DepthStencilView* d) {
    if (g_mine) { o_OMSet(c, n, r, d); return; }
    for (UINT i = 0; i < 4; ++i) g_b.rtv[i] = r && i < n ? r[i] : nullptr; g_b.dsv = d; g_b.nrt = n; g_b.rt0 = ViewTex(g_b.rtv[0]); g_b.ds = ViewTex(d); if (g_b.ds && g_b.ds->role == TR_DEPTH && g_b.rt0 && g_b.rt0->role == TR_HDR) g_sceneDsv = d;
    if (g_gpuTime) GpuMark(c, RoleName(g_b.rt0 ? g_b.rt0 : g_b.ds));
    if (g_b.rt0 && (g_b.rt0->role == TR_BACK || g_b.rt0->role == TR_BACKCOPY)) d = HudDepth(d);
    o_OMSet(c, n, r, d);
}
static void SM Hk_SetVP(Ctx* c, UINT n, const D3D11_VIEWPORT* v) { if (g_mine || n != 1 || !v) { o_SetVP(c, n, v); return; } g_b.vp = v[0]; g_b.vpSet = true; }      // set for real when something is drawn
static void SM Hk_SetSc(Ctx* c, UINT n, const D3D11_RECT* r) {
    if (!g_mine && n == 1 && r) { const TexInfo* t = g_b.rt0 ? g_b.rt0 : g_b.ds; if (t && t->w && t->rw != t->w) { D3D11_RECT q = {r->left * t->rw / t->w, r->top * t->rh / t->h, (r->right * t->rw + t->w - 1) / t->w, (r->bottom * t->rh + t->h - 1) / t->h}; o_SetSc(c, 1, &q); return; } } o_SetSc(c, n, r); }
static void SM Hk_DrawIndexed(Ctx* c, UINT n, UINT s, INT b) { if (g_mine) { o_DrawIndexed(c, n, s, b); return; } if (s_cap) CapDraw(c, "DrawIndexed", n, s, b); if (s_skin) SkinDraw(c, n, s, b); Hud(c); if (Before(c, n, s, b)) { o_DrawIndexed(c, n, s, b); Water(c, [&] { o_DrawIndexed(c, n, s, b); }); } After(c); if (s_cap) CapAfter(c); }
static void SM Hk_Draw(Ctx* c, UINT n, UINT s) { if (g_mine) { o_Draw(c, n, s); return; } if (s_cap) CapDraw(c, "Draw", n, s, 0); Hud(c); if (Before(c, 0, s, 0)) o_Draw(c, n, s); After(c); if (s_cap) CapAfter(c); }
static void SM Hk_ClearRTV(Ctx* c, ID3D11RenderTargetView* r, const FLOAT* f) { if (s_cap) { char b[96]; Tex(r, b, 96); fprintf(s_cap, "clear %s %g %g %g %g\n", b, f[0], f[1], f[2], f[3]); } o_ClearRTV(c, r, f); }
static void SM Hk_ClearDSV(Ctx* c, ID3D11DepthStencilView* r, UINT fl, FLOAT z, UINT8 s) {
    if (s_cap) { char b[96]; Tex(r, b, 96); fprintf(s_cap, "clear depth %s flags %u z %g s %u\n", b, fl, z, s); }
    if (!g_mine && g_b.rt0 && g_b.rt0->role == TR_BACK) r = HudDepth(r);
    o_ClearDSV(c, r, fl, z, s);
}
static void SM Hk_CopyRes(Ctx* c, ID3D11Resource* a, ID3D11Resource* b) { if (s_cap && !g_mine) fprintf(s_cap, "copy %04x <- %04x\n", (unsigned)((uintptr_t)a >> 4 & 0xffff), (unsigned)((uintptr_t)b >> 4 & 0xffff)); o_CopyRes(c, a, b); }
static void SM Hk_CopySub(Ctx* c, ID3D11Resource* a, UINT s, UINT x, UINT y, UINT z, ID3D11Resource* b, UINT t, const D3D11_BOX* q) {
    if (g_mine) { o_CopySub(c, a, s, x, y, z, b, t, q); return; }
    TexInfo *A = TexOf(a), *B = TexOf(b); if (s_cap) fprintf(s_cap, "copy part %04x (%d) %u,%u <- %04x (%d) box %d %d %d %d\n", (unsigned)((uintptr_t)a >> 4 & 0xffff), A ? A->role : 0, x, y, (unsigned)((uintptr_t)b >> 4 & 0xffff), B ? B->role : 0, q ? (int)q->left : -1, q ? (int)q->top : -1, q ? (int)q->right : -1, q ? (int)q->bottom : -1);
    D3D11_BOX k; if (A && B && q && B->rw != B->w) {       // a part of the scene, at the size the scene has
        const uint32_t w = B->w, h = B->h; k = *q; k.left = q->left * B->rw / w; k.top = q->top * B->rh / h; k.right = std::min<UINT>(B->rw, (q->right * B->rw + w - 1) / w); k.bottom = std::min<UINT>(B->rh, (q->bottom * B->rh + h - 1) / h); x = x * A->rw / A->w; y = y * A->rh / A->h; q = &k; }
    o_CopySub(c, a, s, x, y, z, b, t, q);
}

// ------------------------------------------------------------------ the picture and the screen
void GfxBackBuffer(IDXGISwapChain* s, bool lost) {
    static ID3D11Texture2D* was = nullptr; if (lost) { if (was) s_texs.Set(was, nullptr); if (TexInfo* b = g_tex[TR_BACK]) { s_texs.Set(b->tex, nullptr); g_tex[TR_BACK] = nullptr; } was = nullptr; if (s_hudDsv) { s_hudDsv->Release(); s_hudDsv = nullptr; } if (s_hudDepth) { s_hudDepth->Release(); s_hudDepth = nullptr; } return; }
    ID3D11Texture2D* t = nullptr; if (FAILED(s->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&t)) || !t) return;
    if (t != was) { D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); auto* x = new TexInfo{TR_BACK, (uint16_t)d.Width, (uint16_t)d.Height, (uint16_t)d.Width, (uint16_t)d.Height, t, d.Format}; s_texs.Set(t, x); g_tex[TR_BACK] = x; was = t; }
    t->Release();
}
static HRESULT (SM *o_GetBuffer)(IDXGISwapChain*, UINT, REFIID, void**);
static HRESULT SM Hk_GetBuffer(IDXGISwapChain* s, UINT i, REFIID id, void** o) {
    HRESULT hr = o_GetBuffer(s, i, id, o); if (SUCCEEDED(hr) && !i && o && *o && id == __uuidof(ID3D11Texture2D)) { D3D11_TEXTURE2D_DESC d; ((ID3D11Texture2D*)*o)->GetDesc(&d); TexInfo* k = TexOf((ID3D11Resource*)*o); if (k && k->role == TR_BACK && k->w == d.Width && k->h == d.Height) { g_tex[TR_BACK] = k; return hr; }      // the place in memory may have been another picture's until now
        auto* x = new TexInfo{TR_BACK, (uint16_t)d.Width, (uint16_t)d.Height, (uint16_t)d.Width, (uint16_t)d.Height, (ID3D11Texture2D*)*o, d.Format}; s_texs.Set(*o, x); g_tex[TR_BACK] = x; } return hr; }
// The game must not run ahead of the graphics card. While its window is covered it shows nothing, but loads on: the pictures of a whole level wait
// with their copies for a graphics card that Windows' Direct3D is never told to start, until the memory is full and the game ends. So the
// work is handed over whenever that much has gathered, and at most three finished pictures are on their way.
static void Fence(HRESULT shown) {
    static ID3D11Query* q[3]; static bool open[3]; static int at = 0; static ID3D11Device* of = nullptr; if (!g_ctx || !g_dev || g_cfg.dbgNoFence) return; if (of != g_dev) { for (int i = 0; i < 3; ++i) { if (q[i]) q[i]->Release(); q[i] = nullptr; open[i] = false; } of = g_dev; }
    if (!q[at]) { D3D11_QUERY_DESC d = {D3D11_QUERY_EVENT, 0}; if (FAILED(g_dev->CreateQuery(&d, &q[at]))) { q[at] = nullptr; return; } } g_ctx->End(q[at]); open[at] = true; at = (at + 1) % 3;
    if (q[at] && open[at]) { const DWORD t = GetTickCount(); for (int i = 0; g_ctx->GetData(q[at], nullptr, 0, 0) == S_FALSE && GetTickCount() - t < 500; ++i) if (i > 50) Sleep(i > 500 ? 1 : 0); open[at] = false; }
    if (shown == DXGI_STATUS_OCCLUDED) Sleep(15); }      // nobody sees it: no need for hundreds of pictures a second
static uint32_t s_sent = 0; int g_handed = 0;
void* RenderDev(); ID3D11DeviceContext* ContextForGame(ID3D11DeviceContext* c);
static void (SM *o_ClearState)(Ctx*); int g_stateClears = 0;
static void SM Hk_ClearState(Ctx* c) { if (!g_mine) { ++g_stateClears; s_realOk = false; memset(&g_b, 0, sizeof g_b); } o_ClearState(c); }      // everything that was bound is gone: also what the mod knows of it
// Tests: does the thread that is here hold the engine's lock for its context? (what: 0 a load, 1 the first pass of the mod, 2 Present)
int g_lockSeen[3][3]; DWORD g_lockThread[3];
CRITICAL_SECTION* EngineLock() { static CRITICAL_SECTION* l = nullptr; static DWORD t = 0; if (l || GetTickCount() - t < 1000) return l; t = GetTickCount(); extern void* RenderDev(); uint8_t* d = (uint8_t*)RenderDev(); if (!d || !g_ctx) return nullptr;
    const uint32_t a = (uint32_t)(uintptr_t)g_ctx, b = (uint32_t)(uintptr_t)ContextForGame(g_ctx); auto is = [&](uint32_t p) { uint32_t v = 0; return p > 0x10000 && !(p & 3) && ReadMem(p + 0x1f204, &v, 4) && (v == a || v == b); };
    for (int o = 0x20; o < 0x8000 && !l; o += 4) { uint32_t p = 0; if (!ReadMem((uint32_t)(uintptr_t)d + o, &p, 4)) break; if (is(p)) { l = (CRITICAL_SECTION*)(uintptr_t)(p + 0x1f20c); Log("The engine's lock for its context: device +%x", o); } else if (o < 0x100 && p > 0x10000 && !(p & 3)) for (int k = 0; k < 0x80 && !l; k += 4) { uint32_t q = 0; if (ReadMem(p + k, &q, 4) && is(q)) { l = (CRITICAL_SECTION*)(uintptr_t)(q + 0x1f20c); Log("The engine's lock for its context: device +%x +%x", o, k); } } } return l; }
static void LockNote(int k) { if (!g_cfg.dbgLog) return; CRITICAL_SECTION* l = EngineLock(); g_lockThread[k] = GetCurrentThreadId(); if (l) ++g_lockSeen[k][l->OwningThread == (HANDLE)(uintptr_t)GetCurrentThreadId() ? 2 : l->OwningThread ? 1 : 0]; }
static void (SM *o_UpdateSub)(Ctx*, ID3D11Resource*, UINT, const D3D11_BOX*, const void*, UINT, UINT);
static void SM Hk_UpdateSub(Ctx* c, ID3D11Resource* r, UINT sub, const D3D11_BOX* b, const void* d, UINT row, UINT deep) {
    LockNote(0); o_UpdateSub(c, r, sub, b, d, row, deep); if (g_usingDxvk || !r || g_cfg.dbgNoFence) return; D3D11_RESOURCE_DIMENSION k; r->GetType(&k); if (k != D3D11_RESOURCE_DIMENSION_TEXTURE2D) return; D3D11_TEXTURE2D_DESC q; ((ID3D11Texture2D*)r)->GetDesc(&q);
    const UINT h = b ? b->bottom - b->top : std::max(1u, q.Height >> (sub % std::max(1u, q.MipLevels))); const bool block = (q.Format >= DXGI_FORMAT_BC1_TYPELESS && q.Format <= DXGI_FORMAT_BC5_SNORM) || (q.Format >= DXGI_FORMAT_BC6H_TYPELESS && q.Format <= DXGI_FORMAT_BC7_UNORM_SRGB); s_sent += row * (block ? (h + 3) / 4 : h);
    if (s_sent > (96u << 20)) { s_sent = 0; ++g_handed; static ID3D11Query* e = nullptr; static ID3D11Device* of = nullptr; if (of != g_dev) { if (e) e->Release(); e = nullptr; of = g_dev; } if (!e) { D3D11_QUERY_DESC w = {D3D11_QUERY_EVENT, 0}; if (FAILED(g_dev->CreateQuery(&w, &e))) { e = nullptr; c->Flush(); return; } } c->End(e); const DWORD t = GetTickCount(); while (c->GetData(e, nullptr, 0, 0) == S_FALSE && GetTickCount() - t < 500) Sleep(0); } }
int g_unseen = 0; DWORD g_drawThread = 0;
static void LockNote(int k);
static HRESULT SM Hk_Present(IDXGISwapChain* s, UINT sync, UINT fl) {
    if (fl & DXGI_PRESENT_TEST) { const HRESULT hr = o_Present(s, sync, fl); if (hr == DXGI_STATUS_OCCLUDED && !g_usingDxvk) { ++g_unseen; Fence(hr); } return hr; }      // the game asks whether anybody sees it; if not, it draws on but shows nothing
    LockNote(2); g_drawThread = GetCurrentThreadId(); s_realOk = false;      /* (what the mod draws at the end of a picture has places of its own: the next picture must not think that its last one is still set) */ RendererShowsPictures(); if (g_f.toned && !g_f.final) { g_f.final = true; PostFinal(g_ctx); } { void PostCurve(Ctx*); PostCurve(g_ctx); }
    CapFrame(); SkinFrame(); RemoteFrame(s); GpuFrame(g_ctx, g_dev); InterlockedIncrement(&g_frameNo);
    MotionFrame(); PostFrame(); WaterFrame(); if (g_cfg.dbgRemote && g_ctx) { void WaterCounted(Ctx*); g_mine = true; WaterCounted(g_ctx); g_mine = false; } const int ix = g_f.index + 1; memset(&g_f, 0, sizeof g_f); g_f.index = ix; s_votes = s_voteDraws = 0; if (!PostJitter(g_f.jx, g_f.jy)) g_f.jx = g_f.jy = 0;
    extern bool DisplayManaged(); extern void PaceFrame(), HoldForScreen(); if (!DisplayManaged()) return o_Present(s, sync, fl);
    const HRESULT hr = o_Present(s, g_cfg.vsync ? 1 : 0, fl & ~DXGI_PRESENT_TEST); if (!g_usingDxvk) { s_sent = 0; Fence(hr); } HoldForScreen(); PaceFrame(); { static HRESULT last = S_OK; if (hr != last) { last = hr; Log("The picture is shown: %08lx", hr); } } return hr;
}
static HRESULT SM Hk_Resize(IDXGISwapChain* s, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl) { GfxBackBuffer(s, true); PostLost(); g_sceneDsv = nullptr; s_realOk = false; HRESULT hr = o_Resize(s, n, w, h, f, fl); Log("ResizeBuffers %u buffers %ux%u format %d flags %x -> %08lx", n, w, h, (int)f, fl, hr); return hr; }
static HRESULT SM Hk_SetFull(IDXGISwapChain* s, BOOL on, IDXGIOutput* o) { extern bool DisplayManaged(); if (DisplayManaged()) return S_OK; HRESULT hr = o_SetFull(s, on, o); Log("SetFullscreenState %d -> %08lx", on, hr); return hr; }
static HRESULT SM Hk_ResizeTarget(IDXGISwapChain* s, const DXGI_MODE_DESC* m) { extern bool DisplayManaged(); if (DisplayManaged()) return S_OK; HRESULT hr = o_ResizeTarget(s, m); Log("ResizeTarget %ux%u %u/%u -> %08lx", m->Width, m->Height, m->RefreshRate.Numerator, m->RefreshRate.Denominator, hr); return hr; }

StateKeep::StateKeep(ID3D11DeviceContext* k) : c(k) {
    hold = EngineLock(); if (hold) EnterCriticalSection(hold);
    was = g_mine; g_mine = true; c->OMGetRenderTargets(4, rtv, &dsv); c->OMGetBlendState(&bs, bf, &bm); c->OMGetDepthStencilState(&ds, &sr); c->RSGetState(&rs); c->IAGetInputLayout(&il); c->IAGetPrimitiveTopology(&pt); c->IAGetVertexBuffers(0, 2, vb, st, of); c->IAGetIndexBuffer(&ib, &ibf, &ibo);
    c->VSGetShader(&vs, nullptr, nullptr); c->PSGetShader(&ps, nullptr, nullptr); c->VSGetConstantBuffers(0, 1, &vcb); c->PSGetConstantBuffers(0, 1, &pcb); c->PSGetShaderResources(0, 8, srv); c->PSGetSamplers(0, 4, sm); nvp = 2; c->RSGetViewports(&nvp, vp);
}
StateKeep::~StateKeep() {
    ID3D11ShaderResourceView* none[8] = {}; c->PSSetShaderResources(0, 8, none);
    c->OMSetRenderTargets(4, rtv, dsv); c->OMSetBlendState(bs, bf, bm); c->OMSetDepthStencilState(ds, sr); c->RSSetState(rs); c->IASetInputLayout(il); c->IASetPrimitiveTopology(pt); c->IASetVertexBuffers(0, 2, vb, st, of); c->IASetIndexBuffer(ib, ibf, ibo);
    c->VSSetShader(vs, nullptr, 0); c->PSSetShader(ps, nullptr, 0); c->VSSetConstantBuffers(0, 1, &vcb); c->PSSetConstantBuffers(0, 1, &pcb); c->PSSetShaderResources(0, 8, srv); c->PSSetSamplers(0, 4, sm); if (nvp) c->RSSetViewports(nvp, vp);
    for (auto* x : rtv) if (x) x->Release(); if (dsv) dsv->Release(); if (bs) bs->Release(); if (ds) ds->Release(); if (rs) rs->Release(); if (il) il->Release(); for (auto* x : vb) if (x) x->Release(); if (ib) ib->Release();
    if (vs) vs->Release(); if (ps) ps->Release(); if (vcb) vcb->Release(); if (pcb) pcb->Release(); for (auto* x : srv) if (x) x->Release(); for (auto* x : sm) if (x) x->Release();
    g_mine = was; if (g_gpuTime && !was) GpuMark(c, RoleName(g_b.rt0 ? g_b.rt0 : g_b.ds)); if (hold) LeaveCriticalSection(hold);
}

template <class T> static void VH(void* obj, int i, T hook, T* orig) { if (void* o = VtableHook(obj, i, (void*)hook)) if (!*orig) *orig = (T)o; }
static void HookSwap(IDXGISwapChain* s) { VH(s, 8, &Hk_Present, &o_Present); VH(s, 9, &Hk_GetBuffer, &o_GetBuffer); VH(s, 10, &Hk_SetFull, &o_SetFull); VH(s, 13, &Hk_Resize, &o_Resize); VH(s, 14, &Hk_ResizeTarget, &o_ResizeTarget); }
static HRESULT SM Hk_PresentBare(IDXGISwapChain* s, UINT sync, UINT fl) { if (!(fl & DXGI_PRESENT_TEST)) { RemoteFrame(s); GpuFrame(g_ctx, g_dev); } return o_Present(s, g_cfg.dbgBare == 2 ? 0 : sync, fl); }      // 2: without waiting for the screen
static HRESULT (SM *o_CreateSwapHwnd)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*, IDXGISwapChain1**);
static HRESULT SM Hk_CreateSwapHwnd(IDXGIFactory2* f, IUnknown* d, HWND w, const DXGI_SWAP_CHAIN_DESC1* sd, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fd, IDXGIOutput* out, IDXGISwapChain1** o) {
    HRESULT hr = o_CreateSwapHwnd(f, d, w, sd, fd, out, o); Log("Swap chain %ux%u format %d, %u buffers, effect %d, flags %x -> %08lx", sd->Width, sd->Height, (int)sd->Format, sd->BufferCount, (int)sd->SwapEffect, sd->Flags, hr);
    if (SUCCEEDED(hr) && o && *o) { g_swap = *o; g_hwnd = w; if (g_cfg.dbgBare) { VH(*o, 8, &Hk_PresentBare, &o_Present); return hr; } HookSwap(*o); IDXGIFactory* f1 = nullptr; if (SUCCEEDED((*o)->GetParent(__uuidof(IDXGIFactory), (void**)&f1)) && f1) { f1->MakeWindowAssociation(w, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER); f1->Release(); } } return hr;
}
// Windows' own d3d11.dll exchanges the functions in its context's table while it runs (it has several of each, for different states), so what is
// put into that table is gone a moment later. With it the game is given a stand-in for the context, with a table of its own: each function
// there puts the real context in place of the stand-in and goes on to the hook, or to what the real table holds at that moment.
struct StandIn { void** table; ID3D11DeviceContext* real; };
static StandIn* s_standIn = nullptr; static uint8_t* s_thunk = nullptr; static const int kCtx = 160;
static void* Code(std::initializer_list<uint8_t> b, uint32_t v, std::initializer_list<uint8_t> e) { uint8_t* p = s_thunk; memcpy(p, b.begin(), b.size()); memcpy(p + b.size(), &v, 4); memcpy(p + b.size() + 4, e.begin(), e.size()); s_thunk += 32; return p; }
template <class T> static void CH(ID3D11DeviceContext* c, int i, T hook, T* orig) {
    if (g_usingDxvk) { VH(c, i, hook, orig); return; }
    if (!*orig) *orig = (T)Code({0x8B, 0x44, 0x24, 0x04, 0x8B, 0x08, 0xFF, 0xA1}, i * 4, {});      // the real one: whatever its table holds now
    s_standIn->table[i] = Code({0x8B, 0x44, 0x24, 0x04, 0x8B, 0x40, 0x04, 0x89, 0x44, 0x24, 0x04, 0xB9}, (uint32_t)(uintptr_t)hook, {0xFF, 0xE1}); }
static void MakeStandIn(ID3D11DeviceContext* c) {
    s_standIn = new StandIn{new void*[kCtx], c}; s_thunk = (uint8_t*)VirtualAlloc(nullptr, 32 * (kCtx + 80), MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    for (int i = 0; i < kCtx; ++i) s_standIn->table[i] = Code({0x8B, 0x44, 0x24, 0x04, 0x8B, 0x40, 0x04, 0x89, 0x44, 0x24, 0x04, 0x8B, 0x08, 0xFF, 0xA1}, i * 4, {}); }
ID3D11DeviceContext* ContextForGame(ID3D11DeviceContext* c) { return s_standIn && s_standIn->real == c ? (ID3D11DeviceContext*)s_standIn : c; }
static void (SM *o_GetContext)(ID3D11Device*, ID3D11DeviceContext**); static void SM Hk_GetContext(ID3D11Device* d, ID3D11DeviceContext** o) { o_GetContext(d, o); if (o && InGameCode(__builtin_return_address(0))) *o = ContextForGame(*o); }
// Direct3D's context is not made for two threads at once. The game draws in one, prepares a level's things in another and loads textures in a third, with a lock of its own around it. The black sides next to a loading screen were drawn without that lock at first: once in
// all the tests of 1.02 the mod and the game wrote to the same place, and the Vulkan layer crashed a moment later. Now the mod takes the lock whenever it draws (StateKeep), and Direct3D's own guard, which the game leaves off, is on as well: with it one call waits for the other.
bool ContextGuard(bool on) { ID3D10Multithread* m = nullptr; if (!g_dev || (FAILED(g_dev->QueryInterface(__uuidof(ID3D10Multithread), (void**)&m)) && (!g_ctx || FAILED(g_ctx->QueryInterface(__uuidof(ID3D10Multithread), (void**)&m)))) || !m) { Log("No guard for the context"); return false; }
    const BOOL was = m->SetMultithreadProtected(on), is = m->GetMultithreadProtected(); m->Release(); Log("The guard for the context: %d, was %d", (int)is, (int)was); return is != 0; }
void HookDevice(ID3D11Device* d, ID3D11DeviceContext* c) {
    if (g_dev && g_dev != d) WaterLost(); g_dev = d; g_ctx = c; memset(&g_b, 0, sizeof g_b); s_realOk = false;
    IDXGIDevice* gd = nullptr; IDXGIAdapter* ad = nullptr; IDXGIFactory2* fa = nullptr; static bool said = false;
    if (SUCCEEDED(d->QueryInterface(__uuidof(IDXGIDevice), (void**)&gd)) && SUCCEEDED(gd->GetAdapter(&ad)) && SUCCEEDED(ad->GetParent(__uuidof(IDXGIFactory2), (void**)&fa))) {
        DXGI_ADAPTER_DESC de; ad->GetDesc(&de); if (!said) Log("Graphics card: %ls, feature level %x", de.Description, (unsigned)d->GetFeatureLevel()); said = true;
        if (!o_CreateSwapHwnd) CodeHook((*(void***)fa)[15], (void*)&Hk_CreateSwapHwnd, (void**)&o_CreateSwapHwnd, "CreateSwapChainForHwnd"); }
    if (fa) fa->Release(); if (ad) ad->Release(); if (gd) gd->Release();
    if (g_cfg.dbgBare) return;
    ContextGuard(true);
    VH(d, 3, &Hk_CreateBuffer, &o_CreateBuffer); VH(d, 5, &Hk_CreateTex, &o_CreateTex); VH(d, 7, &Hk_CreateSRV, &o_CreateSRV); VH(d, 9, &Hk_CreateRTV, &o_CreateRTV); VH(d, 10, &Hk_CreateDSV, &o_CreateDSV); VH(d, 11, &Hk_CreateIL, &o_CreateIL);
    VH(d, 12, &Hk_CreateVS, &o_CreateVS); VH(d, 15, &Hk_CreatePS, &o_CreatePS); VH(d, 20, &Hk_CreateBS, &o_CreateBS); VH(d, 21, &Hk_CreateDS, &o_CreateDS); VH(d, 23, &Hk_CreateSampler, &o_CreateSampler);
    if (!g_usingDxvk) { MakeStandIn(c); VH(d, 40, &Hk_GetContext, &o_GetContext); }
    CH(c, 7, &Hk_VSSetCB, &o_VSSetCB); CH(c, 8, &Hk_PSSetSRV, &o_PSSetSRV); CH(c, 9, &Hk_PSSetShader, &o_PSSetShader); CH(c, 10, &Hk_PSSetSamplers, &o_PSSetSamplers); CH(c, 11, &Hk_VSSetShader, &o_VSSetShader); CH(c, 12, &Hk_DrawIndexed, &o_DrawIndexed); CH(c, 13, &Hk_Draw, &o_Draw); CH(c, 14, &Hk_Map, &o_Map); CH(c, 15, &Hk_Unmap, &o_Unmap);
    CH(c, 16, &Hk_PSSetCB, &o_PSSetCB); CH(c, 110, &Hk_ClearState, &o_ClearState); CH(c, 17, &Hk_IASetIL, &o_IASetIL); CH(c, 18, &Hk_IASetVB, &o_IASetVB); CH(c, 19, &Hk_IASetIB, &o_IASetIB); CH(c, 33, &Hk_OMSet, &o_OMSet); CH(c, 35, &Hk_OMSetBlend, &o_OMSetBlend); CH(c, 36, &Hk_OMSetDepth, &o_OMSetDepth);
    CH(c, 44, &Hk_SetVP, &o_SetVP); CH(c, 45, &Hk_SetSc, &o_SetSc); CH(c, 46, &Hk_CopySub, &o_CopySub); CH(c, 47, &Hk_CopyRes, &o_CopyRes); if (!g_usingDxvk) CH(c, 48, &Hk_UpdateSub, &o_UpdateSub); CH(c, 50, &Hk_ClearRTV, &o_ClearRTV); CH(c, 53, &Hk_ClearDSV, &o_ClearDSV);
}
void ShadowSize() { static bool ok = GV<uint32_t>(0x10e0c28c) == 0x400; if (!ok) return; const uint32_t n = (uint32_t)std::max(1024, std::min(8192, g_cfg.shadowRes)); WriteMem(G(0x10e0c28c), &n, 4); }
void GfxEngine() {
    // The size of the shadow maps: 1024 in the engine, with the space of four lights in each
    ShadowSize();
    GameCodeHook(G(0x10e35dc0), (void*)&Hk_NewTarget, (void**)&o_NewTarget, "the engine's render targets");
    GameCodeHook(G(0x10e05960), (void*)&Hk_NewDepth, (void**)&o_NewDepth, "the engine's depth buffers");
}
