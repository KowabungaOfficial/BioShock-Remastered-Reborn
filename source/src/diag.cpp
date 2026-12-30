// What went wrong, written to the log: the place and the calls that led there.
#include "common.h"
#include <psapi.h>
#include <winternl.h>
#include <string>
void DumpStacks(FILE* f, DWORD only, int maxWords);
static void Where(uint32_t a, char* b, size_t n) {
    HMODULE m = nullptr; char p[MAX_PATH] = "?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)a, &m) && m) GetModuleFileNameA(m, p, MAX_PATH);
    const char* s = strrchr(p, '\\'); s = s ? s + 1 : p; if (strstr(p, "dxvk\\")) s = strstr(p, "dxvk\\");
    if (m == GetModuleHandleW(nullptr)) snprintf(b, n, "x%08X", a - g_delta); else snprintf(b, n, "%s+%X", s, a - (uint32_t)(uintptr_t)m);
}
static volatile LONG s_said = 0; static uint32_t s_last = ~0u;
void CrashWrite(EXCEPTION_POINTERS* e, const char* what) {
    const CONTEXT& c = *e->ContextRecord; char w[300]; Where(c.Eip, w, sizeof w);
    std::string s; int k = 0; for (uint32_t i = 0; i < 1500 && k < 24; ++i) { uint32_t v; if (!ReadMem(c.Esp + i * 4, &v, 4)) break; uint8_t q[7]; HMODULE m = nullptr;
        if (v < 0x10000 || !ReadMem(v - 7, q, 7) || !(q[2] == 0xE8 || (q[5] == 0xFF && (q[6] & 0x38) == 0x10) || (q[4] == 0xFF && (q[5] & 0x38) == 0x10) || (q[1] == 0xFF && (q[2] & 0x38) == 0x10))) continue;
        MEMORY_BASIC_INFORMATION mb; if (!VirtualQuery((void*)(uintptr_t)v, &mb, sizeof mb) || !(mb.Protect & 0xF0)) continue; (void)m; char t[300]; Where(v, t, sizeof t); s += " "; s += t; ++k; }
    Log("%s %08lX at %s (reads/writes %lu %08lX), eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX, thread %lu", what, e->ExceptionRecord->ExceptionCode, w, e->ExceptionRecord->NumberParameters > 1 ? (DWORD)e->ExceptionRecord->ExceptionInformation[0] : 0, e->ExceptionRecord->NumberParameters > 1 ? (DWORD)e->ExceptionRecord->ExceptionInformation[1] : 0, c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, GetCurrentThreadId());
    Log("  called from:%s", s.c_str());
    if (g_cfg.dbgLog && e->ExceptionRecord->ExceptionCode != 0xE06D7363) { extern void WholeWhere(); WholeWhere(); }
}
static LONG CALLBACK Veh(EXCEPTION_POINTERS* e) {
    const DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c == 0xE06D7363) { if (g_cfg.dbgLog && s_said < 60) { InterlockedIncrement(&s_said); CrashWrite(e, "C++ exception"); } return EXCEPTION_CONTINUE_SEARCH; }
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_STACK_OVERFLOW && c != EXCEPTION_PRIV_INSTRUCTION && c != EXCEPTION_BREAKPOINT && !(c >= 0xC0000300 && c < 0xC0000500)) return EXCEPTION_CONTINUE_SEARCH;
    if (s_last == e->ContextRecord->Eip || s_said > 80) return EXCEPTION_CONTINUE_SEARCH;
    s_last = e->ContextRecord->Eip; InterlockedIncrement(&s_said); CrashWrite(e, "Exception"); return EXCEPTION_CONTINUE_SEARCH;
}
static void (WINAPI* o_ExitProcess)(UINT);
static void WINAPI Hk_ExitProcess(UINT c) { char w[300]; Where((uint32_t)(uintptr_t)__builtin_return_address(0), w, sizeof w); Log("The program ends (%u) from %s", c, w); if (g_cfg.dbgLog) { CONTEXT x = {}; x.ContextFlags = CONTEXT_FULL; RtlCaptureContext(&x); EXCEPTION_RECORD r = {}; EXCEPTION_POINTERS p = {&r, &x}; CrashWrite(&p, "End"); } o_ExitProcess(c); }
static LONG (WINAPI* o_NtEnd)(HANDLE, LONG);
static LONG WINAPI Hk_NtEnd(HANDLE h, LONG c) { if (!h || h == GetCurrentProcess()) { static LONG once = 0; if (!InterlockedExchange(&once, 1)) { char w[300]; Where((uint32_t)(uintptr_t)__builtin_return_address(0), w, sizeof w); Log("The program is ended (%08lX) from %s", c, w); if (g_cfg.dbgLog) { CONTEXT x = {}; x.ContextFlags = CONTEXT_FULL; RtlCaptureContext(&x); EXCEPTION_RECORD r = {}; EXCEPTION_POINTERS p = {&r, &x}; CrashWrite(&p, "End"); } } } return o_NtEnd(h, c); }
static int (WINAPI* o_MsgBoxA)(HWND, LPCSTR, LPCSTR, UINT); static int (WINAPI* o_MsgBoxW)(HWND, LPCWSTR, LPCWSTR, UINT);
static int WINAPI Hk_MsgBoxA(HWND h, LPCSTR t, LPCSTR c, UINT u) { Log("Message box: %s | %s", c ? c : "", t ? t : ""); if (t && strstr(t, "properly shutdown")) return IDNO; return o_MsgBoxA(h, t, c, u); }
static int WINAPI Hk_MsgBoxW(HWND h, LPCWSTR t, LPCWSTR c, UINT u) { Log("Message box: %ls | %ls", c ? c : L"", t ? t : L""); if (t && wcsstr(t, L"properly shutdown")) return IDNO; return o_MsgBoxW(h, t, c, u); }
// Which libraries come in, and who asked for them
struct LdrNote { ULONG flags; const UNICODE_STRING* full; const UNICODE_STRING* base; void* at; ULONG size; };
static VOID CALLBACK DllNote(ULONG why, const LdrNote* n, void*) { if (why != 1 || !n || !n->base) return; char w[4][300] = {}; std::string s; uint32_t* sp = (uint32_t*)__builtin_frame_address(0); int k = 0; HMODULE last = nullptr; for (int i = 0; i < 1500 && k < 10; ++i) { uint32_t v; uint8_t q[7]; if (!ReadMem((uint32_t)(uintptr_t)(sp + i), &v, 4)) break; if (v < 0x10000 || !ReadMem(v - 7, q, 7) || !(q[2] == 0xE8 || (q[5] == 0xFF && (q[6] & 0x38) == 0x10) || (q[4] == 0xFF && (q[5] & 0x38) == 0x10) || (q[1] == 0xFF && (q[2] & 0x38) == 0x10))) continue;
        HMODULE m = nullptr; if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)v, &m) || !m || m == last) continue; last = m; Where(v, w[0], sizeof w[0]); if (strstr(w[0], "ntdll") || strstr(w[0], "KERNEL")) continue; s += " "; s += w[0]; ++k; }
    Log("Library %.*ls at %p, for%s", n->base->Length / 2, n->base->Buffer, n->at, s.c_str()); }
void DiagInstall() {
    if (g_cfg.dbgLog) { typedef LONG (NTAPI* Fn)(ULONG, void*, void*, void**); Fn r = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"); void* c = nullptr; if (r) r(0, (void*)&DllNote, nullptr, &c); }
    AddVectoredExceptionHandler(1, &Veh);
    ApiHook(L"kernel32.dll", "ExitProcess", (void*)&Hk_ExitProcess, (void**)&o_ExitProcess);
    if (g_cfg.dbgLog) ApiHook(L"ntdll.dll", "NtTerminateProcess", (void*)&Hk_NtEnd, (void**)&o_NtEnd);
    ApiHook(L"user32.dll", "MessageBoxA", (void*)&Hk_MsgBoxA, (void**)&o_MsgBoxA); ApiHook(L"user32.dll", "MessageBoxW", (void*)&Hk_MsgBoxW, (void**)&o_MsgBoxW);
}
