// The mod's pages in the game's own menu. The menu is a Flash film; the pages are added to a copy of the player's own film
// (menu_swf.h has only what is new), and here is what they show and what happens when something in them is chosen.
#include "engine.h"
#include "pictures.h"
const char* FilmsStatus();
#include "menu.h"
#include "menu_swf.h"
#include <math.h>
#include <algorithm>
#include <functional>

// ------------------------------------------------------------------ the film: the game's, with the mod's pages at its end
typedef std::vector<uint8_t> Bytes;
struct SwfTag { uint32_t type, at, body, len; };
static uint32_t U16(const uint8_t* p) { return p[0] | p[1] << 8; } static uint32_t U32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static bool NextTag(const Bytes& d, uint32_t& o, uint32_t end, SwfTag& t) {
    if (o + 2 > end) return false; const uint32_t h = U16(&d[o]); t.type = h >> 6; t.at = o; t.len = h & 63; o += 2; if (t.len == 63) { if (o + 4 > end) return false; t.len = U32(&d[o]); o += 4; }
    t.body = o; if (t.len > end - o) return false; o += t.len; return true; }
template <size_t N> static void Add(Bytes& o, const uint8_t (&b)[N]) { o.insert(o.end(), b, b + N); }
// The film is packed on the disk (zlib): a plain unpacker
struct Unpack {
    const uint8_t *p, *e; Bytes& o; uint64_t b = 0; int n = 0; bool bad = false; struct Huff { uint16_t fast[512]; uint16_t count[16], sym[320]; };
    void Fill() { while (n <= 48) { b |= (uint64_t)(p < e ? *p : 0) << n; if (p < e + 16) ++p; else { bad = true; return; } n += 8; } }
    uint32_t Bits(int k) { if (n < k) Fill(); const uint32_t v = (uint32_t)(b & ((1ull << k) - 1)); b >>= k; n -= k; return v; }
    static void Make(Huff& h, const uint8_t* len, int c) { memset(&h, 0, sizeof h); for (int i = 0; i < c; ++i) ++h.count[len[i]]; h.count[0] = 0; uint16_t at[16] = {}, code[16] = {}; for (int i = 1; i < 16; ++i) { at[i] = at[i - 1] + h.count[i - 1]; code[i] = (uint16_t)((code[i - 1] + h.count[i - 1]) << 1); }
        for (int i = 0; i < c; ++i) if (len[i]) { h.sym[at[len[i]]++] = (uint16_t)i; const int l = len[i]; uint32_t v = code[l]++, r = 0; if (l <= 9) { for (int k = 0; k < l; ++k) r |= (v >> k & 1) << (l - 1 - k); for (; r < 512; r += 1u << l) h.fast[r] = (uint16_t)(i << 4 | l); } } }
    int Sym(const Huff& h) { if (n < 16) Fill(); const uint16_t f = h.fast[b & 511]; if (f) { b >>= f & 15; n -= f & 15; return f >> 4; } int code = 0, first = 0, at = 0; for (int l = 1; l < 16; ++l) { code |= (int)(b & 1); b >>= 1; --n; const int c = h.count[l]; if (code - first < c) return h.sym[at + code - first]; at += c; first = (first + c) << 1; code <<= 1; } bad = true; return 256; }
    bool Run() {
        static const uint16_t lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577}; static const uint8_t lx[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0}, dx[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13}, ord[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        p += 2; bool last = false; static Huff L, D; while (!last && !bad) { last = Bits(1); const int t = Bits(2);
            if (t == 0) { Bits(n & 7); const uint32_t c = Bits(16); Bits(16); for (uint32_t i = 0; i < c && !bad; ++i) o.push_back((uint8_t)Bits(8)); continue; } if (t == 3) return false;
            uint8_t len[320]; int nl = 288, nd = 30; if (t == 1) { for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; for (int i = 0; i < 30; ++i) len[288 + i] = 5; }
            else { nl = Bits(5) + 257; nd = Bits(5) + 1; const int nc = Bits(4) + 4; uint8_t c[19] = {}; for (int i = 0; i < nc; ++i) c[ord[i]] = (uint8_t)Bits(3); Make(L, c, 19); for (int i = 0; i < nl + nd && !bad;) { const int s = Sym(L); if (s < 16) len[i++] = (uint8_t)s; else { int r; uint8_t v = 0; if (s == 16) { if (!i) return false; v = len[i - 1]; r = 3 + Bits(2); } else r = s == 17 ? 3 + Bits(3) : 11 + Bits(7); if (i + r > nl + nd) return false; while (r--) len[i++] = v; } } }
            Make(L, len, nl); Make(D, len + nl, nd);
            while (!bad) { const int s = Sym(L); if (s < 256) { o.push_back((uint8_t)s); continue; } if (s == 256) break; if (s > 285) return false; int c = lb[s - 257] + Bits(lx[s - 257]); const int q = Sym(D); if (q > 29) return false; const size_t back = db[q] + Bits(dx[q]); if (back > o.size()) return false; size_t f = o.size() - back; while (c--) { const uint8_t v = o[f++]; o.push_back(v); } } }
        return !bad; }
};
static bool Unpacked(Bytes& d) { if (d.size() < 100 || memcmp(d.data(), "CWS", 3)) return d.size() >= 100; Bytes o(d.begin(), d.begin() + 8); const uint32_t n = U32(&d[4]); if (n > 200000000u) return false; o.reserve(n + 64); Unpack u{d.data() + 8, d.data() + d.size(), o}; if (!u.Run() || o.size() != n) return false; o[0] = 'F'; d.swap(o); return true; }
static bool FilmWithPages(Bytes& d, Bytes& out) {
    if (!Unpacked(d) || memcmp(d.data(), "FWS", 3)) return false; uint32_t o = 8 + (5 + 4 * (d[8] >> 3) + 7) / 8; const uint32_t rate = o; o += 4; if (U16(&d[rate + 2]) != 38) return false;
    out.reserve(d.size() + 40000); out.assign(d.begin(), d.begin() + o); uint32_t frame = 1; std::vector<uint32_t> shown, always, gone, mine; SwfTag t; bool slot = false, end = false;
    { uint32_t q = 0; SwfTag g; const Bytes pg(kMenuPage, kMenuPage + sizeof kMenuPage); while (q < pg.size() && NextTag(pg, q, (uint32_t)pg.size(), g)) if (g.type == 26) mine.push_back(U16(&pg[g.body + 1])); }
    auto remove = [&](uint32_t depth) { const uint8_t r[4] = {(uint8_t)(28 << 6 | 2), 28 >> 2, (uint8_t)depth, (uint8_t)(depth >> 8)}; Add(out, r); };
    while (NextTag(d, o, (uint32_t)d.size(), t)) {
        const uint8_t* b = &d[t.body];
        if (frame == 36 && t.type == 28 && t.len >= 2 && std::find(gone.begin(), gone.end(), U16(b)) != gone.end()) continue;      // the mod's page before it has done that
        if (t.type == 26 && t.len > 3) { const uint32_t dep = U16(b + 1); if (std::find(shown.begin(), shown.end(), dep) == shown.end()) shown.push_back(dep); } else if (t.type == 28 && t.len >= 2) shown.erase(std::remove(shown.begin(), shown.end(), U16(b)), shown.end()); else if (t.type == 5 && t.len >= 4) shown.erase(std::remove(shown.begin(), shown.end(), U16(b + 2)), shown.end());
        if (t.type == 39 && t.len > 4 && U16(b) == 336) {      // the options page's list gets one entry more
            Bytes s(b, b + 4); uint32_t p = t.body + 4, f = 1; SwfTag q; while (NextTag(d, p, t.body + t.len, q)) { if (q.type == 1 && f++ == 3) { Add(s, kMenuSlot); slot = true; } s.insert(s.end(), &d[q.at], &d[q.body] + q.len); }
            const uint8_t h[6] = {(uint8_t)(39 << 6 | 63), 39 >> 2, (uint8_t)s.size(), (uint8_t)(s.size() >> 8), (uint8_t)(s.size() >> 16), 0}; Add(out, h); out.insert(out.end(), s.begin(), s.end()); continue; }
        if (t.type == 1) {
            if (frame == 1) { Add(out, kMenuDefs); Add(out, kMenuF1); always = shown; } else if (frame == 6) Add(out, kMenuF6);
            ++frame; out.insert(out.end(), &d[t.at], &d[t.body] + t.len); if (frame == 7) remove(70);
            if (frame == 36) {      // the mod's page: what every page keeps stays, or the counters would come back empty
                for (uint32_t x : shown) if (std::find(always.begin(), always.end(), x) == always.end()) { gone.push_back(x); remove(x); } for (uint32_t x : gone) shown.erase(std::remove(shown.begin(), shown.end(), x), shown.end());
                Add(out, kMenuPage); const uint8_t e[2] = {0x40, 0}; Add(out, e); for (uint32_t x : mine) remove(x); }
            continue; }
        if (t.type == 0) { const uint8_t e[2] = {0, 0}; Add(out, e); end = true; break; }
        out.insert(out.end(), &d[t.at], &d[t.body] + t.len);
    }
    if (!slot || !end || frame != 39 || mine.empty() || gone.empty()) return false;
    out[rate + 2] = 39; out[rate + 3] = 0; const uint32_t n = (uint32_t)out.size(); for (int i = 0; i < 4; ++i) out[4 + i] = (uint8_t)(n >> (8 * i)); return true;
}
static bool FilmWithHud(Bytes& d, Bytes& out) {      // the interface's film gets one function more, at the end of its only frame
    if (!Unpacked(d) || memcmp(d.data(), "FWS", 3)) return false; uint32_t o = 8 + (5 + 4 * (d[8] >> 3) + 7) / 8 + 4; out.reserve(d.size() + 4000); out.assign(d.begin(), d.begin() + o); SwfTag t; bool in = false;
    while (NextTag(d, o, (uint32_t)d.size(), t)) { if (t.type == 1 && !in) { const uint8_t r[4] = {(uint8_t)(28 << 6 | 2), 28 >> 2, 332 & 255, 332 >> 8}; Add(out, r); Add(out, kHudF1); in = true; }      // (and loses an empty plate left over above its edge, which a taller picture would show)
        out.insert(out.end(), &d[t.at], &d[t.body] + t.len); if (t.type == 0) break; }
    if (!in) return false; const uint32_t n = (uint32_t)out.size(); for (int i = 0; i < 4; ++i) out[4 + i] = (uint8_t)(n >> (8 * i)); return true; }
static bool ReadAll(const std::wstring& p, Bytes& b) { FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return false; fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); const bool ok = b.empty() || fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); return ok; }
static uint32_t Sum(const uint8_t* p, size_t n, uint32_t h = 2166136261u) { while (n--) h = (h ^ *p++) * 16777619u; return h; }
static std::wstring OwnFilm(const std::wstring& game, int which) {      // the copy with what is new in it; made again when the game's film or the new parts are other ones
    static std::wstring made[2]; static bool tried[2]; static const wchar_t* kN[2] = {L"menu", L"hud"}; if (tried[which]) return made[which];
    WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(game.c_str(), GetFileExInfoStandard, &a)) return made[which]; tried[which] = true;
    uint32_t h = Sum((uint8_t*)&a.nFileSizeLow, 4); h = Sum((uint8_t*)&a.ftLastWriteTime, 8, h); if (which) h = Sum(kHudF1, sizeof kHudF1, h); else { h = Sum(kMenuDefs, sizeof kMenuDefs, h); h = Sum(kMenuF1, sizeof kMenuF1, h); h = Sum(kMenuF6, sizeof kMenuF6, h); h = Sum(kMenuPage, sizeof kMenuPage, h); }
    const std::wstring dir = g_modDir + L"cache\\"; wchar_t n[40]; swprintf(n, 40, L"%ls-%08x.swf", kN[which], h); const std::wstring p = dir + n; if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return made[which] = p;
    Bytes d, o; if (!ReadAll(game, d) || !(which ? FilmWithHud(d, o) : FilmWithPages(d, o))) { Log("The %ls film is not the one the mod knows: it stays as it is", kN[which]); return made[which]; }
    CreateDirectoryW(dir.c_str(), nullptr); WIN32_FIND_DATAW fd; HANDLE q = FindFirstFileW((dir + kN[which] + L"-*.swf").c_str(), &fd); if (q != INVALID_HANDLE_VALUE) { do DeleteFileW((dir + fd.cFileName).c_str()); while (FindNextFileW(q, &fd)); FindClose(q); }
    FILE* f = _wfopen((p + L".tmp").c_str(), L"wb"); if (!f) return made[which]; const bool ok = fwrite(o.data(), 1, o.size(), f) == o.size(); fclose(f); if (ok && MoveFileExW((p + L".tmp").c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) made[which] = p; Log("The %ls film with the mod's part: %zu bytes", kN[which], o.size()); return made[which]; }
static HANDLE (WINAPI* o_CreateFileW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); static HANDLE (WINAPI* o_CreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static int WhichFilm(const wchar_t* n) { const size_t k = wcslen(n); return k >= 11 && !_wcsicmp(n + k - 11, L"pausePC.swf") ? 0 : k >= 9 && !_wcsicmp(n + k - 9, L"HUDPC.swf") ? 1 : -1; }
bool FilmRedirect(const wchar_t* n, std::wstring& to) { const int w = WhichFilm(n); if (w < 0) return false; to = OwnFilm(n, w); return !to.empty(); }
static HANDLE WINAPI Hk_CreateFileW(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES q, DWORD c, DWORD f, HANDLE t) { std::wstring to; if (n && !(a & GENERIC_WRITE) && FilmRedirect(n, to)) n = to.c_str(); return o_CreateFileW(n, a, s, q, c, f, t); }
static HANDLE WINAPI Hk_CreateFileA(LPCSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES q, DWORD c, DWORD f, HANDLE t) { if (n && !(a & GENERIC_WRITE)) { const size_t k = strlen(n); if (k >= 4 && !_stricmp(n + k - 4, ".swf")) { wchar_t w[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, n, -1, w, MAX_PATH); std::wstring to; if (FilmRedirect(w, to)) return o_CreateFileW(to.c_str(), a, s, q, c, f, t); } } return o_CreateFileA(n, a, s, q, c, f, t); }

// ------------------------------------------------------------------ calling the film
static UObj* s_gui = nullptr;
static bool Gui() { if (s_gui && IsA(s_gui, "FlashGUIController")) return true; s_gui = nullptr; int n = 0; UObj** o = Objects(&n); if (!ClassOf("FlashGUIController")) return false; for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])).find("FlashGUIController") != std::string::npos && IsA(o[i], "FlashGUIController")) { s_gui = o[i]; if (o[i]->At<int>(0x15c) > 0) return true; } return s_gui != nullptr; }
UObj* Movie(const char* name) { if (!Gui()) return nullptr; UObj** l = s_gui->At<UObj**>(0x158); const int n = s_gui->At<int>(0x15c); for (int i = 0; i < n && i < 40; ++i) if (l[i] && !_stricmp(ObjName(l[i]).c_str(), name)) return l[i]; return nullptr; }
void MovieList(FILE* f) { if (!Gui()) return; UObj** l = s_gui->At<UObj**>(0x158); const int n = s_gui->At<int>(0x15c); for (int i = 0; i < n && i < 40; ++i) if (l[i]) fprintf(f, "%s flags %x view %d,%d %dx%d root %p\n", ObjName(l[i]).c_str(), l[i]->At<int>(0x108), l[i]->At<int>(0x68), l[i]->At<int>(0x6c), l[i]->At<int>(0x70), l[i]->At<int>(0x74), l[i]->At<void*>(0x114)); }
bool FilmCursor(int* v, float* k) { UObj* m = Movie("Pause"); if (!m) return false; static const Field x = FieldIn("FlashMovie", "MouseX"), y = FieldIn("FlashMovie", "MouseY"), a = FieldIn("FlashMovie", "MouseXScale"), b = FieldIn("FlashMovie", "MouseYScale"); if (!x.ok() || !a.ok()) return false; v[0] = m->At<int>(x.off); v[1] = m->At<int>(y.off); k[0] = m->At<float>(a.off); k[1] = m->At<float>(b.off); return true; }
void FilmCursorTo(const int* v) { UObj* m = Movie("Pause"); static const Field x = FieldIn("FlashMovie", "MouseX"), y = FieldIn("FlashMovie", "MouseY"); if (m && x.ok() && y.ok()) { m->At<int>(x.off) = v[0]; m->At<int>(y.off) = v[1]; } }
void FilmsUsePad(bool on);
#define FILM(m, f, fmt, ...) ((void(__cdecl*)(UObj*, const char*, const char*, ...))G<void*>(0x10b33040))(m, f, fmt, ##__VA_ARGS__)

void FilmsUsePad(bool on) { if (!Gui()) return; if (UObj* q = s_gui->At<UObj*>(0xb4)) { uint32_t& v = q->At<uint32_t>(0xdc); v = on ? v | 1 : v & ~1u; } UObj** l = s_gui->At<UObj**>(0x158); const int n = s_gui->At<int>(0x15c); for (int i = 0; i < n && i < 40; ++i) if (l[i]) { FILM(l[i], "UseXBoxController", "%d", on ? 1 : 0); FILM(l[i], "SetPlatform", "%ls", on ? L"PLATFORM_XBOX360" : L"PLATFORM_PC"); } }
bool GamePaused() { UObj* m = Movie("Pause"); extern UObj* LevelInfoNow(); UObj* l = LevelInfoNow(); static const Field p = FieldIn("LevelInfo", "Pauser"); return (l && p.ok() && l->At<uint32_t>(p.off) != 0) || (m && !l); }
// ------------------------------------------------------------------ the pages
enum Kind { K_TOGGLE, K_CHOICE, K_SLIDER, K_ACTION, K_PAGE };
struct Opt { int v; const char* name; };
struct Item { Kind kind; const char* label; const char* key; const char* help; float lo = 0, hi = 1, step = 1; const char* fmt = nullptr; std::vector<Opt> opts; std::function<void()> act; float mul = 1; };
struct Page { const char* id; const char* title; const char* up; std::vector<Item> items; bool list; };
static std::vector<Page> s_pages; static Page* s_page = nullptr; static int s_sel = 0, s_top = 0; static const int kRows = 13;
static Item Tg(const char* l, const char* k, const char* h) { return {K_TOGGLE, l, k, h}; }
static Item Ch(const char* l, const char* k, const char* h, std::vector<Opt> o) { return {K_CHOICE, l, k, h, 0, 1, 1, nullptr, std::move(o)}; }
static Item Sl(const char* l, const char* k, float a, float b, float st, const char* fmt, const char* h, float mul = 1) { return {K_SLIDER, l, k, h, a, b, st, fmt, {}, nullptr, mul}; }
static Item Ac(const char* l, const char* h, std::function<void()> f) { return {K_ACTION, l, "", h, 0, 1, 1, nullptr, {}, std::move(f)}; }
static Item Pg(const char* l, const char* id) { return {K_PAGE, l, id, ""}; }
// Which textures are worn is settled when the game starts. What is chosen here waits for a restart, and the menu asks for it when the page is left
static int s_look = 1, s_fix = 1; static int* Later(const char* key) { return !strcmp(key, "textures") ? &s_look : !strcmp(key, "fixMaterials") ? &s_fix : nullptr; }
static bool Waits() { return s_look != g_cfg.textures || s_fix != g_cfg.fixMaterials; } static void AsNow() { s_look = g_cfg.textures; s_fix = g_cfg.fixMaterials; }
static float Val(const Item& i) { if (const int* v = Later(i.key)) return (float)*v; return (float)atof(SettingsGet(i.key).c_str()); }
static void Set(const char* key, const char* v) { if (int* w = Later(key)) *w = atoi(v); else SettingsSet(key, v); }
void MenuShow(const char* id); static void Draw();
static std::vector<std::wstring> s_text; static std::string s_titleNow, s_b0 = "BACK", s_b1 = "RESTORE DEFAULTS"; static std::string s_msg;
static const Settings kDefaults;
static void Restore(Page* p) { Settings was = g_cfg, def = kDefaults; for (auto& i : p->items) if (i.kind <= K_SLIDER) { g_cfg = def; const std::string v = SettingsGet(i.key); g_cfg = was; Set(i.key, v.c_str()); was = g_cfg; } SettingsChanged(); SettingsSave(); }
void Original() {      // the picture as the game was sold
    g_cfg.renderScale = 100; g_cfg.aaMode = 1; g_cfg.deepColor = 0; g_cfg.reflections = 0; g_cfg.aniso = 4; g_cfg.shadowRes = 1024; g_cfg.shadowSoft = 0; g_cfg.shadowFar = 0; g_cfg.ao = 0; g_cfg.ssr = 0; g_cfg.drawDistance = 0; g_cfg.sharpLods = 0;
    for (const char* k : {"bloom", "dof", "fog", "indoorFog", "lightShafts", "sunRays", "heatHaze", "grading", "tint", "radialBlur", "gaussBlur", "screenBlood", "atmosphere", "softParticles", "headBob", "weaponSway", "camShake", "viewKick", "idleZoom", "autoCenter"}) SettingsSet(k, "1");
    for (const char* k : {"water", "exposure", "glare", "motionBlur", "godRays", "sharpen", "vignetteOn", "chromaOn", "grainOn", "halo", "flare", "lensDirt", "lensBend", "brightness", "vibrance", "temperature"}) SettingsSet(k, "0");
    g_cfg.contrast = g_cfg.saturation = g_cfg.gamma = 1.f; s_look = s_fix = 0; SettingsChanged(); SettingsSave(); }
std::vector<std::pair<int, std::string>> ResolutionList(); std::vector<int> RefreshList(); void DisplayApply(); void DisplayRevert(); void DisplayKeep(); void CalibrateGyro(); std::vector<std::pair<std::string, std::string>> RemapList(); void RemapStart(int i); void RemapReset(); void UpdateAnswer(int a); std::string PadName();
static DWORD s_keepUntil = 0; static std::string s_askFrom; static void AskRestart(); static void Restarts(bool yes);
static void Build() {
    s_pages.clear(); auto P = [&](const char* id, const char* t, const char* up, std::vector<Item> i, bool list = false) { s_pages.push_back({id, t, up, std::move(i), list}); };
    P("main", "REBORN OPTIONS", "", {Pg("DISPLAY", "display"), Pg("IMAGE QUALITY", "image"), Pg("SHADOWS AND LIGHTING", "light"), Pg("EFFECTS", "effects"), Pg("LENS AND FILM", "lens"), Pg("COLOR", "color"), Pg("CAMERA AND INTERFACE", "camera"), Pg("CONTROLLER", "pad"), Pg("GYRO AIMING", "gyro"), Pg("GAME, SOUND, UPDATES", "game")}, true);
    P("display", "DISPLAY", "main", {
        Ch("Display Mode", "displayMode", "Borderless looks the same as fullscreen and changes to other programs at once.", {{DM_FULLSCREEN, "FULLSCREEN"}, {DM_BORDERLESS, "BORDERLESS"}, {DM_WINDOWED, "WINDOWED"}}),
        {K_CHOICE, "Resolution", "res", "The size of the picture in Fullscreen and Windowed. Borderless always has the size of the desktop. Render Scale draws more or less than that."},
        {K_CHOICE, "Refresh Rate", "refresh", "For fullscreen. The others use the desktop's own rate."},
        Ch("Aspect Ratio", "aspect", "Automatic follows the shape of the screen. Any other shape gets black bars.", {{0, "AUTOMATIC"}, {43, "4:3"}, {1610, "16:10"}, {169, "16:9"}, {219, "21:9"}, {329, "32:9"}}),
        Ac("Apply Display Changes", "The changes above are made now. They go back by themselves if you do not keep them.", [] { DisplayApply(); s_keepUntil = GetTickCount() + 15000; MenuShow("keep"); }),
        Tg("Vertical Sync", "vsync", "No torn pictures; the frame rate stays at or under the screen's refresh rate."),
        Ch("Frame Rate Limit", "fpsLimit", "An even pace at the rate you choose.", {{0, "OFF"}, {30, "30"}, {40, "40"}, {48, "48"}, {60, "60"}, {72, "72"}, {75, "75"}, {90, "90"}, {100, "100"}, {117, "117"}, {120, "120"}, {138, "138"}, {144, "144"}, {165, "165"}, {237, "237"}, {240, "240"}}),
        Ch("Renderer (After a Restart)", "renderer", "Vulkan through DXVK is the default. The mod changes to DirectX 11 by itself if the graphics driver has no Vulkan 1.3.", {{0, "VULKAN"}, {1, "DIRECTX 11"}}),
        Tg("Performance Display (After a Restart)", "dxvkHud", "Frame rate, frame times and memory in the corner. Only with Vulkan."),
        Ac("Restart the Game Now", "Closes the game and starts it again. Save first: progress since the last save is lost.", [] { SettingsSave(); RestartGame(); })});
    P("image", "IMAGE QUALITY", "main", {
        Ch("Textures (After a Restart)", "textures", "", {{0, "REMASTER"}, {1, "REBORN"}, {2, "ORIGINAL 2007"}}),
        Sl("Render Scale", "renderScale", 50, 200, 10, "%.0f%%", "The size the world is drawn at. Above 100% is the cleanest picture there is, at a price. Below 100% is faster and softer. Text and menus always stay at full size."),
        Ch("Anti-Aliasing", "aaMode", "TAA is the smoothest in motion. SMAA works on each picture alone. FXAA is the game's own.", {{0, "OFF"}, {1, "FXAA"}, {2, "SMAA"}, {3, "TAA"}}),
        Sl("TAA Sharpness", "taaSharp", 0, 1, .05f, "%.0f%%", "How crisp the picture is after TAA.", 100), Tg("SMAA for New Edges in TAA", "taaSmaa", "Smooths what TAA has not seen before, such as what comes out from behind a corner."),
        Sl("Sharpening", "sharpen", 0, 1, .05f, "%.0f%%", "Extra sharpness with any anti-aliasing.", 100),
        Ch("Texture Filtering", "aniso", "Keeps floors and walls sharp at a flat angle.", {{0, "THE GAME'S"}, {2, "2x"}, {4, "4x"}, {8, "8x"}, {16, "16x"}}),
        Ch("Draw Distance", "drawDistance", "How far away small things, lights and effects are still drawn.", {{0, "THE GAME'S"}, {1, "FAR"}, {2, "HIGHEST"}}), Tg("Best Models at Any Distance", "sharpLods", "People and things keep their finest shape far away too."),
        Tg("Keep Textures Loaded", "streaming", "Textures are loaded in full from much further away, so that they do not sharpen in front of you."),
        Tg("Real Time Reflections", "realReflections", "Mirrors, water and polished floors show the room."), Tg("Full Size Reflections", "reflections", "The game draws reflections at half size. This draws them at the full size."), Tg("Water Ripples", "ripples", "Rings on the water where something touches it."), Tg("Reflective Water", "water", "Water mirrors the room around it. The game shows the same fixed picture in most of its water."), Sl("Reflective Water Strength", "waterStrength", .2f, 2, .1f, "%.0f%%", "", 100),
        Tg("Fix Wrong Textures (After a Restart)", "fixMaterials", "The remaster gives some things the wrong texture, or none. They get the right one out of the game's own files."), 
        Tg("Deep Color", "deepColor", "The world is drawn with more shades of each color, without bands in dark rooms and fog.")});
    P("light", "SHADOWS AND LIGHTING", "main", {
        Ch("Shadow Resolution", "shadowRes", "The size of the shadow maps. The game's own is 1024.", {{1024, "THE GAME'S"}, {2048, "2048"}, {4096, "4096"}, {8192, "8192"}}),
        Ch("Shadow Edges", "shadowSoft", "Smooth filters each shadow with many samples. Natural makes a shadow softer the further it is from what casts it.", {{0, "THE GAME'S"}, {1, "SMOOTH"}, {2, "NATURAL"}}),
        Sl("Shadow Softness", "shadowSize", .5f, 2, .1f, "%.0f%%", "How wide the soft edge is.", 100), Tg("Detailed Far Shadows", "shadowFar", "Shadows far away and of small things get a finer map too, not a few squares."),
        Tg("Ambient Occlusion", "ao", "Soft shade in corners and where things meet."), Sl("Ambient Occlusion Strength", "aoStrength", .2f, 2, .1f, "%.0f%%", "", 100),
        Tg("Screen Space Reflections", "ssr", "An addition: wet and polished floors also mirror what is on the screen."), Sl("Reflection Strength", "ssrStrength", .1f, 1, .05f, "%.0f%%", "", 100)});
    P("effects", "EFFECTS", "main", {
        Tg("Bloom", "bloom", "The glow around bright things."), Tg("Depth of Field", "dof", "The game blurs what is far away or close by in some scenes."), Tg("Fog", "fog", "The haze of the sea and of places outside."), Tg("Indoor Fog", "indoorFog", "The haze inside the rooms."), Tg("Atmospheric Effects", "atmosphere", "Dust, mist and steam in the air."),
        Tg("Light Shafts", "lightShafts", "The beams of lamps."), Tg("Sun Rays", "sunRays", "The rays of light that come down through the sea."), Tg("Sun Glare", "glare", "An addition: short rays around the strongest lights. The game itself has no glare."),
        Tg("Heat Haze and Distortion", "heatHaze", "Air that shimmers over fire, and water that bends what is behind it."), Tg("Eye Adaptation", "exposure", "An addition: the picture slowly gets brighter in the dark and darker in the light. No level of the game does it."), Tg("Color Tint", "tint", "Tints over the whole screen, such as the red of a wound or the green of gas."),
        Tg("Radial Blur", "radialBlur", "The streaks to the edges of the picture, as with a boost of speed."), Tg("Gaussian Blur", "gaussBlur", "The blur over the whole screen when you are dazed, drunk or in a menu."), Tg("Blood and Water on the Screen", "screenBlood", "Drops and splashes on the view."), Tg("Soft Particles", "softParticles", "Smoke has no hard line where it meets a wall."),
        Tg("Motion Blur", "motionBlur", "An addition: a short blur along the way things move."), Sl("Motion Blur Amount", "motionBlurAmount", .1f, 1, .05f, "%.0f%%", "", 100), Tg("God Rays", "godRays", "An addition: rays that spread from bright lights on the screen."), Sl("God Rays Amount", "godRaysAmount", .1f, 1, .05f, "%.0f%%", "", 100)});
    P("lens", "LENS AND FILM", "main", {
        Tg("Halo Glow", "halo", "An addition: a wide, soft halo around lights."), Tg("Lens Flare", "flare", "An addition: reflections of bright lights inside the lens."), Tg("Lens Dirt", "lensDirt", "An addition: dust on the lens that shows in front of bright lights."),
        Tg("Vignette", "vignetteOn", "Darker corners."), Sl("Vignette Amount", "vignette", .1f, 1, .05f, "%.0f%%", "", 100), Tg("Chromatic Aberration", "chromaOn", "Colored edges near the corners."), Sl("Chromatic Aberration Amount", "chroma", .1f, 1, .05f, "%.0f%%", "", 100),
        Tg("Film Grain", "grainOn", "The grain of a film."), Sl("Film Grain Amount", "grain", .1f, 1, .05f, "%.0f%%", "", 100), Tg("Lens Distortion", "lensBend", "The picture bends a little towards the edges.")});
    P("color", "COLOR", "main", {
        Tg("Color Grading", "grading", "Off: the values of this page have no effect. The game has no color grading of its own."),
        Sl("Brightness", "brightness", -.2f, .2f, .01f, "%+.0f", "", 100), Sl("Contrast", "contrast", .7f, 1.3f, .01f, "%.0f%%", "", 100), Sl("Gamma", "gamma", .6f, 1.6f, .02f, "%.2f", "Higher values lift the dark parts."), Sl("Saturation", "saturation", 0, 2, .05f, "%.0f%%", "", 100), Sl("Vibrance", "vibrance", -1, 1, .05f, "%+.0f%%", "Works most on pale colors.", 100), Sl("Color Temperature", "temperature", -1, 1, .05f, "%+.0f", "Higher is warmer.", 100),
        Ac("Restore the Original Look", "Everything the mod changes in the picture goes back to how the game was sold.", [] { Original(); if (Waits()) { AskRestart(); return; } s_msg = "The picture is the original one again."; Draw(); })});
    P("camera", "CAMERA AND INTERFACE", "main", {
        Sl("Field of View", "fov", 60, 130, 1, "%.0f", "Measured across a 16:9 screen, 100 is the game's own. Wider screens show more at the sides by themselves."), Sl("Weapon Field of View", "weaponFov", 0, 100, 5, "%.0f", "How far the hands and the weapon reach into the picture. 0 is the game's own."),
        Tg("Cutscene Field of View Lock", "fovLock", "Scenes that take your control away keep the field of view they were made with."), Ch("Look Centering", "autoCenter", "The view comes back to the horizon while you walk with a controller.", {{0, "OFF"}, {1, "NORMAL"}, {2, "SLOW"}}),
        Tg("Idle Animations", "idleZoom", "The hands play their idle animations, and the view moves with them, when you do nothing for a while."), Tg("Head Bob", "headBob", "The view moves with your steps."), Tg("Weapon Sway", "weaponSway", "The weapon sways and breathes in your hands. Off: it stands still until you use it."), Tg("Camera Shake", "camShake", "The view shakes with explosions and heavy steps."), Tg("Recoil and Hit Kick", "viewKick", "Shots and blows push the view."),
        Tg("Interface at the Screen's Sides", "hudSides", "On ultrawide screens health, weapons and messages go to the sides of the picture, without stretching."), Sl("Interface Size", "hudScale", .5f, 1.5f, .05f, "%.0f%%", "", 100)});
    P("pad", "CONTROLLER", "main", {
        Tg("Controller", "pad", "Xbox, PlayStation, Switch and most others, through SDL 3."), Ch("Button Prompts", "padPrompts", "Automatic shows the buttons of the controller in your hands.", {{0, "AUTOMATIC"}, {1, "XBOX"}, {2, "PLAYSTATION 4"}, {3, "PLAYSTATION 5"}, {4, "SWITCH"}}),
        Pg("Button Layout", "remap"), Tg("Swap A and B", "padSwapAB", "For Nintendo's layout, where A is on the right."),
        Sl("Look Speed Across", "padSensX", .2f, 3, .05f, "%.0f%%", "", 100), Sl("Look Speed Up and Down", "padSensY", .2f, 3, .05f, "%.0f%%", "", 100), Tg("Invert Look", "padInvertY", ""), Ch("Response Curve", "padCurve", "How the stick's way becomes speed.", {{0, "LINEAR"}, {1, "SMOOTH"}, {2, "STEEP"}, {3, "THE GAME'S"}}),
        Sl("Left Stick Dead Zone", "padDeadL", 0, .4f, .01f, "%.0f%%", "", 100), Sl("Right Stick Dead Zone", "padDeadR", 0, .4f, .01f, "%.0f%%", "", 100), Sl("Trigger Dead Zone", "padDeadT", 0, .6f, .02f, "%.0f%%", "", 100), Sl("Vibration", "rumble", 0, 1.5f, .1f, "%.0f%%", "", 100), Tg("Aim Assist", "aimAssist", "The game's soft lock on enemies, for controllers."),
        Tg("Raw Mouse", "rawMouse", "The mouse without acceleration or smoothing, neither Windows' nor the game's own, and the same everywhere.")});
    P("gyro", "GYRO AIMING", "main", {
        Ch("Gyro Aiming", "gyro", "Turn the controller to turn the view, like a mouse. While Aiming: with the left trigger held, or zoomed in.", {{0, "OFF"}, {1, "WHILE AIMING"}, {2, "ALWAYS"}}), Sl("Gyro Sensitivity", "gyroSens", .1f, 8, .1f, "%.2f", "1.00 turns the view exactly as far as the controller."), Sl("Vertical Share", "gyroVert", .2f, 2, .05f, "%.0f%%", "", 100),
        Ch("Gyro Space", "gyroSpace", "Player Space works however you hold the controller.", {{0, "PLAYER"}, {1, "WORLD"}, {2, "LOCAL YAW"}, {3, "LOCAL ROLL"}}), Tg("Slower With a Narrow View", "gyroAimScale", "Zooming in lowers the sensitivity in the same proportion."), Sl("Smoothing of Small Movements", "gyroSmooth", 0, 1, .05f, "%.0f%%", "", 100), Tg("Invert Across", "gyroInvertX", ""), Tg("Invert Up and Down", "gyroInvertY", ""),
        Ac("Gyro Calibration: Calibrate Now", "The gyro calibrates itself whenever the controller lies still. If the view drifts, put the controller on the table and choose this.", [] { CalibrateGyro(); s_msg = "Calibrating: leave the controller still for a few seconds."; Draw(); })});
    P("game", "GAME, SOUND, UPDATES", "main", {
        Tg("Room Echo of 2007", "reverb", "Halls and tiled rooms echo again, with the sounds around you louder than music and radio voices, as in 2007."), Tg("Film Sound of 2007", "filmSound", ""),
        Tg("Skip the Startup Movies", "skipIntros", "From the next start on."), Tg("Quick Start", "fastStart", "The game waits up to ten seconds for its launcher at every start. With this it does not wait when the launcher does not answer."), Tg("Backups of Saved Games", "saveBackups", "The last five saves are kept a second time in the folder Save Backups, next to the game's own saves."),
        Tg("Smooth Camera Animations", "smoothAnims", "Your steps, swings and the blows you take move the view with every picture. The game moves it 60 times a second, which stutters at high frame rates."),
        Tg("Look for Updates", "updates", "A few seconds after the start the mod asks GitHub for a newer version. Nothing is downloaded or installed unless you say yes.")});
    P("remap", "BUTTON LAYOUT", "pad", {}); P("keep", "KEEP THESE DISPLAY SETTINGS?", "display", {Ac("YES", "", [] { s_keepUntil = 0; DisplayKeep(); SettingsSave(); MenuShow("display"); }), Ac("NO", "", [] { s_keepUntil = 0; DisplayRevert(); MenuShow("display"); })}, true);
    P("again", "RESTART THE GAME?", "image", {Ac("YES", "", [] { Restarts(true); }), Ac("NO", "", [] { Restarts(false); })}, true);
    static const char kAsk[] = "Would you like to download and install the latest update?"; P("update", "UPDATE AVAILABLE", "", {Ac("YES", kAsk, [] { UpdateAnswer(1); }), Ac("NO", kAsk, [] { UpdateAnswer(0); }), Ac("NEVER SHOW AGAIN", kAsk, [] { UpdateAnswer(2); })}, true);
}
static bool Asks(const Page& p) { return !strcmp(p.id, "update") || !strcmp(p.id, "keep") || !strcmp(p.id, "again"); }      // a question, and not a page of settings
static Page* Find(const char* id) { for (auto& p : s_pages) if (!_stricmp(p.id, id)) return &p; return nullptr; }
static void Fill(Page* p) {      // what depends on the PC it runs on
    for (auto& i : p->items) if (!strcmp(i.key, "res")) { i.opts.clear(); static std::vector<std::string> keep; keep.clear(); auto l = ResolutionList(); keep.reserve(l.size()); for (auto& r : l) { keep.push_back(r.second); i.opts.push_back({r.first, keep.back().c_str()}); } }
        else if (!strcmp(i.key, "refresh")) { i.opts.clear(); static std::vector<std::string> keep; keep.clear(); auto l = RefreshList(); keep.reserve(l.size() + 1); keep.push_back("AUTOMATIC"); i.opts.push_back({0, keep[0].c_str()}); for (int r : l) { keep.push_back(std::to_string(r) + " Hz"); i.opts.push_back({r, keep.back().c_str()}); } }
    if (!strcmp(p->id, "remap")) { static std::vector<std::pair<std::string, std::string>> l; l = RemapList(); p->items.clear(); int k = 0; for (auto& e : l) { p->items.push_back(Ac(e.first.c_str(), "Choose, then press the button you want for it.", [k] { RemapStart(k); s_msg = "Press a button on the controller..."; Draw(); })); p->items.back().key = e.second.c_str(); ++k; } }
}
static int ChoiceNow(const Item& i) { const int v = !strcmp(i.key, "res") ? (g_cfg.resW ? g_cfg.resW * 10000 + g_cfg.resH : 0) : (int)Val(i); for (size_t k = 0; k < i.opts.size(); ++k) if (i.opts[k].v == v) return (int)k; return 0; }
static std::string Shown(const Item& i) {
    if (i.kind == K_TOGGLE) return Val(i) != 0 ? "ON" : "OFF"; if (i.kind == K_CHOICE) return i.opts.empty() ? "" : i.opts[ChoiceNow(i)].name; char b[40];
    if (i.kind == K_SLIDER) { if (!strcmp(i.key, "weaponFov") && Val(i) == 0) return "GAME"; snprintf(b, sizeof b, i.fmt, Val(i) * i.mul); return b; } if (i.kind == K_ACTION) return i.key; return i.kind == K_PAGE ? ">" : ""; }
static std::wstring Wd(const std::string& s) { std::wstring w; for (unsigned char c : s) w += c == 0x9b ? (wchar_t)0x203a : (wchar_t)c; return w; }
static void Draw() {
    UObj* m = Movie("Pause"); if (!m || !s_page) return; Page& p = *s_page; const int n = (int)p.items.size(); s_sel = std::max(0, std::min(n - 1, s_sel)); if (s_sel < s_top) s_top = s_sel; if (s_sel >= s_top + kRows) s_top = s_sel - kRows + 1; s_top = std::max(0, std::min(s_top, n - kRows)); if (p.list) s_top = 0;
    const std::wstring t = Wd(p.title); const bool ask = Asks(p); FILM(m, "RbHead", "%ls,%ls,%ls,%d", t.c_str(), L"BACK", p.list ? L" " : L"RESTORE DEFAULTS", ask ? 1 : 0);
    for (int i = 0; i < 10; ++i) { const bool on = p.list && i < n; const std::wstring l = on ? Wd(p.items[i].label) : L" "; FILM(m, "RbCat", "%d,%d,%ls", i, on ? 1 : 0, l.c_str()); }
    for (int i = 0; i < kRows; ++i) { const int k = s_top + i; const bool on = !p.list && k < n; std::wstring l = L" ", v = L" "; int kind = 0, pos = 0; if (on) { const Item& q = p.items[k]; l = Wd(q.label); v = Wd(Shown(q)); kind = q.kind == K_SLIDER ? 3 : q.kind <= K_CHOICE ? 2 : 1; if (kind == 3) { l += L": " + v; v = L" "; pos = (int)lroundf((Val(q) - q.lo) / (q.hi - q.lo) * 100); pos = std::max(0, std::min(100, pos)); } }
        FILM(m, "RbRow", "%d,%d,%ls,%ls,%d", i, kind, l.c_str(), v.empty() ? L" " : v.c_str(), pos); }
    FILM(m, "RbSel", "%d,%d", p.list ? 0 : 1, s_sel - s_top);
    std::string h = !s_msg.empty() ? s_msg : n ? !strcmp(p.items[s_sel].key, "textures") ? PicturesStatus(s_look, s_fix) : !strcmp(p.items[s_sel].key, "filmSound") ? FilmsStatus() : p.items[s_sel].help : ""; if (h.empty()) h = " "; char pl[32] = " "; if (!p.list && n > kRows) snprintf(pl, sizeof pl, "%d / %d", s_sel + 1, n); const std::wstring wh = Wd(h), wp = Wd(pl); FILM(m, "RbTell", "%ls,%ls,%d,%d", wh.c_str(), wp.c_str(), s_top > 0 ? 1 : 0, !p.list && s_top + kRows < n ? 1 : 0);
}
static void Sound(int n) { if (UObj* m = Movie("Pause")) FILM(m, "RbSound", "%d", n); }
void MenuShow(const char* id) { if (s_pages.empty()) Build(); Page* p = Find(id); if (!p) return; const char* from = s_page ? s_page->id : ""; if (!strcmp(p->id, "image")) AsNow(); Fill(p); s_sel = s_top = 0; s_msg.clear(); for (size_t i = 0; i < p->items.size(); ++i) if (p->items[i].kind == K_PAGE && !strcmp(p->items[i].key, from)) s_sel = (int)i; s_page = p; Draw(); }
static void Change(Item& i, int dir) {
    if (i.kind == K_TOGGLE) Set(i.key, Val(i) != 0 ? "0" : "1");
    else if (i.kind == K_CHOICE && !i.opts.empty()) { const int n = (int)i.opts.size(), k = (ChoiceNow(i) + dir + n) % n, v = i.opts[k].v; if (!strcmp(i.key, "res")) { g_cfg.resW = v / 10000; g_cfg.resH = v % 10000; } else Set(i.key, std::to_string(v).c_str()); }
    else if (i.kind == K_SLIDER) { float v = Val(i) + dir * i.step; v = i.lo + roundf((v - i.lo) / i.step) * i.step; v = std::max(i.lo, std::min(i.hi, v)); char b[32]; snprintf(b, sizeof b, "%g", v); SettingsSet(i.key, b); } else return;
    s_msg.clear(); SettingsChanged(); SettingsSave(); }
// Not at once: inside the click of the film's own button the change of its frame goes wrong (parts of other pages stay on the screen)
static bool s_leave = false;
static void Leave() { s_page = nullptr; s_leave = true; }
static void LeaveNow() { if (!s_leave) return; s_leave = false; if (UObj* m = Movie("Pause")) FILM(m, "RbLeave", ""); }
static bool InMainMenu() { static const Field m = FieldIn("FlashGUIController", "bIsInMainMenu"); return m.ok() && Movie("Pause") && (s_gui->At<uint32_t>(m.off) & m.mask); }
bool MainMenuShown() { return !s_page && InMainMenu(); }      // the film says it to the game when it shows its first page, and when it leaves it
bool MenuOpen() { return s_page != nullptr && Movie("Pause"); }
static void HoverTick(); void MenuTick() { HoverTick(); LeaveNow();      // once in every turn of the game
    if (s_keepUntil && s_page && !strcmp(s_page->id, "keep")) { const int left = (int)(s_keepUntil - GetTickCount()); static int shown = -1; if (left <= 0) { s_keepUntil = 0; DisplayRevert(); MenuShow("display"); } else if (left / 1000 != shown) { shown = left / 1000; s_msg = "The old settings come back in " + std::to_string(shown + 1) + " seconds."; Draw(); } }
}
void MenuRefresh(const char* msg) { if (msg) s_msg = msg; if (s_page) { Fill(s_page); Draw(); } }
void MenuOpenPage(const std::string& id) { if (s_pages.empty()) Build(); if (UObj* m = Movie("Pause")) if (Find(id.c_str())) FILM(m, "RbOpen", "%ls", Wd(id).c_str()); }      // tests
void MenuPrompt(const std::string& title) { static std::string t; t = title; if (s_pages.empty()) Build(); if (Page* p = Find("update")) p->title = t.c_str(); if (UObj* m = Movie("Pause")) { FILM(m, "RbOpen", "%ls", L"update"); Draw(); } }
void MenuClose() { Leave(); }
static void AskRestart() { s_askFrom = s_page ? s_page->id : "image"; MenuShow("again"); s_msg = InMainMenu() ? "The new textures need a restart. Yes closes the game and starts it again. No keeps the textures you had." : "The new textures need a restart. Yes closes the game and starts it again: progress since your last save is lost. No keeps the textures you had."; s_sel = 1; Draw(); }      // (No is the one chosen: a key pressed twice does not end the game)
static void Restarts(bool yes) {
    const char* said = "The textures stay as they were."; if (yes) { const int a = g_cfg.textures, b = g_cfg.fixMaterials; g_cfg.textures = s_look; g_cfg.fixMaterials = s_fix; SettingsSave(); g_cfg.textures = a; g_cfg.fixMaterials = b; RestartGame(); /* (comes back only if that failed) */ SettingsSave(); said = "The game could not be started again, so the textures stay as they were."; }
    AsNow(); const std::string to = s_askFrom; MenuShow(to.c_str()); s_msg = said; Draw(); }
// The line under the film's cursor. (A quick mouse passes several lines in one step of the film, and it does not name them in the right order.)
static bool CursorLine(bool list, float* line, bool* on) { const float off = s_page && Asks(*s_page) ? 62.f : 0.f; UObj* m = Movie("Pause"); int v[2]; float k[2]; if (!m || !FilmCursor(v, k) || !m->At<uint8_t*>(0x114)) return false; const int* r = (const int*)(m->At<uint8_t*>(0x114) + 0x10); if (r[2] < 1 || r[3] < 1) return false;
    const float x = (v[0] - r[0]) * 1280.f / r[2], y = (v[1] - r[1]) * 720.f / r[3]; *line = list ? (y - 148 - off) / 41 : (y - 112) / 33; *on = list ? x > 392 && x < 888 : x > 305 && x < 979; return true; }
static int LineUnderCursor(bool list, int said) { float l; bool on; if (!CursorLine(list, &l, &on)) return -1; if (fabsf(l - roundf(l)) < .1f && (l > said ? l - said - 1 : said - l) < .1f) return said; /* at the edge of two lines the film is right */ return (int)floorf(l); }
static bool s_byMouse = false;      // the mouse chose the last line
// The film says a line only when the mouse comes onto it. A quick mouse that passes several of them in one step could so end on one line with another one chosen: when it comes to rest the line under it is looked up once more.
static void HoverTick() { static POINT last = {-1, -1}; static DWORD at = 0; static bool due = false; if (!s_page) { due = false; return; } int v[2]; float k[2]; if (!FilmCursor(v, k)) return; if (v[0] != last.x || v[1] != last.y) { last = {v[0], v[1]}; at = GetTickCount(); due = true; return; } if (!due || GetTickCount() - at < 90) return; due = false; if (!s_byMouse) return;
    Page& p = *s_page; float l; bool on; if (!CursorLine(p.list, &l, &on) || !on || l < 0 || fabsf(l - roundf(l)) < .04f) return; const int u = (int)l, n = (int)p.items.size(), c = s_top + u; if (u >= (p.list ? n : std::min(n, kRows)) || c >= n || c == s_sel) return; if (g_cfg.dbgLog) Log("Menu: %s, at rest on %d, was %d", p.id, c, s_sel); s_sel = c; if (!Asks(p)) s_msg.clear(); Sound(1); Draw(); }
static bool Command(const std::string& c) {      // what the film says
    char a[32] = "", b[64] = ""; int x = 0, y = 0; sscanf(c.c_str(), "%31s %63s %d", a, b, &y); x = atoi(b);
    if (!_stricmp(a, "page")) { MenuShow(b); return true; } if (!s_page) return true; if (!_stricmp(a, "ready")) { Draw(); return true; } Page& p = *s_page; const int n = (int)p.items.size(); if (!n && _stricmp(a, "back")) return true;
    static DWORD lastMove = 0; const DWORD now = GetTickCount(); auto slow = [&](DWORD ms) { if (now - lastMove < ms) return true; lastMove = now; return false; };
    // a page that opens under a mouse at rest does not jump to the line that happens to be there
    static POINT rest = {-1, -1}; POINT m = {}; GetCursorPos(&m); if (_stricmp(a, "over")) rest = m; else if (m.x == rest.x && m.y == rest.y) return true;
    if (!_stricmp(a, "up") || !_stricmp(a, "down")) { s_byMouse = false; if (slow(110)) return true; s_sel = (s_sel + (_stricmp(a, "up") ? 1 : n - 1)) % n; s_msg.clear(); Sound(1); Draw(); }
    else if (!_stricmp(a, "over")) { s_byMouse = true; const int u = LineUnderCursor(p.list, x); if (u >= 0 && u < (p.list ? n : std::min(n, kRows))) x = u; const int k = s_top + x; if (k != s_sel && k < n) { s_sel = k; if (!Asks(p)) s_msg.clear(); Sound(1); Draw(); } }
    else if (!_stricmp(a, "left") || !_stricmp(a, "right")) { Item& i = p.items[s_sel]; if (i.kind > K_SLIDER || slow(i.kind == K_SLIDER ? 45 : 140)) return true; Change(i, _stricmp(a, "left") ? 1 : -1); Sound(4); Draw(); }
    else if (!_stricmp(a, "slide")) { const int k = s_top + x; if (k < n && p.items[k].kind == K_SLIDER) { s_byMouse = false; Item& i = p.items[k]; s_sel = k; float v = i.lo + (i.hi - i.lo) * y / 100.f; v = i.lo + roundf((v - i.lo) / i.step) * i.step; char t[32]; snprintf(t, sizeof t, "%g", v); SettingsSet(i.key, t); SettingsChanged(); Draw(); } }
    else if (!_stricmp(a, "slid")) SettingsSave();
    else if (!_stricmp(a, "ok") || !_stricmp(a, "click")) { if (!_stricmp(a, "click")) { if (s_top + x >= n) return true; s_sel = s_top + x; } Item& i = p.items[s_sel]; Sound(2); if (i.kind == K_PAGE) { const std::string id = i.key; MenuShow(id.c_str()); } else if (i.kind == K_ACTION) { auto f = i.act; f(); } else if (i.kind != K_SLIDER) { Change(i, 1); Draw(); } }
    else if (!_stricmp(a, "back")) { Sound(3); if (!strcmp(p.id, "keep")) { s_keepUntil = 0; DisplayRevert(); MenuShow("display"); } else if (!strcmp(p.id, "update")) UpdateAnswer(0); else if (!strcmp(p.id, "again")) Restarts(false); else if (!strcmp(p.id, "image") && Waits()) AskRestart(); else if (*p.up) MenuShow(p.up); else Leave(); }
    else if (!_stricmp(a, "defaults")) { if (p.list) return true; Sound(2); if (!strcmp(p.id, "remap")) RemapReset(); else Restore(&p); Fill(&p); s_msg = "The defaults are back."; Draw(); }
    return true;
}
// Tests: what the menu shows now, or its line i. What kind of line: 0 switch, 1 choice, 2 slider, 3 action, 4 page
bool MenuProbe(int i, std::string& page, int& sel, int& top, int& n, int& kind, std::string& key, std::string& val, float* lo, float* hi) { if (!s_page) return false; Page& p = *s_page; page = p.id; sel = s_sel; top = s_top; n = (int)p.items.size(); if (i < 0) i = s_sel; if (i >= n) return false; Item& q = p.items[i]; kind = q.kind; key = q.key; val = q.kind <= K_SLIDER ? (!strcmp(q.key, "res") ? std::to_string(g_cfg.resW * 10000 + g_cfg.resH) : Later(q.key) ? std::to_string(*Later(q.key)) : SettingsGet(q.key)) : ""; *lo = q.lo; *hi = q.hi; return true; }
// Tests: one setting of the pages gets a value by chance
std::string g_chance; void MenuChance() {
    if (s_pages.empty()) Build(); static const char* kP[] = {"image", "light", "effects", "effects", "lens", "color", "camera", "pad", "gyro", "game", "display"}; Page* p = Find(kP[rand() % 11]); if (!p) return; std::vector<Item*> v; for (auto& i : p->items) if (i.kind <= K_SLIDER && strcmp(i.key, "res") && strcmp(i.key, "refresh") && strcmp(i.key, "renderer") && strcmp(i.key, "dxvkHud") && strcmp(i.key, "updates") && strcmp(i.key, "vsync") && strcmp(i.key, "fpsLimit") && strcmp(i.key, "pad")) v.push_back(&i); if (v.empty()) return;
    Item& i = *v[rand() % v.size()]; char b[32]; if (i.kind == K_TOGGLE) snprintf(b, sizeof b, "%d", rand() & 1); else if (i.kind == K_CHOICE) { if (i.opts.empty()) return; snprintf(b, sizeof b, "%d", i.opts[rand() % i.opts.size()].v); } else snprintf(b, sizeof b, "%g", i.lo + (rand() % ((int)lroundf((i.hi - i.lo) / i.step) + 1)) * i.step);
    SettingsSet(i.key, b); g_chance = std::string(i.key) + "=" + b; SettingsChanged(); if (!strcmp(p->id, "display")) DisplayApply(); }
static int (__fastcall* o_Console)(UObj*, void*, const wchar_t*, void*);
static int __fastcall Hk_Console(UObj* self, void* e, const wchar_t* c, void* out) {
    if (c && !_wcsnicmp(c, L"Reborn ", 7)) { std::string t; for (const wchar_t* p = c + 7; *p; ++p) t += (char)*p; if (g_cfg.dbgLog) Log("Menu: %s", t.c_str()); Command(t); return 1; }
    return o_Console(self, e, c, out); }
void MenuEarly() {
    IatHook(GetModuleHandleW(nullptr), "KERNEL32.dll", "CreateFileW", (void*)&Hk_CreateFileW, (void**)&o_CreateFileW); IatHook(GetModuleHandleW(nullptr), "KERNEL32.dll", "CreateFileA", (void*)&Hk_CreateFileA, (void**)&o_CreateFileA); if (!o_CreateFileW) o_CreateFileW = CreateFileW; if (!o_CreateFileA) o_CreateFileA = CreateFileA;
    GameCodeHook(G(0x10b42670), (void*)&Hk_Console, (void**)&o_Console, "the menu's commands");
}
