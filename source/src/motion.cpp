// What moves by itself: doors, people, the hands and the weapon. The camera's own movement follows from the depth buffer; for
// these the way each point went since the last picture is drawn into a small extra target, so TAA finds its place in the past.
#include "gfx.h"
#include <unordered_map>
#include <algorithm>
#include <math.h>
int g_motionStat[4];
bool LayoutPosition(ID3D11InputLayout* il, UINT* slot, UINT* off, DXGI_FORMAT* f); BufInfo* BufOf(ID3D11Buffer* b);
namespace {
struct Rec { uint64_t key; float wvp[16]; bool dyn; UINT copyAt; ID3D11Buffer *ib, *vb; DXGI_FORMAT ibf; UINT iboff, start, count, stride, voff, posOff; INT base; UINT minI, nv; DXGI_FORMAT posF; float z0, z1; };
std::vector<Rec> s_cur, s_prev; std::unordered_multimap<uint64_t, int> s_prevAt; std::unordered_map<uint64_t, int> s_seen;
const UINT kStore = 24u << 20; ID3D11Buffer *s_store[2]; int s_which = 0; UINT s_used = 0;
ID3D11VertexShader* s_vs = nullptr; ID3D11PixelShader* s_ps = nullptr; ID3D11Buffer* s_cb = nullptr; ID3D11DepthStencilState* s_ds = nullptr; ID3D11RasterizerState* s_rs[3]; ID3DBlob* s_code = nullptr;
struct LayKey { UINT stride, off; DXGI_FORMAT f; ID3D11InputLayout* il; }; std::vector<LayKey> s_lay;
const char kHlsl[] = R"(
cbuffer C : register(b0) { row_major float4x4 cNow; row_major float4x4 cThen; float4 cSize; };
struct O { float4 p : SV_Position; float4 a : TEXCOORD0; float4 b : TEXCOORD1; };
O vs(float3 now : POSITION0, float3 then : POSITION1) {
    O o; o.a = mul(cNow, float4(now, 1)); o.b = mul(cThen, float4(then, 1)); o.p = o.a; o.p.z -= cSize.z * o.p.w; return o; }
float2 ps(O i) : SV_Target { float2 a = i.a.xy / i.a.w, b = i.b.xy / max(i.b.w, 1e-4); return (a - b) * float2(0.5, -0.5); }
)";
bool Ready() {
    static int st = 0; if (st) return st > 0; st = -1; ID3DBlob* p = nullptr; std::string e;
    if (FAILED(BsrCompile(kHlsl, sizeof kHlsl - 1, "vs", "vs_4_0", nullptr, &s_code, &e)) || FAILED(BsrCompile(kHlsl, sizeof kHlsl - 1, "ps", "ps_4_0", nullptr, &p, &e))) { Log("Motion shaders: %s", e.c_str()); return false; }
    g_dev->CreateVertexShader(s_code->GetBufferPointer(), s_code->GetBufferSize(), nullptr, &s_vs); g_dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &s_ps); p->Release();
    D3D11_BUFFER_DESC b = {144, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0}; g_dev->CreateBuffer(&b, nullptr, &s_cb);
    D3D11_BUFFER_DESC v = {kStore, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0}; for (auto& x : s_store) g_dev->CreateBuffer(&v, nullptr, &x);
    D3D11_DEPTH_STENCIL_DESC d = {}; d.DepthEnable = TRUE; d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; d.DepthFunc = D3D11_COMPARISON_LESS_EQUAL; g_dev->CreateDepthStencilState(&d, &s_ds);
    D3D11_RASTERIZER_DESC r = {}; r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; r.DepthClipEnable = TRUE; g_dev->CreateRasterizerState(&r, &s_rs[0]);
    st = s_vs && s_ps && s_cb && s_store[0] && s_store[1] && s_ds && s_rs[0] ? 1 : -1; return st > 0;
}
ID3D11InputLayout* LayoutFor(UINT stride, UINT off, DXGI_FORMAT f) {
    for (auto& l : s_lay) if (l.stride == stride && l.off == off && l.f == f) return l.il;
    D3D11_INPUT_ELEMENT_DESC e[2] = {{"POSITION", 0, f, 0, off, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"POSITION", 1, f, 1, off, D3D11_INPUT_PER_VERTEX_DATA, 0}}; ID3D11InputLayout* il = nullptr;
    if (FAILED(g_dev->CreateInputLayout(e, 2, s_code->GetBufferPointer(), s_code->GetBufferSize(), &il))) il = nullptr; s_lay.push_back({stride, off, f, il}); return il;
}
// Which points of the stream a skinned thing uses: read once from its index buffer, a picture or two later
struct Range { UINT lo, n; int state; uint32_t gen; ID3D11Buffer* st; }; std::unordered_map<uint64_t, Range> s_range;
bool RangeOf(ID3D11DeviceContext* c, uint64_t key, UINT first, UINT n, UINT& lo, UINT& nv) {
    BufInfo* ib = BufOf(g_b.ib); if (!ib || g_b.ibf != DXGI_FORMAT_R16_UINT) return false; Range& r = s_range[key];
    if (r.state && r.gen != ib->gen) { if (r.st) r.st->Release(); r = {}; }
    if (r.state == 2) { lo = r.lo; nv = r.n; return nv != 0; }
    if (!r.state) { const UINT at = g_b.iboff + first * 2; if (at + n * 2 > ib->size) return false; D3D11_BUFFER_DESC d = {n * 2, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0}; const bool was = g_mine; g_mine = true; if (SUCCEEDED(g_dev->CreateBuffer(&d, nullptr, &r.st))) { D3D11_BOX b = {at, 0, 0, at + n * 2, 1, 1}; c->CopySubresourceRegion(r.st, 0, 0, 0, 0, g_b.ib, 0, &b); r.state = 1; r.gen = ib->gen; } g_mine = was; return false; }
    D3D11_MAPPED_SUBRESOURCE m; const bool was = g_mine; g_mine = true; if (c->Map(r.st, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m) == S_OK) { const uint16_t* q = (uint16_t*)m.pData; UINT a = 65535, b = 0; for (UINT i = 0; i < n; ++i) { a = std::min<UINT>(a, q[i]); b = std::max<UINT>(b, q[i]); } c->Unmap(r.st, 0); r.st->Release(); r.st = nullptr; r.lo = a; r.n = b - a + 1; r.state = 2; } g_mine = was;
    return false;
}
Mat Row(const float* p) { Mat m; for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) m.m[i][j] = p[i * 4 + j]; return m; }
}
void MotionLost() { s_cur.clear(); s_prev.clear(); s_prevAt.clear(); s_seen.clear(); s_used = 0; }
void MotionFrame() {
    s_prev.swap(s_cur); s_cur.clear(); s_prevAt.clear(); for (int i = 0; i < (int)s_prev.size(); ++i) s_prevAt.insert({s_prev[i].key, i}); s_seen.clear(); s_which ^= 1; s_used = 0; }
void MotionDraw(ID3D11DeviceContext* c, UINT n, UINT first, INT base) {
    if ((g_cfg.aaMode != 3 && !g_cfg.motionBlur) || !n || !g_b.vs || g_b.vs->wvp < 0 || !g_b.vscb || !g_b.vscb->copy || !g_b.ib || !g_b.vb[0] || s_cur.size() > 3000) return;
    const float* w = (const float*)(g_b.vscb->copy + g_b.vs->wvp); uint32_t h; memcpy(&h, w + 3, 4); uint32_t h2; memcpy(&h2, w + 7, 4);
    uint64_t key = (uint64_t)(uintptr_t)g_b.ib * 1099511628211ull ^ ((uint64_t)first << 20) ^ n ^ ((uint64_t)g_b.stride[0] << 52);
    BufInfo* vb = BufOf(g_b.vb[0]); const bool dyn = vb && vb->dyn && vb->size >= 0x200000;      // the buffer the engine writes skinned people into, anew in every picture
    if (!dyn) key = key * 31 + (uint64_t)(uintptr_t)g_b.vb[0] + base * 977ull + g_b.voff[0];
    if (!s_seen.insert({key ^ ((uint64_t)h << 32 | h2) * 0x9E3779B97F4A7C15ull, 1}).second) return;       // the same thing again (depth first, then its lights)
    D3D11_PRIMITIVE_TOPOLOGY pt; c->IAGetPrimitiveTopology(&pt); if (pt != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) return;
    Rec r = {}; UINT slot = 0; if (!LayoutPosition(g_b.il, &slot, &r.posOff, &r.posF) || slot != 0) return;
    r.key = key; memcpy(r.wvp, w, 64); r.dyn = dyn; r.ib = g_b.ib; r.vb = g_b.vb[0]; r.ibf = g_b.ibf; r.iboff = g_b.iboff; r.start = first; r.count = n; r.base = base; r.stride = g_b.stride[0]; r.voff = g_b.voff[0]; r.z0 = g_b.vp.MinDepth; r.z1 = g_b.vp.MaxDepth;
    if (dyn) {       // its points as they are now: the buffer is written over for the next thing
        if (!Ready() || !RangeOf(c, key, first, n, r.minI, r.nv)) return; const UINT len = r.nv * r.stride; if (s_used + len > kStore) return;
        const INT64 at = (INT64)r.voff + ((INT64)base + r.minI) * r.stride; if (at < 0 || at + len > vb->size) return;
        D3D11_BOX b = {(UINT)at, 0, 0, (UINT)at + len, 1, 1}; g_mine = true; c->CopySubresourceRegion(s_store[s_which], 0, s_used, 0, 0, r.vb, 0, &b); g_mine = false; r.copyAt = s_used; s_used = (s_used + len + 15) & ~15u;
    }
    s_cur.push_back(r);
}
void MotionRender(ID3D11DeviceContext* c, ID3D11RenderTargetView* vel, const Mat& cur, const Mat& prev) {
    memset(g_motionStat, 0, sizeof g_motionStat); g_motionStat[0] = (int)s_cur.size(); if (s_prev.empty() || !Ready()) return;
    Mat inv; if (!MatInv(cur, inv)) return; bool set = false; float z0 = 0, z1 = 1;
    for (auto& r : s_cur) {
        // where it would have been if only the camera had moved
        const Mat W = MatMul(inv, Row(r.wvp)), P = MatMul(prev, W); float want[16]; for (int i = 0; i < 16; ++i) want[i] = (float)P.m[i / 4][i % 4];
        auto q = s_prevAt.equal_range(r.key); int best = -1; double bd = 1e30;
        for (auto i = q.first; i != q.second; ++i) { const float* o = s_prev[i->second].wvp; double d = 0; for (int k = 0; k < 16; ++k) if (k / 4 != 2) d += fabs((double)o[k] - want[k]); if (d < bd) { bd = d; best = i->second; } }
        if (best < 0) { ++g_motionStat[2]; continue; } const Rec& b = s_prev[best]; if (r.dyn && (b.nv != r.nv || b.stride != r.stride)) continue;
        double scale = 0; for (int k = 0; k < 16; ++k) if (k / 4 != 2) scale += fabs(want[k]);
        if (!r.dyn && bd < scale * 2e-5 + 1e-3) continue;           // it stands still
        if (!set) { set = true; c->OMSetDepthStencilState(s_ds, 0); c->VSSetShader(s_vs, nullptr, 0); c->PSSetShader(s_ps, nullptr, 0); c->VSSetConstantBuffers(0, 1, &s_cb); c->PSSetConstantBuffers(0, 1, &s_cb); c->RSSetState(s_rs[0]); c->OMSetBlendState(nullptr, nullptr, ~0u); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); }
        ID3D11InputLayout* il = LayoutFor(r.stride, r.posOff, r.posF); if (!il) continue; c->IASetInputLayout(il);
        D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(c->Map(s_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { float* f = (float*)m.pData; memcpy(f, r.wvp, 64); memcpy(f + 16, b.wvp, 64); f[32] = (float)g_rW; f[33] = (float)g_rH; f[34] = 2e-6f; f[35] = 0; c->Unmap(s_cb, 0); }
        ID3D11Buffer* v[2]; UINT st[2] = {r.stride, r.stride}, of[2]; INT bs = r.base;
        if (r.dyn) { v[0] = s_store[s_which]; v[1] = s_store[s_which ^ 1]; of[0] = r.copyAt; of[1] = b.copyAt; bs = -(INT)r.minI; } else { v[0] = v[1] = r.vb; of[0] = of[1] = r.voff; }
        if (r.z0 != z0 || r.z1 != z1) { z0 = r.z0; z1 = r.z1; D3D11_VIEWPORT vp = {0, 0, (float)g_rW, (float)g_rH, z0, z1}; c->RSSetViewports(1, &vp); }      // the hands and the weapon have the nearest hundredth of the depth to themselves
        c->IASetVertexBuffers(0, 2, v, st, of); c->IASetIndexBuffer(r.ib, r.ibf, r.iboff); c->DrawIndexed(r.count, r.start, bs); ++g_motionStat[1]; if (r.dyn) ++g_motionStat[3];
    }
}
void MotionList(FILE* f) { static std::vector<Rec> a[2]; for (int k = 0; k < 2; ++k) { const LONG n = g_frameNo; while (g_frameNo == n) Sleep(0); a[k] = s_prev; } for (int k = 0; k < 2; ++k) { fprintf(f, "%zu\n", a[k].size()); for (size_t i = 0; i < a[k].size(); ++i) { auto& r = a[k][i]; if (!r.dyn) continue; fprintf(f, "%08x%08x ib %p vb %p start %u n %u base %d off %u stride %u dyn %d min %u verts %u\n", (unsigned)(r.key >> 32), (unsigned)r.key, r.ib, r.vb, r.start, r.count, r.base, r.voff, r.stride, r.dyn, r.minI, r.nv); } } }
