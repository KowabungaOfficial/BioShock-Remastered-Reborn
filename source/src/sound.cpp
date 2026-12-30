// The echo of the rooms. In 2007 every zone of a level said what kind of room it is (a room, tiles, a hall, a cathedral), and the sound engine had one reverb for each kind. The Remaster still sorts every sound
// by the zone it comes from, and still has the numbers of the four reverbs in its files, but the newer sound library it uses no longer has that kind of reverb, so the step was left out. With it went the
// balance: a reverb of 2007 let what goes through it out louder, so that music and radio voices, which never went through one, sat lower than now. It is put back here at the same place, with the same
// calculation (Freeverb by Jezar at Dreampoint, which is in the public domain and is what the library of 2007 had) and with the game's own numbers.
#include "engine.h"
#include "sound.h"
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
#include <mmdeviceapi.h>
#include <algorithm>
#include <atomic>
#include <string>
#include <vector>
// ------------------------------------------------------------------ what is needed of FMOD Ex 4.44
struct FSystem; struct FGroup; struct FDsp; struct DspState { FDsp* inst; void* data; unsigned short speakers; };
typedef int (__stdcall* ReadT)(DspState*, float*, float*, unsigned, int, int); typedef int (__stdcall* StateT)(DspState*);
struct DspDesc { char name[32]; unsigned version; int channels; StateT create, release, reset; ReadT read; void* setPosition; int params; void* paramDesc; void *setParam, *getParam, *config; int cw, ch; void* user; };
static int (__stdcall *f_createDSP)(FSystem*, DspDesc*, FDsp**), (__stdcall *f_addDSP)(FGroup*, FDsp*, void**), (__stdcall *f_bypass)(FDsp*, bool), (__stdcall *f_format)(FSystem*, int*, int*, int*, int*, int*, int*), (__stdcall *f_channels)(FGroup*, int*), (__stdcall *f_release)(FDsp*), (__stdcall *f_remove)(FDsp*), (__stdcall *f_version)(FSystem*, unsigned*);
static bool Library() {
    static int ok = -1; if (ok >= 0) return ok != 0; HMODULE m = GetModuleHandleW(L"fmodex.dll"); if (!m) return false; ok = 1; auto Get = [&](const char* n) { void* p = (void*)GetProcAddress(m, n); if (!p) { ok = 0; Log("The sound library has no %s", n); } return p; };
    *(void**)&f_createDSP = Get("?createDSP@System@FMOD@@QAG?AW4FMOD_RESULT@@PAUFMOD_DSP_DESCRIPTION@@PAPAVDSP@2@@Z"); *(void**)&f_addDSP = Get("?addDSP@ChannelGroup@FMOD@@QAG?AW4FMOD_RESULT@@PAVDSP@2@PAPAVDSPConnection@2@@Z"); *(void**)&f_bypass = Get("?setBypass@DSP@FMOD@@QAG?AW4FMOD_RESULT@@_N@Z");
    *(void**)&f_format = Get("?getSoftwareFormat@System@FMOD@@QAG?AW4FMOD_RESULT@@PAHPAW4FMOD_SOUND_FORMAT@@00PAW4FMOD_DSP_RESAMPLER@@0@Z"); *(void**)&f_channels = Get("?getNumChannels@ChannelGroup@FMOD@@QAG?AW4FMOD_RESULT@@PAH@Z"); *(void**)&f_release = Get("?release@DSP@FMOD@@QAG?AW4FMOD_RESULT@@XZ"); *(void**)&f_remove = Get("?remove@DSP@FMOD@@QAG?AW4FMOD_RESULT@@XZ"); *(void**)&f_version = Get("?getVersion@System@FMOD@@QAG?AW4FMOD_RESULT@@PAI@Z"); return ok != 0; }
// ------------------------------------------------------------------ Freeverb
struct Room { float size, damp, wet, dry, width, mode; };      // as the game's settings have it
struct Comb { std::vector<float> b; int i = 0; float store = 0; }; struct Pass { std::vector<float> b; int i = 0; };
struct Verb {
    Comb c[2][8]; Pass a[2][4]; Room room = {}; int kind = 0, quiet = 0; double in2 = 0, out2 = 0; long long n = 0; int chans = 0;      // in2, out2, n: for tests
    void Start(int rate) { static const int kC[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, kA[4] = {556, 441, 341, 225}; const double k = rate > 8000 ? rate / 44100. : 1; for (int s = 0; s < 2; ++s) { for (int i = 0; i < 8; ++i) c[s][i].b.assign((size_t)lround((kC[i] + 23 * s) * k), 0.f); for (int i = 0; i < 4; ++i) a[s][i].b.assign((size_t)lround((kA[i] + 23 * s) * k), 0.f); } }
    void Clear() { for (auto& s : c) for (auto& x : s) { std::fill(x.b.begin(), x.b.end(), 0.f); x.store = 0; } for (auto& s : a) for (auto& x : s) std::fill(x.b.begin(), x.b.end(), 0.f); }
    float One(int s, float in, float feed, float damp) { float o = 0; for (auto& x : c[s]) { float& p = x.b[x.i]; const float y = p; x.store = y * (1 - damp) + x.store * damp; p = in + x.store * feed; if (++x.i >= (int)x.b.size()) x.i = 0; o += y; } for (auto& x : a[s]) { float& p = x.b[x.i]; const float y = p; p = o + y * .5f; if (++x.i >= (int)x.b.size()) x.i = 0; o = y - o; } return o; }
    void Run(const float* in, float* out, unsigned len, int ch) {
        const float feed = room.size * .28f + .7f, damp = room.damp * .4f, wet = room.wet * 3, w1 = wet * (room.width / 2 + .5f), w2 = wet * ((1 - room.width) / 2), dry = room.dry * 2; chans = ch;
        bool any = false; for (unsigned i = 0; i < len * ch && !any; ++i) any = fabsf(in[i]) > 1e-7f; if (any) quiet = 0; else if (quiet > 6) { memset(out, 0, len * ch * sizeof(float)); return; }      // nothing to hear, and the echo is over
        const unsigned old = _mm_getcsr(); _mm_setcsr(old | 0x8040); double e = 0;      // numbers next to zero are slow
        for (unsigned i = 0; i < len; ++i, in += ch, out += ch) {
            float l = in[0], r = ch > 1 ? in[1] : in[0]; if (ch >= 4) for (int k = ch >= 6 ? 4 : 2; k + 1 < ch; k += 2) { l += in[k]; r += in[k + 1]; } if (ch >= 6) { l += in[2] * .7071f; r += in[2] * .7071f; }      // left, right, middle, bass, then the pairs behind and beside
            const float x = (l + r) * .015f, a0 = One(0, x, feed, damp), a1 = One(1, x, feed, damp), ol = a0 * w1 + a1 * w2, or_ = a1 * w1 + a0 * w2; e += a0 * a0 + a1 * a1;
            if (g_measure) { for (int k = 0; k < ch; ++k) in2 += in[k] * in[k]; } if (ch == 1) out[0] = in[0] * dry + (ol + or_) * .5f; else { for (int k = 0; k < ch; ++k) out[k] = in[k] * dry; out[0] += ol; out[1] += or_; if (ch >= 4) for (int k = ch >= 6 ? 4 : 2; k + 1 < ch; k += 2) { out[k] += ol * .7f; out[k + 1] += or_ * .7f; } }
            if (g_measure) { for (int k = 0; k < ch; ++k) out2 += out[k] * out[k]; ++n; } }
        _mm_setcsr(old); if (!any) { if (e / len < 1e-12) ++quiet; if (quiet == 6) { Clear(); ++quiet; } } }
    static volatile bool g_measure; };
volatile bool Verb::g_measure = false;
static Verb* s_making = nullptr; static Verb* s_verb[5]; static FDsp* s_dsp[5]; static int s_rate = 0; static UObj* s_dev = nullptr; static int s_on = -1; static std::string s_state;
static int __stdcall Cr(DspState* s) { s->data = s_making; return s_making ? 0 : 36; } static int __stdcall Re(DspState* s) { Verb* v = (Verb*)s->data; s->data = nullptr; for (int i = 0; i < 5; ++i) if (s_verb[i] == v) { s_verb[i] = nullptr; s_dsp[i] = nullptr; } delete v; return 0; }
static int __stdcall Rd(DspState* s, float* in, float* out, unsigned len, int ci, int co) { Verb* v = (Verb*)s->data; if (!v || ci != co || ci < 1) { if (ci == co) memcpy(out, in, len * ci * sizeof(float)); else memset(out, 0, len * co * sizeof(float)); return 0; } v->Run(in, out, len, ci); return 0; }
struct Kind { FGroup* all; FDsp* reverb; FGroup* a; FDsp* muffle; FGroup *b, *c; }; struct KindList { Kind* p; int n, max; };      // one for each kind of zone; the place of the reverb is still there
static UObj* Device() { return GV<UObj*>(0x11bd24f0); }
static const Room kRoom[4] = {{.25f, .2f, .2f, .8f, 1, 0}, {.25f, 1, .2f, .8f, 1, 0}, {.6f, .5f, .15f, .85f, 1, 0}, {1, .5f, .12f, .83f, 1, 0}};
static Room Setting(UObj* d, int k) { struct L { Room* p; int n, max; }; UObj* s = d->At<UObj*>(0xe0); static const Field f = FieldIn("FMODAudioSettings", "ReverbSettings"); Room r = kRoom[k - 1]; if (s && f.ok()) { const L& l = s->At<L>(f.off); if (l.n >= k && l.n < 40) r = l.p[k - 1]; } auto C = [](float& x) { x = x >= 0 && x <= 1 ? x : x > 1 ? 1.f : 0.f; }; C(r.size); C(r.damp); C(r.wet); C(r.dry); C(r.width); return r; }
void SoundDeviceTick();
void SoundReverbTick() {
    SoundDeviceTick();
    static DWORD last = 0; const DWORD t = GetTickCount(); if (t - last < 500 && s_on == g_cfg.reverb) return; last = t; UObj* d = Device(); if (!d || !Library()) return; FSystem* sys = d->At<FSystem*>(0x104); KindList& l = d->At<KindList>(0x6c); if (!sys || !l.p || l.n < 5 || l.n > 8) return; SoundHold hold(d); int made = 0;
    for (int k = 1; k < 5; ++k) if (!l.p[k].reverb && l.p[k].all) { if (!g_cfg.reverb) continue; if (!s_rate) { int fm, oc, ic, bits; int rs; if (f_format(sys, &s_rate, &fm, &oc, &ic, &rs, &bits)) s_rate = 48000; } Verb* v = new Verb; v->kind = k; v->room = Setting(d, k); v->Start(s_rate); DspDesc q = {}; strcpy(q.name, "Reverb of 2007"); q.create = &Cr; q.release = &Re; q.read = &Rd; s_making = v; FDsp* p = nullptr; int e = f_createDSP(sys, &q, &p); s_making = nullptr; if (e || !p) { static bool said = false; if (!said) Log("The reverb cannot be made (%d)", e); said = true; if (e) delete v; return; }
        if ((e = f_addDSP(l.p[k].all, p, nullptr))) { Log("The reverb cannot be put in (%d)", e); f_release(p); return; } s_verb[k] = v; s_dsp[k] = l.p[k].reverb = p; f_bypass(p, false); ++made; }
    if (made) { unsigned ver = 0; f_version(sys, &ver); Log("The rooms have their echo again: %d kinds of room, %d Hz, sound library %x", made, s_rate, ver); }
    if (s_on != g_cfg.reverb || made) { s_on = g_cfg.reverb; for (int k = 1; k < 5; ++k) if (s_dsp[k] && l.p[k].reverb == s_dsp[k]) f_bypass(s_dsp[k], !g_cfg.reverb); } (void)s_dev; }
void SoundReverbNote(FILE* f, int ms) {      // echo <ms>: how much sound went through each reverb, and how much louder it came out
    UObj* d = Device(); if (!d || !Library()) { fprintf(f, "no sound\n"); return; } KindList& l = d->At<KindList>(0x6c); for (auto* v : s_verb) if (v) { v->in2 = v->out2 = 0; v->n = 0; } Verb::g_measure = true; Sleep(ms); Verb::g_measure = false; static const char* kN[5] = {"none", "room", "tiles", "hall", "cathedral"};
    for (int k = 0; k < l.n && k < 5; ++k) { int a = 0, b = 0, c = 0; f_channels(l.p[k].a, &a); f_channels(l.p[k].b, &b); f_channels(l.p[k].c, &c); fprintf(f, "%s: %d %d %d sounds", kN[k], a, b, c); if (Verb* v = s_verb[k]) fprintf(f, "; %.2f s of %d channels at %d Hz, level in %.5f, out %.5f; size %g damp %g wet %g dry %g width %g", (double)v->n / s_rate, v->chans, s_rate, v->n ? sqrt(v->in2 / v->n) : 0, v->n ? sqrt(v->out2 / v->n) : 0, v->room.size, v->room.damp, v->room.wet, v->room.dry, v->room.width); fprintf(f, "\n"); } fprintf(f, "%d channels at most\n", d->At<int>(0xf0)); }
// ------------------------------------------------------------------ tests: what is heard, as a file (heard_<name>.wav)
static std::vector<float> s_tape; static std::atomic<int> s_left{0}; static int s_tapeCh = 0;
static int __stdcall Tape(DspState*, float* in, float* out, unsigned len, int ci, int co) { if (ci == co) memcpy(out, in, len * ci * sizeof(float)); else memset(out, 0, len * co * sizeof(float)); if (s_left > 0) { s_tapeCh = ci; const int n = std::min<int>(len, s_left); s_tape.insert(s_tape.end(), in, in + n * ci); s_left -= n; } return 0; }
void SoundTape(FILE* f, const std::string& name, int ms) {
    UObj* d = Device(); if (!d || !Library()) { fprintf(f, "no sound\n"); return; } static FDsp* p = nullptr; if (!p) { SoundHold hold(d); DspDesc q = {}; strcpy(q.name, "tape"); q.read = &Tape; if (f_createDSP(d->At<FSystem*>(0x104), &q, &p) || f_addDSP(d->At<FGroup*>(0xec), p, nullptr)) { fprintf(f, "no tape\n"); return; } }
    if (!s_rate) s_rate = 48000; s_tape.clear(); s_tape.reserve((size_t)(s_rate * (ms / 1000. + 1) * 8)); s_left = (int)(s_rate * (ms / 1000.)); for (int i = 0; i < ms / 10 + 300 && s_left > 0; ++i) Sleep(10); s_left = 0; Sleep(60); FILE* o = _wfopen((g_modDir + L"heard_" + std::wstring(name.begin(), name.end()) + L".wav").c_str(), L"wb"); if (!o) return;
    const int ch = std::max(1, s_tapeCh); const uint32_t n = (uint32_t)s_tape.size() * 2; struct { char r[4]; uint32_t s; char w[8]; uint32_t fs; uint16_t tag, ch; uint32_t rate, bps; uint16_t al, bits; char d[4]; uint32_t n; } h = {{'R', 'I', 'F', 'F'}, n + 36, {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '}, 16, 1, (uint16_t)ch, (uint32_t)s_rate, (uint32_t)s_rate * ch * 2, (uint16_t)(ch * 2), 16, {'d', 'a', 't', 'a'}, n}; fwrite(&h, 1, 44, o);
    float top = 0; double e = 0; std::vector<int16_t> w(s_tape.size()); for (size_t i = 0; i < w.size(); ++i) { const float x = s_tape[i]; top = std::max(top, fabsf(x)); e += x * x; w[i] = (int16_t)lrintf(std::max(-1.f, std::min(1.f, x)) * 32767); } fwrite(w.data(), 2, w.size(), o); fclose(o); fprintf(f, "%zu samples, %d channels, highest %.3f, level %.5f\n", w.size() / ch, ch, top, w.empty() ? 0 : sqrt(e / w.size())); }

// ------------------------------------------------------------------ the device the sound comes out of. The game notices when one is plugged in or out, but not when another one is chosen in Windows: it went on playing on the old one until the next start.
static const GUID kEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}}, kIEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}}, kMeter = {0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64}};
struct Meter : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*) = 0; };      // (the first of IAudioMeterInformation)
static volatile LONG s_moved = 0; int g_soundMoves = 0;
static std::wstring DefaultDevice(IMMDeviceEnumerator* e, float* loud = nullptr) { std::wstring r; IMMDevice* d = nullptr; LPWSTR id = nullptr; if (e && SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d)) && d) { if (SUCCEEDED(d->GetId(&id)) && id) { r = id; CoTaskMemFree(id); } if (loud) { Meter* m = nullptr; if (SUCCEEDED(d->Activate(kMeter, CLSCTX_ALL, nullptr, (void**)&m)) && m) { m->GetPeakValue(loud); m->Release(); } } d->Release(); } return r; }
static DWORD WINAPI DeviceWatch(void*) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 0; IMMDeviceEnumerator* e = nullptr; if (FAILED(CoCreateInstance(kEnumerator, nullptr, CLSCTX_ALL, kIEnumerator, (void**)&e)) || !e) { CoUninitialize(); return 0; } std::wstring was = DefaultDevice(e);
    for (;;) { Sleep(1500); const std::wstring now = DefaultDevice(e); if (now.empty() || now == was) continue; was = now; Sleep(300); InterlockedExchange(&s_moved, 1); } }
static int (__stdcall *f_drivers)(FSystem*, int*), (__stdcall *f_driver)(FSystem*, int*), (__stdcall *f_setDriver)(FSystem*, int), (__stdcall *f_driverInfo)(FSystem*, int, char*, int, GUID*);
static bool Drivers() { static int ok = -1; if (ok >= 0) return ok != 0; HMODULE m = GetModuleHandleW(L"fmodex.dll"); if (!m) return false; *(void**)&f_drivers = (void*)GetProcAddress(m, "?getNumDrivers@System@FMOD@@QAG?AW4FMOD_RESULT@@PAH@Z"); *(void**)&f_driver = (void*)GetProcAddress(m, "?getDriver@System@FMOD@@QAG?AW4FMOD_RESULT@@PAH@Z"); *(void**)&f_setDriver = (void*)GetProcAddress(m, "?setDriver@System@FMOD@@QAG?AW4FMOD_RESULT@@H@Z"); *(void**)&f_driverInfo = (void*)GetProcAddress(m, "?getDriverInfo@System@FMOD@@QAG?AW4FMOD_RESULT@@HPADHPAUFMOD_GUID@@@Z"); ok = f_drivers && f_driver && f_setDriver && f_driverInfo; return ok != 0; }
static void Follow() {      // the list is read again: the one chosen in Windows is always its first
    UObj* d = Device(); if (!d || !Drivers()) return; FSystem* sys = d->At<FSystem*>(0x104); if (!sys) return; SoundHold hold(d); int n = 0, at = -1; f_drivers(sys, &n); f_driver(sys, &at); if (n < 1) return; if (at == 0 && n > 1) f_setDriver(sys, 1); const int e = f_setDriver(sys, 0); char name[128] = ""; f_driverInfo(sys, 0, name, 127, nullptr); ++g_soundMoves; Log("The sound goes to %s now (%d devices, %d)", name, n, e); }
void SoundDeviceTick() { static bool begun = false; if (!begun && Device()) { begun = true; if (HANDLE h = CreateThread(nullptr, 0, DeviceWatch, nullptr, 0, nullptr)) CloseHandle(h); } if (s_moved && Device()) { InterlockedExchange(&s_moved, 0); Follow(); } }
void SoundDeviceTest(FILE* f, const std::string& what) {      // sounddev [other|follow]: which devices there are, and how loud Windows' own one is right now
    UObj* d = Device(); if (!d || !Drivers()) { fprintf(f, "no sound\n"); return; } FSystem* sys = d->At<FSystem*>(0x104); int n = 0, at = -1; if (what == "other") { SoundHold hold(d); f_drivers(sys, &n); fprintf(f, "set to 1: %d\n", f_setDriver(sys, 1)); } if (what == "follow") { InterlockedExchange(&s_moved, 1); Sleep(1200); } { SoundHold hold(d); f_drivers(sys, &n); f_driver(sys, &at); for (int i = 0; i < n && i < 12; ++i) { char b[128] = ""; f_driverInfo(sys, i, b, 127, nullptr); fprintf(f, "%s%d %s\n", i == at ? "> " : "  ", i, b); } }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); IMMDeviceEnumerator* e = nullptr; CoCreateInstance(kEnumerator, nullptr, CLSCTX_ALL, kIEnumerator, (void**)&e); float top = 0; for (int i = 0; i < 40; ++i) { float v = 0; DefaultDevice(e, &v); top = std::max(top, v); Sleep(50); } if (e) e->Release(); CoUninitialize(); fprintf(f, "loudest on Windows' own device in 2 s: %.4f; followed %d times\n", top, g_soundMoves); }
