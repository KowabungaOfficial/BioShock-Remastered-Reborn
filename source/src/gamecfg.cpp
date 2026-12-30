// The game writes its settings from its own variables, and the mod has changed some of those. Without this they would stay in the game's files, and the
// game without the mod would start in a window, with other sizes and without its anti-aliasing. So each time the files are written, these lines hold what
// they held before the mod.
#include "engine.h"
#include <map>
typedef void (__thiscall* SetFn)(void*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*); typedef int (__thiscall* GetFn)(void*, const wchar_t*, const wchar_t*, wchar_t*, int, const wchar_t*);
static void (__fastcall* o_Set)(void*, void*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*); static void (__fastcall* o_Flush)(void*, void*, int, const wchar_t*);
struct Line { std::wstring section, key, file, was, now; bool noFile; }; static std::map<std::wstring, Line> s_lines; static CRITICAL_SECTION s_cs; static bool s_inside = false; static void* s_cfg = nullptr;
static bool Ours(const wchar_t* section, const wchar_t* key) {
    static const wchar_t* kRender[] = {L"StreamingDistanceScale", L"LevelOfAnisotropy", L"UseFxaa", L"UseVSync", L"RealTimeReflection", L"UseRippleSystem", L"UseDistortion", L"UseSpecCubeMap", L"UseHighDetailPostProcEffects", L"UseHighDetailSoftParticles", L"HighDetailShaders", L"PostProcessing", L"Shadows"};
    static const wchar_t* kClient[] = {L"StartupFullscreen", L"WindowedViewportX", L"WindowedViewportY", L"FullscreenViewportX", L"FullscreenViewportY", L"Coronas", L"ScreenFlashes", L"MinDesiredFrameRate"}; static const wchar_t* kUser[] = {L"HorizontalFOV"}; static const wchar_t* kInput[] = {L"MouseSmoothingMode", L"MouseAccelThreshold"};
    auto in = [&](auto& l) { for (const wchar_t* k : l) if (!_wcsicmp(k, key)) return true; return false; };
    return !_wcsicmp(section, L"Engine.RenderConfig") ? in(kRender) : !_wcsicmp(section, L"WinDrv.WindowsClient") ? in(kClient) : !_wcsicmp(section, L"ShockGame.ShockUserSettings") ? in(kUser) : !_wcsicmp(section, L"Engine.PlayerInput") ? in(kInput) : false; }
static void __fastcall Hk_Set(void* c, void* e, const wchar_t* section, const wchar_t* key, const wchar_t* value, const wchar_t* file) {
    s_cfg = c; if (s_inside || !section || !key || !value || !Ours(section, key)) { o_Set(c, e, section, key, value, file); return; }
    EnterCriticalSection(&s_cs); const std::wstring id = std::wstring(section) + L"|" + key + L"|" + (file ? file : L""); auto i = s_lines.find(id);
    if (i == s_lines.end()) { wchar_t b[260] = L""; const bool there = G<GetFn>(0x10cfc5c0)(c, section, key, b, 259, file) != 0; i = s_lines.insert({id, {section, key, file ? file : L"", there ? b : L"", L"", !file}}).first; if (!there) i->second.key.clear(); Log("The game's settings: [%ls] %ls keeps %ls", section, key, there ? b : L"its place empty"); }
    Line l = i->second; if (!l.key.empty()) i->second.now = value; LeaveCriticalSection(&s_cs); if (!l.key.empty()) o_Set(c, e, section, key, value, file); }      // a line that was not there is not made
static void Swap(void* c, bool own) { s_inside = true; for (auto& i : s_lines) { const Line& l = i.second; if (!l.key.empty()) o_Set(c, nullptr, l.section.c_str(), l.key.c_str(), (own ? l.was : l.now).c_str(), l.noFile ? nullptr : l.file.c_str()); } s_inside = false; }
static void __fastcall Hk_Flush(void* c, void* e, int read, const wchar_t* file) { EnterCriticalSection(&s_cs); if (s_lines.empty() || s_inside) o_Flush(c, e, read, file); else { Log("The game writes its settings%s", read ? " for the last time" : ""); Swap(c, true); s_inside = true; o_Flush(c, e, read, file); s_inside = false; if (!read) Swap(c, false); } LeaveCriticalSection(&s_cs); }
// For tests: what a line of the files is from now on, as if the game had come with it
void GameCfgIs(const std::wstring& section, const std::wstring& key, const std::wstring& value) { bool had = false; for (auto& i : s_lines) if (!_wcsicmp(i.second.section.c_str(), section.c_str()) && !_wcsicmp(i.second.key.c_str(), key.c_str())) { i.second.was = value; had = true; } if (!had && s_cfg) { s_inside = true; o_Set(s_cfg, nullptr, section.c_str(), key.c_str(), value.c_str(), L"System"); s_inside = false; } }
void GameCfgShow(FILE* f) { for (auto& i : s_lines) fprintf(f, "%ls: was %ls, now %ls%s\n", i.first.c_str(), i.second.was.c_str(), i.second.now.c_str(), i.second.key.empty() ? " (not written)" : ""); }
void GameCfgEarly() { InitializeCriticalSection(&s_cs); if (GameCodeHook(G(0x10cfc880), (void*)&Hk_Set, (void**)&o_Set, "the game's settings")) GameCodeHook(G(0x10cfc320), (void*)&Hk_Flush, (void**)&o_Flush, "the game's settings files"); }
