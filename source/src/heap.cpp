// For the tests: what fills the 4 GB a 32 bit game can have. Who asked for the memory in use, by the place in the game's code.
#include "common.h"
#include "engine.h"
bool IsObj(uint32_t a);
#include <map>
#include <vector>
#include <algorithm>
#include <psapi.h>
#include <intrin.h>

struct Asked { uint32_t size, site[4]; };
static CRITICAL_SECTION s_cs; static std::map<uint32_t, Asked>* s_live = nullptr;
typedef void* (__thiscall* MallocFn)(void*, uint32_t, uint32_t); typedef void* (__thiscall* ReallocFn)(void*, void*, uint32_t, uint32_t); typedef void (__thiscall* FreeFn)(void*, void*);
static MallocFn o_malloc; static ReallocFn o_realloc; static FreeFn o_free;
static void Note(void* p, uint32_t n, uint32_t* bp) {
    if (!p || n < (g_cfg.dbgLog > 1 ? 16u : 4096u)) return; Asked a = {n, {}};
    for (int i = 0; i < 4; ++i) { uint32_t v[2]; if (!ReadMem((uint32_t)(uintptr_t)bp, v, 8)) break; a.site[i] = v[1] - g_delta; if (v[0] <= (uint32_t)(uintptr_t)bp) break; bp = (uint32_t*)(uintptr_t)v[0]; }
    EnterCriticalSection(&s_cs); (*s_live)[(uint32_t)(uintptr_t)p] = a; LeaveCriticalSection(&s_cs);
}
static void Gone(void* p) { if (!p) return; EnterCriticalSection(&s_cs); s_live->erase((uint32_t)(uintptr_t)p); LeaveCriticalSection(&s_cs); }
static void* __thiscall Hk_Malloc(void* self, uint32_t n, uint32_t al) { void* p = o_malloc(self, n, al); Note(p, n, (uint32_t*)__builtin_frame_address(0)); return p; }
static void* __thiscall Hk_Realloc(void* self, void* q, uint32_t n, uint32_t al) { Gone(q); void* p = o_realloc(self, q, n, al); Note(p, n, (uint32_t*)__builtin_frame_address(0)); return p; }
static void __thiscall Hk_Free(void* self, void* p) { Gone(p); o_free(self, p); }
void HeapWatch() {
    if (s_live) return; InitializeCriticalSection(&s_cs); s_live = new std::map<uint32_t, Asked>;
    void** vt = (void**)G(0x114ebb2c); DWORD old; VirtualProtect(vt, 64, PAGE_READWRITE, &old);
    o_malloc = (MallocFn)vt[1]; o_realloc = (ReallocFn)vt[2]; o_free = (FreeFn)vt[3]; vt[1] = (void*)&Hk_Malloc; vt[2] = (void*)&Hk_Realloc; vt[3] = (void*)&Hk_Free;
}
void HeapReport(FILE* f) {
    HMODULE m[400]; DWORD n = 0; EnumProcessModules(GetCurrentProcess(), m, sizeof m, &n); std::vector<std::pair<uint32_t, std::string>> l;
    for (DWORD i = 0; i < n / 4 && i < 400; ++i) { MODULEINFO q; char b[MAX_PATH] = ""; if (GetModuleInformation(GetCurrentProcess(), m[i], &q, sizeof q)) { GetModuleFileNameA(m[i], b, MAX_PATH); l.push_back({q.SizeOfImage, b}); } }
    std::sort(l.rbegin(), l.rend()); for (size_t i = 0; i < l.size() && i < 16; ++i) fprintf(f, "  %6.1f MB %s\n", l[i].first / 1048576., l[i].second.c_str());
    if (!s_live) return; std::map<std::vector<uint32_t>, std::pair<uint64_t, int>> by; uint64_t all = 0; EnterCriticalSection(&s_cs);
    for (auto& e : *s_live) { auto& r = by[std::vector<uint32_t>(e.second.site, e.second.site + 4)]; r.first += e.second.size; ++r.second; all += e.second.size; } LeaveCriticalSection(&s_cs);
    std::vector<std::pair<uint64_t, std::vector<uint32_t>>> o; for (auto& e : by) o.push_back({e.second.first, e.first}); std::sort(o.rbegin(), o.rend());
    fprintf(f, "  the game's own blocks: %.1f MB\n", all / 1048576.);
    for (size_t i = 0; i < o.size() && i < 40; ++i) fprintf(f, "  %7.2f MB in %5d: x%X x%X x%X x%X\n", o[i].first / 1048576., by[o[i].second].second, o[i].second[0], o[i].second[1], o[i].second[2], o[i].second[3]);
}

// Tests: how often each skeleton is moved on and posed.
struct Pose { LONG f; void* s; float dt; int kind; }; static std::vector<Pose> s_poses; static bool s_poseOn = false; extern volatile LONG g_frameNo;
typedef void (__thiscall* TickFn)(void*, float); static TickFn o_tick; static void __thiscall Hk_Tick(void* s, float dt) { if (s_poseOn && s_poses.size() < 60000) s_poses.push_back({g_frameNo, s, dt, 0}); o_tick(s, dt); }
typedef int (__thiscall* PoseFn)(void*); static PoseFn o_pose; static int __thiscall Hk_Pose(void* s) { if (s_poseOn && s_poses.size() < 60000) s_poses.push_back({g_frameNo, s, 0, 1}); return o_pose(s); }
void PoseWatch() { GameCodeHook(G(0x10c85700), (void*)&Hk_Tick, (void**)&o_tick, "skeleton tick"); GameCodeHook(G(0x10c85e50), (void*)&Hk_Pose, (void**)&o_pose, "skeleton pose"); }
void PoseReport(FILE* f, int ms) {
    s_poses.clear(); s_poses.reserve(60000); s_poseOn = true; Sleep(ms); s_poseOn = false; Sleep(20); std::map<void*, std::vector<Pose>> by; for (auto& p : s_poses) by[p.s].push_back(p);
    for (auto& e : by) { UObj* a = *(UObj**)((uint8_t*)e.first + 4); fprintf(f, "%s:", IsObj((uint32_t)(uintptr_t)a) ? ObjName(a).c_str() : "?"); int k = 0; LONG f0 = 0; for (auto& p : e.second) { if (++k > 60) break; if (p.f != f0) { fprintf(f, " |"); f0 = p.f; } if (p.kind) fprintf(f, "P"); else fprintf(f, "%.1f", p.dt * 1000); } fprintf(f, "\n"); }
}
