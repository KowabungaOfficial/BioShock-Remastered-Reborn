// Fullscreen, borderless and windowed pictures of any size. The engine only knows an exclusive fullscreen that loses its picture
// when another program comes to the front; here it always believes in a window, and the mod gives that window its place.
#include "engine.h"
#include "menu.h"
#include "gfx.h"
#include <algorithm>
#include <math.h>
#include <mmsystem.h>
struct Target { int w, h, mode, hz, sw, sh, sx, sy; };      // the picture; how it is shown; the screen it is on
static UObj* s_vp = nullptr; static WNDPROC s_proc = nullptr; static HWND s_black = nullptr; static bool s_applying = false, s_modeSet = false, s_front = true; static Target s_now = {}; static MONITORINFOEXW s_mi;
struct Shown { int mode, resW, resH, refresh, aspect; bool operator==(const Shown& o) const { return !memcmp(this, &o, sizeof o); } }; static Shown s_kept = {-1, 0, 0, 0, 0};
static Shown Now() { return {g_cfg.displayMode, g_cfg.resW, g_cfg.resH, g_cfg.refresh, g_cfg.aspect}; }
static void Screen() { s_mi.cbSize = sizeof s_mi; HMONITOR m = g_hwnd ? MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY); GetMonitorInfoW(m, &s_mi); }
static DEVMODEW Desktop() { DEVMODEW d = {}; d.dmSize = sizeof d; if (!EnumDisplaySettingsExW(s_mi.szDevice, ENUM_REGISTRY_SETTINGS, &d, 0) || !d.dmPelsWidth) { d.dmPelsWidth = s_mi.rcMonitor.right - s_mi.rcMonitor.left; d.dmPelsHeight = s_mi.rcMonitor.bottom - s_mi.rcMonitor.top; } return d; }
static double Shape(int a) { switch (a) { case 43: return 4. / 3; case 1610: return 1.6; case 169: return 16. / 9; case 219: return 64. / 27; case 329: return 32. / 9; } return 0; }
static Target Want() {
    Screen(); const DEVMODEW d = Desktop(); Target t = {}; t.mode = g_cfg.displayMode; t.sx = s_mi.rcMonitor.left; t.sy = s_mi.rcMonitor.top; t.sw = d.dmPelsWidth; t.sh = d.dmPelsHeight; t.hz = g_cfg.refresh;
    if (t.mode == DM_FULLSCREEN && g_cfg.resW) { t.sw = g_cfg.resW; t.sh = g_cfg.resH; }
    t.w = t.sw; t.h = t.sh; if (t.mode == DM_WINDOWED) { if (g_cfg.resW) { t.w = g_cfg.resW; t.h = g_cfg.resH; } else { t.h = t.sh * 3 / 4; t.w = std::min(t.sw * 3 / 4, t.h * 16 / 9); } }
    if (const double a = Shape(g_cfg.aspect)) { if ((double)t.w / t.h > a) t.w = (int)(t.h * a + .5); else t.h = (int)(t.w / a + .5); }
    t.w = std::max(640, t.w & ~1); t.h = std::max(360, t.h & ~1); return t; }
static DWORD s_settle = 0;      // when the desktop got its own mode back: Windows moves windows about for a moment then
static void ScreenMode(const Target* t) {      // null: the desktop's own again
    if (t && t->mode == DM_FULLSCREEN) {
        DEVMODEW d = {}; d.dmSize = sizeof d; d.dmPelsWidth = t->sw; d.dmPelsHeight = t->sh; d.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT; int hz = t->hz;
        if (!hz) { DEVMODEW q = {}; q.dmSize = sizeof q; const DEVMODEW k = Desktop(); if ((int)k.dmPelsWidth == t->sw && (int)k.dmPelsHeight == t->sh) hz = 0; else for (int i = 0; EnumDisplaySettingsExW(s_mi.szDevice, i, &q, 0); ++i) if ((int)q.dmPelsWidth == t->sw && (int)q.dmPelsHeight == t->sh) hz = std::max(hz, (int)q.dmDisplayFrequency); }      // the fastest this size has
        if (hz) { d.dmDisplayFrequency = hz; d.dmFields |= DM_DISPLAYFREQUENCY; } const DEVMODEW k = Desktop(); if ((int)k.dmPelsWidth == t->sw && (int)k.dmPelsHeight == t->sh && (!hz || hz == (int)k.dmDisplayFrequency)) { if (s_modeSet) { ChangeDisplaySettingsExW(s_mi.szDevice, nullptr, nullptr, 0, nullptr); s_modeSet = false; } return; }
        const LONG r = ChangeDisplaySettingsExW(s_mi.szDevice, &d, nullptr, CDS_FULLSCREEN, nullptr); Log("Screen mode %dx%d %d Hz: %ld", t->sw, t->sh, hz, r); s_modeSet = r == DISP_CHANGE_SUCCESSFUL; return; }
    if (s_modeSet) { ChangeDisplaySettingsExW(s_mi.szDevice, nullptr, nullptr, 0, nullptr); s_modeSet = false; s_settle = GetTickCount() | 1; Log("Screen mode: the desktop's"); }
}
static void Black(const Target& t, bool on) {      // what is around a picture that is smaller than the screen
    if (!on || (t.w >= t.sw && t.h >= t.sh)) { if (s_black) ShowWindow(s_black, SW_HIDE); return; }
    if (!s_black) { WNDCLASSW c = {}; c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"BioShockRebornBlack"; c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); RegisterClassW(&c); s_black = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP | WS_DISABLED, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); }
    SetWindowPos(s_black, g_hwnd, t.sx, t.sy, t.sw, t.sh, SWP_NOACTIVATE | SWP_SHOWWINDOW); }
static void Capture(bool on) { if (s_vp) ((void (__thiscall*)(UObj*, int, int, int))(*(void***)s_vp)[0x120 / 4])(s_vp, on, on, 0); }
static void Place(bool front) {
    if (!g_hwnd || !s_vp) return; const Target t = Want(); s_now = t; ++s_vp->At<int>(0x208);
    if (front) ScreenMode(&t); const bool win = t.mode == DM_WINDOWED; const DWORD st = win ? WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE | WS_CLIPSIBLINGS : WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS;
    if (((DWORD)GetWindowLongW(g_hwnd, GWL_STYLE) & ~(DWORD)WS_MINIMIZE) != st) SetWindowLongW(g_hwnd, GWL_STYLE, st);
    RECT r; if (win) { r = {0, 0, t.w, t.h}; AdjustWindowRect(&r, st, FALSE); const int w = r.right - r.left, h = r.bottom - r.top; const RECT& k = s_mi.rcWork; int x = std::max<int>(k.left, k.left + (k.right - k.left - w) / 2), y = std::max<int>(k.top, k.top + (k.bottom - k.top - h) / 2); r = {x, y, x + w, y + h}; }
    else { const int x = t.sx + (t.sw - t.w) / 2, y = t.sy + (t.sh - t.h) / 2; r = {x, y, x + t.w, y + t.h}; }
    SetWindowPos(g_hwnd, front && !win ? HWND_TOP : nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER | (front && !win ? 0 : SWP_NOZORDER) | (front ? 0 : SWP_NOACTIVATE)); Black(t, !win && front);
    --s_vp->At<int>(0x208); if (front && GetForegroundWindow() == g_hwnd) Capture(true); }
static void Toggle() { static int back = DM_BORDERLESS; if (g_cfg.displayMode == DM_WINDOWED) g_cfg.displayMode = back; else { back = g_cfg.displayMode; g_cfg.displayMode = DM_WINDOWED; } SettingsSave(); MenuRefresh(nullptr); }
static volatile LONG s_wantApply = 0;
static int s_inProc = 0;      // a message for the window is being answered: a size that is asked for now follows the window, no player chose it
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ACTIVATEAPP) {
        const bool on = w != 0; if (on != s_front) { s_front = on; { Log("The game is %s", on ? "in front" : "behind another program"); if (!on && g_cfg.dbgLog) { const HWND o = GetForegroundWindow(); char a[80] = "", b[80] = ""; GetWindowTextA(o, a, 80); GetClassNameA(o, b, 80); Log("  (%s, %s)", a, b); } }
            if (g_cfg.displayMode == DM_FULLSCREEN) { if (on) { if (IsIconic(h)) ShowWindow(h, SW_RESTORE); Place(true); } else { ScreenMode(nullptr); if (s_vp) ++s_vp->At<int>(0x208); ShowWindow(h, SW_MINIMIZE); if (s_vp) --s_vp->At<int>(0x208); } }
            else Black(s_now, on && g_cfg.displayMode != DM_WINDOWED); } }
    if (m == WM_SYSKEYDOWN && w == VK_RETURN && (l & (1 << 29))) { if (!(l & (1 << 30))) { Toggle(); InterlockedExchange(&s_wantApply, 1); } return 0; }
    if (m == WM_CLOSE || (m == WM_SYSCOMMAND && (w & 0xfff0) == SC_CLOSE)) { Log("The window is closed: the game ends"); ScreenMode(nullptr); PostQuitMessage(0); return 0; }      // Alt+F4 and the X: the game itself does nothing
    if (m == WM_SYSCOMMAND && (w & 0xfff0) == SC_KEYMENU) return 0; if (m == WM_SYSCOMMAND && ((w & 0xfff0) == SC_SCREENSAVE || (w & 0xfff0) == SC_MONITORPOWER)) return 0;
    if (m == WM_DESTROY) ScreenMode(nullptr);
    ++s_inProc; const LRESULT r = IsWindowUnicode(h) ? CallWindowProcW(s_proc, h, m, w, l) : CallWindowProcA(s_proc, h, m, w, l); --s_inProc; return r; }
static void Take(UObj* vp) {
    s_vp = vp; UObj* win = vp->At<UObj*>(0x1f8); HWND h = win ? win->At<HWND>(4) : nullptr; if (!h) return; g_hwnd = h; if (s_proc) return;
    s_proc = (WNDPROC)(IsWindowUnicode(h) ? SetWindowLongW(h, GWL_WNDPROC, (LONG)&Proc) : SetWindowLongA(h, GWL_WNDPROC, (LONG)&Proc)); s_front = GetForegroundWindow() == h || !GetForegroundWindow(); }

// ------------------------------------------------------------------ the engine's window and its size
static void (__fastcall* o_OpenWindow)(UObj*, void*, uint32_t, int, int, int, int, int);
static void __fastcall Hk_OpenWindow(UObj* vp, void* e, uint32_t parent, int hidden, int w, int h, int x, int y) {
    UObj* cl = vp->At<UObj*>(0x1c); if (parent || hidden || !cl) { o_OpenWindow(vp, e, parent, hidden, w, h, x, y); return; }
    const Target t = Want(); const int was = cl->At<int>(0xe0); cl->At<int>(0xe0) = 0; s_applying = true; s_vp = vp; o_OpenWindow(vp, e, parent, hidden, t.w, t.h, 0, 0); s_applying = false; cl->At<int>(0xe0) = was; Take(vp); s_kept = Now(); Place(true); SetForegroundWindow(g_hwnd); }
// The engine draws in a thread of its own. Whoever takes its pictures away waits until it is done, as the engine's own code does elsewhere;
// for a change of the resolution it does not, which can crash the game.
void DrawingDone() { int* s = GV<int*>(0x11bd2168); if (s && s[2] == 0) { typedef void (__thiscall* Fn)(int*); (*(Fn**)s)[0](s); (*(Fn**)s)[1](s); } }
static UObj* s_dev = nullptr; static int s_bytes = 0, s_arg = 0;
static void (__fastcall* o_ResizeDev)(UObj*, void*, int, int, int, int, int, int, UObj*);
static void __fastcall Hk_ResizeDev(UObj* d, void* e, int w, int h, int full, int bytes, int a, int save, UObj* vp) {
    DrawingDone(); const Target ask = Want(); extern int g_ownPage; if (g_cfg.dbgLog) Log("The picture's size is asked for: %dx%d full %d, %d %d %d, page %d applying %d in a message %d, now %dx%d mode %d", w, h, full, bytes, a, save, g_ownPage, s_applying, s_inProc, s_now.w, s_now.h, g_cfg.displayMode); extern volatile DWORD g_ownAsk; const bool own = g_ownAsk && GetTickCount() - g_ownAsk < 1500; if (own) g_ownAsk = 0; const bool other = own && s_proc && vp && !s_applying && w == s_now.w && h == s_now.h && !full != (g_cfg.displayMode == DM_WINDOWED);
    if (other) { static int back = DM_BORDERLESS; if (!full) back = g_cfg.displayMode; g_cfg.displayMode = full ? back : DM_WINDOWED; Log("The game's menu asks for %s", full ? "the whole screen" : "a window"); SettingsSave(); s_kept = Now(); }      // the game's own row Windowed Mode, the size stays
    if (vp && !s_applying && !s_inProc && s_proc && w > 0 && h > 0 && (w != s_now.w || h != s_now.h) && (w != ask.w || h != ask.h)) {      // the game's own resolution row
        Screen(); const DEVMODEW k = Desktop(); const bool whole = w == (int)k.dmPelsWidth && h == (int)k.dmPelsHeight; g_cfg.resW = whole ? 0 : w; g_cfg.resH = whole ? 0 : h; if (full && g_cfg.displayMode == DM_WINDOWED) g_cfg.displayMode = whole ? DM_BORDERLESS : DM_FULLSCREEN; else if (full && !whole) g_cfg.displayMode = DM_FULLSCREEN; else if (!full) g_cfg.displayMode = DM_WINDOWED; Log("The game's menu asks for %dx%d, fullscreen %d", w, h, full); SettingsSave(); s_kept = Now(); }
    const Target t = Want(); const bool was = s_applying; s_applying = true; if (vp) { ++vp->At<int>(0x208); s_vp = vp; } if (GetForegroundWindow() == g_hwnd) ScreenMode(&t);
    s_dev = d; s_bytes = bytes; s_arg = a; o_ResizeDev(d, e, t.w, t.h, 0, bytes, a, 0, vp); if (vp) --vp->At<int>(0x208); s_applying = was; if (vp) { Take(vp); Place(GetForegroundWindow() == g_hwnd); } }
static void (__fastcall* o_EndFull)(void*); static void __fastcall Hk_EndFull(void*) { Toggle(); InterlockedExchange(&s_wantApply, 1); }      // the engine's fullscreen key
static void Apply() {
    if (!s_vp || !g_hwnd) return; const Target t = Want(); UObj* dev = s_vp->At<UObj*>(0xa4);
    if (dev && (t.w != s_now.w || t.h != s_now.h)) { s_applying = true; ((int (__thiscall*)(UObj*, UObj*, int, int, int, int, int, int))(*(void***)dev)[0xf4 / 4])(dev, s_vp, t.w, t.h, 0, 0, 0, 0); s_applying = false; } else Place(true);
    Log("Display: mode %d, picture %dx%d on %dx%d", t.mode, t.w, t.h, t.sw, t.sh); }
static volatile LONG s_wantMake = 0;
static void Remake() {      // the same picture with other targets: the size the scene is drawn at, the shadow maps
    if (!s_dev || !s_vp) return; DrawingDone(); extern void ShadowSize(); ShadowSize(); s_applying = true; ++s_vp->At<int>(0x208); o_ResizeDev(s_dev, nullptr, s_now.w, s_now.h, 0, s_bytes, s_arg, 0, s_vp); --s_vp->At<int>(0x208); s_applying = false; Place(GetForegroundWindow() == g_hwnd); }
void* RenderDev() { return s_dev; }
void DisplayRemake() { InterlockedExchange(&s_wantMake, 1); }
void DisplayApply() { Apply(); } void DisplayKeep() { s_kept = Now(); }
void DisplayRevert() { if (s_kept.mode < 0 || s_kept == Now()) return; g_cfg.displayMode = s_kept.mode; g_cfg.resW = s_kept.resW; g_cfg.resH = s_kept.resH; g_cfg.refresh = s_kept.refresh; g_cfg.aspect = s_kept.aspect; SettingsSave(); Apply(); }
void DisplayTick() {
    // Windows itself moves windows a moment after the screen's mode has changed: back to where it belongs
    if (s_settle && GetTickCount() - s_settle > 600) { s_settle = 0; if (s_now.mode == DM_WINDOWED && g_hwnd && !IsIconic(g_hwnd)) Place(GetForegroundWindow() == g_hwnd); }
    { static DWORD look = 0; const DWORD t = GetTickCount(); if (t - look > 400) { look = t; RECT r; if (s_now.w && s_now.mode != DM_WINDOWED && g_hwnd && GetForegroundWindow() == g_hwnd && !IsIconic(g_hwnd) && GetWindowRect(g_hwnd, &r) && (r.left != s_now.sx + (s_now.sw - s_now.w) / 2 || r.top != s_now.sy + (s_now.sh - s_now.h) / 2)) { static int said = 0; if (said++ < 10) Log("The window was moved to %ld,%ld: back", r.left, r.top); Place(true); } } }
    static DWORD since = 0; if (InterlockedExchange(&s_wantMake, 0)) since = GetTickCount() | 1; if (since && GetTickCount() - since > 250) { since = 0; bool FilmCursor(int*, float*); void FilmCursorTo(const int*); int v[2]; float k[2]; const bool c = FilmCursor(v, k); Remake(); if (c) FilmCursorTo(v); /* the game puts its pointer in the middle then */ } if (InterlockedExchange(&s_wantApply, 0)) { Apply(); s_kept = Now(); } }
void DisplayInfo(FILE* f) { RECT r = {}, c = {}; GetWindowRect(g_hwnd, &r); GetClientRect(g_hwnd, &c); DEVMODEW d = {}; d.dmSize = sizeof d; EnumDisplaySettingsExW(s_mi.szDevice, ENUM_CURRENT_SETTINGS, &d, 0); fprintf(f, "mode %d, window %ld,%ld %ldx%ld, inside %ldx%ld, style %08lx, screen now %lux%lu %lu Hz, picture %dx%d, scene %dx%d, front %d iconic %d\n", g_cfg.displayMode, r.left, r.top, r.right - r.left, r.bottom - r.top, c.right, c.bottom, GetWindowLongW(g_hwnd, GWL_STYLE), d.dmPelsWidth, d.dmPelsHeight, d.dmDisplayFrequency, g_bbW, g_bbH, g_rW, g_rH, GetForegroundWindow() == g_hwnd, IsIconic(g_hwnd)); }
bool DisplayManaged() { return g_isGame; }
std::vector<std::pair<int, std::string>> ResolutionList() {
    Screen(); std::vector<std::pair<int, int>> v; DEVMODEW d = {}; d.dmSize = sizeof d; for (int i = 0; EnumDisplaySettingsExW(s_mi.szDevice, i, &d, 0); ++i) if (d.dmPelsWidth >= 800 && d.dmPelsHeight >= 600 && d.dmBitsPerPel == 32) { std::pair<int, int> p(d.dmPelsWidth, d.dmPelsHeight); if (std::find(v.begin(), v.end(), p) == v.end()) v.push_back(p); }
    if (g_cfg.resW && std::find(v.begin(), v.end(), std::pair<int, int>(g_cfg.resW, g_cfg.resH)) == v.end()) v.push_back({g_cfg.resW, g_cfg.resH}); std::sort(v.begin(), v.end()); std::vector<std::pair<int, std::string>> o = {{0, "AUTOMATIC"}}; for (auto& p : v) o.push_back({p.first * 10000 + p.second, std::to_string(p.first) + " x " + std::to_string(p.second)}); return o; }
std::vector<int> RefreshList() { Screen(); const DEVMODEW k = Desktop(); const int w = g_cfg.resW ? g_cfg.resW : k.dmPelsWidth, h = g_cfg.resW ? g_cfg.resH : k.dmPelsHeight; std::vector<int> v; DEVMODEW d = {}; d.dmSize = sizeof d; for (int i = 0; EnumDisplaySettingsExW(s_mi.szDevice, i, &d, 0); ++i) if ((int)d.dmPelsWidth == w && (int)d.dmPelsHeight == h && d.dmDisplayFrequency > 1 && std::find(v.begin(), v.end(), (int)d.dmDisplayFrequency) == v.end()) v.push_back(d.dmDisplayFrequency); std::sort(v.begin(), v.end()); return v; }

// ------------------------------------------------------------------ an even pace
void PaceFrame() {
    static LARGE_INTEGER f; static LONGLONG next = 0; static HANDLE t = nullptr; if (!f.QuadPart) { QueryPerformanceFrequency(&f); t = CreateWaitableTimerExW(nullptr, nullptr, 2 /* high resolution */, TIMER_ALL_ACCESS); if (!t) t = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS); timeBeginPeriod(1); }
    if (g_cfg.fpsLimit <= 0) { next = 0; return; } const LONGLONG step = f.QuadPart / std::max(20, g_cfg.fpsLimit); LARGE_INTEGER n; QueryPerformanceCounter(&n); if (!next || n.QuadPart - next > step * 3) { next = n.QuadPart + step; return; }
    while ((QueryPerformanceCounter(&n), n.QuadPart) < next) { const double ms = (next - n.QuadPart) * 1000. / f.QuadPart; if (ms > 1.2) { LARGE_INTEGER d; d.QuadPart = -(LONGLONG)((ms - 0.7) * 10000); if (t && SetWaitableTimer(t, &d, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(t, 50); else Sleep(1); } else YieldProcessor(); }
    next += step; }

// ------------------------------------------------------------------ vertical sync where the graphics driver does not keep to it. Asked to wait for the screen,
// a driver may still take pictures as fast as they come (a switch in its own panel, or its way with a borderless window). When that is seen, the
// mod waits for the screen itself: a thread counts the screen's pictures, and a frame waits only if none was shown since the last one.
struct KmtOpen { HDC dc; UINT adapter; LUID luid; UINT source; }; struct KmtWait { UINT adapter, device, source; };
static volatile LONG s_blanks = 0, s_blankRun = 0, s_blankFail = 0; static HANDLE s_blank = nullptr;
static DWORD WINAPI BlankThread(void*) {
    HMODULE g = GetModuleHandleW(L"gdi32.dll"); auto open = (LONG (WINAPI*)(KmtOpen*))(void*)GetProcAddress(g, "D3DKMTOpenAdapterFromHdc"); auto wait = (LONG (WINAPI*)(const KmtWait*))(void*)GetProcAddress(g, "D3DKMTWaitForVerticalBlankEvent"); auto shut = (LONG (WINAPI*)(const UINT*))(void*)GetProcAddress(g, "D3DKMTCloseAdapter");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); KmtOpen o = {}; o.dc = CreateDCW(s_mi.szDevice, nullptr, nullptr, nullptr); LONG r = open && wait && o.dc ? open(&o) : -1; const DWORD t0 = GetTickCount(); int n = 0;
    if (r >= 0) { KmtWait w = {o.adapter, 0, o.source}; while (s_blankRun) { r = wait(&w); if (r < 0) break; ++n; if (n == 200 && GetTickCount() - t0 < 200) { r = -2; break; } InterlockedIncrement(&s_blanks); SetEvent(s_blank); } if (shut) shut(&o.adapter); }
    if (o.dc) DeleteDC(o.dc); if (r < 0) { Log("The screen's own beat cannot be had (%08lx): a clock instead", r); s_blankFail = 1; } s_blankRun = 0; return 0; }
void HoldForScreen() {      // after every picture
    static LARGE_INTEGER f, from; static int n = 0, hz = 0; static bool hold = false; static LONG seen = 0; static Shown at = {-1}; if (!f.QuadPart) { QueryPerformanceFrequency(&f); s_blank = CreateEventW(nullptr, FALSE, FALSE, nullptr); }
    if (!g_cfg.vsync) { if (hold) Log("Vertical sync off"); hold = false; s_blankRun = 0; n = 0; hz = 0; return; }
    LARGE_INTEGER t; QueryPerformanceCounter(&t); if (!hz || !(at == Now())) { at = Now(); DEVMODEW d = {}; d.dmSize = sizeof d; hz = EnumDisplaySettingsExW(s_mi.szDevice, ENUM_CURRENT_SETTINGS, &d, 0) && d.dmDisplayFrequency > 1 ? d.dmDisplayFrequency : 60; hold = false; s_blankRun = 0; n = 0; }
    if (!hold) { if (!n++) from = t; else if (t.QuadPart - from.QuadPart >= f.QuadPart) { const double fps = (n - 1) * (double)f.QuadPart / (t.QuadPart - from.QuadPart); n = 0; if (fps > hz * 1.04) { hold = true; Log("Vertical sync: %.0f pictures a second on a screen of %d Hz, so the mod waits for the screen itself", fps, hz); } } return; }
    if (!s_blankFail) { if (!s_blankRun) { s_blankRun = 1; if (HANDLE h = CreateThread(nullptr, 0, &BlankThread, nullptr, 0, nullptr)) CloseHandle(h); else { s_blankRun = 0; s_blankFail = 1; } } for (int i = 0; i < 8 && s_blanks == seen && s_blankRun; ++i) WaitForSingleObject(s_blank, 25); seen = s_blanks; return; }
    static LONGLONG next = 0; const LONGLONG step = f.QuadPart / hz; if (!next || t.QuadPart - next > step) next = t.QuadPart; while ((QueryPerformanceCounter(&t), t.QuadPart) < next) { if (next - t.QuadPart > f.QuadPart / 500) Sleep(1); else YieldProcessor(); } next += step; }

// ------------------------------------------------------------------ the field of view. The engine's is measured across the picture whatever its shape, so a wide
// screen loses the top and bottom; here it is measured across a 16:9 picture, and what the scripts do with it (aiming, scenes) stays in proportion.
bool SceneTakesControl();
static double Tn(double deg) { return tan(deg * 3.14159265358979 / 360); } static double An(double t) { return atan(t) * 360 / 3.14159265358979; }
static void (__fastcall* o_Node)(UObj*);
static void __fastcall Hk_Node(UObj* n) {
    UObj* vp = n->At<UObj*>(0x10); UObj* act = vp ? vp->At<UObj*>(0x48) : nullptr; UObj* dev = vp ? vp->At<UObj*>(0xa4) : nullptr; UObj* cv = n->At<UObj*>(0x14); float& F = n->At<float>(0x3f0); float& W = n->At<float>(0x3f4); const float was = F, wasW = W; static Field fa, ff, fd; if (act && !fa.size) { fa = FieldIn("PlayerController", "FovAngle"); ff = FieldIn("PlayerController", "ForegroundFovAngle"); fd = FieldIn("PlayerController", "DefaultForegroundFOV"); }
    if (dev) dev->At<int>(0x74) = 75;       // the game's own option (100 unless changed), a 75th of which it multiplies the angle with; done here instead
    if (act && cv && fa.ok() && F > 1 && F < 170 && F == act->At<float>(fa.off)) {
        const int w = ((int (__thiscall*)(UObj*))cv->vt[8])(cv), h = ((int (__thiscall*)(UObj*))cv->vt[9])(cv); const double user = g_cfg.fovLock && SceneTakesControl() ? 100 : std::max(50.f, std::min(130.f, g_cfg.fov));
        if (w > 0 && h > 0) { double t = Tn(std::min(150., F * 100. / 75)) / Tn(100) * Tn(user); const double a = (double)w / h * vp->At<float>(0xd8) / (16. / 9); if (a > 1) t *= a; F = (float)std::min(149.5, An(t)); }
        if (g_cfg.weaponFov > 0 && fd.ok()) { const float d = act->At<float>(fd.off); if (d > 1 && W > 1 && W != was) W = (float)std::min(140., An(Tn(W) / Tn(d) * Tn(g_cfg.weaponFov))); } }
    o_Node(n); F = was; W = wasW; }
void DisplayEarly() {
    GameCodeHook(G(0x10eebe30), (void*)&Hk_OpenWindow, (void**)&o_OpenWindow, "the game's window"); GameCodeHook(G(0x10de6360), (void*)&Hk_ResizeDev, (void**)&o_ResizeDev, "the picture's size"); GameCodeHook(G(0x10ef0340), (void*)&Hk_EndFull, (void**)&o_EndFull, "the fullscreen key"); GameCodeHook(G(0x10c61d30), (void*)&Hk_Node, (void**)&o_Node, "the field of view"); }
