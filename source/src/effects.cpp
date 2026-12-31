// What is being drawn, by its name in the game's files: beams of light, dust, steam, glows. The engine's drawing functions are
// followed as far as is needed to know the mesh or the emitter; the switches decide in gfx.cpp.
#include "engine.h"
#include "gfx.h"
#include <unordered_map>
#include <map>
#include <array>
#include <algorithm>
#include <math.h>
#include <mutex>
UObj *g_emitter = nullptr, *g_mesh = nullptr; static void* s_section = nullptr;
bool IsObj(uint32_t p) { uint32_t c = 0, cc = 0, i = 0; int n = 0; UObj** o = Objects(&n); return p > 0x10000 && !(p & 3) && ReadMem(p + 4, &i, 4) && (int)i > 0 && (int)i < n && o && (uint32_t)(uintptr_t)o[i] == p && ReadMem(p + 0x30, &c, 4) && c && ReadMem(c + 4, &cc, 4); }
void DrawnBy(FILE* f) {      // for the capture
    if (g_emitter) fprintf(f, " emitter %s %s", ObjName(ObjClass(g_emitter)).c_str(), ObjName(g_emitter).c_str());
    if (s_section) for (int k = 0; k < 40; ++k) { uint32_t v = 0; if (ReadMem((uint32_t)(uintptr_t)s_section + k * 4, &v, 4) && IsObj(v)) fprintf(f, " [%x] %s %s", k * 4, ObjName(ObjClass((UObj*)(uintptr_t)v)).c_str(), ObjName((UObj*)(uintptr_t)v).c_str()); } }
static int (__fastcall* o_Emit)(UObj*, void*, int, int*, int, void*, int, int);
static int __fastcall Hk_Emit(UObj* e, void* x, int a, int* b, int c, void* d, int g, int h) { extern bool EmitterShown(UObj*); UObj* who = e->At<UObj*>(0x28); if (who && !EmitterShown(who)) return 0; UObj* was = g_emitter; static const Field ow = FieldIn("ParticleEmitter", "Owner"); g_emitter = who && ow.ok() && who->At<UObj*>(ow.off) ? who->At<UObj*>(ow.off) : who; const int r = o_Emit(e, x, a, b, c, d, g, h); g_emitter = was; return r; }
static void (__fastcall* o_Section)(void*, void*, uint32_t, uint32_t, int*);
static void __fastcall Hk_Section(void* s, void* x, uint32_t a, uint32_t b, int* c) { void* was = s_section; s_section = s; o_Section(s, x, a, b, c); s_section = was; }
static std::string Low(std::string s) { for (char& c : s) c = (char)tolower(c); return s; }
static bool Has(const std::string& s, std::initializer_list<const char*> w) { for (auto* x : w) if (s.find(x) != std::string::npos) return true; return false; }
enum { E_NONE, E_AIR, E_SCREEN };
int g_seenEm[3];
volatile LONG g_levelCount = 0;      // counts the levels: what is remembered of an object is forgotten with its level, as another one can lie at the same place later
static int EmitterKind(UObj* p) {      // p: one part of an emitter. What it is says the class of the emitter it belongs to; whether it is on the screen and not in the world, it says itself
    static const Field ow = FieldIn("ParticleEmitter", "Owner"), cs = FieldIn("ParticleEmitter", "CoordinateSystem"); if (!ow.ok() || !cs.ok()) return E_NONE; UObj* e = p->At<UObj*>(ow.off); if (!e) return E_NONE; const bool screen = p->At<uint8_t>(cs.off) == 3;
    static std::mutex l; std::lock_guard<std::mutex> g(l); static std::unordered_map<UObj*, int> m; static LONG of = 0; if (of != g_levelCount) { of = g_levelCount; m.clear(); } UObj* cl = ObjClass(e); auto i = m.find(cl); int k; if (i != m.end()) k = i->second; else { const std::string n = Low(ObjName(cl)); k = Has(n, {"dusthang", "dustmote", "ceilingdust", "whaledust", "lightdust", "mistlow", "mistdrop", "healmist", "murk", "hanging", "steamhang", "steam_lightrising", "engsteam_", "langfog", "beefog", "fogbank", "haze", "blossomfall", "brine"}) ? E_AIR : Has(n, {"blood", "slugspray", "drips", "sheetingwater", "headsteam"}) ? E_SCREEN : E_NONE; m[cl] = k; }
    return k == E_SCREEN && !screen ? E_NONE : k == E_AIR && screen ? E_NONE : k; }      // (what shows where a blow came from, and white and black screens of the story, stay)
static std::map<std::string, int> s_drawnEm; static std::mutex s_drawnL; volatile LONG g_listEm = 0;
void EmitterNames(FILE* f, int ms) { { std::lock_guard<std::mutex> g(s_drawnL); s_drawnEm.clear(); } g_listEm = 1; Sleep(ms); g_listEm = 0; std::lock_guard<std::mutex> g(s_drawnL); for (auto& k : s_drawnEm) fprintf(f, "  %s x%d\n", k.first.c_str(), k.second); }      // tests: which emitters are drawn now
bool EmitterShown(UObj* e) { if (g_cfg.atmosphere && g_cfg.screenBlood && !g_cfg.dbgRemote) return true; const int k = EmitterKind(e); ++g_seenEm[k]; if (g_listEm) { static const Field ow = FieldIn("ParticleEmitter", "Owner"), cs = FieldIn("ParticleEmitter", "CoordinateSystem"); UObj* w = ow.ok() ? e->At<UObj*>(ow.off) : nullptr; std::lock_guard<std::mutex> g(s_drawnL); ++s_drawnEm[(w ? ObjName(ObjClass(w)) : std::string("?")) + " place " + (cs.ok() ? std::to_string(e->At<uint8_t>(cs.off)) : "?") + " kind " + std::to_string(k)]; } return !((k == E_AIR && !g_cfg.atmosphere) || (k == E_SCREEN && !g_cfg.screenBlood)); }
// The mesh that is seen through and drawn now: 1 a lamp's beam, 2 rays that come down through the sea, 0 anything else
int BeamKind() {
    if (!s_section) return 0; UObj* m = *(UObj**)((uint8_t*)s_section + 0x2c); if (!m) return 0; static std::mutex l; std::lock_guard<std::mutex> g(l); static std::unordered_map<UObj*, int> k; static LONG of = 0; if (of != g_levelCount) { of = g_levelCount; k.clear(); } auto i = k.find(m); if (i != k.end()) return i->second; if (!IsObj((uint32_t)(uintptr_t)m)) return 0; if (k.size() > 5000) k.clear();
    const std::string n = Low(ObjName(m)); return k[m] = Has(n, {"lightshaft_underwater", "underwater_light"}) ? 2 : Has(n, {"lightshaft", "light_beam", "lightbeam", "spotlight_beam", "cam_beam"}) ? 1 : 0; }
// Fog belongs to a place (the engine's zones). Fog of the place the view is in is fog in a room; the fog of other places is what lies outside, in the sea beyond the windows.
static float s_fogAt[2] = {-1, -1}; static bool s_sea = false;
// A new level shows by its place, by a clock that starts anew, or by the many shapes that were loaded since the last turn: a saved game can lie at the very place of the level before it, with a later clock
volatile LONG g_shapesLoaded = 0;
void LevelWatch() { extern UObj* LevelInfoNow(); static UObj* was = nullptr; static float then = 0; const LONG shapes = InterlockedExchange(&g_shapesLoaded, 0); UObj* li = LevelInfoNow(); static const Field ts = FieldIn("LevelInfo", "TimeSeconds"); const float now = li && ts.ok() ? li->At<float>(ts.off) : 0; if (li != was || now < then || shapes >= 20) { InterlockedIncrement(&g_levelCount); if (g_cfg.dbgLog) Log("A new level: %ld shapes loaded%s%s", shapes, li != was ? ", another place" : "", now < then ? ", an earlier clock" : ""); } else if (shapes && g_cfg.dbgLog) Log("%ld shapes loaded in the level", shapes); was = li; then = now; }      // before anything else of a turn
void EffectsTick() { extern UObj *Player();  UObj* p = Player(); const Field r = FieldIn("Actor", "Region"); UObj* v = p ? p->At<UObj*>(FieldIn("PlayerController", "ViewTarget").off) : nullptr; if (!v) v = p; UObj* z = v && r.ok() ? v->At<UObj*>(r.off) : nullptr; s_fogAt[0] = s_fogAt[1] = -1; s_sea = false; if (!z) return; if (z->At<uint32_t>(0x558) & 1) { s_fogAt[0] = z->At<float>(0x560); s_fogAt[1] = z->At<float>(0x564); } }
static std::map<std::array<float, 6>, int> s_fogs; void FogList(FILE* f) { fprintf(f, "%zu fogs\n", s_fogs.size()); for (auto& k : s_fogs) fprintf(f, "  drawn: start %g reach %g most %g; the place: %g to %g; %s, %d draws\n", k.first[0] ? -k.first[1] / k.first[0] : 0, k.first[0] ? 1 / k.first[0] : 0, k.first[5], k.first[2], k.first[3], k.first[4] ? "inside" : "sea", k.second); s_fogs.clear(); }
static bool Inside(const float* t) { if (s_fogAt[1] <= s_fogAt[0] || t[0] == 0) return false; const float start = -t[1] / t[0], reach = fabsf(1.f / t[0]), want = (s_fogAt[1] - s_fogAt[0]) / 4.60517f; return fabsf(start - s_fogAt[0]) < 2.f + fabsf(s_fogAt[0]) * .02f && fabsf(reach - want) < 2.f + want * .05f; }      // the fog is e^-x with 1% left at its end
bool FogIsIndoor(const float* t) { const bool in = Inside(t); if (g_cfg.dbgRemote && s_fogs.size() < 200 && t[0] != 0) ++s_fogs[{t[0], t[1], s_fogAt[0], s_fogAt[1], in ? 1.f : 0.f, t[2]}]; return in; }
// Text: letters come from small pictures up to those pictures' own size and from their outlines above it. Measured here, to be sure that no letter is ever stretched.
float g_glyphMost = 0; int g_glyphs = 0; float g_glyphScale = 0;
static void* o_Glyph; extern "C" void __cdecl GlyphNote(const float* m, int size) { const float s = sqrtf(m[0] * m[0] + m[3] * m[3]) * 1536.f / std::max(1, size) / 20.f * g_glyphScale; g_glyphMost = std::max(g_glyphMost, s); ++g_glyphs; }
__attribute__((naked)) static void Hk_Glyph() { __asm__("pushl %%ecx\n pushl %%edx\n pushl 16(%%esp)\n pushl %%ecx\n call _GlyphNote\n addl $8, %%esp\n popl %%edx\n popl %%ecx\n jmp *%0" : : "m"(o_Glyph)); }      // the caller cleans up here
void NameList(FILE* f) {      // the names of what a level has: its emitters by class (s: on the screen), its meshes that are seen through
    int n = 0; UObj** o = Objects(&n); std::map<std::string, int> em, me; const Field sub = FieldIn("Emitter", "Emitters"), cs = FieldIn("ParticleEmitter", "CoordinateSystem"), tx = FieldIn("ParticleEmitter", "Texture");
    for (int i = 0; i < n; ++i) { UObj* x = o[i]; if (!x) continue;
        if (IsA(x, "Emitter")) { std::string k = ObjName(ObjClass(x)); if (sub.ok()) { uint32_t a = x->At<uint32_t>(sub.off); const int c = x->At<int>(sub.off + 4); for (int j = 0; j < c && j < 12; ++j) { uint32_t p = 0; if (!ReadMem(a + j * 4, &p, 4) || !IsObj(p)) continue; UObj* q = (UObj*)(uintptr_t)p; if (cs.ok() && q->At<uint8_t>(cs.off) == 3) k += " SCREEN"; if (tx.ok()) if (UObj* t = q->At<UObj*>(tx.off)) k += " " + ObjName(t); } } ++em[k]; }
        else if (ObjName(ObjClass(x)) == "StaticMesh") ++me[ObjName(x)]; }
    fprintf(f, "emitters:"); for (auto& e : em) fprintf(f, " | %s", e.first.c_str()); fprintf(f, "\nmeshes:"); for (auto& e : me) fprintf(f, " %s", e.first.c_str()); fprintf(f, "\n"); }
void EffectsEarly() { if (g_cfg.dbgRemote) GameCodeHook(G(0x10e99d50), (void*)&Hk_Glyph, (void**)&o_Glyph, "the letters"); GameCodeHook(G(0x10b93230), (void*)&Hk_Emit, (void**)&o_Emit, "the emitters"); GameCodeHook(G(0x10aefd90), (void*)&Hk_Section, (void**)&o_Section, "the meshes that are seen through"); }
