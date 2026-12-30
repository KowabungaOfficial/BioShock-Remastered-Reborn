// "Textures: Original 2007": where the player's own copy of the original game is, and the textures whose level comes out of it (whole.cpp).
// Both games keep the small sizes of a texture in the level and read the large ones in the background, when they are needed. The engine asks one function of its own for the file, the place and the length.
// For a texture of the original that function names the original's file; the game does the rest itself, with its own care for memory. Nothing of that game is in the mod, and no file is changed.
#include "engine.h"
#include "addr.h"
#include "pictures.h"
#include <math.h>
#include <string.h>
#include <algorithm>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
std::vector<std::wstring> OriginalPlaces();      // films.cpp: folders in which the original game may be
struct At { int file; uint32_t at, size; };
static std::mutex s_m; static int s_state = 0; static std::wstring s_dir; static std::vector<std::wstring> s_files; static std::unordered_map<uint32_t, At> s_all; static volatile LONG s_asked = 0, s_came = 0;      // s_state: 1 found, -1 not
static uint32_t Number(const std::string& s) { uint32_t h = 2166136261u; char was = 0; for (char c : s) { if (c == '_' && was == '_') continue; was = c; h = (h ^ (uint8_t)tolower((unsigned char)c)) * 16777619u; } return h; }      // (a name that ends in a number has one more _ in the game than in its lists)
static int Size(int w, int h, int form) { return form == 3 ? w * h / 2 : form == 5 ? w * h * 4 : w * h; }
// ------------------------------------------------------------------ where the original is
static bool There() {      // (with s_m held)
    if (s_state) return s_state > 0; s_state = -1; LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a);
    for (std::wstring d : OriginalPlaces()) { while (!d.empty() && (d.back() == L'\\' || d.back() == L'/' || d.back() == L'"' || d.back() == L' ')) d.pop_back(); if (d.empty()) continue;
        for (const wchar_t* sub : {L"\\Content\\BulkContent\\", L"\\BulkContent\\", L"\\..\\..\\Content\\BulkContent\\", L"\\..\\BulkContent\\", L"\\"}) { const std::wstring p = d + sub; if (GetFileAttributesW((p + L"Catalog.bdc").c_str()) == INVALID_FILE_ATTRIBUTES || GetFileAttributesW((p + L"1-medicalLevel.blk").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            std::unordered_map<std::string, Place> l; s_files.clear(); s_all.clear(); if (!ReadCatalog(p + L"Catalog.bdc", s_files, l) || l.size() < 1000) continue; for (auto& e : l) s_all[Number(e.first)] = {e.second.file, e.second.at, e.second.size};
            wchar_t full[MAX_PATH * 2]; s_dir = GetFullPathNameW(p.c_str(), MAX_PATH * 2, full, nullptr) ? full : p; s_state = 1; break; }
        if (s_state > 0) break; }
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); if (s_state > 0) Log("The original game is at %ls: %zu textures (%.0f ms)", s_dir.c_str(), s_all.size(), (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart); else Log("The original game is not found"); return s_state > 0; }
// ------------------------------------------------------------------ relief maps in the packed form (sideways in the alpha, up in the green): the Remaster has programs for them only for a few materials. The original's own store has all of them (programs.cpp).
// For a copy of the original without that store they are unpacked to plain ones
static void Unpack12(const uint8_t* s, int w, int h, uint8_t* o) {      // blue, green, red, alpha
    const int bw = w / 4; for (int by = 0; by < h / 4; ++by) for (int bx = 0; bx < bw; ++bx, s += 16) { int a[8] = {s[0], s[1]}; for (int k = 1; k < 7; ++k) a[k + 1] = s[0] > s[1] ? ((7 - k) * s[0] + k * s[1]) / 7 : k < 5 ? ((5 - k) * s[0] + k * s[1]) / 5 : k == 5 ? 0 : 255; uint64_t q = 0; memcpy(&q, s + 2, 6); uint32_t e, ix; memcpy(&e, s + 8, 4); memcpy(&ix, s + 12, 4);
        const int g0 = (e >> 5 & 63) * 255 / 63, g1 = (e >> 21 & 63) * 255 / 63, g[4] = {g0, g1, (2 * g0 + g1) / 3, (g0 + 2 * g1) / 3};
        for (int i = 0; i < 16; ++i) { const int x = a[q >> (3 * i) & 7], y = g[ix >> (2 * i) & 3]; const float nx = x / 127.5f - 1, ny = y / 127.5f - 1, z = sqrtf(std::max(0.f, 1 - nx * nx - ny * ny)); uint8_t* p = o + ((by * 4 + i / 4) * w + bx * 4 + (i & 3)) * 4; p[0] = (uint8_t)lrintf((z + 1) * 127.5f); p[1] = (uint8_t)y; p[2] = (uint8_t)x; p[3] = 255; } } }
static void Large12(const uint8_t* s, int w, int h, uint8_t* o) { Unpack12(s, w, h, o); for (int i = 0; i < w * h; ++i) std::swap(o[i * 4], o[i * 4 + 2]); }      // (the engine swaps red and blue of the small sizes on their way to the graphics card, and of the large ones it does not)
// ------------------------------------------------------------------ a texture of the game that is one of the original's now
struct Entry { void* name[2]; void* group[2]; uint32_t x, at, size, size2, y; }; static_assert(sizeof(Entry) == 0x24, "an entry of the game's list");
struct Now { Entry e; std::wstring path; int w, h, big; bool packed; }; static std::unordered_map<UObj*, Now*> s_in; struct Str { wchar_t* p; int n, max; };
struct Level { int w, h; uint8_t wb, hb, pad[2]; int zero; void** vt; void* from; int a, at, b; uint8_t* data; int n, max, rest; }; static_assert(sizeof(Level) == 0x34, "the size of a level"); struct List { Level* p; int n, max; };
static void* Alloc(int n) { void* m = GV<void*>(A::Memory); return m ? (*(void* (__thiscall***)(void*, int, int))m)[1](m, n, 8) : nullptr; }
void OriginalForget(UObj* t) { std::lock_guard<std::mutex> l(s_m); auto i = s_in.find(t); if (i != s_in.end()) { delete i->second; s_in.erase(i); } }
static void Prune() { int n = 0; UObj** o = Objects(&n); std::unordered_set<UObj*> there(o, o + (o ? n : 0)); for (auto i = s_in.begin(); i != s_in.end();) if (there.count(i->first)) ++i; else { delete i->second; i = s_in.erase(i); } }      // (with s_m held) those that went with their level
void OriginalNewLevel() { WholeNewLevel(); std::lock_guard<std::mutex> l(s_m); if (!s_in.empty()) Prune(); }
// ------------------------------------------------------------------ the original's levels themselves (whole.cpp)
std::wstring OriginalLevel(const wchar_t* n) {      // the original's file of a level
    const size_t k = wcslen(n); if (k < 5 || _wcsicmp(n + k - 4, L".bsm") || (k > 8 && n[k - 8] == L'_')) return L""; const wchar_t* b = wcsrchr(n, L'\\'); b = b ? b + 1 : n; if (!_wcsicmp(b, L"Entry.bsm")) return L""; std::lock_guard<std::mutex> l(s_m); if (!There()) return L""; const std::wstring p = s_dir + L"..\\Maps\\" + b; wchar_t full[MAX_PATH * 2]; if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES || !GetFullPathNameW(p.c_str(), MAX_PATH * 2, full, nullptr)) return L""; return full; }
std::wstring OriginalFile(const wchar_t* path) { std::lock_guard<std::mutex> l(s_m); return There() ? s_dir + L"..\\..\\" + path : std::wstring(); }      // a file in the folder of the original
bool ProgramsThere();      // programs.cpp
static std::unordered_map<UObj*, int> s_form; static int s_old = 0, s_oldNo = 0; static void Old(UObj* t) {      // a texture as the original's level has it: its large sizes lie in the original's files
    const auto was = s_form.find(t); const int before = was == s_form.end() ? -1 : was->second; if (was != s_form.end()) s_form.erase(was); const int w = t->At<int>(0xa4), h = t->At<int>(0xa8), form = t->At<uint8_t>(0x9c); List& l = t->At<List>(0x118); const bool plain = form == 12 && before != 12 && !ProgramsThere();
    if (plain) { int n = 0; while (n < l.n && std::min(l.p[n].w, l.p[n].h) >= 4) ++n; if (n < l.n && t->At<uint8_t>(0xe4) > l.n - n) t->At<uint8_t>(0xe4) -= (uint8_t)(l.n - n); l.n = n; for (int i = 0; i < n; ++i) { Level& q = l.p[i]; if (!q.data || q.n < q.w * q.h) continue; const int c = q.w * q.h * 4; uint8_t* d = (uint8_t*)Alloc(c); if (!d) return; Unpack12(q.data, q.w, q.h, d); q.data = d; q.n = q.max = c; } t->At<uint8_t>(0x9c) = 5; }      // (the Remaster has programs for the packed form only where it uses it itself)
    if (!(t->At<uint32_t>(0xdc) & 1)) return; UObj* g = t->At<UObj*>(0x1c); if (!g || !There()) return; std::string group = ObjName(g); if (group.rfind("LightMaps_", 0) == 0) if (UObj* level = g->At<UObj*>(0x1c)) { group = ObjName(level); if (group.size() > 5 && !group.compare(group.size() - 5, 5, "_2007")) group.resize(group.size() - 5); }      /* (a level's own pictures are listed under the level) */
    const std::string full = group + "." + ObjName(t); auto a = s_all.find(Number(full)); if (a == s_all.end()) { const size_t k = full.rfind('_'); if (k != std::string::npos && k + 1 < full.size() && full.find_first_not_of("0123456789", k + 1) == std::string::npos) a = s_all.find(Number(full.substr(0, k) + full.substr(k + 1))); } int big = 0;      /* (its list has a number right behind the name) */ while (big < l.n && !l.p[big].data) ++big; if (a == s_all.end()) { ++s_oldNo; if (s_oldNo < 20) Log("Not in the original's list: %s.%s", ObjName(g).c_str(), ObjName(t).c_str()); return; }
    Now* q = new Now; memset(&q->e, 0, sizeof q->e); q->w = w; q->h = h; q->packed = plain; uint32_t c = 0; for (int i = 0; i < big; ++i) c += Size(w >> i, h >> i, form); q->e.at = a->second.at; q->e.size = q->e.size2 = c; q->big = big; if (c > a->second.size) { static int said = 0; if (++said < 20) Log("%s.%s: %dx%d form %d, %d of %d sizes, %u of %u bytes", ObjName(g).c_str(), ObjName(t).c_str(), w, h, form, big, l.n, c, a->second.size); delete q; ++s_oldNo; return; } wchar_t own[16]; swprintf(own, 16, L"|%02x%08x|", a->second.file, a->second.at); q->path = own + s_files[a->second.file]; s_in[t] = q; ++s_old; }
void OriginalTexture(UObj* t, int form) { std::lock_guard<std::mutex> l(s_m); s_form[t] = form; }      // it has just been read out of the original's level; the Remaster has it in this form
static void (__fastcall* o_Loaded)(UObj*); static void __fastcall Hk_Loaded(UObj* t) {
    if (WholeOn() || !s_in.empty()) { static UObj* cls = nullptr; if (!cls) cls = ClassOf("Texture"); if (cls && ObjClass(t) == cls) { std::lock_guard<std::mutex> l(s_m); auto i = s_in.find(t); if (i != s_in.end()) { delete i->second; s_in.erase(i); } if (WholeFrom(t)) Old(t); } }
    o_Loaded(t); }
static Entry* (__fastcall* o_Where)(void*, void*, UObj*, Str*, const wchar_t*); static Entry* __fastcall Hk_Where(void* m, void* e, UObj* t, Str* out, const wchar_t* level) {
    if (!s_in.empty()) { std::lock_guard<std::mutex> l(s_m); auto i = s_in.find(t); if (i != s_in.end()) { Now* q = i->second; Str s = {(wchar_t*)q->path.c_str(), (int)q->path.size() + 1, (int)q->path.size() + 1}; ((void (__thiscall*)(Str*, Str*))G(A::StringSet))(out, &s); InterlockedIncrement(&s_asked); return &q->e; } } return o_Where(m, e, t, out, level); }
static int (__fastcall* o_Data)(UObj*, void*, uint8_t*, int*, int); static int __fastcall Hk_Data(UObj* t, void* e, uint8_t* p, int* n, int f) {      // the large sizes have been read
    InterlockedIncrement(&s_came); int w = 0, h = 0, big = 0; if (!s_in.empty()) { std::lock_guard<std::mutex> l(s_m); auto i = s_in.find(t); if (i != s_in.end() && i->second->packed) { w = i->second->w; h = i->second->h; big = i->second->big; } } if (!big || !p) return o_Data(t, e, p, n, f);
    int c = 0; for (int i = 0; i < big; ++i) c += Size(w >> i, h >> i, 5); std::vector<uint8_t> b(c); const uint8_t* s = p; uint8_t* o = b.data(); for (int i = 0; i < big; ++i) { Large12(s, w >> i, h >> i, o); s += Size(w >> i, h >> i, 12); o += Size(w >> i, h >> i, 5); } return o_Data(t, e, b.data(), &c, f); }
// The game puts its own folder in front of the file's name. And it reads neighbors in one go, which only works with the spacing of its own files. So each texture has a name of its own here, and the mod opens the file
static int (__fastcall* o_Open)(uint8_t*, void*, const wchar_t*); static int __fastcall Hk_Open(uint8_t* q, void* e, const wchar_t* path) {
    const wchar_t* b = path ? wcschr(path, L'|') : nullptr; if (!b || wcslen(b) < 13 || b[11] != L'|') return o_Open(q, e, path); std::lock_guard<std::mutex> l(s_m); static std::vector<HANDLE> open; const int k = (int)(wcstoull(b + 1, nullptr, 16) >> 32); if (k < 0 || k >= (int)s_files.size()) return 0; if (open.size() < s_files.size()) open.resize(s_files.size(), INVALID_HANDLE_VALUE);
    HANDLE& h = open[k]; if (h == INVALID_HANDLE_VALUE) h = CreateFileW((s_dir + s_files[k]).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr); if (h == INVALID_HANDLE_VALUE) return 0; SetFilePointer(h, *(LONG*)(q + 0x2c), nullptr, FILE_BEGIN); *(HANDLE*)(q + 0x34) = h; return 1; }
void OriginalEarly() { WholeEarly(); GameCodeHook(G(A::StreamOpen), (void*)&Hk_Open, (void**)&o_Open, "the file of a texture is opened"); GameCodeHook(G(A::TextureLoaded), (void*)&Hk_Loaded, (void**)&o_Loaded, "a texture was loaded"); GameCodeHook(G(A::TextureWhere), (void*)&Hk_Where, (void**)&o_Where, "where the large sizes of a texture are"); GameCodeHook(G(A::TextureData), (void*)&Hk_Data, (void**)&o_Data, "the large sizes of a texture were read"); }
const char* OriginalStatus() { std::lock_guard<std::mutex> l(s_m); return There() ? "The world as in the original BioShock of 2007: its textures, models, characters, lamps and effects, read out of your own copy of it. How the game plays, its menus and its films stay the same."
    : "This needs the original BioShock (2007) on this PC as well, and it was not found. The README tells how to show the mod where it is. Until then everything is as with Reborn."; }
void OriginalSaid(FILE* f) { std::lock_guard<std::mutex> l(s_m); Prune(); WholeSaid(f); extern void ProgramsSaid(FILE*); ProgramsSaid(f); fprintf(f, "2007: %s; textures with large sizes: %zu now, %d so far, %d not in its list\n", s_state > 0 ? "found" : s_state ? "not found" : "not looked for", s_in.size(), s_old, s_oldNo);
    int st[5] = {}; for (auto& e : s_in) { const int k = e.first->At<int>(0xe0); ++st[k < 0 || k > 3 ? 4 : k]; } fprintf(f, "asked for %ld times, large sizes came %ld times; state 0: %d, 1: %d, 2: %d, 3: %d, other: %d\n", s_asked, s_came, st[0], st[1], st[2], st[3], st[4]); }
