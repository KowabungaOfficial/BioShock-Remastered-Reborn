// Crashes and freezes that come from two threads of the game meeting. "Limit the game to four processor cores" is the known advice against them: that only makes them meet less often. Here
// they cannot meet any more, and the game may use every core there is.
#include "engine.h"
#include <tlhelp32.h>
#include <string.h>
#include <string>
#include <vector>

// ------------------------------------------------------------------ the sound library is not made for two threads at once
// The game has one thread that keeps the sound going (FMOD's "update"), and lets it have the library to itself: nearly everything the game asks of the sound waits for that thread, and the other way round.
// Seven things do not wait: a door that moves its piece of the sound's walls, a sound that is stopped for a while and goes on, the walls of a level that are handed over, a sound that is read in advance, the
// muffled sound under water and the slowed-down sound of a time effect. If one of them comes while the thread is at work, both change the same lists. They wait now as the others do.
static CRITICAL_SECTION* SoundLock(UObj* d) { uint8_t* l = d ? d->At<uint8_t*>(0xe4) : nullptr; return l ? (CRITICAL_SECTION*)(l + 4) : nullptr; }
int g_soundWaits = 0; static volatile LONG g_soundOpen = 0;      // g_soundOpen: tests, as the game does it
struct WithSound { CRITICAL_SECTION* c; WithSound(UObj* d) : c(g_soundOpen ? nullptr : SoundLock(d)) { if (c && !TryEnterCriticalSection(c)) { ++g_soundWaits; EnterCriticalSection(c); } } ~WithSound() { if (c) LeaveCriticalSection(c); } };
static void (__fastcall *o_Wall)(UObj*, void*, void*), (__fastcall *o_Walls)(UObj*, void*, void*), (__fastcall *o_Muffle)(UObj*, void*, float), (__fastcall *o_Slow)(UObj*, void*, float);
static int (__fastcall *o_Hold)(UObj*, void*, int), (__fastcall *o_GoOn)(UObj*, void*, int), (__fastcall *o_Ahead)(UObj*, void*, const wchar_t*, int);
static void __fastcall Hk_Wall(UObj* d, void* e, void* a) { WithSound w(d); o_Wall(d, e, a); }
static void __fastcall Hk_Walls(UObj* d, void* e, void* a) { WithSound w(d); o_Walls(d, e, a); }
static void __fastcall Hk_Muffle(UObj* d, void* e, float a) { WithSound w(d); o_Muffle(d, e, a); }
static void __fastcall Hk_Slow(UObj* d, void* e, float a) { WithSound w(d); o_Slow(d, e, a); }
static int __fastcall Hk_Hold(UObj* d, void* e, int c) { WithSound w(d); return o_Hold(d, e, c); }
static int __fastcall Hk_GoOn(UObj* d, void* e, int c) { WithSound w(d); return o_GoOn(d, e, c); }
static int __fastcall Hk_Ahead(UObj* d, void* e, const wchar_t* n, int x) { WithSound w(d); return o_Ahead(d, e, n, x); }

// ------------------------------------------------------------------ the list of everything in the level
// People, things, effects: whatever is made during play goes into one list. When the list is full it moves to a larger piece of memory, and the old piece is given back at once. Whoever reads the list at that
// moment in another thread (the picture's, the sound's) reads something that is gone. The old piece is kept for two seconds.
static volatile uint32_t s_list = 0, s_listBytes = 0; int g_listMoves = 0; struct Held { uint32_t p; DWORD t; }; static std::vector<Held> s_held; static CRITICAL_SECTION s_lock; static bool s_ready = false;
typedef void* (__fastcall* ReallocT)(UObj*, void*, uint32_t, uint32_t, uint32_t); static ReallocT o_Realloc; static UObj* s_heap = nullptr;
// When the level goes, its list goes, and the same place in memory can belong to anything else a moment later: from then on it is no longer the list.
static volatile uint32_t s_gone = 0, s_goneBytes = 0; int g_wouldTake = 0; static void Forget() { if (g_cfg.dbgLog) { s_gone = s_list; s_goneBytes = s_listBytes; } s_list = 0; }
static void (__fastcall* o_Free)(UObj*, void*, uint32_t); static void __fastcall Hk_Free(UObj* m, void* e, uint32_t p) { if (p && p == s_list) Forget(); o_Free(m, e, p); }
static void* __fastcall Hk_Realloc(UObj* m, void* e, uint32_t p, uint32_t n, uint32_t al) {
    if (s_gone && p == s_gone && n) { ++g_wouldTake; Log("The place of the old list (%u bytes) belongs to something else that grows to %u bytes", s_goneBytes, n); }
    if (p && p == s_list && !n) Forget(); if (!p || p != s_list || !n) return o_Realloc(m, e, p, n, al); const uint32_t was = s_listBytes; void** vt = m->vt; void* r = ((void* (__thiscall*)(void*, uint32_t, uint32_t))vt[1])(m, n, al); if (!r) return o_Realloc(m, e, p, n, al);
    memcpy(r, (void*)(uintptr_t)p, n < was ? n : was); s_heap = m; EnterCriticalSection(&s_lock); s_held.push_back({p, GetTickCount()}); LeaveCriticalSection(&s_lock); s_list = (uint32_t)(uintptr_t)r; s_listBytes = n; ++g_listMoves; return r; }
static UObj* LevelNow() { extern UObj* Player(); UObj* p = Player(); static const Field f = FieldIn("Actor", "XLevel"); return p && f.ok() ? p->At<UObj*>(f.off) : nullptr; }
void CrashTick() {
    if (!s_ready) return; UObj* l = LevelNow(); s_listBytes = l ? l->At<uint32_t>(0x4c) * 4 : 0; s_list = l ? l->At<uint32_t>(0x44) : 0; if (s_list) s_gone = 0; const DWORD t = GetTickCount();
    for (;;) { uint32_t go = 0; EnterCriticalSection(&s_lock); if (!s_held.empty() && t - s_held[0].t > 2000) { go = s_held[0].p; s_held.erase(s_held.begin()); } LeaveCriticalSection(&s_lock); if (!go || !s_heap) break; ((void (__thiscall*)(void*, uint32_t))s_heap->vt[3])(s_heap, go); } }

// ------------------------------------------------------------------ "a fatal error": the engine writes what is wrong into its log, which nobody has, and then ends the game by writing to
// address 0. The mod's log says it now, and the game goes on: most of these are checks that are only worried. If they do not stop, the game ends as before.
extern "C" { void BsrFatal(); void __cdecl BsrFatalNote(const wchar_t* what, uint32_t from); }
__asm__(".text\n.globl _BsrFatal\n_BsrFatal:\n pushal\n pushl 4(%ebp)\n leal -0x2000(%ebp),%eax\n pushl %eax\n call _BsrFatalNote\n addl $8,%esp\n popal\n ret\n");
int g_fatal = 0;
void __cdecl BsrFatalNote(const wchar_t* what, uint32_t from) { static DWORD first = 0; const DWORD t = GetTickCount(); if (!g_fatal || t - first > 10000) { first = t; g_fatal = 0; } wchar_t w[400]; int i = 0; for (; i < 399 && what[i]; ++i) w[i] = what[i] < 32 ? ' ' : what[i]; w[i] = 0; if (g_fatal++ < 20) Log("The engine calls this a fatal error (from x%08X): %ls", from - g_delta, w); if (g_fatal > 300) { Log("... and it does not stop: the game ends"); *(volatile int*)0 = 123; } }
static bool Swap(uint32_t at, std::initializer_list<uint8_t> was, void* to, const char* what) {      // was: the bytes there; a call comes instead of them
    uint8_t now[16], n[16]; const int len = (int)was.size(); if (!ReadMem((uint32_t)(uintptr_t)G(at), now, len) || memcmp(now, was.begin(), len)) { Log("Not where it was: %s", what); return false; }
    n[0] = 0xe8; const uint32_t d = (uint32_t)(uintptr_t)to - ((uint32_t)(uintptr_t)G(at) + 5); memcpy(n + 1, &d, 4); for (int k = 5; k < len; ++k) n[k] = 0x90; return WriteMem(G(at), n, len); }

void CrashesEarly() {
    InitializeCriticalSection(&s_lock); s_ready = GameCodeHook(G(0x10f09f40), (void*)&Hk_Realloc, (void**)&o_Realloc, "memory that grows"); if (s_ready) s_ready = GameCodeHook(G(0x10f054d0), (void*)&Hk_Free, (void**)&o_Free, "memory that is given back");
    GameCodeHook(G(0x10e4ebd0), (void*)&Hk_Wall, (void**)&o_Wall, "a wall for the sound"); GameCodeHook(G(0x10e4dd30), (void*)&Hk_Walls, (void**)&o_Walls, "the walls for the sound"); GameCodeHook(G(0x10e503c0), (void*)&Hk_Muffle, (void**)&o_Muffle, "muffled sound"); GameCodeHook(G(0x10e504c0), (void*)&Hk_Slow, (void**)&o_Slow, "slowed-down sound");
    GameCodeHook(G(0x10e4eec0), (void*)&Hk_Hold, (void**)&o_Hold, "a sound held"); GameCodeHook(G(0x10e4ef10), (void*)&Hk_GoOn, (void**)&o_GoOn, "a sound that goes on"); GameCodeHook(G(0x10e52be0), (void*)&Hk_Ahead, (void**)&o_Ahead, "a sound read ahead");
    for (uint32_t a : {0x10d74aa4u, 0x10d74af4u}) Swap(a, {0xc7, 0x05, 0, 0, 0, 0, 0x7b, 0, 0, 0}, (void*)&BsrFatal, "fatal errors"); }

// ------------------------------------------------------------------ tests. "chaos <ms> [most ms a thread is held]": one thread of the game after the other is stopped at any place for a moment. Windows may do that
// to a program at any time and does so more often the more there is to do, so nothing may go wrong; but what two threads do to each other shows up in minutes instead of weeks.
extern DWORD g_mainThread;
void Chaos(FILE* f, int ms, int most) {
    LARGE_INTEGER fq, a, b; QueryPerformanceFrequency(&fq); const DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId(), t0 = GetTickCount(); uint32_t r = t0 | 1; int n = 0, held = 0; std::vector<HANDLE> th; size_t known = 0; DWORD look = t0 - 5000;
    while (GetTickCount() - t0 < (DWORD)ms) {
        if (GetTickCount() - look > 3000) { look = GetTickCount(); for (HANDLE h : th) CloseHandle(h); th.clear(); HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 te = {sizeof te}; for (BOOL ok = Thread32First(s, &te); ok; ok = Thread32Next(s, &te)) if (te.th32OwnerProcessID == pid && te.th32ThreadID != me) if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID)) { th.push_back(h); if (te.th32ThreadID == g_mainThread) { DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); th.push_back(h); } } CloseHandle(s); known = th.size(); }
        r ^= r << 13; r ^= r >> 17; r ^= r << 5; if (th.empty()) break; HANDLE h = th[r % th.size()]; const int us = (int)((r >> 8) % (uint32_t)(most * 1000)) + 20; if (SuspendThread(h) == (DWORD)-1) continue; QueryPerformanceCounter(&a); do { YieldProcessor(); QueryPerformanceCounter(&b); } while ((b.QuadPart - a.QuadPart) * 1000000 / fq.QuadPart < us); ResumeThread(h); held += us; if (!(++n & 15)) Sleep(1); }
    for (HANDLE h : th) CloseHandle(h); fprintf(f, "%zu threads, held %d times, %d ms in all; the game still runs\n", known, n, held / 1000); }
void SoundOpen(bool on) { InterlockedExchange(&g_soundOpen, on); }
void CrashNote(FILE* f) { fprintf(f, "the list moved %d times since the start; %d errors the engine calls fatal; %d times one of the seven had to wait for the sound's thread; %d times something else grew where the old list had been\n", g_listMoves, g_fatal, g_soundWaits, g_wouldTake); }
