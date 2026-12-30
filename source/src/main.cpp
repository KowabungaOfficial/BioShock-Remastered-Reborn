// BioShock Remastered Reborn - d3d11.dll proxy entry point
#include "common.h"
#include <stdarg.h>
#include <algorithm>

std::wstring g_gameDir, g_modDir;
bool g_isGame = false, g_usingDxvk = false;
const char* g_rendererNote = "";
uint32_t g_delta = 0;
ID3D11DeviceContext* ContextForGame(ID3D11DeviceContext* c);
static bool s_active = false;            // false: a plain pass-through to the system's d3d11
static HMODULE s_self = nullptr, s_real = nullptr;
static CRITICAL_SECTION s_logLock; static FILE* s_log = nullptr;

void Log(const char* fmt, ...) {
    if (!s_log) return;
    EnterCriticalSection(&s_logLock);
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(s_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(s_log, fmt, ap); va_end(ap);
    fputc('\n', s_log); fflush(s_log);
    LeaveCriticalSection(&s_logLock);
}

// The version the mod knows: GOG's BioshockHD.exe, build 122872 (the header's own time stamp and size).
static bool DetectGame() {
    auto base = (uint8_t*)GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS32*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    g_delta = (uint32_t)(uintptr_t)base - 0x10900000u;
    return nt->FileHeader.TimeDateStamp == BSR_EXE_TIME && nt->OptionalHeader.SizeOfImage == BSR_EXE_SIZE;
}

// Is there a graphics driver DXVK can use (Vulkan 1.3)? Without one DXVK ends the whole program, so it is asked first.
static bool VulkanWorks() {
    struct AppInfo { int type; const void* next; const char* app; uint32_t appV; const char* eng; uint32_t engV, api; };
    struct CreateInfo { int type; const void* next; uint32_t flags; const AppInfo* app; uint32_t layers; const char* const* layerNames; uint32_t exts; const char* const* extNames; };
    typedef int (WINAPI* Create)(const CreateInfo*, const void*, void**); typedef void (WINAPI* Destroy)(void*, const void*);
    typedef void* (WINAPI* GetProc)(void*, const char*); typedef int (WINAPI* Enum)(void*, uint32_t*, void**); typedef void (WINAPI* Props)(void*, uint32_t*);
    const UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX); HMODULE m = LoadLibraryW(L"vulkan-1.dll"); SetErrorMode(mode); if (!m) { Log("No Vulkan on this system (vulkan-1.dll)"); return false; }
    auto get = (GetProc)GetProcAddress(m, "vkGetInstanceProcAddr"); auto create = get ? (Create)get(nullptr, "vkCreateInstance") : nullptr;
    if (!create) { Log("No Vulkan on this system (vulkan-1.dll has no functions)"); FreeLibrary(m); return false; }
    AppInfo a = {0, nullptr, "BioShock Remastered", 0, "", 0, (1u << 22) | (3u << 12)}; CreateInfo c = {1, nullptr, 0, &a, 0, nullptr, 0, nullptr}; void* inst = nullptr;
    const int r = create(&c, nullptr, &inst); if (r || !inst) { Log("No Vulkan driver (vkCreateInstance: %d)", r); return false; }
    auto destroy = (Destroy)get(inst, "vkDestroyInstance"); auto en = (Enum)get(inst, "vkEnumeratePhysicalDevices"); auto props = (Props)get(inst, "vkGetPhysicalDeviceProperties");
    uint32_t n = 8, best = 0; void* dev[8] = {}; if (en && props && en(inst, &n, dev) >= 0) for (uint32_t i = 0; i < n && i < 8; ++i) {
        static uint32_t p[1024]; props(dev[i], p);                // apiVersion, driverVersion, vendorID, deviceID, deviceType, ...
        if (p[4] != 4 && p[0] > best) best = p[0];                // (not a processor drawing in software)
    }
    if (destroy) destroy(inst, nullptr);
    if (best < ((1u << 22) | (3u << 12))) { Log("The graphics driver has Vulkan %u.%u, DXVK needs 1.3", best >> 22, (best >> 12) & 1023); return false; }
    return true;
}
// A start with Vulkan that never got to a picture: DirectX 11 the next time.
static std::wstring VulkanMark() { return g_modDir + L"vulkan-start.tmp"; }
void RendererShowsPictures() { static bool done = false; if (!done) { done = true; if (g_usingDxvk) DeleteFileW(VulkanMark().c_str()); } }

static void WriteDxvkConf() {
    if (FILE* f = _wfopen((g_modDir + L"dxvk.conf").c_str(), L"wb")) {
        fprintf(f, "# Written by the mod at every start.\r\n");
        fprintf(f, "dxgi.maxFrameLatency = 1\r\n");
        fclose(f);
    }
}
static HMODULE s_dxgi = nullptr; static HMODULE (WINAPI* o_LoadLibraryW)(LPCWSTR);
static HMODULE WINAPI Hk_LoadLibraryW(LPCWSTR n) { if (n && s_dxgi && !_wcsicmp(n, L"dxgi.dll")) { wchar_t p[MAX_PATH]; GetModuleFileNameW(s_dxgi, p, MAX_PATH); return o_LoadLibraryW(p); } return o_LoadLibraryW(n); }
static void LoadReal() {
    if (s_real) return;
    bool vulkan = s_active && g_cfg.renderer == R_VULKAN && !g_cfg.dbgBare;
    if (vulkan && !g_cfg.dbgRemote && GetFileAttributesW(VulkanMark().c_str()) != INVALID_FILE_ATTRIBUTES) {
        Log("The last start with Vulkan did not get to a picture: DirectX 11 this time"); DeleteFileW(VulkanMark().c_str());
        vulkan = false; g_rendererNote = "DirectX 11 (Vulkan failed last time)";
    } else if (vulkan && !VulkanWorks()) { vulkan = false; g_rendererNote = "DirectX 11 (no Vulkan 1.3 driver)"; }
    if (vulkan) {
        if (FILE* f = _wfopen(VulkanMark().c_str(), L"wb")) fclose(f);
        WriteDxvkConf();
        CreateDirectoryW((g_modDir + L"logs").c_str(), nullptr);
        SetEnvironmentVariableW(L"DXVK_CONFIG_FILE", (g_modDir + L"dxvk.conf").c_str());
        SetEnvironmentVariableW(L"DXVK_LOG_PATH", (g_modDir + L"logs").c_str());
        SetEnvironmentVariableW(L"DXVK_LOG_LEVEL", g_cfg.dbgLog ? L"info" : L"warn");
        if (g_cfg.dxvkHud) SetEnvironmentVariableW(L"DXVK_HUD", L"devinfo,fps,frametimes,gpuload,memory,api"); else SetEnvironmentVariableW(L"DXVK_HUD", nullptr);
        // Windows' own dxgi.dll is in the process already (d3d9.dll brings it), and a name leads to the first one loaded: DXVK's
        // d3d11.dll and the game are given DXVK's by hand
        HMODULE gi = LoadLibraryW((g_modDir + L"dxvk\\dxgi.dll").c_str());
        if (gi) s_real = LoadLibraryW((g_modDir + L"dxvk\\d3d11.dll").c_str());
        if (s_real) { int n = 0; for (const char* fn : {"CreateDXGIFactory", "CreateDXGIFactory1", "CreateDXGIFactory2"}) if (void* p = (void*)GetProcAddress(gi, fn)) n += IatHook(s_real, "dxgi.dll", fn, p, nullptr);
            s_dxgi = gi; IatHook(GetModuleHandleW(nullptr), "KERNEL32.dll", "LoadLibraryW", (void*)&Hk_LoadLibraryW, (void**)&o_LoadLibraryW); Log("DXVK's dxgi in place (%d)", n); }
        if (s_real) { g_usingDxvk = true; g_rendererNote = "Vulkan (DXVK)"; Log("Loaded DXVK"); }
        else { Log("DXVK could not be loaded (error %lu), falling back to DirectX 11", GetLastError()); g_rendererNote = "DirectX 11 (DXVK failed to load)"; }
    }
    if (!s_real) {
        wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
        s_real = LoadLibraryW((std::wstring(sys) + L"\\d3d11.dll").c_str());
        g_usingDxvk = false; if (!*g_rendererNote) g_rendererNote = "DirectX 11";
        Log("Loaded the system's d3d11 (%p)", s_real);
    }
}
static FARPROC Real(const char* name) { LoadReal(); return s_real ? GetProcAddress(s_real, name) : nullptr; }

extern "C" {
HRESULT WINAPI Proxy_D3D11CreateDevice(IDXGIAdapter* a, D3D_DRIVER_TYPE t, HMODULE sw, UINT flags, const D3D_FEATURE_LEVEL* fl, UINT nfl, UINT sdk, ID3D11Device** dev, D3D_FEATURE_LEVEL* got, ID3D11DeviceContext** ctx) {
    auto f = (PFN_D3D11_CREATE_DEVICE)Real("D3D11CreateDevice"); if (!f) return E_FAIL;
    const bool ours = s_active && InGameCode(__builtin_return_address(0));
    ID3D11DeviceContext* c = nullptr; ID3D11Device* d = nullptr;
    if (!ours) return f(a, t, sw, flags, fl, nfl, sdk, dev, got, ctx);
    HRESULT hr = f(a, t, sw, flags, fl, nfl, sdk, dev ? &d : nullptr, got, &c);
    Log("D3D11CreateDevice(adapter %p, type %d, flags %x) -> %08lx via %s", a, (int)t, flags, hr, g_rendererNote);
    if (SUCCEEDED(hr) && d && c) HookDevice(d, c);
    if (dev) *dev = d; if (ctx) *ctx = ContextForGame(c); else if (c) c->Release();
    return hr;
}
HRESULT WINAPI Proxy_D3D11CreateDeviceAndSwapChain(IDXGIAdapter* a, D3D_DRIVER_TYPE t, HMODULE sw, UINT flags, const D3D_FEATURE_LEVEL* fl, UINT nfl, UINT sdk, const DXGI_SWAP_CHAIN_DESC* sd, IDXGISwapChain** sc, ID3D11Device** dev, D3D_FEATURE_LEVEL* got, ID3D11DeviceContext** ctx) {
    auto f = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)Real("D3D11CreateDeviceAndSwapChain"); return f ? f(a, t, sw, flags, fl, nfl, sdk, sd, sc, dev, got, ctx) : E_FAIL; }
HRESULT WINAPI Proxy_D3D11CoreCreateDevice(void* a, void* b, UINT c, void* d, UINT e, void** g) { typedef HRESULT (WINAPI* fn)(void*, void*, UINT, void*, UINT, void**); auto f = (fn)Real("D3D11CoreCreateDevice"); return f ? f(a, b, c, d, e, g) : E_FAIL; }
HRESULT WINAPI Proxy_D3D11On12CreateDevice(void* a, UINT b, void* c, UINT d, void* e, UINT f_, UINT g, void* h, void* i, void* j) { typedef HRESULT (WINAPI* fn)(void*, UINT, void*, UINT, void*, UINT, UINT, void*, void*, void*); auto f = (fn)Real("D3D11On12CreateDevice"); return f ? f(a, b, c, d, e, f_, g, h, i, j) : E_FAIL; }
}

static void WaitForPreviousInstance() {
    wchar_t buf[32]; if (!GetEnvironmentVariableW(L"BSR_WAIT_PID", buf, 32)) return;
    SetEnvironmentVariableW(L"BSR_WAIT_PID", nullptr);
    if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, wcstoul(buf, nullptr, 10))) { WaitForSingleObject(h, 15000); CloseHandle(h); }
}
void RestartGame() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t pid[32]; swprintf(pid, 32, L"%lu", GetCurrentProcessId()); SetEnvironmentVariableW(L"BSR_WAIT_PID", pid);
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\"" + (g_cfg.dbgRemote && g_cfg.skipIntros ? L" -nointro" : L""); STARTUPINFOW si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exe, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, g_gameDir.c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); Log("Restarting"); TerminateProcess(GetCurrentProcess(), 0); }
    Log("Restart failed (%lu)", GetLastError());
}

// The game waits up to ten seconds for GOG's program at every start, 100 pauses of 100 ms, also when that is not running at all.
#include <tlhelp32.h>
static bool GalaxyRuns() { static int s = -1; if (s < 0) { s = 0; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e = {sizeof e}; for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) if (!_wcsicmp(e.szExeFile, L"GalaxyClient.exe")) s = 1; CloseHandle(h); } return s != 0; }
static void WINAPI Hk_LauncherSleep(DWORD ms) { static int n = 0; if (ms == 100 && ++n <= 101 && g_cfg.fastStart && !GalaxyRuns()) ms = 0; Sleep(ms); }
static LPSTR (WINAPI* o_CmdLine)(); static LPSTR WINAPI Hk_CmdLine() { static std::string s; if (s.empty()) { s = o_CmdLine(); if (g_cfg.skipIntros && s.find("-nointro") == std::string::npos) s += " -nointro"; } return &s[0]; }
// The mod's work before the game's own first instruction: here everything may be loaded (in DllMain it may not).
static int (WINAPI* o_Entry)();
void EngineEarly(); void DiagInstall();
extern DWORD g_mainThread;
static int WINAPI Hk_Entry() {
    g_mainThread = GetCurrentThreadId();
    DiagInstall(); LoadReal();
    if (g_cfg.dbgBare) { void EngineBare(); if (g_isGame) EngineBare(); return o_Entry(); }      // the game without the mod, for measuring
    if (HMODULE c = GetModuleHandleW(L"common.dll")) IatHook(c, "KERNEL32.dll", "Sleep", (void*)&Hk_LauncherSleep, nullptr); IatHook(GetModuleHandleW(nullptr), "KERNEL32.dll", "GetCommandLineA", (void*)&Hk_CmdLine, (void**)&o_CmdLine);
    if (g_isGame) { HooksTogether(true); EngineEarly(); { void MemoryStart(); MemoryStart(); void FixesEarly(); FixesEarly(); } HooksTogether(false); }
    return o_Entry();
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    s_self = inst; DisableThreadLibraryCalls(inst); InitializeCriticalSection(&s_logLock);
    wchar_t path[MAX_PATH]; GetModuleFileNameW(nullptr, path, MAX_PATH);
    g_gameDir = path; g_gameDir = g_gameDir.substr(0, g_gameDir.find_last_of(L"\\/") + 1); g_modDir = g_gameDir + L"BioShockReborn\\";
    const wchar_t* n = wcsrchr(path, L'\\');
    if (!n || _wcsicmp(n + 1, L"BioshockHD.exe")) return TRUE;                     // another program: a plain pass-through
    WaitForPreviousInstance();
    if (auto aware = (BOOL (WINAPI*)())GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware")) aware();   // real pixels on a scaled desktop
    CreateDirectoryW(g_modDir.c_str(), nullptr);
    s_log = _wfopen((g_modDir + L"BioShockReborn.log").c_str(), L"w");
    Log("%s %s starting in %ls", BSR_NAME, BSR_VERSION, path);
    // Wine and Proton leave the memory of a crash behind as a file called "core". The game takes it for its own package Core and does not start any more until it is gone
    { const std::wstring c = g_gameDir + L"core"; char h[4] = {}; if (FILE* f = _wfopen(c.c_str(), L"rb")) { const size_t n = fread(h, 1, 4, f); fclose(f); if (n == 4 && !memcmp(h, "\x7f" "ELF", 4)) Log(MoveFileExW(c.c_str(), (g_modDir + L"core.dump").c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) ? "What a crash under Wine left behind (core) was moved to BioShockReborn\\core.dump" : "A file called core is in the way and cannot be moved"); } }
    SettingsLoad(); { extern bool g_oldFov; if (g_oldFov) { Log("The field of view is 100 now, as in the game itself; the mod came with 75 before"); SettingsSave(); } }
    if (g_cfg.dbgPassthrough) { Log("Debug pass-through: the mod is inactive"); if (g_cfg.dbgRemote) RemoteStart(); return TRUE; }
    s_active = true; g_isGame = DetectGame();
    if (!g_isGame) Log("This BioshockHD.exe is not the build the mod knows: only the parts that work with any version are on");
    auto base = (uint8_t*)GetModuleHandleW(nullptr); auto nt = (IMAGE_NT_HEADERS32*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    GameCodeHook(base + nt->OptionalHeader.AddressOfEntryPoint, (void*)&Hk_Entry, (void**)&o_Entry, "the game's start");
    if (g_cfg.dbgRemote) { RemoteStart(); if (g_cfg.dbgLog) { void HeapWatch(); HeapWatch(); void PoseWatch(); PoseWatch(); } } else for (const wchar_t* w : {L"out.txt", L"prof.txt"}) DeleteFileW((g_modDir + w).c_str());      // what the tests leave behind
    if (!g_cfg.dbgBare) { void SavesStart(); void UpdateStart(); SavesStart(); UpdateStart(); }
    return TRUE;
}
