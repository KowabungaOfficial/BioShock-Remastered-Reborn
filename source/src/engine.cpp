// The game's engine (a much changed Unreal 2.5): what the mod reads from it and changes in it.
#include "common.h"
#include "engine.h"
#include <algorithm>
#include "menu.h"
#include <deque>
#include <mutex>

UObj* Engine()   { return GV<UObj*>(0x11bf1424); }
UObj* Client()   { UObj* e = Engine(); return e ? e->At<UObj*>(0x4c) : nullptr; }
UObj* Viewport() { UObj* c = Client(); if (!c || c->At<int>(0x48) < 1) return nullptr; UObj** v = c->At<UObj**>(0x44); return v ? v[0] : nullptr; }
UObj* RenderConfig() { UObj* v = Viewport(); return v ? v->At<UObj*>(0xa8) : nullptr; }

// ------------------------------------------------------------------ console commands, with what they answer
struct OutDev { void** vt; std::string* text; };
static void __fastcall Od_Dtor(OutDev*, void*, int) {}
static void __fastcall Od_Serialize(OutDev* o, void*, const wchar_t* t, int) { if (t && o->text && o->text->size() < 200000) { char b[2000]; WideCharToMultiByte(CP_UTF8, 0, t, -1, b, sizeof b, nullptr, nullptr); b[1999] = 0; *o->text += b; *o->text += "\n"; } }
static void __fastcall Od_Nothing(OutDev*, void*) {}
static int  __fastcall Od_One(OutDev*, void*) { return 1; }
static void* s_odVt[8] = {(void*)&Od_Dtor, (void*)&Od_Serialize, (void*)&Od_Nothing, (void*)&Od_Nothing, (void*)&Od_One, (void*)&Od_One, (void*)&Od_One, (void*)&Od_One};
bool EngineCommand(const std::wstring& cmd, std::string* answer) {
    UObj* v = Viewport(); if (!v) return false;
    std::string t; OutDev o = {s_odVt, answer ? answer : &t}; void* ex = (uint8_t*)v + 0x44;
    return ((int (__thiscall*)(void*, const wchar_t*, OutDev*))(*(void***)ex)[0])(ex, cmd.c_str(), &o) != 0;
}
static std::mutex s_m; static std::deque<std::string> s_cmds; static std::string s_answer; static volatile LONG s_answered = 0;
void EngineExec(FILE* f, const std::string& line) {
    { std::lock_guard<std::mutex> l(s_m); InterlockedExchange(&s_answered, 0); s_cmds.push_back(line); }
    for (int i = 0; i < 1000 && !s_answered; ++i) Sleep(10);
    fprintf(f, "%s\n", s_answered ? s_answer.c_str() : "no answer");
}

static void (*volatile s_call)() = nullptr;      // something the harness wants done in the game's own thread
void EngineCall(void (*f)()) { s_call = f; for (int i = 0; i < 1000 && s_call; ++i) Sleep(10); }

// ------------------------------------------------------------------ names and objects
std::string NameOf(uint32_t idx, uint32_t num) {
    uint32_t t = GV<uint32_t>(0x11c03c94), e = 0; wchar_t w[64]; if (!t || !ReadMem(t + idx * 4, &e, 4) || !e || !ReadMem(e + 16, w, sizeof w)) return "?"; w[63] = 0; std::string s; for (int i = 0; w[i]; ++i) s += (char)w[i]; if (num) s += "_" + std::to_string(num - 1); return s; }
std::string ObjName(UObj* o) { return o ? NameOf(o->At<uint32_t>(0x28), o->At<uint32_t>(0x2c)) : "None"; }
UObj* ObjClass(UObj* o) { return o ? o->At<UObj*>(0x30) : nullptr; }
static uint32_t s_objs = 0;
UObj** Objects(int* n) {       // the engine's list of all objects
    if (!s_objs) { UObj* r = RenderConfig(); if (!r) return nullptr; const uint32_t ix = r->At<uint32_t>(4); for (uint32_t a = 0x11a3a000; a < 0x11ce0000; a += 4) { const uint32_t p = GV<uint32_t>(a); uint32_t v; if (p > 0x10000 && !(p & 3) && ReadMem(p + ix * 4, &v, 4) && v == (uint32_t)(uintptr_t)r) { s_objs = a; Log("Objects at x%08X", a); break; } } if (!s_objs) return nullptr; }
    *n = GV<int>(s_objs + 4); return GV<UObj**>(s_objs); }
void ObjList(FILE* f, const std::string& what, const std::string& cls, int most) {
    int n = 0, k = 0; UObj** o = Objects(&n); fprintf(f, "%d objects, list at x%08X\n", n, s_objs); for (int i = 0; i < n; ++i) { UObj* x = o[i]; if (!x) continue; const std::string a = ObjName(x), c = ObjName(ObjClass(x)); if ((what != "*" && a.find(what) == std::string::npos) || (!cls.empty() && c.find(cls) == std::string::npos)) continue; if (k++ < most) fprintf(f, "%p %s %s in %s\n", x, c.c_str(), a.c_str(), ObjName(x->At<UObj*>(0x1c)).c_str()); } fprintf(f, "%d\n", k); }

// ------------------------------------------------------------------ one turn of the game's main loop
volatile DWORD g_lastTurn = 0, g_turnsSince = 0; DWORD g_turnThread = 0;      // turns since the last time it stood still for half a second (a level being loaded)
void DisplayTick(); void UiTick(); void ApplyTick(); void EffectsTick(); void InputFrame(); void UpdateTick(); void IdleTick();
volatile LONGLONG g_turnAt = 0; float g_tickMs[4], g_tickMost[4]; int g_ticks = 0;      // tests: what the mod's own work costs
static void (__fastcall* o_Turn)(void*);
static void __fastcall Hk_Turn(void* loop) {
    if (g_cfg.dbgRemote) { LARGE_INTEGER q; QueryPerformanceCounter(&q); g_turnAt = q.QuadPart; }
    std::string c; { std::lock_guard<std::mutex> l(s_m); if (!s_cmds.empty()) { c = s_cmds.front(); s_cmds.pop_front(); } }
    if (!c.empty()) { std::string a; const bool ok = EngineCommand(std::wstring(c.begin(), c.end()), &a); s_answer = (ok ? "(known) " : "(not known) ") + a; InterlockedExchange(&s_answered, 1); }
    if (s_call) { s_call(); s_call = nullptr; }
    { void LevelWatch(); LevelWatch(); void CrashTick(), QuestsTick(), MaterialsTick(), SoundReverbTick(); static void (*const kT[4])() = {&CrashTick, &QuestsTick, &MaterialsTick, &SoundReverbTick}; if (!g_cfg.dbgRemote) for (auto f : kT) f(); else for (int i = 0; i < 4; ++i) { LARGE_INTEGER a, b, q; QueryPerformanceCounter(&a); kT[i](); QueryPerformanceCounter(&b); QueryPerformanceFrequency(&q); const float ms = (b.QuadPart - a.QuadPart) * 1000.f / q.QuadPart; g_tickMs[i] += ms; g_tickMost[i] = std::max(g_tickMost[i], ms); if (!i) ++g_ticks; } }
    InputFrame(); UpdateTick(); MenuTick(); DisplayTick(); UiTick(); ApplyTick(); EffectsTick(); IdleTick();
    const DWORD t = GetTickCount(); if (t - g_lastTurn > 500) g_turnsSince = 0; else ++g_turnsSince; g_lastTurn = t; g_turnThread = GetCurrentThreadId();
    if (g_cfg.dbgRemote) { extern void PanTick(UObj*); extern UObj* Player(); if (UObj* p = Player()) PanTick(p); }
    o_Turn(loop);
}
void GfxEngine(); void DisplayEarly(); void CameraEarly(); void UiEarly(); void EffectsEarly(); void ApplyEarly(); void InputEarly(); void TextEarly(); void ApplyTick(); void UiTick();
static void __fastcall Hk_TurnBare(void* loop) {
    std::string c; { std::lock_guard<std::mutex> l(s_m); if (!s_cmds.empty()) { c = s_cmds.front(); s_cmds.pop_front(); } } if (!c.empty()) { std::string a; const bool ok = EngineCommand(std::wstring(c.begin(), c.end()), &a); s_answer = (ok ? "(known) " : "(not known) ") + a; InterlockedExchange(&s_answered, 1); } if (s_call) { s_call(); s_call = nullptr; }
    const DWORD t = GetTickCount(); if (t - g_lastTurn > 500) g_turnsSince = 0; else ++g_turnsSince; g_lastTurn = t; g_turnThread = GetCurrentThreadId(); o_Turn(loop); }
void EngineBare() { GameCodeHook(G(0x10f0a3b0), (void*)&Hk_TurnBare, (void**)&o_Turn, "the main loop"); }
void EngineEarly() {
    { void GameCfgEarly(), GamePageEarly(); GameCfgEarly(); GamePageEarly(); void CrashesEarly(); CrashesEarly(); void MaterialsEarly(); MaterialsEarly(); void OriginalEarly(); OriginalEarly(); void FilmsEarly(); FilmsEarly(); void PostCurveEarly(); PostCurveEarly(); }
    GfxEngine(); MenuEarly(); DisplayEarly(); CameraEarly(); UiEarly(); EffectsEarly(); ApplyEarly(); InputEarly(); TextEarly();
    GameCodeHook(G(0x10f0a3b0), (void*)&Hk_Turn, (void**)&o_Turn, "the main loop");
}

UObj* LevelInfoNow() { extern UObj* Player(); UObj* p = Player(); static const Field l = FieldIn("Actor", "Level"); return p && l.ok() ? p->At<UObj*>(l.off) : nullptr; }
