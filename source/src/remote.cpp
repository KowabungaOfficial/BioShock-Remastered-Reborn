// Debug only ([Debug] dbgRemote=1): commands from a file, for testing. BioShockReborn\\cmd.txt is read a few times a second
// and deleted; the answers go to BioShockReborn\\out.txt. One command a line, see Run() below.
#include <windows.h>
#include <mmsystem.h>
#include <psapi.h>
#include "common.h"
#include "engine.h"
#include "gfx.h"
#include <dxgi1_4.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <sstream>
#include <algorithm>
#include <deque>
#include <mutex>
#include <math.h>
#include <deque>
#include <array>
#include <map>
static std::vector<float> g_frameTimes; static volatile bool g_frameNote = false;
static void FrameNote() { static LONGLONG last = 0; LARGE_INTEGER t, q; QueryPerformanceCounter(&t); if (g_frameNote && last) { QueryPerformanceFrequency(&q); g_frameTimes.push_back((float)((t.QuadPart - last) * 1000. / q.QuadPart)); } last = t.QuadPart; }
static std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
static bool s_noOut = false;
// Where the picture is really seen from, against where the player is and looks: what the steps, blows and shakes add
struct CamAt { double off[3], ang[2]; }; static std::vector<CamAt> s_cam; static volatile LONG s_camOn = 0;
static void CamFrame() {
    if (!s_camOn || !g_f.camOk) return; Mat i; if (!MatInv(g_f.vp, i) || i.m[3][2] == 0 || i.m[3][3] == 0) return; extern UObj* Player(); UObj* p = Player(); static const Field loc = FieldIn("Actor", "Location"), rot = FieldIn("Actor", "Rotation"), pw = FieldIn("Controller", "Pawn"); UObj* q = p ? p->At<UObj*>(pw.off) : nullptr; if (!q || s_cam.size() > 20000) return;
    double e[3], n[3], d[3]; for (int k = 0; k < 3; ++k) { e[k] = i.m[k][2] / i.m[3][2]; n[k] = i.m[k][3] / i.m[3][3]; d[k] = n[k] - e[k]; } CamAt c; for (int k = 0; k < 3; ++k) c.off[k] = e[k] - (&q->At<float>(loc.off))[k]; const double yaw = atan2(d[1], d[0]) * 57.29578, pitch = atan2(d[2], hypot(d[0], d[1])) * 57.29578; int r0 = p->At<int>(rot.off) & 65535; if (r0 > 32767) r0 -= 65536;
    double dy = yaw - (p->At<int>(rot.off + 4) & 65535) * 360. / 65536; while (dy > 180) dy -= 360; while (dy < -180) dy += 360; c.ang[0] = dy; c.ang[1] = pitch - r0 * 360. / 65536; s_cam.push_back(c); }
static void CamSay(FILE* f, const char* what) { double lo[5], hi[5]; for (int k = 0; k < 5; ++k) { lo[k] = 1e9; hi[k] = -1e9; } for (auto& c : s_cam) for (int k = 0; k < 5; ++k) { const double v = k < 3 ? c.off[k] : c.ang[k - 3]; lo[k] = std::min(lo[k], v); hi[k] = std::max(hi[k], v); } fprintf(f, "  %-28s %5zu pictures: the view moves by itself %.2f across, %.2f up and down, turns %.2f and %.2f degrees\n", what, s_cam.size(), std::max(hi[0] - lo[0], hi[1] - lo[1]), hi[2] - lo[2], hi[3] - lo[3], hi[4] - lo[4]); fflush(f); }
static struct { volatile LONG left; int n, x, y, w, h; std::vector<ID3D11Texture2D*> t; } g_film;
static volatile LONG g_shotWanted = 0; static char g_shotName[64]; static int g_crop[4]; static volatile LONG g_remoteFrames = 0;
bool SaveTexture(ID3D11Resource* res, const wchar_t* path, UINT maxW, const RECT* crop);
static int64_t PerfNow() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
bool ReadMem(uint32_t a, void* o, size_t n) { SIZE_T g = 0; return ReadProcessMemory(GetCurrentProcess(), (void*)(uintptr_t)a, o, n, &g) && g == n; }
static void Describe(DWORD a, std::string& out) {
    HMODULE m = nullptr; wchar_t path[MAX_PATH]; char b[128];
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void*)(uintptr_t)a, &mbi, sizeof(mbi)) || !(mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) return;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)a, &m) || !m || !GetModuleFileNameW(m, path, MAX_PATH)) {
        snprintf(b, sizeof(b), " %08lX", a); out += b; return; }
    const wchar_t* nm = wcsrchr(path, L'\\'); nm = nm ? nm + 1 : path;
    if (m == GetModuleHandleW(nullptr)) snprintf(b, sizeof(b), " x%08lX", a - g_delta); else snprintf(b, sizeof(b), " %ls+%lX", nm, a - (DWORD)(uintptr_t)m);
    out += b;
}
void DumpStacks(FILE* f, DWORD only, int maxWords) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te = {sizeof(te)};
    DWORD pid = GetCurrentProcessId(), self = GetCurrentThreadId();
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == self || (only && te.th32ThreadID != only)) continue;
        HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
        if (!t) continue;
        CONTEXT c = {}; c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        static DWORD stack[1024]; SIZE_T got = 0;
        if (SuspendThread(t) != (DWORD)-1) {
            if (GetThreadContext(t, &c)) for (SIZE_T want = sizeof(stack); want >= 256 && !got; want /= 2)
                if (!ReadProcessMemory(GetCurrentProcess(), (void*)(uintptr_t)c.Esp, stack, want, &got)) got = 0;
            ResumeThread(t);
        }
        CloseHandle(t);
        std::string s; Describe(c.Eip, s); s += " <-";
        for (SIZE_T i = 0; i < got / 4 && (int)i < maxWords; ++i) Describe(stack[i], s);
        if (f) fprintf(f, "thread %lu:%s\n", te.th32ThreadID, s.c_str()); else Log("thread %lu:%s", te.th32ThreadID, s.substr(0, 3000).c_str());
    }
    CloseHandle(snap);
}

// Where the main thread spends its time: its place is looked at every millisecond.
DWORD g_mainThread = 0;
static void Prof(FILE* f, int ms) {
    HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, g_mainThread); if (!t) return;
    std::map<std::string, int> at, from; int n = 0; timeBeginPeriod(1);
    for (DWORD t0 = timeGetTime(); timeGetTime() - t0 < (DWORD)ms; Sleep(1)) {
        CONTEXT c = {}; c.ContextFlags = CONTEXT_CONTROL; static DWORD st[512]; SIZE_T got = 0;
        if (SuspendThread(t) == (DWORD)-1) break;
        if (GetThreadContext(t, &c)) ReadProcessMemory(GetCurrentProcess(), (void*)(uintptr_t)c.Esp, st, sizeof st, &got);
        ResumeThread(t);
        HMODULE m = nullptr; char name[MAX_PATH] = "?", b[96]; GetModuleHandleExA(6, (LPCSTR)(uintptr_t)c.Eip, &m); if (m) GetModuleFileNameA(m, name, MAX_PATH);
        const char* sn = strrchr(name, '\\'); sn = sn ? sn + 1 : name; const bool exe = m == GetModuleHandleW(nullptr);
        if (exe) snprintf(b, sizeof b, "exe %08X", (unsigned)((c.Eip - g_delta) & ~0xffu)); else snprintf(b, sizeof b, "%s +%06X", sn, (unsigned)((c.Eip - (uintptr_t)m) & ~0xffu));
        ++at[b]; ++n;
        std::string chain; int k = 0; for (SIZE_T i = 0; i < got / 4 && k < 4; ++i) if (st[i] - g_delta > 0x10901005 && st[i] - g_delta < 0x114c5000 && *(const uint8_t*)(uintptr_t)(st[i] - 5) == 0xE8) { snprintf(b, sizeof b, " %08X", (unsigned)(st[i] - g_delta)); chain += b; ++k; }
        ++from[(exe ? "exe" : sn) + chain];
    }
    CloseHandle(t);
    for (auto* m : {&at, &from}) { std::vector<std::pair<int, std::string>> v; for (auto& e : *m) v.push_back({e.second, e.first}); std::sort(v.rbegin(), v.rend()); fprintf(f, "-- of %d\n", n); for (size_t i = 0; i < v.size() && i < 14; ++i) fprintf(f, "%4d %s\n", v[i].first, v[i].second.c_str()); }
}

// [10770ac]+1a0  ->  address
static uint32_t Eval(const char*& p) {
    uint32_t v = 0; bool first = true; int sign = 1;
    while (*p && *p != ' ' && *p != ']') {
        uint32_t t = 0;
        if (*p == '+') { sign = 1; ++p; continue; }
        if (*p == '-') { sign = -1; ++p; continue; }
        if (*p == 'x') { ++p; char* e; t = strtoul(p, &e, 16) + g_delta; p = e; }
        else if (*p == '[') { ++p; uint32_t a = Eval(p); if (*p == ']') ++p; if (!ReadMem(a, &t, 4)) t = 0; }
        else { char* e; t = strtoul(p, &e, 16); if (e == p) break; p = e; }
        v += sign * t; first = false; sign = 1;
    }
    (void)first;
    return v;
}
static void Find(FILE* f, const std::string& hex) {
    std::vector<uint8_t> pat; std::istringstream is(hex); std::string t;
    while (is >> t) pat.push_back((uint8_t)strtoul(t.c_str(), nullptr, 16));
    if (pat.size() < 3) { fprintf(f, "too short\n"); return; }
    std::vector<uint8_t> buf(1 << 20); int n = 0;
    MEMORY_BASIC_INFORMATION mbi;
    for (uintptr_t a = 0x10000; a < 0xFFFE0000u && n < 40 && VirtualQuery((void*)a, &mbi, sizeof(mbi));) {
        uintptr_t b = (uintptr_t)mbi.BaseAddress; size_t sz = mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (mbi.Protect & 0xEE))
            for (size_t o = 0; o < sz && n < 40; o += buf.size() - 64) {
                SIZE_T g = 0; size_t w = std::min(buf.size(), sz - o);
                if (!ReadProcessMemory(GetCurrentProcess(), (void*)(b + o), buf.data(), w, &g)) continue;
                for (size_t i = 0; i + pat.size() <= g && n < 40; ++i)
                    if (buf[i] == pat[0] && !memcmp(&buf[i], pat.data(), pat.size()) && &buf[0] != (uint8_t*)(b + o)) { fprintf(f, "  %08X\n", (unsigned)(b + o + i)); ++n; }
            }
        if (b + sz <= a) break;
        a = b + sz;
    }
    fprintf(f, "%d found\n", n);
}
// the commanded controller
static XINPUT_GAMEPAD s_pad; static DWORD s_padUntil = 0; static bool s_padOn = false;
static void PadCommand(const std::string& k, int ms, bool waits = true) {
    if (k == "off") { s_padOn = false; return; }
    XINPUT_GAMEPAD g = {};
    std::istringstream is(k); std::string t;
    static const struct { const char* n; WORD b; } kB[] = {{"a", 0x1000}, {"b", 0x2000}, {"x", 0x4000}, {"y", 0x8000}, {"lb", 0x100}, {"rb", 0x200}, {"start", 0x10}, {"back", 0x20},
        {"up", 1}, {"down", 2}, {"left", 4}, {"right", 8}, {"l3", 0x40}, {"r3", 0x80}};
    while (std::getline(is, t, '+')) {
        for (auto& b : kB) if (t == b.n) g.wButtons |= b.b;
        if (t == "lt") g.bLeftTrigger = 255;
        if (t == "rt") g.bRightTrigger = 255;
        if (t.size() > 3 && t[2] == '=') {
            SHORT v = (SHORT)(std::max(-1.0, std::min(1.0, atof(t.c_str() + 3))) * 32767);
            if (t[0] == 'l' && t[1] == 'x') g.sThumbLX = v; else if (t[0] == 'l') g.sThumbLY = v; else if (t[1] == 'x') g.sThumbRX = v; else g.sThumbRY = v;
        }
    }
    s_pad = g; s_padUntil = GetTickCount() + ms; s_padOn = true;
    if (waits) Sleep(ms);
}
bool RemotePad(XINPUT_GAMEPAD& g) {
    if (!s_padOn) return false;
    if ((int)(s_padUntil - GetTickCount()) > 0) g = s_pad; else memset(&g, 0, sizeof(g));
    return true;
}


static void Shot(FILE* f, int kind) { InterlockedExchange(&g_shotWanted, kind); for (int i = 0; i < 100 && g_shotWanted; ++i) Sleep(50); fprintf(f, g_shotWanted ? "no frame\n" : "saved\n"); }
static int Vk(const std::string& k) {
    static const struct { const char* n; int v; } kK[] = {{"esc", VK_ESCAPE}, {"enter", VK_RETURN}, {"space", VK_SPACE}, {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT}, {"right", VK_RIGHT}, {"tab", VK_TAB}, {"shift", VK_SHIFT}, {"ctrl", VK_CONTROL}, {"back", VK_BACK}, {"del", VK_DELETE}, {"home", VK_HOME}, {"end", VK_END}, {"pgup", VK_PRIOR}, {"pgdn", VK_NEXT}, {"tilde", VK_OEM_3}};
    for (auto& e : kK) if (k == e.n) return e.v;
    if (k.size() > 1 && k[0] == 'f' && isdigit((unsigned char)k[1])) return VK_F1 + atoi(k.c_str() + 1) - 1;
    return k.size() == 1 ? toupper((unsigned char)k[0]) : 0;
}
static void Key(int vk, bool down) { const LPARAM l = 1 | (MapVirtualKeyW(vk, 0) << 16) | ((vk >= VK_PRIOR && vk <= VK_DELETE) ? 1 << 24 : 0) | (down ? 0 : 0xC0000000); PostMessageW(g_hwnd, down ? WM_KEYDOWN : WM_KEYUP, vk, l); }
// Input made here is for the game alone: nothing is sent while another window is in front.
// A camera move that is the same every time, one step a picture: the same pictures can be taken with other settings and compared.
static struct { volatile LONG on; int k, n; double yaw, dyaw, slide; float at[3]; bool quiet; } s_pan;
void PanTick(UObj* pc) {
    if (!s_pan.on) return; const Field rot = FieldIn("Actor", "Rotation"), loc = FieldIn("Actor", "Location"), pw = FieldIn("Controller", "Pawn"); UObj* q = pc->At<UObj*>(pw.off);
    const double y = s_pan.yaw + s_pan.dyaw * s_pan.k; pc->At<int>(rot.off + 4) = (int)lround(y * 65536 / 360) & 65535; if (q && s_pan.slide != 0) { const double a = s_pan.yaw * 0.017453292519943295; q->At<float>(loc.off) = (float)(s_pan.at[0] - sin(a) * s_pan.slide * s_pan.k); q->At<float>(loc.off + 4) = (float)(s_pan.at[1] + cos(a) * s_pan.slide * s_pan.k); }
    if (++s_pan.k == 24 && !s_pan.quiet) InterlockedExchange(&g_film.left, s_pan.n); if (s_pan.k > 24 + s_pan.n + 6) InterlockedExchange(&s_pan.on, 0); }
static bool Ours() { return g_hwnd && GetForegroundWindow() == g_hwnd; }
// Escape pressed for the whole system is also the stop key of the program that runs these tests: it goes to the game's window only.
static bool s_held[256];      // what was pressed is let go again, whatever is in front by then
static void Send(int vk, bool down) { if (vk == VK_ESCAPE) { Key(vk, down); return; } if (down ? !Ours() : !s_held[vk & 255]) return; s_held[vk & 255] = down; INPUT i = {}; i.type = INPUT_KEYBOARD; i.ki.wVk = (WORD)vk; i.ki.wScan = (WORD)MapVirtualKeyW(vk, 0); i.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | ((vk >= VK_PRIOR && vk <= VK_DELETE) ? KEYEVENTF_EXTENDEDKEY : 0); SendInput(1, &i, sizeof i); }
static std::string WindowIs(HWND w) { char a[80] = "", b[80] = "", p[MAX_PATH] = "?"; GetWindowTextA(w, a, 80); GetClassNameA(w, b, 80); DWORD id = 0; GetWindowThreadProcessId(w, &id); if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id)) { DWORD n = MAX_PATH; if (!QueryFullProcessImageNameA(h, 0, p, &n)) strcpy(p, "?"); CloseHandle(h); } const char* s = strrchr(p, '\\'); RECT r = {}; GetWindowRect(w, &r); char o[500]; snprintf(o, sizeof o, "'%s' %s of %s, style %lx, more %lx, %ld,%ld to %ld,%ld", a, b, s ? s + 1 : p, GetWindowLongW(w, GWL_STYLE), GetWindowLongW(w, GWL_EXSTYLE), r.left, r.top, r.right, r.bottom); return o; }
static BOOL CALLBACK Above(HWND w, LPARAM) { if (w == g_hwnd) return FALSE; POINT p; RECT r; GetCursorPos(&p); if (IsWindowVisible(w) && GetWindowRect(w, &r) && PtInRect(&r, p)) Log("  over the game at the cursor: %s", WindowIs(w).c_str()); return TRUE; }
// A click goes to the game alone, at the place where it asks DirectInput for the mouse: whatever else lies under Windows' cursor gets none
struct Btn { DWORD what, down; }; static std::deque<Btn> s_btn; static std::mutex s_btnM; static HRESULT (WINAPI* o_DeviceData)(IDirectInputDevice8A*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
static HRESULT WINAPI Hk_DeviceData(IDirectInputDevice8A* d, DWORD cb, DIDEVICEOBJECTDATA* o, DWORD* n, DWORD fl) { if (n && *n && o && !(fl & DIGDD_PEEK) && d == *G<IDirectInputDevice8A**>(0x11bfd624)) { std::lock_guard<std::mutex> l(s_btnM); if (!s_btn.empty()) { memset(o, 0, cb); o->dwOfs = s_btn.front().what; o->dwData = s_btn.front().down; o->dwTimeStamp = GetTickCount(); s_btn.pop_front(); *n = 1; return DI_OK; } } return o_DeviceData(d, cb, o, n, fl); }
static void Button(DWORD what, DWORD down) { auto* d = *G<IDirectInputDevice8A**>(0x11bfd624); if (!d) return; if (!o_DeviceData) o_DeviceData = (decltype(o_DeviceData))VtableHook(d, 10, (void*)&Hk_DeviceData); std::lock_guard<std::mutex> l(s_btnM); s_btn.push_back({what, down}); }
static void Mouse(DWORD fl, int dx, int dy) {
    static bool held[2]; static const DWORD kD[2] = {MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN}, kU[2] = {MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP}; for (int b = 0; b < 2; ++b) { if ((fl & kD[b]) && !held[b] && Ours()) { held[b] = true; Button(12 + b, 0x80); } if ((fl & kU[b]) && held[b]) { held[b] = false; Button(12 + b, 0); } }
    if (!Ours()) return;
    if (fl & MOUSEEVENTF_MOVE) { INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = dx; i.mi.dy = dy; i.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &i, sizeof i); } }
void EngineExec(FILE* f, const std::string& line);
static std::vector<std::array<float, 3>> Spots();
static void Tour(FILE*, int, int, const std::string&, int);
static std::vector<std::string> s_best;      // the places the last "seek" found, the best first
static void Run(FILE* f, const std::string& line) {
    std::istringstream is(line); std::string c; is >> c; if (c.empty()) return;
    fprintf(f, "> %s\n", line.c_str());
    if (c == "quit") { fclose(f); Log("Debug remote: quit"); TerminateProcess(GetCurrentProcess(), 0); }
    else if (c == "update") {   // a new build from BioShockReborn\\new.dll, then the game starts again
        std::wstring nw = g_modDir + L"new.dll", cur = g_gameDir + L"d3d11.dll", old = g_modDir + L"old.dll"; DeleteFileW(old.c_str());
        std::string nx; is >> nx; fflush(f); if (!nx.empty()) { CopyFileW((g_modDir + L"out.txt").c_str(), (g_modDir + L"was_" + Wide(nx)).c_str(), FALSE); CopyFileW((g_modDir + L"BioShockReborn.log").c_str(), (g_modDir + L"was_" + Wide(nx) + L".log").c_str(), FALSE); MoveFileExW((g_modDir + Wide(nx)).c_str(), (g_modDir + L"cmd.txt").c_str(), MOVEFILE_REPLACE_EXISTING); }
        bool ok = GetFileAttributesW(nw.c_str()) != INVALID_FILE_ATTRIBUTES && MoveFileW(cur.c_str(), old.c_str());
        if (ok && !MoveFileW(nw.c_str(), cur.c_str())) { MoveFileW(old.c_str(), cur.c_str()); ok = false; }
        fprintf(f, ok ? "updated\n" : "update failed %lu\n", GetLastError()); if (ok) { fflush(f); RestartGame(); }
    }
    else if (c == "restart") {      // restart [file]: the game starts again and runs that file; the answers and the log so far are kept as was_<file>
        extern void SettingsSave(); SettingsSave(); std::string nx; is >> nx; fprintf(f, "restart\n"); fflush(f); if (!nx.empty()) { CopyFileW((g_modDir + L"out.txt").c_str(), (g_modDir + L"was_" + Wide(nx)).c_str(), FALSE); CopyFileW((g_modDir + L"BioShockReborn.log").c_str(), (g_modDir + L"was_" + Wide(nx) + L".log").c_str(), FALSE); MoveFileExW((g_modDir + Wide(nx)).c_str(), (g_modDir + L"cmd.txt").c_str(), MOVEFILE_REPLACE_EXISTING); } RestartGame(); }
    else if (c == "wait") { int ms = 0; is >> ms; Sleep(ms); }
    else if (c == "shot") { std::string n; is >> n; snprintf(g_shotName, sizeof g_shotName, "%s", n.c_str()); Shot(f, 1); }
    else if (c == "small") { std::string n; is >> n; snprintf(g_shotName, sizeof g_shotName, "%s", n.c_str()); Shot(f, 3); }
    else if (c == "crop") { std::string n; is >> n >> g_crop[0] >> g_crop[1] >> g_crop[2] >> g_crop[3]; snprintf(g_shotName, sizeof g_shotName, "%s", n.c_str()); Shot(f, 2); }
    else if (c == "cap") CaptureCommand(f, line);
    else if (c == "film") {      // film <name> <x> <y> <w> <h> <pictures>: that part of so many pictures one after the other, 24 bit raw, to film_<name>.raw
        std::string n; int k = 8; is >> n >> g_film.x >> g_film.y >> g_film.w >> g_film.h >> k; g_film.n = k; g_film.t.clear(); InterlockedExchange(&g_film.left, k); for (int i = 0; i < 200 && g_film.left > 0; ++i) Sleep(20); Sleep(60); InterlockedExchange(&g_film.left, -1); for (int i = 0; i < 300 && g_film.left == -1; ++i) Sleep(20);
        fprintf(f, "%zu pictures\n", g_film.t.size()); MoveFileExW((g_modDir + L"film.raw").c_str(), (g_modDir + L"film_" + Wide(n) + L".raw").c_str(), MOVEFILE_REPLACE_EXISTING); g_film.t.clear(); }
    else if (c == "set") { std::string k, v; is >> k >> v; fprintf(f, SettingsSet(k.c_str(), v.c_str()) ? "ok\n" : "unknown key\n"); }
    else if (c == "get") { std::string k; is >> k; fprintf(f, "%s\n", SettingsGet(k.c_str()).c_str()); }
    else if (c == "front") { ShowWindow(g_hwnd, SW_RESTORE); SetForegroundWindow(g_hwnd); fprintf(f, "%s\n", GetForegroundWindow() == g_hwnd ? "in front" : "not in front"); }
    else if (c == "away" || c == "mini") {      // away|mini <ms>: another window comes to the front, or this one is minimized; then the game comes back
        int ms = 1500; is >> ms; if (!Ours()) { fprintf(f, "the game is not in front\n"); return; } if (c == "mini") ShowWindow(g_hwnd, SW_MINIMIZE); else SetForegroundWindow(GetShellWindow()); Sleep(ms); const bool gone = !Ours(); if (IsIconic(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE); SetForegroundWindow(g_hwnd); for (int i = 0; i < 40 && !Ours(); ++i) { Sleep(50); if (i == 10) { keybd_event(VK_F24, 0, 0, 0); keybd_event(VK_F24, 0, KEYEVENTF_KEYUP, 0); SetForegroundWindow(g_hwnd); } } fprintf(f, "%s, %s\n", gone ? "it was gone" : "it stayed in front", Ours() ? "back in front" : "not back in front"); Sleep(700); }
    else if (c == "cover") {      // cover <ms>: another window over the whole screen, in front of the game
        int ms = 5000; is >> ms; const HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, GetModuleHandleW(nullptr), nullptr); SetForegroundWindow(w); const LONG f0 = g_remoteFrames; const DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < (DWORD)ms) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); }
        extern int g_unseen, g_handed; fprintf(f, "%s, %.0f pictures a second, %d drawn unseen so far, %d times handed over\n", Ours() ? "still in front" : "covered", (g_remoteFrames - f0) * 1000. / ms, g_unseen, g_handed); Run(f, "mem"); DestroyWindow(w); SetForegroundWindow(g_hwnd); Sleep(500); }
    else if (c == "key") { std::string k; int ms = 60; is >> k >> ms; if (int v = Vk(k)) { Send(v, true); Sleep(ms); Send(v, false); Sleep(40); } }
    else if (c == "pkey") { std::string k; int ms = 60; is >> k >> ms; if (int v = Vk(k)) { Key(v, true); Sleep(ms); Key(v, false); Sleep(40); } }
    else if (c == "keydown" || c == "keyup") { std::string k; is >> k; if (int v = Vk(k)) Send(v, c == "keydown"); }
    else if (c == "click" || c == "point") { if (!Ours()) { fprintf(f, "the game is not in front\n"); return; } int x = 0, y = 0; is >> x >> y; bool FilmCursor(int*, float*); for (int i = 0; i < 600; ++i) { int v[2]; float k[2]; if (!FilmCursor(v, k)) break; const int dx = x - v[0], dy = y - v[1]; if (abs(dx) < 3 && abs(dy) < 3) break; auto st = [](int d) { return abs(d) > 60 ? d / 4 : d > 0 ? 1 : d < 0 ? -1 : 0; }; Mouse(MOUSEEVENTF_MOVE, st(dx), st(dy)); Sleep(abs(dx) > 60 || abs(dy) > 60 ? 16 : 3); } Sleep(120); if (c == "click") { Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); Sleep(60); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); } Sleep(60); }
    else if (c == "mouse") { int x = 0, y = 0, n = 1; is >> x >> y >> n; for (int i = 0; i < n; ++i) { Mouse(MOUSEEVENTF_MOVE, x, y); Sleep(8); } }
    else if (c == "btn") { std::string b; int ms = 60; is >> b >> ms; const DWORD d = b == "r" ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN; Mouse(d, 0, 0); Sleep(ms); Mouse(d << 1, 0, 0); Sleep(40); }
    else if (c == "pad") { std::string k; int ms = 100; is >> k >> ms; PadCommand(k, ms); }
    else if (c == "hold") { std::string k; int ms = 100; is >> k >> ms; PadCommand(k, ms, false); }
    else if (c == "stack") DumpStacks(f, 0, 400);
    else if (c == "prof") { int ms = 2000; is >> ms; Prof(f, ms); }
    else if (c == "frames") {    // frames <ms>: how long the frames take
        int ms = 3000; is >> ms; g_frameTimes.clear(); g_frameTimes.reserve(100000); g_frameNote = true; Sleep(ms); g_frameNote = false; Sleep(30); std::vector<float> v = g_frameTimes; if (v.size() < 3) { fprintf(f, "no frames\n"); return; }
        double s = 0; for (float x : v) s += x; std::vector<float> o = v; std::sort(o.begin(), o.end()); double dev = 0; for (size_t i = 1; i < v.size(); ++i) dev += fabs(v[i] - v[i - 1]);
        fprintf(f, "%zu frames, %.1f fps, median %.2f ms, 99%% %.2f, 99.9%% %.2f, longest %.2f, from one to the next %.3f\n", v.size(), 1000. * v.size() / s, o[o.size() / 2], o[(size_t)(o.size() * .99)], o[(size_t)(o.size() * .999)], o.back(), dev / v.size());
    }
    else if (c == "watch") {      // watch 1 ... watch 0: the frames in between: how many took how long
        int on = 0; is >> on; if (on) { g_frameTimes.clear(); g_frameTimes.reserve(400000); g_frameNote = true; } else { g_frameNote = false; Sleep(30); std::vector<float> o = g_frameTimes; if (o.size() < 3) return; double s = 0; int over[5] = {}; const float kO[5] = {8.f, 16.7f, 25, 50, 100}; for (float x : o) { s += x; for (int i = 0; i < 5; ++i) over[i] += x > kO[i]; } std::sort(o.begin(), o.end());
            fprintf(f, "%zu frames in %.1f s, median %.2f ms, 99%% %.2f, 99.9%% %.2f, longest %.1f; over 8 ms: %d, 16.7: %d, 25: %d, 50: %d, 100: %d\n", o.size(), s / 1000, o[o.size() / 2], o[(size_t)(o.size() * .99)], o[(size_t)(o.size() * .999)], o.back(), over[0], over[1], over[2], over[3], over[4]); } }
    else if (c == "vigil") { void VigilRun(FILE*, int, double, std::vector<std::string>); int n = 2; double t = 6; is >> n >> t; std::vector<std::string> l; std::string x; while (is >> x) l.push_back(x); VigilRun(f, n, t, l); }
    else if (c == "padtest") { void PadTest(FILE*); PadTest(f); }
    else if (c == "locks") { extern int g_lockSeen[3][3]; extern DWORD g_lockThread[3]; static const char* k[3] = {"loads", "the mod's passes", "Present"}; for (int i = 0; i < 3; ++i) fprintf(f, "%s: thread %lu; the lock free %d, another thread's %d, its own %d times\n", k[i], g_lockThread[i], g_lockSeen[i][0], g_lockSeen[i][1], g_lockSeen[i][2]); memset(g_lockSeen, 0, sizeof g_lockSeen); }
    else if (c == "whoclick") {      // a real click where Windows' cursor is, and who is in front then
        if (!Ours()) { fprintf(f, "the game is not in front\n"); return; } EnumWindows(&Above, 0); INPUT q[2] = {}; q[0].type = q[1].type = INPUT_MOUSE; q[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; q[1].mi.dwFlags = MOUSEEVENTF_LEFTUP; SendInput(1, &q[0], sizeof q[0]); Sleep(70); SendInput(1, &q[1], sizeof q[0]); for (int i = 0; i < 5; ++i) { const HWND w = GetForegroundWindow(); Log("in front after the click: %s", WindowIs(w).c_str()); Sleep(60); } fprintf(f, "%s\n", Ours() ? "still in front" : "NOT in front any more"); }
    else if (c == "where") { bool FilmCursor(int*, float*); int v[2] = {}; float k[2] = {}; POINT p; GetCursorPos(&p); RECT q; GetClipCursor(&q); const bool ok = FilmCursor(v, k); fprintf(f, "%s: %d %d scale %g %g; Windows' cursor %ld %ld, kept in %ld,%ld to %ld,%ld\n", ok ? "the film's cursor" : "no film", v[0], v[1], k[0], k[1], p.x, p.y, q.left, q.top, q.right, q.bottom); void MovieList(FILE*); MovieList(f); }
    else if (c == "gpu") { int ms = 2000; is >> ms; void GpuReport(FILE*, int); GpuReport(f, ms); }
    else if (c == "menutest") {      // menutest key|pad|mouse: every page and every line of it, with real key presses, buttons or mouse clicks: is it chosen, does it change, does it go back?
        std::string how; is >> how; bool MenuProbe(int, std::string&, int&, int&, int&, int&, std::string&, std::string&, float*, float*); std::string page, key, val; int sel = 0, top = 0, n = 0, kind = 0; float lo = 0, hi = 0; int good = 0, bad = 0; const bool m = how == "mouse", pd = how == "pad"; auto Fr = [&](int n) { const LONG a = g_remoteFrames; for (int k = 0; k < 400 && g_remoteFrames - a < n; ++k) Sleep(5); }; auto P = [&](int i = -1) { return MenuProbe(i, page, sel, top, n, kind, key, val, &lo, &hi); };
        RECT r; GetClientRect(g_hwnd, &r); const float s = std::min(r.right / 1280.f, r.bottom / 720.f), ox = (r.right - 1280 * s) / 2, oy = (r.bottom - 720 * s) / 2; bool FilmCursor(int*, float*); auto At = [&](float x, float y, bool click) {      // the game's own cursor only follows the way the mouse goes: it is led there
            const int tx = (int)(ox + x * s), ty = (int)(oy + y * s); for (int i = 0; i < 400; ++i) { int v[2]; float k[2]; if (!FilmCursor(v, k)) break; const int dx = tx - v[0], dy = ty - v[1]; if (abs(dx) < 3 && abs(dy) < 3) break; auto st = [](int d) { return abs(d) > 60 ? d / 4 : d > 0 ? 1 : d < 0 ? -1 : 0; }; Mouse(MOUSEEVENTF_MOVE, st(dx), st(dy)); Sleep(abs(dx) > 60 || abs(dy) > 60 ? 16 : 3); } Sleep(120); if (click) { Fr(3); Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); Sleep(60); Fr(3); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); Sleep(200); Fr(6); if (page == "image" || page == "light") { Sleep(700); Fr(6); } } };
        auto Do = [&](const char* k) { Fr(3); if (pd) { PadCommand(!strcmp(k, "enter") ? "a" : !strcmp(k, "esc") ? "b" : k, 80); Sleep(160); } else { const int v = Vk(k); Send(v, true); Sleep(60); Fr(3); Send(v, false); Sleep(160); } Fr(6); if (page == "image" || page == "light") { Sleep(strcmp(k, "up") && strcmp(k, "down") ? 700 : 0); Fr(6); } }; auto Say = [&](bool ok, const char* what) { ++(ok ? good : bad); if (!ok) { fprintf(f, "  %s / %s: %s (line %d of %d, value %s)\n", page.c_str(), key.c_str(), what, sel, n, val.c_str()); fflush(f); } };
        if (!Ours()) { fprintf(f, "the game is not in front\n"); return; } if (!P() || page != "main") { fprintf(f, "the list of pages is not open\n"); return; } const int pages = n; FILE* nul = fopen("NUL", "w"); static Settings keep; keep = g_cfg; if (pd) { PadCommand("lb", 80); Sleep(600); }
        for (int k = 0; k < pages; ++k) {
            if (m) At(640, 168 + 41.f * k, false); P(); if (!m && !k) for (int t = 0; t < 20 && sel != 0; ++t) { Do("down"); P(); } Say(sel == k, m ? "the mouse does not choose the page" : "the page is not chosen"); P(k); const std::string want = key; if (m) At(640, 168 + 41.f * k, true); else Do("enter"); Sleep(250); P(); Say(page == want, "the page does not open"); if (page != want) break; const int lines = n;
            for (int i = 0; i < lines; ++i) {
                P(i); if (m) { for (int t = 0; t < 40 && (i < top || i >= top + 13); ++t) { At(986, i < top ? 134 : 522, true); P(i); } At(433, 128 + 33.f * (i - top), false); P(i); } Say(sel == i, "the line is not chosen"); if (!m) for (int t = 0; t < 40 && sel != i; ++t) { Do(sel < i ? "down" : "up"); P(i); } if (sel != i && !m) break; const std::string v0 = val; const int row = i - top; const std::string ky = key; const int kd = kind;
                if (kd <= 2 && !(pd && ky == "pad")) { const bool atEnd = kd == 2 && atof(v0.c_str()) >= hi - 1e-4; const char *a = atEnd ? "left" : "right", *b = atEnd ? "right" : "left"; const float xa = atEnd ? 771 : 956, xb = atEnd ? 956 : 771, y = 133 + 33.f * row;
                    if (m) At(xa, y, true); else Do(a); P(i); Say(val != v0, "does not change"); if (m) At(xb, y, true); else Do(b); P(i); Say(fabs(atof(val.c_str()) - atof(v0.c_str())) < 1e-3, "does not go back");
                    if (kd == 0) { for (int t = 0; t < 2; ++t) { const std::string was = val; if (sel != i) break; if (m) At(433, 128 + 33.f * row, true); else Do(pd && ky == "padSwapAB" && t ? "esc" : "enter"); P(i); Say(val != was, m ? "a click on the line does not switch it" : "enter does not switch it"); } }
                    if (kd == 2 && m) { At(533 + 277 + 53, 131 + 33.f * row, true); P(i); Say(fabs(atof(val.c_str()) - (lo + hi) / 2) < (hi - lo) * .06, "a click in the middle of the slider"); SettingsSet(ky.c_str(), v0.c_str()); } }
                if (!m) { Do("down"); } }
            P(); if (!m) Say(sel == 0, "down on the last line does not go to the first"); if (m) At(379, 668, true); else Do("esc"); Sleep(250); P(); Say(page == "main" && sel == k, "back does not lead to the list"); if (page != "main") break; if (!m) Do("down"); }
        void EngineCall(void (*)()); g_cfg = keep; EngineCall([] { extern void SettingsSave(); void SettingsChanged(); SettingsChanged(); SettingsSave(); }); fclose(nul); fprintf(f, "%s: %d checks passed, %d failed\n", how.c_str(), good, bad); }
    else if (c == "peek") {      // peek x<address in the disassembly>|<address> [n]
        std::string a; int n = 8; is >> a >> n; const char* p = a.c_str(); uint32_t at = Eval(p);
        for (int i = 0; i < n && i < 4096; ++i) { uint32_t v; if (!ReadMem(at + i * 4, &v, 4)) { fprintf(f, " unreadable\n"); break; } float fl; memcpy(&fl, &v, 4); if (i % 4 == 0) fprintf(f, "%s%08X +%03X:", i ? "\n" : "", at + i * 4, i * 4); fprintf(f, " %08X(%.5g)", v, fl); }
        fprintf(f, "\n");
    }
    else if (c == "poke") { std::string a, v; is >> a >> v; const char* p = a.c_str(); uint32_t at = Eval(p), x = v.find('.') != std::string::npos ? 0 : strtoul(v.c_str(), nullptr, 16); if (v.find('.') != std::string::npos) { float q = (float)atof(v.c_str()); memcpy(&x, &q, 4); } fprintf(f, WriteMem((void*)(uintptr_t)at, &x, 4) ? "ok %08X\n" : "failed %08X\n", at); }
    else if (c == "find") { std::string r; std::getline(is, r); Find(f, r); }
    else if (c == "ready" || c == "level") {     // level <map>: loads it and waits until it runs; ready: waits until the game runs
        extern volatile DWORD g_lastTurn, g_turnsSince; if (c == "level") { std::string m; is >> m; for (int i = 0; i < 1200 && !(g_turnsSince > 100 && GetTickCount() - g_lastTurn < 200); ++i) Sleep(50); EngineExec(f, "LeftMainMenu"); EngineExec(f, "open " + m); Sleep(1500); }
        const DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < 150000 && !(g_turnsSince > 200 && GetTickCount() - g_lastTurn < 200)) Sleep(50); fprintf(f, "%s after %lu ms\n", g_turnsSince > 200 ? "runs" : "does not run", GetTickCount() - t0); }
    else if (c == "taa") { extern int g_motionStat[4]; fprintf(f, "objects %d, moving %d (skinned %d), new %d\n", g_motionStat[0], g_motionStat[1], g_motionStat[3], g_motionStat[2]); }
    else if (c == "objs") { void ObjList(FILE*, const std::string&, const std::string&, int); std::string w, k; int m = 40; is >> w >> k >> m; if (k == "-") k.clear(); ObjList(f, w, k, m); }
    else if (c == "obj") { void ObjShow(FILE*, const std::string&, const std::string&, const std::string&, int); std::string w, k, v; is >> w >> k >> v; ObjShow(f, w, k, v, 40); }
    else if (c == "tp") {      // tp x y z [yaw pitch, in degrees] [1: fly]
        void EngineExec(FILE*, const std::string&); void ObjShow(FILE*, const std::string&, const std::string&, const std::string&, int); float x = 0, y = 0, z = 0, yaw = 0, pi = 0; int fly = 0; is >> x >> y >> z >> yaw >> pi >> fly; char b[120]; FILE* n = fopen("NUL", "w"); EngineExec(n, "Ghost"); snprintf(b, sizeof b, "GotoLocation %.1f,%.1f,%.1f", x, y, z); EngineExec(n, b); if (!fly) EngineExec(n, "Walk"); snprintf(b, sizeof b, "%d,%d,0", (int)(pi * 65536 / 360) & 65535, (int)(yaw * 65536 / 360) & 65535); ObjShow(n, "ShockPlayerController", "Rotation", b, 1); fclose(n); fprintf(f, "there\n"); }
    else if (c == "pawns") {   // everybody in the level that is really there
        int n = 0; UObj** o = Objects(&n); const Field loc = FieldIn("Actor", "Location"), rot = FieldIn("Actor", "Rotation"), h = FieldIn("Pawn", "Health"); for (int i = 0; i < n; ++i) if (o[i] && IsA(o[i], "Pawn")) { float* l = &o[i]->At<float>(loc.off); fprintf(f, "%s %s %.0f %.0f %.0f yaw %.0f health %g\n", ObjName(ObjClass(o[i])).c_str(), ObjName(o[i]).c_str(), l[0], l[1], l[2], (o[i]->At<int>(rot.off + 4) & 65535) * 360. / 65536, h.ok() ? o[i]->At<float>(h.off) : 0.f); } }
    else if (c == "movies") { void MovieList(FILE*); MovieList(f); }
    else if (c == "tpmode") {}
    else if (c == "mem") { uint64_t fr = 0, big = 0, pv = 0, mp = 0, im = 0, rs = 0; std::map<size_t, int> sz; MEMORY_BASIC_INFORMATION m; for (uint8_t* a = nullptr; VirtualQuery(a, &m, sizeof m); a = (uint8_t*)m.BaseAddress + m.RegionSize) { if (m.State == MEM_FREE) { fr += m.RegionSize; big = std::max<uint64_t>(big, m.RegionSize); } else if (m.State == MEM_RESERVE) rs += m.RegionSize; else if (m.Type == MEM_PRIVATE) { pv += m.RegionSize; if (m.RegionSize >= 1 << 20) ++sz[m.RegionSize >> 20]; } else if (m.Type == MEM_MAPPED) mp += m.RegionSize; else im += m.RegionSize; if ((uintptr_t)m.BaseAddress + m.RegionSize < (uintptr_t)m.BaseAddress) break; }
        fprintf(f, "memory: free %llu MB (largest piece %llu), private %llu, mapped %llu, images %llu, reserved %llu; pieces of MB:", fr >> 20, big >> 20, pv >> 20, mp >> 20, im >> 20, rs >> 20); int k = 0; for (auto i = sz.rbegin(); i != sz.rend() && k < 14; ++i, ++k) fprintf(f, " %zux%d", i->first, i->second); fprintf(f, "\n"); void MemoryNote(FILE*); MemoryNote(f); { extern void PicturesNote(FILE*); PicturesNote(f); IDXGIDevice* dd = nullptr; IDXGIAdapter* ad = nullptr; IDXGIAdapter3* a3 = nullptr; DXGI_QUERY_VIDEO_MEMORY_INFO vi = {}, vn = {}; if (SUCCEEDED(g_dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dd)) && SUCCEEDED(dd->GetAdapter(&ad)) && SUCCEEDED(ad->QueryInterface(__uuidof(IDXGIAdapter3), (void**)&a3))) { a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi); a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &vn); fprintf(f, "video memory: %llu MB, shared %llu MB\n", vi.CurrentUsage >> 20, vn.CurrentUsage >> 20); } if (a3) a3->Release(); if (ad) ad->Release(); if (dd) dd->Release(); } void HeapReport(FILE*); std::string w; if (is >> w) HeapReport(f); }
    else if (c == "phys") {     // phys <rates>...: does the game behave the same at these frame rates? time, height of a jump, length of a walk
        extern UObj* Player(); UObj* LevelInfoNow(); int r, was = g_cfg.fpsLimit; const Field loc = FieldIn("Actor", "Location"), pw = FieldIn("Controller", "Pawn"), ts = FieldIn("LevelInfo", "TimeSeconds"); LARGE_INTEGER fq, a, b; QueryPerformanceFrequency(&fq);
        while (is >> r) { SettingsSet("fpsLimit", std::to_string(r).c_str()); Sleep(700); UObj* p = Player(); UObj* q = p ? p->At<UObj*>(pw.off) : nullptr; UObj* li = LevelInfoNow(); if (!q || !li || !ts.ok()) { fprintf(f, "nobody to test with\n"); break; }
            const float t0 = li->At<float>(ts.off); const LONG f0 = g_remoteFrames; QueryPerformanceCounter(&a); Sleep(1500); const float t1 = li->At<float>(ts.off); const LONG f1 = g_remoteFrames; QueryPerformanceCounter(&b); const double real = double(b.QuadPart - a.QuadPart) / fq.QuadPart;
            fprintf(f, "%d: %.1f fps, the game's clock runs %.3f times as fast as a real one;", r, (f1 - f0) / real, (t1 - t0) / real);
            for (int k = 0; k < 2; ++k) { const float z0 = q->At<float>(loc.off + 8); float top = z0; Send(VK_SPACE, true); QueryPerformanceCounter(&a); double land = 0, at = 0; bool up = false; for (;;) { QueryPerformanceCounter(&b); const double t = double(b.QuadPart - a.QuadPart) / fq.QuadPart; if (t > .1 && t < .2) Send(VK_SPACE, false); const float z = q->At<float>(loc.off + 8); if (z > top) { top = z; at = t; } if (z > z0 + 5) up = true; if (up && z <= z0 + .5f && !land) land = t; if (t > 1.6) break; Sleep(1); }
                fprintf(f, " jump %.1f high (top after %.3f s, down after %.3f s);", top - z0, at, land); }
            float x0 = q->At<float>(loc.off), y0 = q->At<float>(loc.off + 4); Send('S', true); Sleep(700); Send('S', false); Sleep(300); float x1 = q->At<float>(loc.off), y1 = q->At<float>(loc.off + 4); const float back = hypotf(x1 - x0, y1 - y0); Send('W', true); Sleep(700); Send('W', false); Sleep(300); fprintf(f, " walked %.0f back, %.0f forward\n", back, hypotf(q->At<float>(loc.off) - x1, q->At<float>(loc.off + 4) - y1)); fflush(f); }
        SettingsSet("fpsLimit", std::to_string(was).c_str()); }
    else if (c == "poses") { void PoseReport(FILE*, int); int ms = 300; is >> ms; PoseReport(f, ms); }
    else if (c == "seek") {     // seek <counter> <setting> [how many]: goes through the level until something of that kind is in view and takes pictures with the setting on, off and on again
        extern int g_seen[20], g_seenEm[3]; std::string w, k; int m = 2, found = 0; std::string pre; is >> w >> k >> m >> pre; if (pre.empty()) pre = k; static const char* kN[15] = {"sea_fog", "fog", "beams", "sea_rays", "cones", "meter", "curve", "distort", "soft", "dof", "double", "grey", "radial", "shadows", "mirrors"};
        int id = -1; for (int i = 0; i < 15; ++i) if (w == kN[i]) id = i; if (w == "air") id = 101; if (w == "SCREEN") id = 102; auto v = Spots(); const std::string on = SettingsGet(k.c_str()); FILE* nul = fopen("NUL", "w");
        auto go = [&](size_t i) { auto& q = v[i]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (int)(i * 137) % 360); Run(nul, b); };
        std::vector<std::pair<int, size_t>> best; for (size_t i = 0; i < v.size() && id >= 0; i += std::max<size_t>(1, v.size() / 90)) { go(i); Sleep(150); memset(g_seen, 0, sizeof g_seen); memset(g_seenEm, 0, sizeof g_seenEm); const LONG f0 = g_remoteFrames; Sleep(100); const int fr = std::max<LONG>(1, g_remoteFrames - f0), n = (id > 100 ? g_seenEm[id - 100] : g_seen[id]) / fr; if (n > 0) best.push_back({n, i}); }
        std::sort(best.rbegin(), best.rend()); s_best.clear(); for (auto& e : best) { auto& q = v[e.second]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (int)(e.second * 137) % 360); s_best.push_back(b); }
        for (auto& e : best) { if (found >= m) break; go(e.second); fprintf(f, "%s %d a frame at spot %zu\n", w.c_str(), e.first, e.second); Sleep(k == "fog" || k == "indoorFog" ? 9000 : 1500); Run(nul, "freeze 1"); Sleep(2200);
            for (int j = 0; j < 3; ++j) { SettingsSet(k.c_str(), j == 1 ? (on == "0" ? "1" : "0") : on.c_str()); extern void SettingsChanged(); Run(nul, "changed"); Sleep(k == "exposure" ? 2500 : 300); snprintf(g_shotName, sizeof g_shotName, "%s%d%c", pre.c_str(), found, "abc"[j]); Shot(nul, 3); } Run(nul, "freeze 0"); ++found; }
        fclose(nul); fprintf(f, "%d found among %zu spots\n", found, v.size()); }
    else if (c == "seen") {      // what is drawn right now, by kind, for a time of ms
        extern int g_seen[20], g_seenEm[3]; int ms = 300; is >> ms; static const char* kN[15] = {"sea_fog", "fog", "beams", "sea_rays", "cones", "meter", "curve", "distort", "soft", "dof", "double", "grey", "radial", "shadows", "mirrors"}; memset(g_seen, 0, sizeof g_seen); memset(g_seenEm, 0, sizeof g_seenEm); const LONG f0 = g_remoteFrames; Sleep(ms); fprintf(f, "%ld pictures:", g_remoteFrames - f0); for (int k = 0; k < 15; ++k) if (g_seen[k]) fprintf(f, " %s %d", kN[k], g_seen[k]); if (g_seenEm[1]) fprintf(f, " air %d", g_seenEm[1]); if (g_seenEm[2]) fprintf(f, " SCREEN %d", g_seenEm[2]); fprintf(f, "\n"); }
    else if (c == "tone") { UObj* LevelInfoNow(); void ObjShow(FILE*, const std::string&, const std::string&, const std::string&, int); UObj* l = LevelInfoNow(); if (!l) { fprintf(f, "no level\n"); return; } char b[16]; for (const char* n : {"ToneMapSettings", "CurrentToneMapSettings"}) { const Field k = FieldIn("LevelInfo", n); UObj* o = k.ok() ? l->At<UObj*>(k.off) : nullptr; snprintf(b, sizeof b, "%08x", (unsigned)(uintptr_t)o); fprintf(f, "%s: %s %s\n", n, b, o ? ObjName(o).c_str() : "none"); if (o) { uint32_t d = o->At<uint32_t>(0x54c); snprintf(b, sizeof b, "%08x", n[0] == (char)67 ? (unsigned)(uintptr_t)o : d); ObjShow(f, b, "~Tone", "", 1); ObjShow(f, b, "bEnableAutoexposure", "", 1); } } }
    else if (c == "loot") { void LootList(FILE*, const std::string&); std::string w; is >> w; LootList(f, w); }
    else if (c == "spot") { size_t i = 0; is >> i; auto v = Spots(); if (i < v.size()) { auto& q = v[i]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (int)(i * 137) % 360); Run(f, b); } }
    else if (c == "pan") {     // pan <name> <pictures> <degrees a picture> <units to the side a picture> <x> <y> <w> <h>
        extern UObj* Player(); std::string n; int k = 8; double dy = 0, sl = 0; is >> n >> k >> dy >> sl >> g_film.x >> g_film.y >> g_film.w >> g_film.h; UObj* p = Player(); const Field rot = FieldIn("Actor", "Rotation"), loc = FieldIn("Actor", "Location"), pw = FieldIn("Controller", "Pawn"); UObj* q = p ? p->At<UObj*>(pw.off) : nullptr; if (!q) { fprintf(f, "nobody\n"); return; }
        const int r0 = p->At<int>(rot.off + 4); s_pan.yaw = (r0 & 65535) * 360. / 65536; s_pan.dyaw = dy; s_pan.slide = sl; memcpy(s_pan.at, &q->At<float>(loc.off), 12); s_pan.k = 0; s_pan.n = k; s_pan.quiet = false; g_film.n = k; g_film.t.clear(); InterlockedExchange(&s_pan.on, 1);
        for (int i = 0; i < 500 && (s_pan.on || g_film.left > 0); ++i) Sleep(20); InterlockedExchange(&s_pan.on, 0); Sleep(60); InterlockedExchange(&g_film.left, -1); for (int i = 0; i < 300 && g_film.left == -1; ++i) Sleep(20);
        fprintf(f, "%zu pictures\n", g_film.t.size()); MoveFileExW((g_modDir + L"film.raw").c_str(), (g_modDir + L"film_" + Wide(n) + L".raw").c_str(), MOVEFILE_REPLACE_EXISTING); g_film.t.clear(); p->At<int>(rot.off + 4) = r0; memcpy(&q->At<float>(loc.off), s_pan.at, 12); Sleep(200); }
    else if (c == "census") {     // census <spots>: how often each kind of effect is seen in the level, and where most
        extern int g_seen[20], g_seenEm[3]; static const char* kN[15] = {"sea_fog", "fog", "beams", "sea_rays", "cones", "meter", "curve", "distort", "soft", "dof", "double", "grey", "radial", "shadows", "mirrors"}; int n = 60; is >> n; auto v = Spots(); FILE* nul = fopen("NUL", "w"); int in[18] = {}, most[18] = {}; size_t where[18] = {};
        for (size_t i = 0; i < v.size(); i += std::max<size_t>(1, v.size() / n)) { auto& q = v[i]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (int)(i * 137) % 360); Run(nul, b); Sleep(140); memset(g_seen, 0, sizeof g_seen); memset(g_seenEm, 0, sizeof g_seenEm); const LONG f0 = g_remoteFrames; Sleep(80); const int fr = std::max<LONG>(1, g_remoteFrames - f0);
            for (int k = 0; k < 17; ++k) { const int x = (k < 15 ? g_seen[k] : g_seenEm[k - 14]) / fr; if (x > 0) { ++in[k]; if (x > most[k]) { most[k] = x; where[k] = i; } } } }
        fclose(nul); for (int k = 0; k < 17; ++k) if (in[k]) fprintf(f, "  %s: %d places, most %d at spot %zu\n", k < 15 ? kN[k] : k == 15 ? "air" : "SCREEN", in[k], most[k], where[k]); }
    else if (c == "clean") {     // the pictures and films of the tests go; clean all: everything the tests left in the mod's folder, and the saves they made
        std::string all; is >> all; int n = 0; auto Gone = [&](const std::wstring& dir, std::initializer_list<const wchar_t*> pats) { for (const wchar_t* w : pats) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((dir + w).c_str(), &d); if (h == INVALID_HANDLE_VALUE) continue; do { if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && _wcsicmp(d.cFileName, L"README.txt") && _wcsicmp(d.cFileName, L"gamecontrollerdb.txt") && _wcsicmp(d.cFileName, L"out.txt") && DeleteFileW((dir + d.cFileName).c_str())) ++n; } while (FindNextFileW(h, &d)); FindClose(h); } };
        Gone(g_modDir, {L"cap_*.bmp", L"film_*.raw", L"film.raw", L"frame.txt", L"prof.txt", L"old.dll"}); fprintf(f, "%d files removed\n", n);
        if (all == "all") { Gone(g_modDir, {L"was_*", L"bundle_*.bin", L"upd*.zip", L"new.dll", L"vulkan.gone", L"vulkan-start.tmp", L"*.txt", L"cache\\*.cso"}); Gone(g_modDir + L"cache\\", {L"*.cso"}); DeleteFileW((g_gameDir + L"vulkan-1.dll").c_str());
            wchar_t p[MAX_PATH] = L""; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p); const std::wstring sv = std::wstring(p) + L"\\BioshockHD\\Bioshock\\"; const std::wstring keep = sv + L"Saves made by the tests\\"; CreateDirectoryW(keep.c_str(), nullptr); for (const wchar_t* w : {L"12_27_2026_1_1_52.bsb", L"QuickSave.bsb"}) if (MoveFileW((sv + L"SaveGames\\" + w).c_str(), (keep + w).c_str())) fprintf(f, "a save set aside\n"); Gone(sv + L"Save Backups\\", {L"Backup ? - QuickSave.bsb", L"Backup ? - 12_27_2026_1_1_52.bsb"}); RemoveDirectoryW((sv + L"Save Backups").c_str());
            wchar_t a[MAX_PATH] = L""; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, a); const std::wstring ac = std::wstring(a) + L"\\BioshockHD\\Bioshock\\SaveGames\\Ach.cache"; if (MoveFileW(ac.c_str(), (ac + L".tests").c_str())) fprintf(f, "Ach.cache set aside\n"); s_noOut = true; fprintf(f, "%d files removed in all\n", n); } }
    else if (c == "bundle") {      // bundle <name> <pattern>...: files of this folder in one, bundle_<name>.bin
        std::string n, w; is >> n; FILE* o = _wfopen((g_modDir + L"bundle_" + Wide(n) + L".bin").c_str(), L"wb"); int k = 0; if (!o) return; while (is >> w) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((g_modDir + Wide(w)).c_str(), &d); if (h == INVALID_HANDLE_VALUE) continue; do { std::vector<uint8_t> b(d.nFileSizeLow); FILE* i = _wfopen((g_modDir + d.cFileName).c_str(), L"rb"); if (!i) continue; const size_t got = fread(b.data(), 1, b.size(), i); fclose(i); char nm[60] = {}; snprintf(nm, sizeof nm, "%ls", d.cFileName); const uint32_t s = (uint32_t)got; fwrite(nm, 1, 60, o); fwrite(&s, 1, 4, o); fwrite(b.data(), 1, got, o); DeleteFileW((g_modDir + d.cFileName).c_str()); ++k; } while (FindNextFileW(h, &d)); FindClose(h); }
        fclose(o); fprintf(f, "%d files\n", k); }
    else if (c == "stress") {      // stress <minutes> <seed>: levels, places, settings, menus, walking and shooting by chance. The settings come back at the end
        extern void MenuChance(); extern std::string g_chance; void EngineCall(void (*)()); double min = 1; unsigned seed = 1; is >> min >> seed; srand(seed); static Settings keep; keep = g_cfg; FILE* nul = fopen("NUL", "w"); const DWORD t0 = GetTickCount(); DWORD note = 0; int n[8] = {}; static const char* kL[] = {"0-Lighthouse", "1-Welcome", "1-Medical", "2-SubBay", "2-Fisheries", "3-Arcadia", "3-Market", "4-Recreation", "5-Hephaestus", "5-Ryan", "6-Resi", "6-Slums", "7-Science", "7-Gauntlet", "7-BossFight"};
        while (GetTickCount() - t0 < min * 60000) { const int r = rand() % 100; if (g_cfg.dbgLog) Log("Stress: %d", r);
            if (r < 50) { EngineCall(&MenuChance); Log("Stress: %s", g_chance.c_str()); ++n[0]; Sleep(100 + rand() % 500); }
            else if (r < 63) { char b[30]; snprintf(b, sizeof b, "place %d 60", rand() % 60); Run(nul, b); ++n[1]; Sleep(300 + rand() % 900); }
            else if (r < 78) { static const char kW[] = "WASD"; const int k = kW[rand() % 4]; Send(k, true); for (int i = 0; i < 20; ++i) { Mouse(MOUSEEVENTF_MOVE, rand() % 121 - 60, rand() % 41 - 20); Sleep(25); } if (rand() & 1) { Send(VK_SPACE, true); Sleep(60); Send(VK_SPACE, false); } Send(k, false); ++n[2]; }
            else if (r < 86) { Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); Sleep(80); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); ++n[3]; Sleep(200); }
            else if (r < 92) { Key(VK_ESCAPE, true); Sleep(60); Key(VK_ESCAPE, false); Sleep(900); if (rand() & 1) EngineCall(&MenuChance); Sleep(400); Key(VK_ESCAPE, true); Sleep(60); Key(VK_ESCAPE, false); ++n[4]; Sleep(700); }
            else if (r < 94) { const char* l = kL[rand() % 15]; Log("Stress: level %s", l); Run(nul, std::string("level ") + l); Run(nul, "exec God"); ++n[5]; }
            else { char b[60]; static const char* kG[] = {"Pistol", "Shotgun", "MachineGun", "Wrench"}; snprintf(b, sizeof b, "exec GiveWeapon ShockGame.%s", kG[rand() % 4]); Run(nul, b); ++n[6]; Sleep(200); }
            if (GetTickCount() - note > 60000) { note = GetTickCount(); if (!Ours()) Run(nul, "front"); fprintf(f, "%lu s: %d settings, %d places, %d walks, %d shots, %d pauses, %d levels, %d weapons\n", (note - t0) / 1000, n[0], n[1], n[2], n[3], n[4], n[5], n[6]); Run(f, "mem"); fflush(f); } }
        EngineCall([] { extern void DisplayApply(); void SettingsChanged(); extern void SettingsSave(); g_cfg = keep; SettingsChanged(); SettingsSave(); DisplayApply(); }); fclose(nul); fprintf(f, "%d settings, %d places, %d walks, %d shots, %d pauses, %d levels, %d weapons\n", n[0], n[1], n[2], n[3], n[4], n[5], n[6]); }
    else if (c == "novulkan") { int on = 0; is >> on; const std::wstring p = g_gameDir + L"vulkan-1.dll"; if (on) { std::string w; is >> w; if (w == "bad") { FILE* o = _wfopen(p.c_str(), L"wb"); if (o) { fputs("not a library: a test of the way back to DirectX 11", o); fclose(o); } } else { wchar_t d[MAX_PATH] = L""; GetSystemWow64DirectoryW(d, MAX_PATH); if (!CopyFileW((std::wstring(d) + L"\\version.dll").c_str(), p.c_str(), FALSE)) fprintf(f, "no copy: %lu\n", GetLastError()); } } else if (!DeleteFileW(p.c_str())) MoveFileExW(p.c_str(), (g_modDir + L"vulkan.gone").c_str(), MOVEFILE_REPLACE_EXISTING); fprintf(f, "%s\n", GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES ? "Vulkan hidden" : "Vulkan as it is"); }
    else if (c == "flips") { int n = 0; is >> n; FILE* nul = fopen("NUL", "w"); for (int i = 0; i < n; ++i) { Run(nul, "look original"); Sleep(300 + rand() % 400); Run(nul, "look mod"); Sleep(300 + rand() % 400); if (i % 10 == 9) { char b[30]; snprintf(b, sizeof b, "place %d 40", rand() % 40); Run(nul, b); } if (i % 25 == 24) { fprintf(f, "%d changes\n", (i + 1) * 2); fflush(f); } } fclose(nul); }      // the original picture and back, over and over
    else if (c == "stop") {}
    else if (c == "texdetail") { uint8_t *cl = GV<uint8_t*>(0x11bd2608), *rc = GV<uint8_t*>(0x11bd268c); if (cl && rc) { fprintf(f, "taken off the largest size:"); for (int i = 0; i < 9; ++i) fprintf(f, " %d", *(int*)(cl + 0xa4 + i * 4)); fprintf(f, " minus %d / 2\n", *(int*)(rc + 0x50)); } }
    else if (c == "place") { int k = 0, n = 1; is >> k >> n; auto v = Spots(); if (!v.empty()) { char b[40]; snprintf(b, sizeof b, "spot %d", (int)((v.size() - 1) * (double)k / std::max(1, n - 1))); Run(f, b); } }      // place k of n, spread over the level
    else if (c == "look") {      // look original|mod: the original picture for a moment, and back
        extern void Original(); void SettingsChanged(); static Settings keep; static bool have = false; std::string w; is >> w; if (w == "original") { if (!have) { keep = g_cfg; have = true; } void EngineCall(void (*)()); static int aa; aa = keep.aaMode; EngineCall([] { Original(); g_cfg.aaMode = aa; SettingsChanged(); }); } else if (have) { void EngineCall(void (*)()); have = false; EngineCall([] { extern void SettingsSave(); g_cfg = keep; SettingsChanged(); SettingsSave(); }); } }
    else if (c == "best") { size_t i = 0; is >> i; if (i < s_best.size()) Run(f, s_best[i]); else fprintf(f, "no such place\n"); }
    else if (c == "tiles") { extern int g_tileHit, g_tileMiss; fprintf(f, "shadow tests with their part of the map known: %d, not: %d\n", g_tileHit, g_tileMiss); g_tileHit = g_tileMiss = 0; }
    else if (c == "fogs") { void FogList(FILE*); FogList(f); }
    else if (c == "tour") { int n = 10, ms = 400, from = 0; std::string p; is >> n >> ms >> p >> from; if (p == "-") p.clear(); Tour(f, n, ms, p, from); }
    else if (c == "freeze") { int on = 0; is >> on; extern UObj *LevelInfoNow(), *Player(); UObj *l = LevelInfoNow(), *p = Player(); const Field a = FieldIn("LevelInfo", "Pauser"), b = FieldIn("Controller", "PlayerReplicationInfo"); if (l && p && a.ok() && b.ok()) l->At<UObj*>(a.off) = on ? p->At<UObj*>(b.off) : nullptr; fprintf(f, "%s\n", l && a.ok() && b.ok() ? "ok" : "no"); }
    else if (c == "sdlpad") { extern int g_sdlTest; is >> g_sdlTest; fprintf(f, "ok\n"); }
    else if (c == "padinfo") { void PadInfo(FILE*); PadInfo(f); }
    else if (c == "gyro") { extern float g_gyroTest[3]; int ms = 0; is >> g_gyroTest[0] >> g_gyroTest[1] >> g_gyroTest[2] >> ms; if (ms) { Sleep(ms); g_gyroTest[0] = g_gyroTest[1] = g_gyroTest[2] = 0; } }
    else if (c == "calibrate") { void CalibrateGyro(); CalibrateGyro(); }
    else if (c == "upd") { void UpdateTest(FILE*, const std::string&, const std::string&, const std::string&); std::string a, b, d; is >> a >> b >> d; UpdateTest(f, a, b, d); }
    else if (c == "camtest") {      // head bob, recoil and shake with their switches on and off: how far does the view move by itself?
        FILE* nul = fopen("NUL", "w"); auto Take = [&](const char* w, int ms) { s_cam.clear(); InterlockedExchange(&s_camOn, 1); Sleep(ms); InterlockedExchange(&s_camOn, 0); Sleep(30); CamSay(f, w); };
        Run(nul, "exec GiveWeapon ShockGame.Pistol"); Run(nul, "exec GiveItem 60 ShockGame.Pistol_Bullet"); Sleep(2500); Run(nul, "exec DismissTraining"); Sleep(400); Send('2', true); Sleep(70); Send('2', false); Sleep(1500); Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); Sleep(80); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); Sleep(3500); Take("standing", 1000);
        for (int on = 1; on >= 0; --on) { g_cfg.headBob = on; Sleep(300); Send(on ? 'W' : 'S', true); Sleep(400); Take(on ? "walking, head bob on" : "walking, head bob off", 1200); Send(on ? 'W' : 'S', false); Sleep(900); } g_cfg.headBob = 1;
        for (int on = 1; on >= 0; --on) { g_cfg.viewKick = on; Sleep(300); Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); s_cam.clear(); InterlockedExchange(&s_camOn, 1); Sleep(80); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); Sleep(900); InterlockedExchange(&s_camOn, 0); Sleep(30); CamSay(f, on ? "a shot, recoil on" : "a shot, recoil off"); Sleep(600); }
        for (int on = 1; on >= 0; --on) { g_cfg.viewKick = on; Sleep(300); s_cam.clear(); InterlockedExchange(&s_camOn, 1); Run(nul, "exec TestMeleeHitCamera"); Sleep(1500); InterlockedExchange(&s_camOn, 0); Sleep(30); CamSay(f, on ? "a blow, recoil and hits on" : "a blow, recoil and hits off"); Sleep(600); } g_cfg.viewKick = 1;
        for (int on = 1; on >= 0; --on) { g_cfg.camShake = on; Sleep(300); s_cam.clear(); InterlockedExchange(&s_camOn, 1); Run(nul, "exec TestPush"); Run(nul, "exec ShakeView"); Sleep(1500); InterlockedExchange(&s_camOn, 0); Sleep(30); CamSay(f, on ? "a push, shake on" : "a push, shake off"); Sleep(600); } g_cfg.camShake = 1; fclose(nul); }
    else if (c == "shake") {      // the engine's own shake of the view, asked for the way its scripts do, with the switch on and off
        void EngineCall(void (*)()); static float v[10] = {.275f, 850, 0, 0, 1.5f, 120000, 0, 0, 10, 1}; static bool ok; for (int on = 1; on >= 0; --on) { g_cfg.camShake = on; Sleep(300); s_cam.clear(); InterlockedExchange(&s_camOn, 1); EngineCall([] { UObj* Player(); bool CallScript(UObj*, const char*, void*); float q[32] = {}; memcpy(q, v, sizeof v); ok = Player() && CallScript(Player(), "ShakeView", q); }); Sleep(1500); InterlockedExchange(&s_camOn, 0); Sleep(30); fprintf(f, "asked %d; ", ok); CamSay(f, on ? "a shake, switch on" : "a shake, switch off"); Sleep(3000); } g_cfg.camShake = 1; }
    else if (c == "fire") { int ms = 80; is >> ms; Mouse(MOUSEEVENTF_LEFTDOWN, 0, 0); Sleep(ms); Mouse(MOUSEEVENTF_LEFTUP, 0, 0); }
    else if (c == "close") { PostMessageW(g_hwnd, WM_SYSCOMMAND, SC_CLOSE, 0); Sleep(3000); fprintf(f, "still here\n"); }      // the X of the window, and Alt+F4
    else if (c == "cinema") { int on = 0; is >> on; UObj* v = Viewport(); if (v) v->At<int>(0x184) = on; fprintf(f, "a scene has the camera: %d\n", on); }
    else if (c == "keyhold") { std::string k; int on = 0; is >> k >> on; if (!k.empty()) Send(k[0], on != 0); }
    else if (c == "defaults") { void EngineCall(void (*)()); EngineCall([] { void SettingsChanged(); void SettingsSave(); g_cfg = Settings(); SettingsChanged(); SettingsSave(); }); fprintf(f, "ok\n"); }      // everything as it comes, the tests off from the next start on
    else if (c == "save") { void SettingsSave(); SettingsSave(); fprintf(f, "ok\n"); }
    else if (c == "names") { void NameList(FILE*); NameList(f); }
    else if (c == "text") { extern float g_glyphMost, g_glyphScale; extern int g_glyphs; fprintf(f, "text: %d letters from pictures, the largest at %.3f of its picture's size (screen scale %.3f)\n", g_glyphs, g_glyphMost, g_glyphScale); g_glyphMost = 0; g_glyphs = 0; extern long g_letters; extern float g_letterMost; extern int g_letterMade; fprintf(f, "%ld letters from the mod's pictures (%d made), the largest at %.3f of its size\n", g_letters, g_letterMade, g_letterMost); g_letters = 0; g_letterMost = 0; }
    else if (c == "disp") { void DisplayInfo(FILE*); DisplayInfo(f); }
    else if (c == "apply") { extern void SettingsChanged(); void EngineCall(void (*)()); void DisplayApply(); EngineCall(&DisplayApply); fprintf(f, "applied\n"); }
    else if (c == "changed") { void EngineCall(void (*)()); void SettingsChanged(); EngineCall(&SettingsChanged); fprintf(f, "ok\n"); }
    else if (c == "recs") { void MotionList(FILE*); MotionList(f); }
    else if (c == "exec") { std::string r; std::getline(is, r); EngineExec(f, r.empty() ? r : r.substr(1)); }
    else fprintf(f, "?\n");
}
// tour <places> <ms> [picture prefix]: from place to place through the level (the spots its people walk along), and what was drawn at each
static std::vector<std::array<float, 3>> Spots() { std::vector<std::array<float, 3>> v; int n = 0; UObj** o = Objects(&n); const Field l = FieldIn("Actor", "Location"); for (int i = 0; i < n; ++i) if (o[i] && IsA(o[i], "NavigationPoint")) { const float* q = &o[i]->At<float>(l.off); if (q[0] || q[1] || q[2]) v.push_back({q[0], q[1], q[2]}); } return v; }
static void Tour(FILE* f, int places, int ms, const std::string& pic, int from) {
    extern int g_seen[20], g_seenEm[3]; auto v = Spots(); fprintf(f, "%zu spots\n", v.size()); if (v.empty()) return; Run(f, "tpmode"); static const char* kN[15] = {"sea fog", "fog", "beams", "sea rays", "cones", "meter", "curve", "distort", "soft", "dof", "double", "grey", "radial", "shadows", "mirrors"};
    for (int i = from; i < places; ++i) { auto& q = v[(size_t)i * v.size() / places]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (i * 137) % 360); FILE* nul = fopen("NUL", "w"); Run(nul ? nul : f, b); if (nul) fclose(nul); Sleep(ms / 2); memset(g_seen, 0, sizeof g_seen); memset(g_seenEm, 0, sizeof g_seenEm); const LONG f0 = g_remoteFrames; Sleep(ms / 2); const int fr = std::max<LONG>(1, g_remoteFrames - f0);
        fprintf(f, "%d at %.0f %.0f %.0f yaw %d, %d frames:", i, q[0], q[1], q[2], (i * 137) % 360, fr); for (int k = 0; k < 15; ++k) if (g_seen[k]) fprintf(f, " %s %d", kN[k], (g_seen[k] + fr - 1) / fr); if (g_seenEm[1]) fprintf(f, " air %d", (g_seenEm[1] + fr - 1) / fr); if (g_seenEm[2]) fprintf(f, " SCREEN %d", (g_seenEm[2] + fr - 1) / fr); fprintf(f, "\n"); fflush(f);
        if (!pic.empty()) { snprintf(g_shotName, sizeof g_shotName, "%s%02d", pic.c_str(), i); Shot(f, 3); } } }
// padtest: a controller made in SDL is moved, and what the game's view does is measured, for each option of the pages Controller and Gyro Aiming
void PadTest(FILE* f) {
    extern UObj* Player(); extern int g_sdlTest, g_rumbles, g_rumbleMost; extern float g_gyroTest[3]; void PadOut(int*); void EngineCall(void (*)()); static Settings keep; keep = g_cfg; FILE* nul = fopen("NUL", "w"); int good = 0, bad = 0; static UObj* p; p = Player(); if (!p) { fprintf(f, "no player\n"); return; }
    auto Say = [&](bool ok, const char* what, double a, double b) { ++(ok ? good : bad); fprintf(f, "  %s %s: %.3g (%.3g)\n", ok ? "ok    " : "FAILED", what, a, b); fflush(f); }; auto Yaw = [&] { return (p->At<int>(0x1e8) & 65535) * 360. / 65536; }; auto Pitch = [&] { double v = (p->At<int>(0x1e4) & 65535) * 360. / 65536; return v > 180 ? v - 360 : v; };
    auto Level = [&](double deg) { p->At<int>(0x1e4) = (int)(deg * 65536 / 360) & 65535; }; auto Diff = [](double a, double b) { double d = b - a; while (d > 180) d -= 360; while (d < -180) d += 360; return d; };
    // the turn in the second half of a second with the stick held, in degrees a second (several short stretches, as it may go round)
    auto Turn = [&](const char* stick, bool up) { Level(0); Level(up ? -20 : 0); PadCommand(stick, 3000, false); Sleep(up ? 200 : 700); double sum = 0; LARGE_INTEGER q, a, b; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&a); double was = up ? Pitch() : Yaw(); for (int i = 0; i < (up ? 15 : 50); ++i) { Sleep(10); const double now = up ? Pitch() : Yaw(); sum += Diff(was, now); was = now; } QueryPerformanceCounter(&b); PadCommand("off", 0, false); s_padOn = true; s_padUntil = 0; Sleep(250); return sum / ((double)(b.QuadPart - a.QuadPart) / q.QuadPart); };
    g_sdlTest = 3; Sleep(1500); s_padOn = true; PadCommand("lb", 80); Sleep(500); g_cfg.gyro = 0; g_cfg.autoCenter = 0; g_cfg.padSensX = g_cfg.padSensY = 1; g_cfg.padCurve = 0; g_cfg.padDeadL = .12f; g_cfg.padDeadR = .1f; g_cfg.padDeadT = .12f; g_cfg.padInvertY = 0; g_cfg.padSwapAB = 0; g_cfg.aimAssist = 0; g_cfg.rumble = 1; int o[7];
    const double full = Turn("rx=1", false); Say(fabs(full) > 60, "stick to the right, degrees a second", full, 0); g_cfg.padSensX = .5f; const double half = Turn("rx=1", false); Say(fabs(half / full - .5) < .1, "look speed across 50%: share of it", half / full, .5); g_cfg.padSensX = 2; const double two = Turn("rx=1", false); Say(fabs(two / full - 2) < .3, "look speed across 200%", two / full, 2); g_cfg.padSensX = 1;
    const double up = Turn("ry=1", true); Say(fabs(up) > 20, "stick up", up, 0); g_cfg.padSensY = .5f; const double uh = Turn("ry=1", true); Say(fabs(uh / up - .5) < .12, "look speed up and down 50%", uh / up, .5); g_cfg.padSensY = 1; g_cfg.padInvertY = 1; const double ui = Turn("ry=1", true); Say(fabs(ui / up + 1) < .12, "invert look", ui / up, -1); g_cfg.padInvertY = 0;
    double c[4]; for (int i = 0; i < 4; ++i) { g_cfg.padCurve = i; c[i] = Turn("rx=0.5", false) / full; } const double e = .4706 * .4; Say(fabs(c[0] / e - 1) < .05, "curve linear: half the way gives of the full speed (which grows to 2.5 times while the stick is held out)", c[0], e); Say(fabs(c[1] / (.3027 * .4) - 1) < .06, "curve smooth", c[1], .3027 * .4); Say(fabs(c[2] / (.1042 * .4) - 1) < .08, "curve steep", c[2], .1042 * .4); Say(c[3] != 0, "the game's curve", c[3], 0); g_cfg.padCurve = 0;
    g_cfg.padDeadR = .1f; const double d1 = Turn("rx=0.2", false); g_cfg.padDeadR = .3f; const double d2 = Turn("rx=0.2", false); Say(fabs(d1) > 1, "a small move past the dead zone 10%", d1, 0); Say(fabs(d2) < .01, "the same inside the dead zone 30%", d2, 0); g_cfg.padDeadR = .1f;
    auto Out = [&](const char* k) { PadCommand(k, 400, false); Sleep(150); PadOut(o); PadCommand("off", 0, false); s_padOn = true; s_padUntil = 0; Sleep(200); }; g_cfg.padDeadL = .12f; Out("lx=0.2"); Say(o[3] > 0, "left stick past its dead zone 12%", o[3], 0); g_cfg.padDeadL = .4f; Out("lx=0.2"); Say(o[3] == 0, "inside its dead zone 40%", o[3], 0); g_cfg.padDeadL = .12f;
    g_cfg.padDeadT = .12f; Out("lt"); Say(o[1] == 255, "left trigger whole", o[1], 255); Out("a"); Say(o[0] == 0x1000, "button A", o[0], 0x1000); g_cfg.padSwapAB = 1; Sleep(150); Out("a"); Say(o[0] == 0x2000, "A and B swapped", o[0], 0x2000); g_cfg.padSwapAB = 0; Sleep(150);
    // the layout: Jump (3) gets the button X (2); who had X gets Y
    { extern void RemapStart(int); extern void RemapReset(); RemapStart(3); Sleep(300); PadCommand("x", 200); Sleep(400); Out("x"); Say(o[0] == 0x8000, "the button X was given to Jump", o[0], 0x8000); Out("y"); Say(o[0] == 0x4000, "what X did is on Y now", o[0], 0x4000); extern int PadButtonFor(int); Say(PadButtonFor(3) == 2, "the pictures follow: Jump shows button", PadButtonFor(3), 2); RemapReset(); Sleep(150); Out("x"); Say(o[0] == 0x4000, "defaults again", o[0], 0x4000); }
    // vibration: a shot
    for (int i = 0; i < 3; ++i) { static const float kR[3] = {1, .5f, 0}; static double most[3]; g_cfg.rumble = kR[i]; if (!i) { Run(nul, "exec GiveWeapon ShockGame.Pistol"); Run(nul, "exec GiveItem 60 ShockGame.Pistol_Bullet"); Sleep(2500); Run(nul, "exec DismissTraining"); Sleep(500); Send('2', true); Sleep(70); Send('2', false); Sleep(1500); PadCommand("rt", 150); Sleep(3500); } g_rumbles = g_rumbleMost = 0; PadCommand("rt", 200); Sleep(900); most[i] = g_rumbleMost; if (!i) Run(nul, "small pt0"); if (!i) Say(most[0] > 0, "vibration with a shot", most[0], 0); else if (i == 1) Say(most[1] > 0 && most[1] < most[0] * .75, "vibration 50%: share", most[1] / std::max(1., most[0]), .5); else Say(most[2] == 0, "vibration 0%", most[2], 0); }
    // gyro: 90 degrees a second for one second
    auto Spin = [&](float x, float y, float z) { Level(0); Sleep(100); const double a = Yaw(), b = Pitch(); g_gyroTest[0] = x; g_gyroTest[1] = y; g_gyroTest[2] = z; Sleep(1000); g_gyroTest[0] = g_gyroTest[1] = g_gyroTest[2] = 0; Sleep(200); return std::pair<double, double>(Diff(a, Yaw()), Diff(b, Pitch())); };
    extern float g_gyroSum[2]; auto Went = [&](float x, float y, float z, bool vert) { g_gyroSum[0] = g_gyroSum[1] = 0; const auto r = Spin(x, y, z); const double s = vert ? g_gyroSum[1] : g_gyroSum[0]; return s != 0 ? (vert ? r.second : r.first) / s : 0; };
    g_cfg.gyroSens = 1; g_cfg.gyroVert = 1; g_cfg.gyroSpace = 0; g_cfg.gyroInvertX = g_cfg.gyroInvertY = 0; g_cfg.gyroSmooth = 0; g_cfg.gyro = 0; Sleep(200); Say(fabs(Spin(0, 60, 0).first) < .05, "gyro off: turned", Spin(0, 60, 0).first, 0); g_cfg.gyro = 2; Sleep(600);
    double g1 = Went(0, 60, 0, false); Say(fabs(fabs(g1) - 1) < .02, "gyro always, 1.00: the view turned of what the controller did", g1, -1); g_cfg.gyroSens = 3; double g3 = Went(0, 40, 0, false); Say(fabs(g3 / g1 - 3) < .06, "gyro 3.00", g3 / g1, 3); g_cfg.gyroSens = 1; g_cfg.gyroInvertX = 1; Say(fabs(Went(0, 60, 0, false) / g1 + 1) < .02, "gyro turned round", Went(0, 60, 0, false) / g1, -1); g_cfg.gyroInvertX = 0;
    double gv = Went(30, 0, 0, true); Say(fabs(fabs(gv) - 1) < .02, "gyro up", gv, 1); g_cfg.gyroVert = .5f; Say(fabs(Went(30, 0, 0, true) / gv - .5) < .02, "vertical share 50%", Went(30, 0, 0, true) / gv, .5); g_cfg.gyroVert = 1;
    static const char* kS[4] = {"player space", "world space", "local yaw", "local roll"}; for (int i = 0; i < 4; ++i) { g_cfg.gyroSpace = i; Level(0); const auto r = i == 3 ? Spin(0, 0, 40) : Spin(0, 40, 0); Say(fabs(fabs(r.first) - 40) < 3, kS[i], r.first, 40); } g_cfg.gyroSpace = 0;
    g_cfg.gyro = 1; const double na = Spin(0, 60, 0).first; Say(fabs(na) < .05, "while aiming only: not aiming", na, 0); PadCommand("r3", 120); Sleep(900); g_cfg.gyroAimScale = 0; const double am = Went(0, 40, 0, false); Say(fabs(fabs(am) - 1) < .03, "aiming", am, -1); g_cfg.gyroAimScale = 1; const double as = Went(0, 40, 0, false); Say(fabs(as) > .1 && fabs(as) < .97, "aiming, slower with the narrow view", as, 0); PadCommand("r3", 120); Sleep(900); PadCommand("lt", 2500, false); Sleep(300); const double lt = Went(0, 40, 0, false); Say(fabs(fabs(lt) - 1) < .03, "the left trigger held", lt, -1); Sleep(1500); const double l0 = Spin(0, 60, 0).first; Say(fabs(l0) < .05, "and let go", l0, 0); g_cfg.gyro = 0;
    // the view back to the horizon while walking
    for (int i = 0; i < 3; ++i) { static const int kC[3] = {0, 2, 1}; static double left[3]; g_cfg.autoCenter = kC[i]; Level(25); Sleep(100); PadCommand("ly=0.8", 2600); left[i] = Pitch(); if (!i) Say(fabs(left[0] - 25) < 1, "look centering off: of 25 degrees up are left", left[0], 25); else if (i == 1) Say(left[1] < left[0] - 2, "slow", left[1], 0); else Say(left[2] < left[1] - 2, "normal", left[2], 0); }
    g_sdlTest = 0; g_cfg = keep; Sleep(300); EngineCall([] { extern void SettingsSave(); void SettingsChanged(); SettingsChanged(); SettingsSave(); }); fclose(nul); fprintf(f, "controller: %d checks passed, %d failed\n", good, bad); }
static DWORD WINAPI Thread(LPVOID) {
    std::wstring cmd = g_modDir + L"cmd.txt", out = g_modDir + L"out.txt";
    for (;;) {
        Sleep(100); FILE* c = _wfopen(cmd.c_str(), L"rb"); if (!c) continue;
        std::string t; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), c)) > 0) t.append(b, n); fclose(c); if (t.empty()) continue; DeleteFileW(cmd.c_str());
        FILE* f = _wfopen(out.c_str(), L"wb"); if (!f) continue; std::istringstream is(t); std::string l;
        while (std::getline(is, l)) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); Run(f, l); fflush(f); }
        fprintf(f, "done\n"); fclose(f); if (s_noOut) { DeleteFileW(out.c_str()); s_noOut = false; }
    }
}
static DWORD WINAPI ProfStart(LPVOID) { while (!g_mainThread) Sleep(1); FILE* f = _wfopen((g_modDir + L"prof.txt").c_str(), L"wb"); if (f) { for (int i = 0; i < 6; ++i) { fprintf(f, "== second %d on\n", i * 3); Prof(f, 3000); fflush(f); } fclose(f); } return 0; }
// A start before this one that got stuck (a message of Windows that nobody answers) would keep the files
static void EndOthers() { wchar_t me[MAX_PATH] = L""; GetModuleFileNameW(nullptr, me, MAX_PATH); HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e = {}; e.dwSize = sizeof e; if (h == INVALID_HANDLE_VALUE) return; for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) { if (e.th32ProcessID == GetCurrentProcessId() || _wcsicmp(e.szExeFile, L"BioshockHD.exe")) continue; HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID); if (!p) continue; wchar_t n[MAX_PATH] = L""; DWORD k = MAX_PATH; if (QueryFullProcessImageNameW(p, 0, n, &k) && !_wcsicmp(n, me)) { TerminateProcess(p, 0); Log("An earlier start that was stuck was ended"); } CloseHandle(p); } CloseHandle(h); }
void RemoteStart() { EndOthers(); if (g_cfg.dbgLog) CreateThread(nullptr, 0, ProfStart, nullptr, 0, nullptr); CreateThread(nullptr, 0, Thread, nullptr, 0, nullptr); }
// The eye of the long watch: every picture, a quarter as wide and high, against the two before it. A dot that is different in one picture only is a flash;
// what changes at once in more than a two-hundredth of the picture and stays is a jump.
static struct { volatile LONG on; ID3D11Texture2D *t, *st[4]; ID3D11ShaderResourceView* v; UINT w, h, k; std::vector<uint8_t> a, b, c; std::vector<uint16_t> flash; int frames, jumps; long flashes; float most; } g_eye;
static void EyeFrame(IDXGISwapChain* sc) {
    auto& e = g_eye; if (!e.on) return; if (e.on == 3) return; if (e.on == 2) { InterlockedExchange(&e.on, 3); return; } ID3D11Texture2D* bb = nullptr; if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return; D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d);
    if (e.t && (e.w != d.Width / 4 || e.h != d.Height / 4)) { e.t->Release(); e.v->Release(); for (auto*& x : e.st) x->Release(); e.t = nullptr; }
    if (!e.t) { D3D11_TEXTURE2D_DESC m = d; m.MipLevels = 3; m.Usage = D3D11_USAGE_DEFAULT; m.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; m.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS; m.CPUAccessFlags = 0; if (FAILED(g_dev->CreateTexture2D(&m, nullptr, &e.t)) || FAILED(g_dev->CreateShaderResourceView(e.t, nullptr, &e.v))) { bb->Release(); return; } e.w = d.Width / 4; e.h = d.Height / 4; m.Width = e.w; m.Height = e.h; m.MipLevels = 1; m.Usage = D3D11_USAGE_STAGING; m.BindFlags = 0; m.MiscFlags = 0; m.CPUAccessFlags = D3D11_CPU_ACCESS_READ; for (auto*& x : e.st) g_dev->CreateTexture2D(&m, nullptr, &x); e.k = 0; }
    g_ctx->CopySubresourceRegion(e.t, 0, 0, 0, 0, bb, 0, nullptr); bb->Release(); g_ctx->GenerateMips(e.v); g_ctx->CopySubresourceRegion(e.st[e.k & 3], 0, 0, 0, 0, e.t, 2, nullptr); const size_t n = (size_t)e.w * e.h; if (e.k == 0) { e.a.assign(n, 0); e.b.assign(n, 0); e.c.assign(n, 0); e.flash.assign(n, 0); e.frames = e.jumps = 0; e.flashes = 0; e.most = 0; }
    if (++e.k < 4) return; D3D11_MAPPED_SUBRESOURCE m; ID3D11Texture2D* s = e.st[e.k & 3]; if (FAILED(g_ctx->Map(s, 0, D3D11_MAP_READ, 0, &m))) return; for (UINT y = 0; y < e.h; ++y) { const uint8_t* p = (uint8_t*)m.pData + y * m.RowPitch; uint8_t* o = &e.c[(size_t)y * e.w]; for (UINT x = 0; x < e.w; ++x) o[x] = (uint8_t)((p[x * 4] * 77 + p[x * 4 + 1] * 150 + p[x * 4 + 2] * 29) >> 8); } g_ctx->Unmap(s, 0);
    if (++e.frames >= 3) { int big = 0; for (size_t i = 0; i < n; ++i) { const int x = e.a[i], y = e.b[i], z = e.c[i], u = y - x, v = y - z, w = x - z; if ((u > 12 && v > 12) || (u < -12 && v < -12)) { if (w < 7 && w > -7) { ++e.flash[i]; ++e.flashes; } } big += v > 12 || v < -12; } const float part = (float)big / n; e.most = std::max(e.most, part); if (part > .005f) ++e.jumps; }
    e.a.swap(e.b); e.b.swap(e.c); }
// vigil <places a level> <seconds a place> <level>...: stands, turns and moves at each place, with the mod's settings and with the original look, and counts flashes and jumps
static void Vigil(FILE* f, int places, double sec, std::vector<std::string> levels) {
    extern UObj* Player(); FILE* nul = fopen("NUL", "w"); const DWORD t0 = GetTickCount(); long pictures = 0; for (auto& lv : levels) { Run(nul, "level " + lv); Run(nul, "exec God"); Run(nul, "exec HideHud"); Sleep(1500); auto v = Spots(); if (v.empty()) continue;
        for (int i = 0; i < places; ++i) for (int look = 0; look < 2; ++look) { Run(nul, look ? "look original" : "look mod"); auto& q = v[(size_t)(i * 2 + 1) * v.size() / (places * 2)]; char b[200]; snprintf(b, sizeof b, "tp %.0f %.0f %.0f %d 0 1", q[0], q[1], q[2] + 40, (i * 137 + 40) % 360); Run(nul, b); Sleep(1500);
            for (int ph = 0; ph < 3; ++ph) { UObj* p = Player(); const Field rot = FieldIn("Actor", "Rotation"), loc = FieldIn("Actor", "Location"), pw = FieldIn("Controller", "Pawn"); UObj* u = p ? p->At<UObj*>(pw.off) : nullptr; if (!u) break; s_pan.yaw = (p->At<int>(rot.off + 4) & 65535) * 360. / 65536; s_pan.dyaw = ph == 1 ? .06 : 0; s_pan.slide = ph == 2 ? .12 : 0; memcpy(s_pan.at, &u->At<float>(loc.off), 12); s_pan.k = 0; s_pan.n = 1 << 28; s_pan.quiet = true; InterlockedExchange(&s_pan.on, 1); Sleep(150); g_eye.k = 0; InterlockedExchange(&g_eye.on, 1); Sleep((DWORD)(sec * 1000 / 3)); InterlockedExchange(&g_eye.on, 2); for (int w = 0; w < 200 && g_eye.on != 3; ++w) Sleep(5); InterlockedExchange(&s_pan.on, 0);
                auto& e = g_eye; long spots = 0; std::map<int, int> cell; for (UINT y = 0; y < e.h; ++y) for (UINT x = 0; x < e.w; ++x) if (e.flash[y * e.w + x] >= 3) { ++spots; ++cell[(int)(y / 30) * 100 + x / 30]; } int bc = 0, bn = 0; for (auto& c : cell) if (c.second > bn) { bn = c.second; bc = c.first; } pictures += e.frames; static const char* kP[] = {"still", "turning", "moving"};
                fprintf(f, "%s %d %s %s: %d pictures, %ld flashes, %ld dots that flash, most in one place %d at %d %d; jumps %d, largest %.2f%%\n", lv.c_str(), i, look ? "original" : "mod", kP[ph], e.frames, e.flashes, spots, bn, (bc % 100) * 30 + 15, (bc / 100) * 30 + 15, e.jumps, e.most * 100); fflush(f);
                if (bn > 15) { char nm[80]; snprintf(nm, sizeof nm, "V%s_%d%s%d", lv.c_str(), i, look ? "o" : "m", ph); snprintf(g_shotName, sizeof g_shotName, "%s", nm); Shot(nul, 1); if (FILE* o = _wfopen((g_modDir + L"cap_" + Wide(nm) + L"_f.bmp").c_str(), L"wb")) { const UINT row = (e.w * 3 + 3) & ~3u; BITMAPFILEHEADER fh = {0x4D42, (DWORD)(54 + row * e.h), 0, 0, 54}; BITMAPINFOHEADER ih = {40, (LONG)e.w, (LONG)e.h, 1, 24, 0, row * e.h, 0, 0, 0, 0}; fwrite(&fh, 14, 1, o); fwrite(&ih, 40, 1, o); std::vector<uint8_t> l(row); for (UINT y = e.h; y-- > 0;) { for (UINT x = 0; x < e.w; ++x) { const int c = std::min(255, e.flash[y * e.w + x] * 12); l[x * 3] = l[x * 3 + 1] = l[x * 3 + 2] = (uint8_t)c; } fwrite(l.data(), 1, row, o); } fclose(o); } } InterlockedExchange(&g_eye.on, 0); } } }
    Run(nul, "look mod"); Run(nul, "exec ShowHud"); fclose(nul); fprintf(f, "watched for %.1f minutes, %ld pictures compared\n", (GetTickCount() - t0) / 60000., pictures); }
void VigilRun(FILE* f, int n, double t, std::vector<std::string> l) { Vigil(f, n, t, l); }
void RemoteFrame(IDXGISwapChain* sc) {
    InterlockedIncrement(&g_remoteFrames); FrameNote(); CamFrame(); EyeFrame(sc);
    if (g_film.left > 0) { ID3D11Texture2D *bb = nullptr, *st = nullptr; if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) && bb) { D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d); d.Width = g_film.w; d.Height = g_film.h; d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0; if (SUCCEEDED(g_dev->CreateTexture2D(&d, nullptr, &st))) { D3D11_BOX b = {(UINT)g_film.x, (UINT)g_film.y, 0, (UINT)(g_film.x + g_film.w), (UINT)(g_film.y + g_film.h), 1}; g_ctx->CopySubresourceRegion(st, 0, 0, 0, 0, bb, 0, &b); g_film.t.push_back(st); } bb->Release(); } InterlockedDecrement(&g_film.left); }
    if (g_film.left == -1) { if (FILE* o = _wfopen((g_modDir + L"film.raw").c_str(), L"wb")) { std::vector<uint8_t> l(g_film.w * 3); for (auto* t : g_film.t) { D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(g_ctx->Map(t, 0, D3D11_MAP_READ, 0, &m))) { for (int y = 0; y < g_film.h; ++y) { const uint8_t* p = (uint8_t*)m.pData + y * m.RowPitch; for (int x = 0; x < g_film.w; ++x) { l[x * 3] = p[x * 4]; l[x * 3 + 1] = p[x * 4 + 1]; l[x * 3 + 2] = p[x * 4 + 2]; } fwrite(l.data(), 1, l.size(), o); } g_ctx->Unmap(t, 0); } t->Release(); } fclose(o); } InterlockedExchange(&g_film.left, -2); }
    if (!g_shotWanted) return;
    ID3D11Texture2D* bb = nullptr;
    if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) && bb) { RECT r = {g_crop[0], g_crop[1], g_crop[0] + g_crop[2], g_crop[1] + g_crop[3]}; SaveTexture(bb, (g_modDir + L"cap_" + Wide(g_shotName) + L".bmp").c_str(), g_shotWanted == 3 ? 640 : 1920, g_shotWanted == 2 ? &r : nullptr); bb->Release(); }
    InterlockedExchange(&g_shotWanted, 0);
}
