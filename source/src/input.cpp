// Controllers. The game knows XInput only; here every controller SDL 3 knows (Xbox, DualShock 4, DualSense, Switch Pro and most others)
// gives the state the game asks XInput for, with its own dead zones, response curve, layout, vibration and turning (gyro).
#include "engine.h"
#include "menu.h"
#include <GamepadMotion.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <math.h>
UObj* Player(); bool SceneTakesControl(); bool CallScript(UObj* o, const char* name, void* parms); UObj* Movie(const char* name); void FilmsUsePad(bool on);
volatile LONG g_padStyle = 0;      // the buttons shown: 0 Xbox, 1 PlayStation 4, 2 PlayStation 5, 3 Switch
int g_sdlTest = 0; float g_gyroTest[3] = {}, g_gyroGravity[3] = {0, 1, 0}, g_gyroSum[2] = {}; int g_calibrating = 0;      // tests; 1 it is being done, 2 it is done
struct Pad { SDL_Gamepad* gc; SDL_JoystickID id; std::string name; int style; DWORD active; int gyro; bool rumble; }; static std::vector<Pad> s_pads; static int s_cur = -1; static bool s_up = false, s_bad = false;
static const char* kStyle[4] = {"Xbox", "PlayStation 4", "PlayStation 5", "Switch"};
static int StyleOf(SDL_Gamepad* g) { switch (SDL_GetGamepadType(g)) { case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: return 1; case SDL_GAMEPAD_TYPE_PS5: return 2; case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return 3; default: return 0; } }
// The sixteen buttons, in the order of the layout
enum { B_A, B_B, B_X, B_Y, B_LB, B_RB, B_LT, B_RT, B_LS, B_RS, B_BACK, B_START, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_N };
static const WORD kBit[B_N] = {0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0, 0, 0x40, 0x80, 0x20, 0x10, 1, 2, 4, 8};
static const char* kJob[B_N] = {"Use, Pick Up, Confirm", "First Aid Kit, Back", "Reload, Hack, EVE Hypo", "Jump", "Choose a Plasmid", "Choose a Weapon", "Use the Plasmid", "Fire", "Crouch", "Zoom", "Map and Help", "Pause Menu", "Ammo Up", "Ammo Down", "Ammo Left", "Hint"};
static const char* kName[4][B_N] = {{"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "VIEW", "MENU", "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT"}, {"CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "L3", "R3", "TOUCHPAD", "OPTIONS", "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT"},
    {"CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "L3", "R3", "TOUCHPAD", "OPTIONS", "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT"}, {"B", "A", "Y", "X", "L", "R", "ZL", "ZR", "L STICK", "R STICK", "MINUS", "PLUS", "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT"}};
static void Map(int m[B_N]) {      // m[job]: the button that does it. A damaged list counts as none.
    int seen = 0; for (int i = 0; i < B_N; ++i) { m[i] = ((uint32_t)(i < 8 ? g_cfg.padMapLo : g_cfg.padMapHi) >> (i % 8 * 4)) & 15; seen |= 1 << m[i]; } if (seen != 0xffff) for (int i = 0; i < B_N; ++i) m[i] = i;
    if (g_cfg.padSwapAB) for (int i = 0; i < B_N; ++i) if (m[i] < 2) m[i] ^= 1; }
static void PutMap(const int m[B_N]) { uint32_t v[2] = {}; for (int i = 0; i < B_N; ++i) { int b = m[i]; if (g_cfg.padSwapAB && b < 2) b ^= 1; v[i / 8] |= (uint32_t)b << (i % 8 * 4); } g_cfg.padMapLo = (int)v[0]; g_cfg.padMapHi = (int)v[1]; }
int PadStyleShown() { return g_cfg.padPrompts > 0 ? std::min(3, g_cfg.padPrompts - 1) : (int)g_padStyle; }
int PadButtonFor(int job) { int m[B_N]; Map(m); return job >= 0 && job < B_N ? m[job] : job; }
static int s_learn = -1; static WORD s_heldLearn = 0; static bool s_learnFree = false;
std::vector<std::pair<std::string, std::string>> RemapList() { std::vector<std::pair<std::string, std::string>> l; int m[B_N]; Map(m); for (int i = 0; i < B_N; ++i) l.push_back({kJob[i], kName[PadStyleShown()][m[i]]}); return l; }
void RemapStart(int job) { s_learn = job; s_learnFree = false; }
void RemapReset() { g_cfg.padMapLo = 0x76543210; g_cfg.padMapHi = (int)0xfedcba98; g_cfg.padSwapAB = 0; s_learn = -1; }
std::string PadName() { return s_cur >= 0 && s_cur < (int)s_pads.size() ? s_pads[s_cur].name : ""; }

// ------------------------------------------------------------------ gyro. How the controller lies in the hand and what its sensor reports at rest is worked out by GamepadMotionHelpers (Julian "Jibb" Smart).
static GamepadMotion s_mo; static SDL_JoystickID s_moOf = 0; static float s_acc[3] = {0, 1, 0}, s_turned[2] = {}; static volatile LONG s_calAsk = 0; static DWORD s_calFrom = 0;
void CalibrateGyro() { InterlockedExchange(&s_calAsk, 1); }
static const auto kAuto = GamepadMotionHelpers::CalibrationMode::Stillness | GamepadMotionHelpers::CalibrationMode::SensorFusion;
static void Turned(const SDL_GamepadSensorEvent& e) {
    if (e.sensor == SDL_SENSOR_ACCEL) { for (int i = 0; i < 3; ++i) s_acc[i] = e.data[i] / SDL_STANDARD_GRAVITY; return; } if (e.sensor != SDL_SENSOR_GYRO) return;
    if (s_moOf != e.which) { s_moOf = e.which; s_mo.Reset(); s_mo.SetCalibrationMode(kAuto); }
    static Uint64 last = 0; const Uint64 at = e.sensor_timestamp ? e.sensor_timestamp : e.timestamp; const float dt = last && at > last ? std::min(0.05f, (float)((at - last) * 1e-9)) : 0.f; last = at; if (dt <= 0) return;
    if (InterlockedExchange(&s_calAsk, 0)) { s_calFrom = GetTickCount() | 1; g_calibrating = 1; s_mo.PauseContinuousCalibration(); s_mo.SetCalibrationMode(GamepadMotionHelpers::CalibrationMode::Manual); }
    if (s_calFrom) { const DWORD t = GetTickCount() - s_calFrom; static bool on = false;      // a second to put it down, two to listen
        if (t > 1000 && !on) { on = true; s_mo.ResetContinuousCalibration(); s_mo.StartContinuousCalibration(); }
        if (t > 3000) { on = false; s_mo.PauseContinuousCalibration(); s_calFrom = 0; float x, y, z; s_mo.GetCalibrationOffset(x, y, z); s_mo.SetCalibrationMode(kAuto); g_calibrating = 2; Log("Gyro calibrated: at rest it reports %.3f %.3f %.3f degrees a second", x, y, z); MenuRefresh("Done. The gyro is calibrated."); } }
    { static bool rest = true; const float most = 5.f / 57.29578f; const bool now = fabsf(e.data[0]) < most && fabsf(e.data[1]) < most && fabsf(e.data[2]) < most; if (!s_calFrom && now != rest) { rest = now; s_mo.SetCalibrationMode(now ? kAuto : GamepadMotionHelpers::CalibrationMode::Manual); } }      // a hand that turns it evenly is nothing to learn from
    const float deg = 57.29578f; s_mo.ProcessMotion(e.data[0] * deg, e.data[1] * deg, e.data[2] * deg, s_acc[0], s_acc[1], s_acc[2], dt); if (s_calFrom) return;
    float x = 0, y = 0, z = 0; if (g_cfg.gyroSpace == 0) s_mo.GetPlayerSpaceGyro(x, y); else if (g_cfg.gyroSpace == 1) s_mo.GetWorldSpaceGyro(x, y); else { s_mo.GetCalibratedGyro(x, y, z); if (g_cfg.gyroSpace == 3) y = z; }
    if (g_cfg.gyroSmooth > 0) { const float v = sqrtf(x * x + y * y), most = g_cfg.gyroSmooth * 8.f; if (v < most) { static float sx = 0, sy = 0; const float a = std::min(1.f, dt / 0.06f); sx += (x - sx) * a; sy += (y - sy) * a; const float k = v / most; x = sx + (x - sx) * k; y = sy + (y - sy) * k; } }      // small movements only: a hand's tremor
    s_turned[0] += y * dt; s_turned[1] += x * dt; g_gyroSum[0] += y * dt; g_gyroSum[1] += x * dt; }      // degrees: to the left, up
static bool Aiming(UObj* p) { return p->At<float>(0x648) < p->At<float>(0x64c) - 1.f; }
static int LeftTrigger();
static void Gyro() {
    float t[2] = {s_turned[0], s_turned[1]}; s_turned[0] = s_turned[1] = 0; if (!g_cfg.gyro || (t[0] == 0 && t[1] == 0)) return; UObj* p = Player(); if (!p || MenuOpen() || SceneTakesControl() || !p->At<UObj*>(FieldIn("Controller", "Pawn").off)) return; extern bool GamePaused(); if (GamePaused()) return; if (g_cfg.gyro == 1 && !Aiming(p) && LeftTrigger() < 40) return;
    float k = g_cfg.gyroSens; if (g_cfg.gyroAimScale) { const float a = p->At<float>(0x45c), b = p->At<float>(0x64c); if (a > 1 && b > 1 && a < b) k *= tanf(a * 0.00872665f) / tanf(b * 0.00872665f); }
    static float rest[2] = {}; int* r = &p->At<int>(0x1e4); rest[0] += (g_cfg.gyroInvertX ? t[0] : -t[0]) * k * (65536.f / 360); rest[1] += (g_cfg.gyroInvertY ? -t[1] : t[1]) * k * g_cfg.gyroVert * (65536.f / 360); const int y = (int)rest[0], x = (int)rest[1]; rest[0] -= y; rest[1] -= x; if (!x && !y) return;
    r[1] += y; int pi = (r[0] & 65535); if (pi > 32767) pi -= 65536; pi = std::max(-16384, std::min(18000 - 1, pi + x)); r[0] = pi & 65535; }

// Walking with a controller brings the view back to the horizon, unless the player looks up or down or aims
static LONG s_use = -1;
static void CenterBy(float move, float look, float seconds) {
    static float still = 0; UObj* p = Player(); extern bool GamePaused(); if (!p || !g_cfg.autoCenter || s_use != 1 || MenuOpen() || GamePaused() || SceneTakesControl() || Aiming(p) || fabsf(look) > .15f || fabsf(move) < .35f) { still = 0; return; } still += seconds; if (still < .9f) return;
    int* r = &p->At<int>(0x1e4); int pi = r[0] & 65535; if (pi > 32767) pi -= 65536; static float rest = 0; const float rate = g_cfg.autoCenter == 2 ? .55f : 1.6f, f = 1 - expf(-rate * seconds * std::min(1.f, (still - .9f) * 1.5f)); rest += pi * f; const int d = (int)rest; rest -= d; if (abs(pi) > 30) r[0] = (pi - d) & 65535; }
// ------------------------------------------------------------------ SDL
static void OpenNew(bool plugged) {
    int n = 0; SDL_JoystickID* ids = SDL_GetGamepads(&n); if (!ids) return;
    for (int i = 0; i < n && s_pads.size() < 8; ++i) { bool open = false; for (auto& p : s_pads) open |= p.id == ids[i]; if (open) continue; SDL_Gamepad* g = SDL_OpenGamepad(ids[i]); if (!g) { Log("A controller could not be opened: %s", SDL_GetError()); continue; }
        const char* nm = SDL_GetGamepadName(g); s_pads.push_back({g, ids[i], nm ? nm : "Controller", StyleOf(g), plugged ? GetTickCount() : 1, 0, SDL_GetBooleanProperty(SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false)}); auto& p = s_pads.back(); Log("Controller: %s (%s buttons, vibration %s, gyro %s)", p.name.c_str(), kStyle[p.style], p.rumble ? "yes" : "no", SDL_GamepadHasSensor(g, SDL_SENSOR_GYRO) ? "yes" : "no"); }
    SDL_free(ids); }
static void TestPad();
static void Pump() {
    if (s_bad) return;
    if (!s_up) {
        for (auto& h : {SDL_HINT_JOYSTICK_HIDAPI_XBOX, SDL_HINT_JOYSTICK_WGI, SDL_HINT_JOYSTICK_RAWINPUT}) SDL_SetHint(h, "0"); for (auto& h : {SDL_HINT_XINPUT_ENABLED, SDL_HINT_JOYSTICK_THREAD, SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, SDL_HINT_JOYSTICK_ENHANCED_REPORTS, SDL_HINT_NO_SIGNAL_HANDLERS}) SDL_SetHint(h, "1");
        const int v = SDL_GetVersion(); if (!SDL_Init(SDL_INIT_GAMEPAD)) { Log("SDL does not start: %s", SDL_GetError()); s_bad = true; return; } s_up = true;
        const std::wstring db = g_modDir + L"gamecontrollerdb.txt"; char u[MAX_PATH * 3]; int more = 0; if (GetFileAttributesW(db.c_str()) != INVALID_FILE_ATTRIBUTES && WideCharToMultiByte(CP_UTF8, 0, db.c_str(), -1, u, sizeof u, nullptr, nullptr) > 0) more = SDL_AddGamepadMappingsFromFile(u); Log("SDL %d.%d.%d looks after the controllers (%d more layouts from gamecontrollerdb.txt)", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v), more); OpenNew(false); }
    TestPad(); SDL_PumpEvents(); SDL_Event e; bool added = false;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_JOYSTICK_ADDED) added = true;
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED) for (size_t i = 0; i < s_pads.size(); ++i) if (s_pads[i].id == e.gdevice.which) { Log("Controller gone: %s", s_pads[i].name.c_str()); SDL_CloseGamepad(s_pads[i].gc); s_pads.erase(s_pads.begin() + i); s_cur = -1; break; }
        if (e.type == SDL_EVENT_GAMEPAD_SENSOR_UPDATE && s_cur >= 0 && s_cur < (int)s_pads.size() && e.gsensor.which == s_pads[s_cur].id) Turned(e.gsensor); }
    if (added) OpenNew(true);
    for (auto& p : s_pads) if (p.gyro >= 0 && p.gyro != (g_cfg.gyro != 0)) {      // only while it is wanted: it costs the battery
        if (!SDL_GamepadHasSensor(p.gc, SDL_SENSOR_GYRO)) p.gyro = -1; else { p.gyro = g_cfg.gyro != 0; if (SDL_GamepadHasSensor(p.gc, SDL_SENSOR_ACCEL)) SDL_SetGamepadSensorEnabled(p.gc, SDL_SENSOR_ACCEL, p.gyro != 0); const bool ok = SDL_SetGamepadSensorEnabled(p.gc, SDL_SENSOR_GYRO, p.gyro != 0); Log("Controller %s: gyro %s%s", p.name.c_str(), p.gyro ? "on" : "off", ok ? "" : " - failed"); } } }
struct State { WORD b; float lx, ly, rx, ry, lt, rt; };
static State Read(SDL_Gamepad* g) {
    static const struct { SDL_GamepadButton b; WORD x; } kMap[] = {{SDL_GAMEPAD_BUTTON_SOUTH, 0x1000}, {SDL_GAMEPAD_BUTTON_EAST, 0x2000}, {SDL_GAMEPAD_BUTTON_WEST, 0x4000}, {SDL_GAMEPAD_BUTTON_NORTH, 0x8000}, {SDL_GAMEPAD_BUTTON_BACK, 0x20}, {SDL_GAMEPAD_BUTTON_START, 0x10}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, 0x40}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0x80}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x100}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x200},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, 1}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 2}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 4}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 8}, {SDL_GAMEPAD_BUTTON_TOUCHPAD, 0x20}};
    State s = {}; for (auto& m : kMap) if (SDL_GetGamepadButton(g, m.b)) s.b |= m.x; auto ax = [&](SDL_GamepadAxis a) { return std::max(-1.f, SDL_GetGamepadAxis(g, a) / 32767.f); };
    s.lx = ax(SDL_GAMEPAD_AXIS_LEFTX); s.ly = -ax(SDL_GAMEPAD_AXIS_LEFTY); s.rx = ax(SDL_GAMEPAD_AXIS_RIGHTX); s.ry = -ax(SDL_GAMEPAD_AXIS_RIGHTY); s.lt = ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER); s.rt = ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER); return s; }
static bool Used(const State& s) { return s.b || s.lt > .25f || s.rt > .25f || fabsf(s.lx) > .4f || fabsf(s.ly) > .4f || fabsf(s.rx) > .4f || fabsf(s.ry) > .4f; }

// ------------------------------------------------------------------ what the game gets
static XINPUT_GAMEPAD s_out = {}; static bool s_there = false; static int LeftTrigger() { return s_out.bLeftTrigger; } static DWORD s_packet = 0; static volatile DWORD s_keys = 0, s_padUsed = 0;
static SHORT S16(float v) { return (SHORT)lroundf(std::max(-1.f, std::min(1.f, v)) * 32767.f); }
static void Stick(float& x, float& y, float dead, int curve) {      // round, with nothing lost at the edge; then past the dead zone (0.225 on each axis) that the game takes off by itself
    float m = sqrtf(x * x + y * y); if (m <= dead || m < 1e-4f) { x = y = 0; return; } float n = std::min(1.f, (m - dead) / std::max(.05f, .95f - dead)); if (curve == 1) n = n * n * (3 - 2 * n) * .35f + n * n * .65f; else if (curve == 2) n = n * n * n; x *= n / m; y *= n / m;
    auto past = [](float v) { return fabsf(v) < .002f ? 0.f : copysignf(.225f + fabsf(v) * .775f, v); }; x = past(x); y = past(y); }
static void Center(const State& s) { static LARGE_INTEGER f, l; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); const float dt = l.QuadPart ? std::min(.1f, (float)(t.QuadPart - l.QuadPart) / f.QuadPart) : 0; l = t; CenterBy(s.ly, s.ry, dt); }
static bool MouseMoved() {      // the game does not read the mouse while it uses the controller
    static LONG s = 0; static DWORD t0 = 0; auto* dev = *G<IDirectInputDevice8A**>(0x11bfd624); if (!dev) return false; DIMOUSESTATE2 m = {}; if (FAILED(dev->GetDeviceState(sizeof(DIMOUSESTATE), &m)) && (FAILED(dev->Acquire()) || FAILED(dev->GetDeviceState(sizeof(DIMOUSESTATE), &m)))) return false;
    const DWORD t = GetTickCount(); if (t - t0 > 250) { t0 = t; s = 0; } s += abs(m.lX) + abs(m.lY); return s > 24 || m.rgbButtons[0] || m.rgbButtons[1]; }
static bool Keys() { for (int k = 1; k < 0xFF; ++k) { if ((k >= 0xC3 && k <= 0xDA) || k == VK_MENU || k == VK_LMENU || k == VK_RMENU || k == VK_TAB || k == VK_LWIN || k == VK_RWIN || k == VK_SNAPSHOT || k == VK_CAPITAL || k == VK_NUMLOCK || k == VK_SCROLL) continue; if (GetAsyncKeyState(k) & 0x8000) return true; } return false; }
static void UseNow(bool on) {      // tells the game which of the two is in the player's hands
    if (s_use == (on ? 1 : 0)) return; s_use = on; UObj* c = Client(); if (!c) return; if (((int (__thiscall*)(UObj*))c->vt[0x114 / 4])(c) != (int)on) ((void (__thiscall*)(UObj*, int))c->vt[0x118 / 4])(c, on); FilmsUsePad(on); Log("The game now shows the %s", on ? "controller" : "keyboard and mouse"); }
void InputFrame() {
    if (!g_cfg.pad) { if (s_there) { s_there = false; memset(&s_out, 0, sizeof s_out); } return; } Pump(); const DWORD now = GetTickCount(); int best = -1; State st = {};
    for (size_t i = 0; i < s_pads.size(); ++i) { const State q = Read(s_pads[i].gc); if (Used(q)) s_pads[i].active = now; if (best < 0 || (int)(s_pads[i].active - s_pads[best].active) > 0) { best = (int)i; st = q; } }
    if (best != s_cur) { s_cur = best; if (best >= 0) Log("In use: %s", s_pads[best].name.c_str()); } s_there = best >= 0; if (best >= 0) { if (InterlockedExchange(&g_padStyle, s_pads[best].style) != s_pads[best].style) MenuRefresh(nullptr); if (Used(st)) s_padUsed = now | 1; }
    const bool front = GetForegroundWindow() == g_hwnd || g_sdlTest; if (!front) { st = {}; s_turned[0] = s_turned[1] = 0; } else if (Keys() || (s_use == 1 && MouseMoved())) s_keys = now | 1;
    if (!s_there) UseNow(false); else if (s_padUsed && (!s_keys || (int)(s_padUsed - s_keys) > 0)) UseNow(true); else if (s_keys || s_use < 0) UseNow(false);
    // The layout: each job from the button that does it
    float am[B_N]; for (int i = 0; i < B_N; ++i) am[i] = i == B_LT ? st.lt : i == B_RT ? st.rt : (st.b & kBit[i]) ? 1.f : 0.f;
    if (s_learn >= 0) { int got = -1; for (int i = 0; i < B_N; ++i) if (am[i] > .5f) got = i; if (got < 0) s_learnFree = true; else if (s_learnFree) { int m[B_N]; Map(m); for (int j = 0; j < B_N; ++j) if (m[j] == got && j != s_learn) m[j] = m[s_learn]; m[s_learn] = got; PutMap(m); SettingsSave(); s_learn = -1; s_heldLearn = 1; MenuRefresh("Saved."); } }
    { static int was[3] = {g_cfg.padMapLo, g_cfg.padMapHi, g_cfg.padSwapAB}; const int is[3] = {g_cfg.padMapLo, g_cfg.padMapHi, g_cfg.padSwapAB}; if (memcmp(was, is, sizeof was)) { memcpy(was, is, sizeof was); s_heldLearn = 1; } }      // a button that is held while its job changes does nothing until it was let go (A that swaps A and B would be B at once, and leave the page)
    if (s_learn >= 0 || s_heldLearn) { bool any = false; for (int i = 0; i < B_N; ++i) any |= am[i] > .5f; if (!any && s_learn < 0) s_heldLearn = 0; memset(am, 0, sizeof am); st.lx = st.ly = st.rx = st.ry = 0; }
    int m[B_N]; Map(m); XINPUT_GAMEPAD g = {}; for (int i = 0; i < B_N; ++i) { float a = am[m[i]]; if (i == B_LT || i == B_RT) { a = m[i] == B_LT || m[i] == B_RT ? (a <= g_cfg.padDeadT ? 0 : (a - g_cfg.padDeadT) / std::max(.05f, 1 - g_cfg.padDeadT)) : a; (i == B_LT ? g.bLeftTrigger : g.bRightTrigger) = (BYTE)lroundf(std::min(1.f, a) * 255); } else if (a > (m[i] == B_LT || m[i] == B_RT ? std::max(.35f, g_cfg.padDeadT) : .5f)) g.wButtons |= kBit[i]; }
    Stick(st.lx, st.ly, g_cfg.padDeadL, 0); Stick(st.rx, st.ry, g_cfg.padDeadR, g_cfg.padCurve); if (g_cfg.padInvertY && !MenuOpen()) st.ry = -st.ry; g.sThumbLX = S16(st.lx); g.sThumbLY = S16(st.ly); g.sThumbRX = S16(st.rx); g.sThumbRY = S16(st.ry);
    if (memcmp(&g, &s_out, sizeof g)) { s_out = g; ++s_packet; }
    Gyro(); Center(st);
    if (UObj* p = Player()) {      // speeds, the curve and aim assist are the game's own numbers
        static const Field in = FieldIn("PlayerController", "PlayerInput"); UObj* q = in.ok() ? p->At<UObj*>(in.off) : nullptr;
        if (q && IsA(q, "GamepadPlayerInput")) { static UObj* of = nullptr; static float was[4], map[5]; static const Field v[4] = {FieldIn("GamepadPlayerInput", "YawMaxVel"), FieldIn("GamepadPlayerInput", "YawFinalVel"), FieldIn("GamepadPlayerInput", "PitchMaxVel"), FieldIn("GamepadPlayerInput", "PitchFinalVel")}, a = FieldIn("GamepadPlayerInput", "AnalogInputMap"), lock = FieldIn("GamepadPlayerInput", "SoftLockOn"), stick = FieldIn("GamepadPlayerInput", "StickyTargetOn");
            if (v[0].ok() && v[3].ok() && a.ok()) { if (q != of) { of = q; for (int i = 0; i < 4; ++i) was[i] = q->At<float>(v[i].off); memcpy(map, &q->At<float>(a.off), 20); static bool told = false; if (!told) { told = true; Log("The game's stick: across %.0f to %.0f, up and down %.0f to %.0f, map %.2f %.2f %.2f %.2f kind %d", was[0], was[1], was[2], was[3], map[0], map[1], map[2], map[3], *(uint8_t*)&map[4]); } }
                for (int i = 0; i < 4; ++i) q->At<float>(v[i].off) = was[i] * (i < 2 ? g_cfg.padSensX : g_cfg.padSensY); if (g_cfg.padCurve == 3) memcpy(&q->At<float>(a.off), map, 17); else { float* w = &q->At<float>(a.off); w[0] = 0; w[1] = 0; w[2] = 1; w[3] = 0; *(uint8_t*)&w[4] = 0; } }
            if (!g_cfg.aimAssist) for (auto& f : {lock, stick}) if (f.ok()) q->At<uint32_t>(f.off) &= ~f.mask; }
        if (q && g_cfg.rawMouse) { static const Field sm = FieldIn("PlayerInput", "MouseSmoothingMode"), ac = FieldIn("PlayerInput", "MouseAccelThreshold"); if (sm.ok()) q->At<uint8_t>(sm.off) = 0; if (ac.ok()) q->At<float>(ac.off) = 0; } }
}
static DWORD WINAPI My_GetState(DWORD i, XINPUT_STATE* s) { if (!s) return ERROR_BAD_ARGUMENTS; memset(s, 0, sizeof *s); if (i || !s_there) return ERROR_DEVICE_NOT_CONNECTED; s->dwPacketNumber = s_packet; if (s_use == 1) s->Gamepad = s_out; return ERROR_SUCCESS; }
static DWORD WINAPI My_SetState(DWORD i, XINPUT_VIBRATION* v) { if (i || s_cur < 0 || s_cur >= (int)s_pads.size()) return ERROR_DEVICE_NOT_CONNECTED; const float k = s_use == 1 ? std::max(0.f, std::min(2.f, g_cfg.rumble)) : 0.f; SDL_RumbleGamepad(s_pads[s_cur].gc, (Uint16)std::min(65535.f, v->wLeftMotorSpeed * k), (Uint16)std::min(65535.f, v->wRightMotorSpeed * k), 4000); return ERROR_SUCCESS; }
static bool Ordinal(WORD ord, void* hook) {
    auto base = (uint8_t*)GetModuleHandleW(nullptr); auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) { if (_stricmp((const char*)(base + imp->Name), "xinput1_3.dll")) continue; auto t = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk), n = (IMAGE_THUNK_DATA*)(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk)); for (; n->u1.AddressOfData; ++n, ++t) if (IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) && IMAGE_ORDINAL(n->u1.Ordinal) == ord) return WriteMem(&t->u1.Function, &hook, 4); }
    return false; }
void InputEarly() { if (!g_cfg.pad) return; const bool a = Ordinal(2, (void*)&My_GetState), b = Ordinal(3, (void*)&My_SetState); Log("Controllers go through the mod (%d %d)", a, b); }
void PadOut(int* o) { o[0] = s_out.wButtons; o[1] = s_out.bLeftTrigger; o[2] = s_out.bRightTrigger; o[3] = s_out.sThumbLX; o[4] = s_out.sThumbLY; o[5] = s_out.sThumbRX; o[6] = s_out.sThumbRY; }
void PadInfo(FILE* f) { { extern bool GamePaused(); extern volatile DWORD g_pauseDrawn; fprintf(f, "paused %d, the menu was drawn %ld ms ago, a page is open %d\n", GamePaused(), g_pauseDrawn ? (long)(GetTickCount() - g_pauseDrawn) : -1, MenuOpen()); } { const DWORD t = GetTickCount(); fprintf(f, "keys used %ld ms ago, the controller %ld; down now:", s_keys ? (long)(t - s_keys) : -1, s_padUsed ? (long)(t - s_padUsed) : -1); for (int k = 1; k < 0xFF; ++k) if (GetAsyncKeyState(k) & 0x8000) fprintf(f, " %02x", k); fprintf(f, "; the mouse moved: %d\n", s_use == 1 && MouseMoved()); } for (size_t i = 0; i < s_pads.size(); ++i) fprintf(f, "%s%s, %s, gyro %d\n", (int)i == s_cur ? "* " : "  ", s_pads[i].name.c_str(), kStyle[s_pads[i].style], s_pads[i].gyro); fprintf(f, "in use %ld, prompts %s, out %04x L %d R %d stick %d %d / %d %d, turned %.2f %.2f, calibration %d\n", s_use, kStyle[PadStyleShown()], s_out.wButtons, s_out.bLeftTrigger, s_out.bRightTrigger, s_out.sThumbLX, s_out.sThumbLY, s_out.sThumbRX, s_out.sThumbRY, g_gyroSum[0], g_gyroSum[1], g_calibrating); if (UObj* p = Player()) { int* r = &p->At<int>(0x1e4); fprintf(f, "view pitch %.2f yaw %.2f\n", (int16_t)r[0] * 360. / 65536, (r[1] & 65535) * 360. / 65536); } }

// ------------------------------------------------------------------ tests: a controller made in SDL itself, moved by the harness' commands, goes the same way as a real one
int g_rumbles = 0, g_rumbleMost = 0; static bool SDLCALL TestRumble(void* u, Uint16 l, Uint16 r) { if (l || r) { ++g_rumbles; g_rumbleMost = std::max<int>(g_rumbleMost, std::max(l, r)); } Log("Test controller %s: vibration %u / %u", (const char*)u, l, r); return true; }
static void TestPad() {
    static int have = 0; static SDL_JoystickID id = 0; if (g_sdlTest != have) { have = g_sdlTest; if (id) { SDL_DetachVirtualJoystick(id); id = 0; }
        static const struct { Uint16 v, p; const char* n; } k[4] = {{0x045e, 0x0b12, "Test Xbox"}, {0x054c, 0x09cc, "Test DualShock 4"}, {0x054c, 0x0ce6, "Test DualSense"}, {0x057e, 0x2009, "Test Switch Pro"}};
        if (have >= 1 && have <= 4) { SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d); auto& q = k[have - 1]; d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT; d.vendor_id = q.v; d.product_id = q.p; d.name = q.n; d.userdata = (void*)q.n; d.Rumble = TestRumble; static const SDL_VirtualJoystickSensorDesc s[2] = {{SDL_SENSOR_GYRO, 250.f}, {SDL_SENSOR_ACCEL, 250.f}}; if (have > 1) { d.nsensors = 2; d.sensors = s; } id = SDL_AttachVirtualJoystick(&d); Log("%s plugged in%s", q.n, id ? "" : ": failed"); } }
    if (!id) return; SDL_Joystick* j = SDL_GetJoystickFromID(id); if (!j) return; XINPUT_GAMEPAD g = {}; RemotePad(g);
    static const struct { WORD x; SDL_GamepadButton b; } b[] = {{0x1000, SDL_GAMEPAD_BUTTON_SOUTH}, {0x2000, SDL_GAMEPAD_BUTTON_EAST}, {0x4000, SDL_GAMEPAD_BUTTON_WEST}, {0x8000, SDL_GAMEPAD_BUTTON_NORTH}, {0x100, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {0x200, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {0x20, SDL_GAMEPAD_BUTTON_BACK}, {0x10, SDL_GAMEPAD_BUTTON_START}, {1, SDL_GAMEPAD_BUTTON_DPAD_UP}, {2, SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {4, SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {8, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}, {0x40, SDL_GAMEPAD_BUTTON_LEFT_STICK}, {0x80, SDL_GAMEPAD_BUTTON_RIGHT_STICK}};
    for (auto& q : b) SDL_SetJoystickVirtualButton(j, q.b, (g.wButtons & q.x) != 0); auto neg = [](SHORT v) { return (Sint16)(v < -32767 ? 32767 : -v); }; SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_LEFTX, g.sThumbLX); SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_LEFTY, neg(g.sThumbLY)); SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_RIGHTX, g.sThumbRX); SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_RIGHTY, neg(g.sThumbRY)); SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, (Sint16)(g.bLeftTrigger * 257 - 32768)); SDL_SetJoystickVirtualAxis(j, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, (Sint16)(g.bRightTrigger * 257 - 32768));
    if (g_sdlTest > 1) { float w[3], a[3]; for (int i = 0; i < 3; ++i) { w[i] = g_gyroTest[i] * 0.01745329f; a[i] = g_gyroGravity[i] * SDL_STANDARD_GRAVITY; } const Uint64 t = SDL_GetTicksNS(); SDL_SendJoystickVirtualSensorData(j, SDL_SENSOR_ACCEL, t, a, 3); SDL_SendJoystickVirtualSensorData(j, SDL_SENSOR_GYRO, t, w, 3); } }
