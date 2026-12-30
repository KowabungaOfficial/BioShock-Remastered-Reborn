// Text. The game keeps one small picture of every letter (64 pixels) and stretches it to whatever size the screen needs, which is soft from 1080p on
// and blurred at 4K. Here each letter is drawn from its own outline, once for every size it is shown at, with smooth edges, and the
// game shows these pictures at their size or a little smaller, never larger.
#include "engine.h"
#include <algorithm>
#include <math.h>
#include <unordered_map>
extern float g_glyphScale; int g_letterMade = 0; float g_letterMost = 0; long g_letters = 0;
struct Edge { float cx, cy, ax, ay; }; struct Path { int f0, f1, line; float ax, ay; Edge* e; int n; int x[2]; }; static_assert(sizeof(Path) == 0x24 && sizeof(Edge) == 16, "outline");
struct Letter { void* bmp; float at[4], uv[4]; uint32_t sum; bool none; };
static std::vector<float> s_a;      // signed areas
static void Line(int w, int h, float x0, float y0, float x1, float y1) {      // what a line adds to the area right of it (Raph Levien's way)
    if (y0 == y1) return; const float dir = y0 < y1 ? 1.f : -1.f; if (y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); } const float k = (x1 - x0) / (y1 - y0); float x = x0; if (y0 < 0) { x -= y0 * k; y0 = 0; }
    for (int y = (int)y0; y < std::min(h, (int)ceilf(y1)); ++y) { float* r = s_a.data() + y * (w + 2); const float dy = std::min((float)(y + 1), y1) - std::max((float)y, y0), xn = x + k * dy, d = dy * dir; float a = std::min(x, xn), b = std::max(x, xn); a = std::max(0.f, std::min((float)w, a)); b = std::max(0.f, std::min((float)w, b)); const float af = floorf(a); const int ai = (int)af; const float bc = ceilf(b); const int bi = (int)bc;
        if (bi <= ai + 1) { const float m = .5f * (a + b) - af; r[ai] += d - d * m; r[ai + 1] += d * m; }
        else { const float s = 1.f / (b - a), xf = a - af, a0 = .5f * s * (1 - xf) * (1 - xf), xb = b - bc + 1, am = .5f * s * xb * xb; r[ai] += d * a0; if (bi == ai + 2) r[ai + 1] += d * (1 - a0 - am); else { const float a1 = s * (1.5f - xf); r[ai + 1] += d * (a1 - a0); for (int i = ai + 2; i < bi - 1; ++i) r[i] += d * s; const float a2 = a1 + (bi - ai - 3) * s; r[bi - 1] += d * (1 - a2 - am); } r[bi] += d * am; }
        x = xn; } }
static uint32_t Sum(const uint8_t* shape) { const Path* p = *(Path**)(shape + 0x28); const int n = *(int*)(shape + 0x2c); if (!p || n <= 0 || n > 4000) return 0; uint32_t h = 2166136261u ^ n; auto add = [&](const void* q, size_t k) { const uint32_t* v = (const uint32_t*)q; for (size_t i = 0; i < k / 4; ++i) h = (h ^ v[i]) * 16777619u; }; add(p, 0x1c); if (p->n > 0 && p->e) add(p->e, sizeof(Edge) * std::min(3, p->n)); return h | 1; }
// The game's letters have no arrow. The mod's own titles have a \x203a in its place, which the game's menu never shows, and this is drawn for it.
std::unordered_map<uint32_t, int> g_letterSeen; std::unordered_map<uint32_t, std::vector<float>> g_letterBox; bool g_letterNote = false;
static bool Make(const uint8_t* shape, float s, Letter& l) {
    const Path* p = *(Path**)(shape + 0x28); const int n = *(int*)(shape + 0x2c); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; auto grow = [&](float x, float y) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); };
    for (int i = 0; i < n; ++i) { grow(p[i].ax, p[i].ay); for (int j = 0; j < p[i].n; ++j) { grow(p[i].e[j].ax, p[i].e[j].ay); grow(p[i].e[j].cx, p[i].e[j].cy); } } if (!(x1 > x0) || !(y1 > y0)) return false;
    const bool arrow = n == 1 && p[0].n == 6 && fabsf(x0 - 43) < 2 && fabsf(x1 - 232) < 2 && fabsf(y0 + 467) < 2 && fabsf(y1) < 2; if (arrow) { const float w = x1 - x0; x0 -= w * .9f; x1 += w * .9f; }      // (by its outline: that one letter of the title's font)
    const float ox = floorf(x0 * s) - 1, oy = floorf(y0 * s) - 1; const int w = (int)ceilf(x1 * s - ox) + 1, h = (int)ceilf(y1 * s - oy) + 1; if (w < 2 || h < 2 || w > 2000 || h > 2000) return false; s_a.assign((size_t)(w + 2) * h, 0.f);
    if (arrow) { const float X0 = x0 * s - ox, X1 = x1 * s - ox, Y = (y0 + y1) / 2 * s - oy, H = (y1 - y0) * s / 2, t = H * .17f, k = X1 - H * .95f; const float v[8][2] = {{X0, Y - t}, {k, Y - t}, {k, Y - H}, {X1, Y}, {k, Y + H}, {k, Y + t}, {X0, Y + t}, {X0, Y - t}}; for (int i = 0; i < 7; ++i) Line(w, h, v[i][0], v[i][1], v[i + 1][0], v[i + 1][1]); }
    else for (int i = 0; i < n; ++i) { const bool a = p[i].f1 > 0, b = p[i].f0 > 0; if (a == b) continue; float px = p[i].ax * s - ox, py = p[i].ay * s - oy;
        for (int j = 0; j < p[i].n; ++j) { const Edge& e = p[i].e[j]; const float cx = e.cx * s - ox, cy = e.cy * s - oy, qx = e.ax * s - ox, qy = e.ay * s - oy, bend = fabsf(px - 2 * cx + qx) + fabsf(py - 2 * cy + qy); const int k = bend < .05f ? 1 : std::min(64, 2 + (int)(sqrtf(bend) * 2)); float lx = px, ly = py;
            for (int t = 1; t <= k; ++t) { const float u = (float)t / k, v = 1 - u, x = v * v * px + 2 * u * v * cx + u * u * qx, y = v * v * py + 2 * u * v * cy + u * u * qy; a ? Line(w, h, lx, ly, x, y) : Line(w, h, x, y, lx, ly); lx = x; ly = y; } px = qx; py = qy; } }
    std::vector<uint8_t> out((size_t)w * h); for (int y = 0; y < h; ++y) { float acc = 0; const float* r = s_a.data() + y * (w + 2); for (int x = 0; x < w; ++x) { acc += r[x]; out[(size_t)y * w + x] = (uint8_t)std::min(255.f, fabsf(acc) * 255.f + .5f); } }
    void* rh = GV<void*>(0x11c4af70); if (!rh) return false; void* o = ((void* (__thiscall*)(void*, int, int, const void*))(*(void***)rh)[0xc / 4])(rh, w, h, out.data()); if (!o) return false; int* ref = (int*)((uint8_t*)o + *(int*)(*(int*)o + 4) + 4); ++*ref;
    l.bmp = o; l.at[0] = ox / s; l.at[1] = (ox + w) / s; l.at[2] = oy / s; l.at[3] = (oy + h) / s; l.uv[0] = 0; l.uv[1] = 1; l.uv[2] = 0; l.uv[3] = 1; ++g_letterMade; return true; }
static std::unordered_map<uint64_t, Letter> s_l; static void* s_rh = nullptr;
extern "C" int __cdecl LetterDraw(const uint8_t* shape, const uint8_t* glyph, const float* m, uint32_t color) {
    if (!g_cfg.sharpText || !shape || g_glyphScale <= 0) return 0; void* rh = GV<void*>(0x11c4af70); if (!rh) return 0; if (rh != s_rh) { s_l.clear(); s_rh = rh; }
    const float need = std::max(sqrtf(m[0] * m[0] + m[3] * m[3]), sqrtf(m[1] * m[1] + m[4] * m[4])) * g_glyphScale / 20.f; if (!(need > 1e-4f)) return 0; const int lv = (int)ceilf(log2f(need) * 2.f - .01f); const uint32_t sum = Sum(shape); if (!sum) return 0; if (g_letterNote && !g_letterSeen[sum]++) { const Path* p = *(Path**)(shape + 0x28); const int n = *(int*)(shape + 0x2c); std::vector<float>& b = g_letterBox[sum]; b = {1e9f, -1e9f, 1e9f, -1e9f, (float)n, 0}; for (int i = 0; i < n; ++i) { b[5] += p[i].n; for (int j = 0; j < p[i].n; ++j) { b[0] = std::min(b[0], p[i].e[j].ax); b[1] = std::max(b[1], p[i].e[j].ax); b[2] = std::min(b[2], p[i].e[j].ay); b[3] = std::max(b[3], p[i].e[j].ay); } } }
    Letter& l = s_l[((uint64_t)(uintptr_t)shape << 8) | (uint8_t)(lv + 100)]; const float s = powf(2.f, lv / 2.f); if (l.sum != sum) { l = {}; l.sum = sum; l.none = !Make(shape, s, l); } if (l.none) return 0;
    ++g_letters; g_letterMost = std::max(g_letterMost, need / s); ((void (__thiscall*)(void*, const float*, void*, const float*, const float*, uint32_t))(*(void***)rh)[0x50 / 4])(rh, m, l.bmp, l.at, l.uv, color); return 1; }
static uint32_t s_draw, s_other, s_next;
__attribute__((naked)) static void Stub() { __asm__(      // ecx the outline, eax the small picture, esi the color, esp + 0x1c the letter's place
    "testl %%ecx, %%ecx\n je 1f\n pushl %%eax\n pushl %%ecx\n pushl %%edx\n leal 0x28(%%esp), %%edx\n pushl %%esi\n pushl %%edx\n pushl %%eax\n pushl %%ecx\n call _LetterDraw\n addl $16, %%esp\n testl %%eax, %%eax\n popl %%edx\n popl %%ecx\n popl %%eax\n jne 2f\n"
    "1: cmpl $0, 0xc(%%eax)\n je 3f\n jmp *%0\n 2: jmp *%2\n 3: jmp *%1" : : "m"(s_draw), "m"(s_other), "m"(s_next)); }
void TextEarly() {
    uint8_t* at = G<uint8_t*>(0x10e873ef); static const uint8_t kIs[6] = {0x83, 0x78, 0x0c, 0x00, 0x74, 0x20}; if (memcmp(at, kIs, 6)) { Log("The letters are drawn in another way than the mod knows"); return; }
    s_draw = (uint32_t)G(0x10e873f5); s_other = (uint32_t)G(0x10e87415); s_next = (uint32_t)G(0x10e8743d); uint8_t j[6] = {0xE9, 0, 0, 0, 0, 0x90}; const int32_t d = (int32_t)((uint32_t)(uintptr_t)&Stub - ((uint32_t)(uintptr_t)at + 5)); memcpy(j + 1, &d, 4); WriteMem(at, j, 6); }
