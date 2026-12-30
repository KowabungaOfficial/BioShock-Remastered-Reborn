// The game's screens on wide pictures: menus, videos and loading screens keep the shape they were drawn in, and the interface
// of the game itself (health, weapons, messages) goes to the sides of the picture without being stretched.
#include "engine.h"
#include "menu.h"
#include "gfx.h"
#include <algorithm>
#include <math.h>
UObj* Movie(const char* name);
#define FILM(m, f, fmt, ...) ((void(__cdecl*)(UObj*, const char*, const char*, ...))G<void*>(0x10b33040))(m, f, fmt, ##__VA_ARGS__)
UObj* UserSettings() { UObj* e = Engine(); UObj* d = e ? e->At<UObj*>(0x58) : nullptr; return d ? d->At<UObj*>(0x64) : nullptr; }
static const uint32_t kKeepBit = 0x400; static float s_kx = 1, s_ky = 1; static volatile bool s_over = false; static bool s_hud = false, s_isHud = false; static UObj* s_hudMovie = nullptr; static void *s_hudRoot = nullptr, *s_pauseRoot = nullptr;
static bool s_isFade = false; static void* s_fades[3] = {};      // the films that only turn the picture black or back: they cover all of it
static struct { const char* film; float light; void* root; } s_dark[] = {{"ComboLock", .58f, nullptr}, {"PCWeaponSelection", .43f, nullptr}, {"Bathysphere", 0, nullptr}};      // the ones that darken what is behind them, and how much is left of it
volatile DWORD g_pauseDrawn = 0;      // when the menu was last drawn
static void (__fastcall* o_Root)(void*); static float s_half = 640;      // half the width of what the screen shows of the interface's film, in its own measure: for 4:3 it has another layout, 960 wide
// Every film keeps its shape in the middle of the picture. The game does that for wide screens only, squeezes the films on 16:10, and after a
// change from a wide shape to another one it goes on using the old place.
static void Fit(uint8_t* u, const uint8_t* d, bool hud) {
    auto F = [&](int o) { return *(const float*)(d + o); }; auto I = [&](int o) -> int& { return *(int*)(u + o); }; const float X = F(0x78) * F(0x6c) - F(0x80) - F(0x68), Y = F(0x7c) * F(0x74) - F(0x84) - F(0x70); if (!(X > 1) || !(Y > 1) || !g_bbW || !g_bbH) return; if (hud) s_half = 360 * X / Y;
    const int w = I(0x18), h = I(0x1c), W = g_bbW, H = g_bbH; if (!g_cfg.uiKeep || w > W || h > H || (W - w > 2 && H - h > 2)) return; const float a = X / Y, s = (float)W / H; int nw = W, nh = H; if (s > a * 1.01f) nw = (int)lroundf(H * std::min(a, 16 / 9.f)); else if (s < a * .99f) nh = (int)lroundf(W / a); nw = std::min(nw, W); nh = std::min(nh, H);
    I(0x18) = nw; I(0x1c) = nh; I(0x10) = (W - nw) / 2; I(0x14) = (H - nh) / 2; }
extern float g_glyphScale;
static void __fastcall Hk_Root(void* r) { {      // The film keeps the scale of the size it was made for. By it the letters are chosen: small pictures of them up to that size and their outlines above. Kept wrong, small pictures are stretched over the screen.
        uint8_t* u = (uint8_t*)r; const uint8_t* d = *(uint8_t**)(u + 8); auto F = [&](int o) { return *(const float*)(d + o); }; const float w = d ? (F(0x6c) - F(0x68)) / 20.f : 0, h = d ? (F(0x74) - F(0x70)) / 20.f : 0;
        if (w > 1 && h > 1) { if (r == s_fades[0] || r == s_fades[1] || r == s_fades[2]) { if (g_cfg.uiKeep && g_bbW && g_bbH) { int* v = (int*)(u + 0x10); v[0] = v[1] = 0; v[2] = g_bbW; v[3] = g_bbH; } } else Fit(u, d, r == s_hudRoot); const float k = std::max(*(int*)(u + 0x18) / w, *(int*)(u + 0x1c) / h); if (k > 0) { g_glyphScale = k; if (g_cfg.sharpText) *(float*)(u + 0x20) = k; } } } s_isFade = r && g_cfg.uiKeep && g_bbW && (r == s_fades[0] || r == s_fades[1] || r == s_fades[2]); s_isHud = r && r == s_hudRoot; s_hud = s_isHud && (s_kx != 1 || s_ky != 1);
    if (r && r == s_pauseRoot) g_pauseDrawn = GetTickCount();
    if (r && r == s_pauseRoot && g_cfg.uiKeep) { extern DWORD g_drawThread; extern ID3D11DeviceContext* g_ctx; void PostDim(ID3D11DeviceContext*, int, int, int, int, float); bool GamePaused(); const int* v = (const int*)((uint8_t*)r + 0x10); if (GetCurrentThreadId() == g_drawThread && GamePaused()) PostDim(g_ctx, v[0], v[1], v[2], v[3], .4f); }
    if (r && g_cfg.uiKeep) for (auto& q : s_dark) if (r == q.root) { extern DWORD g_drawThread; extern ID3D11DeviceContext* g_ctx; void PostDim(ID3D11DeviceContext*, int, int, int, int, float); const int* v = (const int*)((uint8_t*)r + 0x10); if (GetCurrentThreadId() == g_drawThread) PostDim(g_ctx, v[0], v[1], v[2], v[3], q.light); }      // as dark next to it as in the middle
    if (r && g_cfg.uiKeep) {      // a loading screen: drawn by a thread of its own, while the level's films are gone. Next to it: black, not the picture of the place one has left
        extern ID3D11DeviceContext* g_ctx; void PostDim(ID3D11DeviceContext*, int, int, int, int, float); const int* v = (const int*)((uint8_t*)r + 0x10);
        extern volatile DWORD g_lastTurn; extern DWORD g_turnThread; const DWORD t = GetTickCount(); extern bool g_dimLoad; if (g_dimLoad && g_turnThread && GetCurrentThreadId() != g_turnThread && t - g_lastTurn > 60 && (v[2] < g_bbW || v[3] < g_bbH)) { static DWORD since = 0, last = 0; if (t - last > 1000) since = t; last = t; PostDim(g_ctx, v[0], v[1], v[2], v[3], std::max(0.f, 1 - (t - since) / 400.f)); } }
    o_Root(r); s_hud = s_isHud = s_isFade = false; }
static void (__fastcall* o_Begin)(void*, void*, uint32_t, int, int, int, int, float, float, float, float);
static void __fastcall Hk_Begin(void* h, void* e, uint32_t bg, int x, int y, int w, int hh, float x0, float x1, float y0, float y1) {
    UObj* u = UserSettings(); if (s_isFade && u) { const uint32_t was = u->At<uint32_t>(0x84); u->At<uint32_t>(0x84) = was & ~kKeepBit; o_Begin(h, e, bg, 0, 0, g_bbW, g_bbH, x0, x1, y0, y1); u->At<uint32_t>(0x84) = was; return; }
    if (!s_hud || !u || !g_bbW) { o_Begin(h, e, bg, x, y, w, hh, x0, x1, y0, y1); return; }
    const uint32_t was = u->At<uint32_t>(0x84); u->At<uint32_t>(0x84) = was & ~kKeepBit; const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hx = (x1 - x0) / 2 * s_kx, hy = (y1 - y0) / 2 * s_ky;
    o_Begin(h, e, bg, 0, 0, g_bbW, g_bbH, cx - hx, cx + hx, cy - hy, cy + hy); u->At<uint32_t>(0x84) = was; }
void UiTick() {
    static UObj* gui = nullptr; UObj* u = UserSettings(); if (!u || !g_bbW || !g_bbH) return; (void)gui;
    if (g_cfg.uiKeep) u->At<uint32_t>(0x84) |= kKeepBit;
    { auto Root = [](const char* n) -> void* { UObj* m = Movie(n); return m ? m->At<void*>(0x114) : nullptr; }; static const char* const kF[3] = {"FadeOut", "FadeIn", "LevelFadeIn"}; for (int i = 0; i < 3; ++i) s_fades[i] = Root(kF[i]); for (auto& q : s_dark) q.root = Root(q.film); }
    static DWORD last = 0; static UObj* on = nullptr; const DWORD t = GetTickCount(); if (t - last < 200) return; last = t;
    { UObj* p = Movie("Pause"); s_pauseRoot = p ? p->At<void*>(0x114) : nullptr; } s_over = Movie("WouldYouKindlyMovie") != nullptr; UObj* m = Movie("HUD"); if (!m) { s_hudRoot = nullptr; on = nullptr; return; } void* root = m->At<void*>(0x114); static float was[4] = {}; const float sc = std::max(0.4f, std::min(1.6f, g_cfg.hudScale)), shape = (float)g_bbW / g_bbH * 360 / s_half, vx = shape > 1.01f ? shape : 1, vy = shape < .99f ? 1 / shape : 1, ex = g_cfg.hudSides ? vx : 1;
    const bool own = sc != 1 || ex > 1 || vy > 1; const float now[4] = {own ? (ex / sc - 1) * s_half : 0, own ? (vy / sc - 1) * 360 : 0, own ? vx / sc : 1, own ? vy / sc : 1};      // how far its parts go to the sides, up and down, and how much of the film's plane the picture shows
    if (m != on || root != s_hudRoot || memcmp(now, was, sizeof now)) { on = m; s_hudRoot = root; memcpy(was, now, sizeof was); s_kx = now[2]; s_ky = now[3]; if (g_cfg.dbgLog) Log("The interface: sides %.0f, up and down %.0f, it shows %.2f x %.2f of the film, half its width is %.0f", now[0], now[1], now[2], now[3], s_half); FILM(m, "RbSides", "%f,%f,%f,%f", (double)now[0], (double)now[1], (double)now[2], (double)now[3]); } }
// The movies. The game works out their place on a plane of 1920 x 1080 and lays that over the whole picture, which is right for 16:9 and, with its own bars, for wider ones. On 16:10 it drew the endings and the story's movies 10% too
// high, and on 4:3 and 5:4 it showed only their left part. They keep their shape here, as the menus around them do.
static volatile DWORD s_filmThread = 0; static float s_filmShape = 0; int g_filmPlaced = 0;
static void (__fastcall* o_Movie)(void*, void*, void*, const uint32_t**, int); static void (__fastcall* o_Quad)(void*, void*, int, int, float*, int);
static void __fastcall Hk_Movie(void* d, void* e, void* view, const uint32_t** film, int late) { const uint32_t* f = film ? *film : nullptr; s_filmShape = f && f[0] && f[1] && f[0] < 20000 && f[1] < 20000 ? (float)f[0] / f[1] : 0; s_filmThread = GetCurrentThreadId(); o_Movie(d, e, view, film, late); s_filmThread = 0; }
static void __fastcall Hk_Quad(void* d, void* e, int kind, int n, float* v, int step) {
    if (v && kind == 5 && n == 2 && step == 0x14 && s_filmThread == GetCurrentThreadId() && s_filmShape > 0 && g_cfg.uiKeep && g_bbW > 0 && g_bbH > 0) {
        const float W = (float)g_bbW, H = (float)g_bbH, s = W / H; auto X = [&](int i) -> float& { return v[i * 5]; }; auto Y = [&](int i) -> float& { return v[i * 5 + 1]; };      // the corners, from -1 to 1: above left, above right, below left, below right
        const float w = (X(1) - X(0)) / 2 * W, h = (Y(0) - Y(2)) / 2 * H, plane = s > 1.3334f ? 16 / 9.f : 4 / 3.f; if (s < 1.77f && w > 1 && h > 1 && fabsf(w / h / s_filmShape - 1) > .012f) {      // (what has the right shape already was made for this screen)
            const float k = s / plane; if (k < 1) for (int i = 0; i < 4; ++i) { if (s_over) X(i) /= k; else Y(i) *= k; }      // the whole plane keeps its shape, in the middle (a movie that lies over the game itself fills the picture, or the game would be seen above and below it)
            ++g_filmPlaced; }
        if (s < 1.77f && !s_over && X(0) < -.99f && X(1) > 1.02f) { const float half = W / s_filmShape / H; X(0) = X(2) = -1; X(1) = X(3) = 1; Y(0) = Y(1) = half; Y(2) = Y(3) = -half; ++g_filmPlaced; }      // wider than the screen: all of it, with bars above and below
        const float have = (X(1) - X(0)) * W / ((Y(0) - Y(2)) * H); auto at = [](float a, float b) { return fabsf(a - b) < .02f; };      // the startup movies: laid over the whole picture, whatever its shape
        if (!s_over && have > 0 && fabsf(have / s_filmShape - 1) > .012f && at(X(0), -1) && at(X(1), 1) && at(Y(0), 1) && at(Y(2), -1)) { for (int i = 0; i < 4; ++i) { if (s_filmShape < s) X(i) *= s_filmShape / s; else Y(i) *= s / s_filmShape; } ++g_filmPlaced; } }
    o_Quad(d, e, kind, n, v, step); }
static float __fastcall FilmScale(void*) { return g_cfg.sharpText && g_glyphScale > 0 ? g_glyphScale : 1.f; }      // letters and shapes ask how large the screen is: the game's answer was always 1
void UiEarly() { for (uint32_t t : {0x116ec3c4u, 0x116eae74u, 0x116eb0d4u}) { void** e = G<void**>(t + 0x98); if (*e == G<void*>(0x10e5d4d0)) { void* f = (void*)&FilmScale; WriteMem(e, &f, 4); } } GameCodeHook(G(0x10e632d0), (void*)&Hk_Root, (void**)&o_Root, "the Flash screens"); GameCodeHook(G(0x10e07ef0), (void*)&Hk_Begin, (void**)&o_Begin, "the Flash screens' place"); GameCodeHook(G(0x10e31f20), (void*)&Hk_Movie, (void**)&o_Movie, "the movies"); GameCodeHook(G(0x10dea340), (void*)&Hk_Quad, (void**)&o_Quad, "the movies' place"); }
