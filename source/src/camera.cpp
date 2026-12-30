// The camera and the hands: what moves the view besides the player, each with its own switch
#include "engine.h"
#include <unordered_map>
#include <set>
#include <math.h>
#include <algorithm>
bool SceneTakesControl() { UObj* v = Viewport(); return v && v->At<int>(0x184) != 0; }      // the scripts' "enter cinematic mode"
UObj* Player() { UObj* v = Viewport(); return v ? v->At<UObj*>(0x48) : nullptr; }           // the player's controller
enum { FX_BOB = 1, FX_KICK, FX_SHAKE };
static int KindOf(UObj* settings) {      // a camera animation's kind, by the class and the name of the animation
    extern volatile LONG g_levelCount; static LONG of = 0; static std::unordered_map<UObj*, int> s; if (of != g_levelCount) { of = g_levelCount; s.clear(); } auto i = s.find(ObjClass(settings)); if (i != s.end()) return i->second;
    const std::string cls = ObjName(ObjClass(settings)); static Field an = FieldIn("CameraAnimationSettings", "AnimationName"); std::string a = an.ok() ? NameOf(settings->At<uint32_t>(an.off), settings->At<uint32_t>(an.off + 4)) : ""; std::string l; for (char c : cls + " " + a) l += (char)tolower(c);
    int k = FX_SHAKE; if (IsA(settings, "HeadbobAnimSettings") || l.find("bob") != std::string::npos) k = FX_BOB; else for (const char* w : {"fire", "shoot", "recoil", "kick", "attack", "melee", "swing", "hit", "damage", "pain", "gun", "pistol", "wrench", "reload", "plasmid"}) if (l.find(w) != std::string::npos) k = FX_KICK;
    if (g_cfg.dbgLog) Log("Camera animation %s (%s): %s", cls.c_str(), a.c_str(), k == FX_BOB ? "head bob" : k == FX_KICK ? "recoil and hits" : "shake"); return s[ObjClass(settings)] = k; }
static bool Off(int k) { return k == FX_BOB ? !g_cfg.headBob : k == FX_KICK ? !g_cfg.viewKick : !g_cfg.camShake; }
static void (__fastcall* o_CamAnims)(UObj*, void*, float);
static void __fastcall Hk_CamAnims(UObj* pc, void* e, float dt) {
    uint8_t* fx = pc->At<uint8_t*>(0x8ec); const int n = pc->At<int>(0x8f0); UObj* an = pc->At<UObj*>(0x93c);
    if (fx && an && n > 0 && n < 64) for (int i = 0; i < n; ++i) { UObj* s = *(UObj**)(fx + i * 0x34 + 0x28); const int h = *(int*)(fx + i * 0x34 + 0x2c); if (s && Off(KindOf(s))) ((void (__thiscall*)(UObj*, int, float))an->vt[0x74 / 4])(an, h, 0.f); }
    if (!g_cfg.camShake) for (int o = 0x7fc; o < 0x838; o += 4) pc->At<uint32_t>(o) = 0;
    o_CamAnims(pc, e, dt); }
// The hands' own movement: with the steps it is an animation on the hands' third channel, while they rest the one on the first, which breathes and
// sways. Off means still: the first stands (and goes on when the switch comes back), the third weighs nothing.
static bool Resting(UObj* h) {
    uint8_t* fr = h->At<uint8_t*>(0x10); UObj* st = fr ? *(UObj**)(fr + 0x50) : nullptr; if (!st) return false; const std::string n = ObjName(st);
    return n == "WeaponIdling" || n == "WeaponZoomedIdling" || n == "AbilityIdling" || n == "AbilityGenericIdling"; }
static void Hands(UObj* h) {
    static bool still = false; if (g_cfg.weaponSway && !still) return; UObj *ch = h->At<UObj*>(0x408), *an = h->At<UObj*>(0x3fc); if (!an || !ch) return;
    const auto On = [&](int c) { return ((int (__thiscall*)(UObj*, int))ch->vt[0x14 / 4])(ch, c); }; const auto Rate = [&](int a, float r) { ((void (__thiscall*)(UObj*, int, float))an->vt[0x70 / 4])(an, a, r); };
    if (Resting(h)) { const int a = On(0); if (a && a != -1) Rate(a, g_cfg.weaponSway ? 1.f : 0.f); if (g_cfg.weaponSway) still = false; else still = true; } else if (g_cfg.weaponSway) still = false;
    if (g_cfg.weaponSway) return; const int hd = On(2); if (hd && hd != -1) ((void (__thiscall*)(UObj*, int, float))an->vt[0x74 / 4])(an, hd, 0.f); }
static void (__fastcall* o_Event)(UObj*, void*, UObj*, void*, void*);
void InputPlayerTick(UObj* pc, float dt);
static void __fastcall Hk_Event(UObj* self, void* e, UObj* fn, void* parms, void* res) {
    if (!fn) { o_Event(self, e, fn, parms, res); return; } const int id = fn->At<int>(0x28);
    if (id == GV<int>(0x11bfe44c)) { o_Event(self, e, fn, parms, res); Hands(self); return; }
    o_Event(self, e, fn, parms, res); }
UObj* FindFn(UObj* o, const char* name) { for (UObj* c = ObjClass(o); c; c = SuperOf(c)) for (UObj* p = c->At<UObj*>(0x5c); p; p = p->At<UObj*>(0x44)) if (!_stricmp(ObjName(p).c_str(), name) && ObjName(ObjClass(p)) == "Function") return p; return nullptr; }      // (names keep the letters of whoever wrote them first: "UnLock")
bool CallScript(UObj* o, const char* name, void* parms) { UObj* f = o ? FindFn(o, name) : nullptr; if (!f) return false; ((void (__thiscall*)(UObj*, UObj*, void*, void*))o->vt[3])(o, f, parms, nullptr); return true; }
void IdleTest(FILE* f) {      // tests: what the game's own choice of an idle animation comes to for each weapon, asked 400 times
    static FILE* g; g = f; const Field an = FieldIn("Weapon", "IdlingHandsAnim"); if (!an.ok()) return; int n = 0; UObj** o = Objects(&n); for (int i = 0; i < n; ++i) if (o[i] && IsA(o[i], "Weapon")) { uint32_t a = o[i]->At<uint32_t>(an.off); const int c = o[i]->At<int>(an.off + 4); if (!a || c < 2 || c > 16) continue; int first = 0, other = 0; for (int k = 0; k < 400; ++k) { int r[4] = {}; if (!CallScript(o[i], "GetIdlingHandsAnim", r)) break; (r[0] == *(int*)(uintptr_t)a ? first : other)++; } fprintf(g, "%s: %d idle animations, the calm one %d times, another one %d times\n", ObjName(o[i]).c_str(), c, first, other); } }
// The camera's animations (steps, swings, blows, shakes) are moved on 60 times a second, whatever the frame rate: at 144 pictures a second the
// view stands still in one and jumps in the next. With one step a picture, as long as that picture took, they are as smooth as the rest.
static int (__fastcall* o_PcTick)(UObj*, void*, float, int);
static int __fastcall Hk_PcTick(UObj* pc, void* e, float dt, int kind) {
    float& step = GV<float>(0x11c00a20); if (g_cfg.smoothAnims && dt > 0) { step = std::min(dt, .067f); pc->At<float>(0x934) = 0; } else if (step != 1.f / 60) step = 1.f / 60;
    return o_PcTick(pc, e, dt, kind); }
void CameraEarly() {
    GameCodeHook(G(0x10ab1020), (void*)&Hk_PcTick, (void**)&o_PcTick, "the player's turn"); GameCodeHook(G(0x10ab4200), (void*)&Hk_CamAnims, (void**)&o_CamAnims, "the camera's animations"); GameCodeHook(G(0x10a96490), (void*)&Hk_Event, (void**)&o_Event, "script events"); }

// The hands' extra idle animations (slapping the wrench, turning the launcher over): only the plain one is left when they are off
void IdleTick() {
    static DWORD last = 0; const DWORD t = GetTickCount(); if (t - last < 1000) return; last = t; static int was = 1; if (g_cfg.idleZoom && was) return; was = g_cfg.idleZoom; static std::unordered_map<UObj*, std::vector<float>> kept; const Field w = FieldIn("Weapon", "IdlingHandsAnimWeight"); if (!w.ok()) return;
    int n = 0; UObj** o = Objects(&n); for (int i = 0; i < n; ++i) if (o[i] && IsA(o[i], "Weapon")) { uint32_t a = o[i]->At<uint32_t>(w.off); const int c = o[i]->At<int>(w.off + 4); if (!a || c < 2 || c > 16) continue; float* v = (float*)(uintptr_t)a; auto& k = kept[o[i]]; if ((int)k.size() != c) k.assign(v, v + c); for (int j = 1; j < c; ++j) v[j] = g_cfg.idleZoom ? k[j] : 0.f; } }
