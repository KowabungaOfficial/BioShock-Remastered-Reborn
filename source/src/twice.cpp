// "Textures: Original 2007" and saved games. A saved game holds everything that stands in the level, with where it stands and what it looks like. If those were the original's, a game saved with that choice would look half like the original with
// every other choice, and a game saved before would lose the original's look. So what the Remaster says is kept next to what the original says, for every thing that differs: a saved game is always written as the Remaster would write it, and when
// one is read, what is still as the Remaster has it becomes the original's again. What the game itself has changed since stays changed. So saved games go with every choice, and without the mod.
#include "engine.h"
#include "addr.h"
#include "pictures.h"
#include "twice.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
namespace {
enum { F_NEXT = 0x44, P_DIM = 0x4c, P_SIZE = 0x50, P_OFF = 0x74, P_SUB = 0x9c, S_CHILD = 0x5c, S_SIZE = 0x60, kFlags = 0x20, kOuter = 0x1c, kLike = 0x34 };      // kLike: the thing it was made after
enum { kWord, kByte, kBit, kList, kHeavy };
struct Slot { int off, kind, size; uint32_t mask; bool thing; std::vector<int> things; };      // size: of an entry of a list; things: where in it other things are named
struct Layout { uint32_t name = 0; int lo = 0, hi = 0; std::vector<Slot> s; };
struct List { uint8_t* p; int n, max; };
struct Part { int off, kind; uint32_t mask, was, now; bool thing; }; struct Long { int off, size; std::vector<uint8_t> was, now; std::vector<int> things; };
struct Two { uint32_t name[2]; UObj* cls; std::vector<Part> part; std::vector<Long> list; };
struct Undo { uint8_t* at; int n; uint8_t was[12]; };
std::unordered_map<UObj*, Two> s_two; std::unordered_set<UObj*> s_kept; std::vector<Undo> s_undo; UObj* s_level = nullptr; uint8_t s_held[60], s_own[60]; bool s_hold = false, s_shown = false; std::vector<int> s_packs; int s_put = 0, s_saves = 0;
bool IsProp(const std::string& c) { return c.size() > 8 && !c.compare(c.size() - 8, 8, "Property"); }
void Fields(UObj* of, int base, std::vector<Slot>& o, int deep) {
    for (UObj* c = of; c && ObjName(c) != "Object"; c = SuperOf(c)) for (UObj* p = c->At<UObj*>(S_CHILD); p; p = p->At<UObj*>(F_NEXT)) { const std::string t = ObjName(ObjClass(p)); if (!IsProp(t)) continue;
        const int size = p->At<int>(P_SIZE), dim = std::max(1, p->At<int>(P_DIM)); for (int d = 0; d < dim; ++d) { const int a = base + p->At<int>(P_OFF) + d * size;
            if (t == "BoolProperty") o.push_back({a, kBit, 4, p->At<uint32_t>(P_SUB), false, {}}); else if (t == "ByteProperty") o.push_back({a, kByte, 1, 0xff, false, {}}); else if (t == "ObjectProperty" || t == "ClassProperty") o.push_back({a, kWord, 4, ~0u, true, {}});
            else if (t == "IntProperty" || t == "FloatProperty") o.push_back({a, kWord, 4, ~0u, false, {}}); else if (t == "NameProperty") { o.push_back({a, kWord, 4, ~0u, false, {}}); o.push_back({a + 4, kWord, 4, ~0u, false, {}}); }
            else if (t == "StructProperty" && deep < 6) Fields(p->At<UObj*>(P_SUB), a, o, deep + 1); else if (t == "StrProperty") o.push_back({a, kList, 2, 0, false, {}});
            else if (t == "ArrayProperty") { UObj* in = p->At<UObj*>(P_SUB); const std::string k = in ? ObjName(ObjClass(in)) : ""; Slot s = {a, kList, in ? in->At<int>(P_SIZE) : 0, 0, false, {}}; if (k == "ObjectProperty" || k == "ClassProperty") s.things.push_back(0); else if (k == "StructProperty") { std::vector<Slot> q; Fields(in->At<UObj*>(P_SUB), 0, q, deep + 1); for (auto& e : q) { if (e.kind >= kList) s.kind = kHeavy; if (e.thing) s.things.push_back(e.off); } } else if (k == "StrProperty" || k == "ArrayProperty" || k == "MapProperty" || s.size < 1) s.kind = kHeavy; if (s.kind == kHeavy) s.size = 12; o.push_back(s); }
            else if (size == 4) o.push_back({a, kWord, 4, ~0u, false, {}}); else if (size > 4) o.push_back({a, kHeavy, size, 0, false, {}}); } } }
const Layout& LayoutOf(UObj* c) { static std::unordered_map<UObj*, Layout> m; Layout& l = m[c]; const uint32_t n = c->At<uint32_t>(0x28) + 1; if (l.name == n) return l; l = Layout(); l.name = n; Fields(c, 0, l.s, 0); int lo = 1 << 20, hi = 0; for (auto& s : l.s) { lo = std::min(lo, s.off); hi = std::max(hi, s.off + (s.kind == kList ? 12 : s.size)); }
    const int size = c->At<int>(S_SIZE); if (lo < 0x34 || hi <= lo || size < hi || size > 0x4000) { Log("%s is not laid out as expected (%x to %x of %x)", ObjName(c).c_str(), lo, hi, size); l.s.clear(); } l.lo = lo; l.hi = size; return l; }
void Free(void* p) { if (!p) return; UObj* a = *(UObj**)G(0x11bf13fc); if (a) ((void* (__thiscall*)(UObj*, void*, int, int))a->vt[2])(a, p, 0, 8); }
std::vector<uint8_t> Bytes(const uint8_t* o, const Slot& s) { const List& l = *(const List*)(o + s.off); return l.p && l.n > 0 && l.n < 1 << 20 ? std::vector<uint8_t>(l.p, l.p + l.n * s.size) : std::vector<uint8_t>(); }
uint32_t Read(const uint8_t* a, int kind, uint32_t mask) { return kind == kByte ? *a : *(const uint32_t*)a & mask; }
void Write(uint8_t* a, int kind, uint32_t mask, uint32_t v) { if (kind == kByte) *a = (uint8_t)v; else { uint32_t& x = *(uint32_t*)a; x = (x & ~mask) | (v & mask); } }
void Keep(UObj* t) { if (t && !s_kept.count(t) && !IsA(t, "Actor")) s_kept.insert(t); }      // (what only one of the two names would be thrown away. Not what stands in the level: that stays by itself, and it would hold on to the whole level)
void KeepIn(const std::vector<uint8_t>& b, const Slot& s) { for (size_t i = 0; i + s.size <= b.size(); i += s.size) for (int q : s.things) Keep(*(UObj* const*)(b.data() + i + q)); }
bool Remember(uint8_t* at, int n) { Undo u = {at, n, {}}; memcpy(u.was, at, n); s_undo.push_back(u); return true; }
void EmptyLists(uint8_t* l) { for (int at : {0, 0x14, 0x28}) { void* fn = G(at == 0x14 ? 0x10bba0c0 : 0x10bba020); void* c = l + at; __asm__ volatile("call *%[fn]" : "+c"(c) : [fn] "r"(fn) : "eax", "edx", "memory", "cc"); } }
const Two* Known(UObj* o) { auto i = s_two.find(o); for (int g = 0; i == s_two.end() && g < 3; ++g) { UObj* k = o->At<UObj*>(kLike); if (!k || ObjClass(k) != ObjClass(o)) return nullptr; o = k; i = s_two.find(o); } return i == s_two.end() || i->second.cls != ObjClass(o) || memcmp(i->second.name, &o->At<uint32_t>(0x28), 8) ? nullptr : &i->second; }
}
bool TwiceFirst(UObj* o, Seen& r, void (*read)(void*), void* what) {      // before the original's is read into it: what does the Remaster say?
    r = Seen(); const Layout& l = LayoutOf(ObjClass(o)); if (l.s.empty()) return false; uint8_t* b = (uint8_t*)o; for (auto& s : l.s) if (s.kind == kHeavy && *(uint32_t*)(b + s.off)) return false;
    const std::vector<uint8_t> blank(b + l.lo, b + l.hi); std::vector<std::vector<uint8_t>> own; for (auto& s : l.s) if (s.kind == kList) { own.push_back(Bytes(b, s)); memset(b + s.off, 0, 12); }
    const uint32_t f = o->At<uint32_t>(kFlags); read(what); r.mem.assign(b + l.lo, b + l.hi); size_t k = 0; for (auto& s : l.s) if (s.kind == kList) { List& q = *(List*)(b + s.off); r.list.push_back(q.max || q.p ? Bytes(b, s) : own[k]); ++k; if (q.p) Free(q.p); }
    memcpy(b + l.lo, blank.data(), blank.size()); o->At<uint32_t>(kFlags) = f; r.ok = true; return true; }      // (as it was: the original does not say what is as usual)
void TwiceNow(UObj* o, Seen& r) { r = Seen(); const Layout& l = LayoutOf(ObjClass(o)); if (l.s.empty()) return; const uint8_t* b = (uint8_t*)o; r.mem.assign(b + l.lo, b + l.hi); for (auto& s : l.s) if (s.kind == kList) r.list.push_back(Bytes(b, s)); r.ok = true; }
void TwiceSecond(UObj* o, const Seen& r) {      // and what does it say now?
    if (!r.ok) return; const Layout& l = LayoutOf(ObjClass(o)); const uint8_t* b = (uint8_t*)o; Two t = {{o->At<uint32_t>(0x28), o->At<uint32_t>(0x2c)}, ObjClass(o), {}, {}}; if (r.mem.size() != (size_t)(l.hi - l.lo)) return; size_t k = 0;
    for (auto& s : l.s) { if (s.kind == kHeavy) continue; if (s.kind == kList) { const auto& w = r.list[k++]; std::vector<uint8_t> n = Bytes(b, s); if (w == n) continue; KeepIn(w, s); KeepIn(n, s); t.list.push_back({s.off, s.size, w, std::move(n), s.things}); continue; }
        const uint32_t w = Read(r.mem.data() + s.off - l.lo, s.kind, s.mask), n = Read(b + s.off, s.kind, s.mask); if (w == n) continue; if (s.thing) { Keep((UObj*)(uintptr_t)w); Keep((UObj*)(uintptr_t)n); } t.part.push_back({s.off, s.kind, s.mask, w, n, s.thing}); }
    if (t.part.empty() && t.list.empty()) s_two.erase(o); else s_two[o] = std::move(t); }
bool TwiceLevel(UObj* level) {      // the level says in advance where which picture is needed, and knows only the Remaster's. Without that the engine finds it out; what it said is kept for the saved games
    uint8_t* l = (uint8_t*)level + 0x4204; if (s_hold) EmptyLists(s_held); memcpy(s_held, l, sizeof s_held); memset(l, 0, sizeof s_held); EmptyLists(l); s_level = level; return s_hold = true; }
void TwicePackage(UObj* pack) { const int n = pack->At<int>(0x28); if (std::find(s_packs.begin(), s_packs.end(), n) == s_packs.end()) s_packs.push_back(n); }
bool TwiceAny() { return !s_two.empty() || s_hold; }
void TwiceForget() {      // another level
    if (s_hold) EmptyLists(s_held); s_hold = false; s_level = nullptr; s_two.clear(); s_kept.clear(); }
void TwiceRead(UObj* o) {      // read out of a saved game: what is still as the Remaster has it is the original's again
    if (o == s_level) { TwiceLevel(o); return; } const Two* t = Known(o); if (!t) return; uint8_t* b = (uint8_t*)o; bool any = false;
    for (auto& p : t->part) if (Read(b + p.off, p.kind, p.mask) == p.was) { Write(b + p.off, p.kind, p.mask, p.now); any = true; }
    for (auto& q : t->list) { List& l = *(List*)(b + q.off); const size_t n = l.p && l.n > 0 ? (size_t)l.n * q.size : 0; if (n != q.was.size() || (n && memcmp(l.p, q.was.data(), n))) continue; l.n = 0; const int c = (int)q.now.size() / q.size; if (c) { const int at = ((int (__thiscall*)(List*, int, int))G(A::ListAdd))(&l, c, q.size); memcpy(l.p + at * q.size, q.now.data(), q.now.size()); } any = true; }
    if (any) ++s_put; }
void TwiceSaving(bool begins) {      // a game is saved: as long as it is written, everything is as the Remaster has it
    if (!begins) { if (s_shown) { uint8_t* q = (uint8_t*)s_level + 0x4204; memcpy(s_held, q, 60); memcpy(q, s_own, 60); s_shown = false; }      // (the engine lays the lists out anew while it writes them)
        for (size_t i = s_undo.size(); i-- > 0;) memcpy(s_undo[i].at, s_undo[i].was, s_undo[i].n); s_undo.clear(); return; } if (!TwiceAny()) return; LARGE_INTEGER a, z, f; QueryPerformanceCounter(&a);
    int n = 0, things = 0, made = 0; UObj** o = Objects(&n); std::unordered_map<UObj*, bool> kinds; for (auto& t : s_two) kinds[t.second.cls] = true; bool level = false; std::unordered_set<UObj*> there(o, o + n); auto Gone = [&](uint32_t q) { return q && !there.count((UObj*)(uintptr_t)q); };
    for (int i = 0; i < n; ++i) { UObj* x = o[i]; if (!x) continue; if (x == s_level) level = true; if (!kinds.count(ObjClass(x))) continue; const Two* t = Known(x); if (!t) continue; uint8_t* b = (uint8_t*)x; bool any = false;
        for (auto& p : t->part) if (Read(b + p.off, p.kind, p.mask) == p.now && !(p.thing && Gone(p.was))) { Remember(b + p.off, p.kind == kByte ? 1 : 4); Write(b + p.off, p.kind, p.mask, p.was); any = true; }
        for (auto& q : t->list) { List& l = *(List*)(b + q.off); const size_t c = l.p && l.n > 0 ? (size_t)l.n * q.size : 0; if (c != q.now.size() || (c && memcmp(l.p, q.now.data(), c))) continue; bool gone = false; for (size_t i = 0; i + q.size <= q.was.size(); i += q.size) for (int g : q.things) gone |= Gone(*(const uint32_t*)(q.was.data() + i + g)); if (gone) continue; Remember(b + q.off, 12); l.p = q.was.empty() ? nullptr : (uint8_t*)q.was.data(); l.n = l.max = (int)q.was.size() / q.size; any = true; }
        if (any) { ++things; if (!s_two.count(x)) ++made; } }
    if (s_hold && level) { uint8_t* q = (uint8_t*)s_level + 0x4204; memcpy(s_own, q, 60); memcpy(q, s_held, 60); s_shown = true; }
    QueryPerformanceCounter(&z); QueryPerformanceFrequency(&f); ++s_saves; Log("A game is saved: %d things are written as the Remaster has them (%d of them made since)%s (%.1f ms)", things, made, s_hold && level ? ", the level's lists too" : "", (z.QuadPart - a.QuadPart) * 1000. / f.QuadPart); }
void TwiceSaid(FILE* f) { size_t p = 0, l = 0; for (auto& t : s_two) { p += t.second.part.size(); l += t.second.list.size(); } fprintf(f, "different in the two: %zu things, %zu settings and %zu lists; kept for that: %zu; %d put back after reading a saved game, %d saves\n", s_two.size(), p, l, s_kept.size(), s_put, s_saves); }
// what is only in the original's file must not be named in a saved game: it could not be found again
static UObj* (__fastcall* o_Names)(UObj*, void*, UObj**); static UObj* __fastcall Hk_Names(UObj* ar, void* e, UObj** p) {
    if (!s_packs.empty() && *p) { UObj* t = *p; for (int g = 0; g < 12 && t->At<UObj*>(kOuter); ++g) t = t->At<UObj*>(kOuter); if (std::find(s_packs.begin(), s_packs.end(), t->At<int>(0x28)) != s_packs.end()) return ar; } return o_Names(ar, e, p); }
// as long as the level is used, so is what is kept for it
static void (__fastcall* o_Used)(void*, void*, UObj*); static void __fastcall Hk_Used(void* ar, void* e, UObj* o) {
    const bool now = o && o == s_level && (o->At<uint32_t>(kFlags) & 2); o_Used(ar, e, o); if (!now || (o->At<uint32_t>(kFlags) & 2)) return; auto Name = (void* (__fastcall*)(void*, void*, UObj**))G(0x10d8c770);
    for (auto i = s_kept.begin(); i != s_kept.end();) { UObj* t = *i; Name(ar, nullptr, &t); if (t) ++i; else i = s_kept.erase(i); }
    if (s_hold) for (int at : {0, 0x14, 0x28}) { const List& l = *(const List*)(s_held + at); const int size = at == 0x14 ? 0xc : 0x20; for (int i = 0; i < l.n && l.p; ++i) Name(ar, nullptr, (UObj**)(l.p + i * size + 8)); } }      // (the level's lists name the Remaster's pictures)
void TwiceEarly() { GameCodeHook(G(0x10d8c5d0), (void*)&Hk_Used, (void**)&o_Used, "what is still used"); GameCodeHook(G(0x10d89110), (void*)&Hk_Names, (void**)&o_Names, "the things a saved game names"); }
// for tests: does anything name something that is gone?
int TwiceCheck(FILE* f) {
    int n = 0, bad = 0; UObj** o = Objects(&n); std::unordered_set<UObj*> there(o, o + n); static const Field ms = FieldIn("StaticMesh", "Materials"); UObj* mesh = ClassOf("StaticMesh"); auto Name = [&](UObj* x) { std::string p = ObjName(x); for (UObj* g = x->At<UObj*>(kOuter); g && there.count(g) && p.size() < 200; g = g->At<UObj*>(kOuter)) p = ObjName(g) + "." + p; return ObjName(ObjClass(x)) + " " + p; };
    auto Say = [&](UObj* x, int at, UObj* q) { if (++bad > 12) return; if (f) fprintf(f, "  %s +%x names %p, which is gone%s\n", Name(x).c_str(), at, q, WholeFrom(x) ? " (2007)" : ""); else Log("%s +%x names %p, which is gone%s", Name(x).c_str(), at, q, WholeFrom(x) ? " (2007)" : ""); };
    for (int i = 0; i < n; ++i) { UObj* x = o[i]; if (!x || (x->At<uint32_t>(kFlags) & 0x800200)) continue; UObj* c = ObjClass(x); if (!c || !there.count(c)) continue; const uint8_t* b = (uint8_t*)x; const std::string cn = ObjName(c); if (cn.find("Property") != std::string::npos || cn == "Class" || cn == "Function" || cn == "State" || cn == "Struct" || cn == "Enum" || cn == "Const" || cn == "Package" || cn == "TextBuffer") continue;
        if (c == mesh && ms.ok()) { const List& l = *(const List*)(b + ms.off); for (int k = 0; k < l.n && l.p; ++k) { UObj* q = *(UObj**)(l.p + k * A::MaterialStep); if (q && !there.count(q)) Say(x, 0x1000 + k, q); } }
        const Layout& l = LayoutOf(c); for (auto& s : l.s) if (s.thing && s.kind == kWord) { UObj* q = *(UObj* const*)(b + s.off); if (q && !there.count(q)) Say(x, s.off, q); } }
    if (s_hold) for (int at : {0, 0x14, 0x28}) { const List& l = *(const List*)(s_held + at); const int size = at == 0x14 ? 0xc : 0x20; for (int i = 0; i < l.n && l.p; ++i) { UObj* q = *(UObj**)(l.p + i * size + 8); if (q && !there.count(q)) Say(s_level, 0x4204 + at, q); } }
    if (s_level && there.count(s_level)) for (int at : {0, 0x14, 0x28}) { const List& l = *(const List*)((uint8_t*)s_level + 0x4204 + at); const int size = at == 0x14 ? 0xc : 0x20; for (int i = 0; i < l.n && l.p; ++i) { UObj* q = *(UObj**)(l.p + i * size + 8); if (q && !there.count(q)) Say(s_level, 0x14204 + at, q); } }
    if (f) fprintf(f, "%d names of things that are gone, in %d things\n", bad, n); return bad; }
