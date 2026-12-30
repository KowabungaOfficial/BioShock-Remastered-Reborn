// The game's own page Graphics Options. Most of its lines are about things the mod does itself (the texture filter, vertical sync, anti-aliasing, the field of view, the window),
// so the values it changed had no effect or went back at once. Now it shows the mod's values, and what is changed there is changed in the mod: the two pages say the same.
#include "engine.h"
#include "menu.h"
#include <math.h>
#include <algorithm>
int g_ownPage = 0;      // more than 0: the game's page is asking or changing something now
volatile DWORD g_ownAsk = 0;      // when it asked for another picture: the game carries that out a moment later
static int s_never = 0; UObj* UserSettings(); void SettingsChanged();
static int (__fastcall* o_IsFull)(UObj*); static int __fastcall Hk_IsFull(UObj* vp) { return s_never ? 1 : g_ownPage ? g_cfg.displayMode != DM_WINDOWED : o_IsFull(vp); }      // the engine itself always believes in a window (display.cpp)
static bool Ready() { static int ok = -1; if (ok > 0) return true; UObj* v = Viewport(); if (!v || !RenderConfig() || !UserSettings()) return false; if (ok < 0) { void* o = VtableHook(v, 0xfc / 4, (void*)&Hk_IsFull); if (o && !o_IsFull) o_IsFull = (int(__fastcall*)(UObj*))o; ok = o_IsFull != nullptr; Log("The game's page Graphics Options and the mod's pages %s", ok ? "say the same" : "are not linked"); } return ok > 0; }
struct Lines { int aniso, vsync, aa, haze, mirrors, ripples, fov, keep; };
static Lines Mod() { const Settings& q = g_cfg; return {std::max(1, q.aniso), q.vsync != 0, q.aaMode != 0, q.heatHaze != 0, q.realReflections != 0, q.ripples != 0, (int)lroundf(q.fov), q.uiKeep != 0}; }
static Lines Get() { UObj* r = RenderConfig(); return {r->At<int>(0x9c), r->At<int>(0xa0), r->At<int>(0xa4), r->At<int>(0x78), r->At<int>(0x70), r->At<int>(0x90), UserSettings()->At<int>(0x8c), (int)(UserSettings()->At<uint32_t>(0x84) >> 10 & 1)}; }
static void Put(const Lines& l) { UObj* r = RenderConfig(); r->At<int>(0x9c) = l.aniso; r->At<int>(0xa0) = l.vsync; r->At<int>(0xa4) = l.aa; r->At<int>(0x78) = l.haze; r->At<int>(0x70) = l.mirrors; r->At<int>(0x90) = l.ripples; UObj* u = UserSettings(); u->At<int>(0x8c) = l.fov; uint32_t& k = u->At<uint32_t>(0x84); k = l.keep ? k | 0x400 : k & ~0x400u; }
static void (__fastcall* o_Read)(UObj*); static void __fastcall Hk_Read(UObj* g) {      // the page fills its lines
    if (!Ready()) { o_Read(g); return; } const Lines was = Get(); Put(Mod()); ++g_ownPage; o_Read(g); --g_ownPage; Put(was); }
static int s_was[3] = {-1, 0, 0};      // the picture before the last Apply
static void (__fastcall* o_Accept)(UObj*, void*, void*, void*); static void __fastcall Hk_Accept(UObj* g, void* e, void* stack, void* res) {      // Apply
    uint8_t* o = g->At<uint8_t*>(0xb4); if (!Ready() || !o) { o_Accept(g, e, stack, res); return; }
    const uint32_t b = *(uint32_t*)(o + 0xb0), d = *(uint32_t*)(o + 0xd4); const Lines now = {*(int*)(o + 0xac), (int)(b >> 6 & 1), (int)(b >> 7 & 1), (int)(b >> 5 & 1), (int)(b >> 4 & 1), (int)(d & 1), *(int*)(o + 0xcc), (int)(d >> 1 & 1)}, m = Mod(), was = Get(); Settings& q = g_cfg; const bool other = memcmp(&now, &m, sizeof m) != 0;
    if (now.aniso != m.aniso) q.aniso = now.aniso; if (now.vsync != m.vsync) q.vsync = now.vsync; if (now.aa != m.aa) q.aaMode = now.aa ? 3 : 0; if (now.haze != m.haze) q.heatHaze = now.haze; if (now.mirrors != m.mirrors) q.realReflections = now.mirrors; if (now.ripples != m.ripples) q.ripples = now.ripples; if (now.keep != m.keep) q.uiKeep = now.keep; if (now.fov != m.fov) q.fov = (float)std::max(60, std::min(130, now.fov));
    s_was[0] = q.displayMode; s_was[1] = q.resW; s_was[2] = q.resH; Put(now); g_ownAsk = GetTickCount() | 1; ++g_ownPage; o_Accept(g, e, stack, res); --g_ownPage; { Lines back = was; back.keep = now.keep; Put(back); } if (other) { Log("The game's page changes: filter %dx, vertical sync %d, anti-aliasing %d, heat haze %d, reflections %d, ripples %d, field of view %.0f", q.aniso, q.vsync, q.aaMode, q.heatHaze, q.realReflections, q.ripples, q.fov); SettingsChanged(); SettingsSave(); } }
static void (__fastcall* o_Revert)(UObj*); static void __fastcall Hk_Revert(UObj* g) { if (!Ready()) { o_Revert(g); return; } const Lines was = Get(); g_ownAsk = 0; if (s_was[0] >= 0) { g_cfg.displayMode = s_was[0]; g_cfg.resW = s_was[1]; g_cfg.resH = s_was[2]; SettingsSave(); } ++g_ownPage; o_Revert(g); --g_ownPage; Put(was); }      // the change of the picture is not kept
// Adjust Brightness is gray in a window, as Windows did not take the curve then. The mod lays it over the picture itself, so it works in every mode
static void (__fastcall* o_Windowed)(UObj*, void*, void*, void*); static void __fastcall Hk_Windowed(UObj* g, void* e, void* stack, void* res) { const bool r = Ready(); s_never += r; o_Windowed(g, e, stack, res); s_never -= r; }
void GamePageEarly() {
    GameCodeHook(G(0x10b49fb0), (void*)&Hk_Read, (void**)&o_Read, "the game's page Graphics Options"); GameCodeHook(G(0x10b4c920), (void*)&Hk_Accept, (void**)&o_Accept, "its Apply"); GameCodeHook(G(0x10b4c050), (void*)&Hk_Revert, (void**)&o_Revert, "its way back"); GameCodeHook(G(0x10b4d1d0), (void*)&Hk_Windowed, (void**)&o_Windowed, "its brightness button"); }
