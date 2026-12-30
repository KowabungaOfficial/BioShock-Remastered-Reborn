// A setting is another one now: whatever has to be told is told, in the game's own thread.
#include "engine.h"
#include "menu.h"
#include "gfx.h"
#include <algorithm>
void DisplayRemake();
static float s_noCull = 0.f; static uint8_t s_light0[8];
static void Bit(UObj* o, const char* cls, const char* f, bool on) { const Field k = FieldIn(cls, f); if (!o || !k.ok()) return; if (k.mask) { uint32_t& v = o->At<uint32_t>(k.off); v = on ? v | k.mask : v & ~k.mask; } else o->At<int>(k.off) = on; }
static void Num(UObj* o, const char* cls, const char* f, float v) { const Field k = FieldIn(cls, f); if (o && k.ok()) o->At<float>(k.off) = v; }
static void (__fastcall* o_Proxy)(UObj*, void*, UObj*);
static void __fastcall Hk_Proxy(UObj* p, void* e, UObj* a) { o_Proxy(p, e, a); const int k = g_cfg.drawDistance; if (k > 0 && p->At<float>(0x9c) > 1) p->At<float>(0x9c) *= k > 1 ? 8.f : 2.f; }      // the distance at which a thing is left out
static void Engine_() {
    UObj* r = RenderConfig(); if (!r) return; const Settings& q = g_cfg; const char* R = "RenderConfig";
    Bit(r, R, "PostProcessing", true); Bit(r, R, "Shadows", true); Bit(r, R, "HighDetailShaders", true); Bit(r, R, "UseHighDetailPostProcEffects", true); Bit(r, R, "UseSpecCubeMap", true); Bit(r, R, "UseHighDetailSoftParticles", true); Bit(r, R, "RealTimeReflection", q.realReflections); Bit(r, R, "UseRippleSystem", q.ripples); Bit(r, R, "UseDistortion", true);
    r->At<int>(0xa4) = q.aaMode == 1; r->At<int>(0xa0) = 0; Num(r, R, "StreamingDistanceScale", q.streaming ? 6000.f : 1000.f);
    // How large a shadow's own map is: so many points for each one it covers on the screen, not under and not over a size. The engine's numbers are for one map
    // of 1024 for all of them. Only the largest size grows with that map by itself, and a shadow far away or of a small thing stays at 32 points: a few squares.
    { static float per = 0; static uint32_t least = 0; float& p = r->At<float>(0xec); uint32_t &a = r->At<uint32_t>(0xf0), &b = r->At<uint32_t>(0xf4);
      if (per == 0) { per = -1; if (p > .01f && p < 50 && a >= 8 && a <= 256 && b >= a && b <= 4096) { per = p; least = a; } Log("Shadows: %g points for each on the screen, %u to %u", p, a, b); }
      if (per > 0) { const int k = std::max(1, std::min(8, q.shadowRes / 1024)); p = per * k; a = least * (q.shadowFar ? k * 2 : 1); } }
    if (UObj* c = Client()) { Bit(c, "WindowsClient", "Coronas", true); Bit(c, "WindowsClient", "ScreenFlashes", q.tint); if (q.sharpLods) Num(c, "WindowsClient", "MinDesiredFrameRate", 1.f); }      // the last: under this rate the game leaves out details
    extern UObj* Player(); if (UObj* p = Player()) Num(p, "PlayerController", "FOVBias", q.sharpLods ? 0.05f : 1.f);
    uint8_t* at = G<uint8_t*>(0x10cb2d4c); static bool ok = at[0] == 0xF3 && at[1] == 0x0F && at[2] == 0x10 && at[3] == 0x87; static int is = 0; const int want = q.drawDistance > 1; if (ok && is != want) { if (!is) memcpy(s_light0, at, 8); uint8_t n[8] = {0xF3, 0x0F, 0x10, 0x05}; float* z = &s_noCull; memcpy(n + 4, &z, 4); WriteMem(at, want ? n : s_light0, 8); is = want; }      // lights that go out with the distance
}
void ApplyTick() { static DWORD last = 0; const DWORD t = GetTickCount(); if (t - last < 250) return; last = t; Engine_(); }
void SettingsChanged() {
    static Settings was; static bool first = true; const Settings& q = g_cfg; const bool made = first || was.renderScale != q.renderScale || was.reflections != q.reflections || was.deepColor != q.deepColor || was.shadowRes != q.shadowRes; const bool go = !first && made; first = false; was = q;
    Engine_(); if (go) DisplayRemake(); }
void ApplyEarly() { SettingsChanged(); if (*G<uint32_t*>(0x10c8020d) == 0x87100FF3) GameCodeHook(G(0x10c801b0), (void*)&Hk_Proxy, (void**)&o_Proxy, "the draw distance"); }
