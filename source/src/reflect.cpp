// The engine's own description of its objects: classes, their fields and where these lie. Everything the mod reads or changes in
// an object of the game's scripts is looked up by its name.
#include "engine.h"
#include <unordered_map>
#include <map>
#include <math.h>
namespace { enum { F_SUPER = 0x40, F_NEXT = 0x44, P_DIM = 0x4c, P_SIZE = 0x50, P_FLAGS = 0x54, P_OFF = 0x74, P_SUB = 0x9c, S_CHILD = 0x5c, S_SIZE = 0x60 }; }
UObj* ClassOf(const char* name) {
    static std::unordered_map<std::string, UObj*> s; auto i = s.find(name); if (i != s.end()) return i->second;
    int n = 0; UObj** o = Objects(&n); for (int k = 0; k < n; ++k) if (o[k] && ObjName(o[k]) == name && ObjName(ObjClass(o[k])) == "Class") return s[name] = o[k]; return nullptr; }
UObj* SuperOf(UObj* c) { return c ? c->At<UObj*>(F_SUPER) : nullptr; }
bool IsA(UObj* o, const char* cls) { UObj* w = ClassOf(cls); if (!w) return false; for (UObj* c = ObjClass(o); c; c = SuperOf(c)) if (c == w) return true; return false; }
static bool IsProp(UObj* p) { const std::string c = ObjName(ObjClass(p)); return c.size() > 8 && c.compare(c.size() - 8, 8, "Property") == 0; }
UObj* FieldOf(UObj* cls, const char* name) { for (UObj* c = cls; c; c = SuperOf(c)) for (UObj* p = c->At<UObj*>(S_CHILD); p; p = p->At<UObj*>(F_NEXT)) if (!_stricmp(ObjName(p).c_str(), name) && IsProp(p)) return p; return nullptr; }
Field FieldIn(const char* cls, const char* name) {
    static std::map<std::string, Field> s; const std::string k = std::string(cls) + "." + name; auto i = s.find(k); if (i != s.end()) return i->second;
    Field f = {-1, 0, 0}; UObj* c = ClassOf(cls); if (!c) return f; UObj* p = FieldOf(c, name); if (p) { f.off = p->At<int>(P_OFF); f.size = p->At<int>(P_SIZE); if (ObjName(ObjClass(p)) == "BoolProperty") f.mask = p->At<uint32_t>(P_SUB); } else Log("No field %s", k.c_str()); s[k] = f; return f; }
static void Show(FILE* f, UObj* p, uint8_t* a, int depth) {
    const std::string t = ObjName(ObjClass(p)); a += p->At<int>(P_OFF); uint32_t v = 0; ReadMem((uint32_t)(uintptr_t)a, &v, 4);
    if (t == "FloatProperty") { float x; memcpy(&x, &v, 4); fprintf(f, "%g", x); } else if (t == "IntProperty") fprintf(f, "%d", (int)v); else if (t == "ByteProperty") fprintf(f, "%u", v & 255); else if (t == "BoolProperty") fprintf(f, "%s", v & p->At<uint32_t>(P_SUB) ? "True" : "False");
    else if (t == "NameProperty") { uint32_t n = 0; ReadMem((uint32_t)(uintptr_t)a + 4, &n, 4); fprintf(f, "'%s'", NameOf(v, n).c_str()); } else if (t == "ObjectProperty" || t == "ClassProperty") { uint32_t q; if (!v) fprintf(f, "None"); else if (ReadMem(v + 0x30, &q, 4)) fprintf(f, "%s %08x", ObjName((UObj*)(uintptr_t)v).c_str(), v); }
    else if (t == "StrProperty") { wchar_t w[80] = {}; if (v) ReadMem(v, w, 158); fprintf(f, "\"%ls\"", w); } else if (t == "StructProperty" && depth < 2) { UObj* s = p->At<UObj*>(P_SUB); fprintf(f, "("); bool c = false; for (UObj* q = s->At<UObj*>(S_CHILD); q; q = q->At<UObj*>(F_NEXT)) if (IsProp(q)) { fprintf(f, "%s%s=", c ? "," : "", ObjName(q).c_str()); c = true; Show(f, q, a, depth + 1); } fprintf(f, ")"); }
    else if (t.find("Array") != std::string::npos) { uint32_t n = 0; ReadMem((uint32_t)(uintptr_t)a + 4, &n, 4); fprintf(f, "[%u] at %08x", n, v); } else fprintf(f, "%s %08x", t.c_str(), v);
}
static bool Put(UObj* p, uint8_t* a, const std::string& val) {
    const std::string t = ObjName(ObjClass(p)); a += p->At<int>(P_OFF);
    if (t == "FloatProperty") *(float*)a = (float)atof(val.c_str()); else if (t == "IntProperty") *(int*)a = atoi(val.c_str()); else if (t == "ByteProperty") *a = (uint8_t)atoi(val.c_str()); else if (t == "BoolProperty") { if (atoi(val.c_str())) *(uint32_t*)a |= p->At<uint32_t>(P_SUB); else *(uint32_t*)a &= ~p->At<uint32_t>(P_SUB); }
    else if (t == "StructProperty") { float v[4]; const int n = sscanf(val.c_str(), "%f,%f,%f", v, v + 1, v + 2); if (ObjName(p->At<UObj*>(P_SUB)) == "Rotator") { for (int i = 0; i < n; ++i) ((int*)a)[i] = (int)v[i]; } else memcpy(a, v, n * 4); } else return false; return true; }
void ObjShow(FILE* f, const std::string& who, const std::string& what, const std::string& val, int most) {      // who: an address, or a class (its objects)
    std::vector<UObj*> l; uint32_t a = 0; if (sscanf(who.c_str(), "%8x", &a) == 1 && who.size() == 8) l.push_back((UObj*)(uintptr_t)a);
    else { int n = 0; UObj** o = Objects(&n); for (int i = 0; i < n && (int)l.size() < most; ++i) if (o[i] && ObjName(o[i]) == who) { l.clear(); l.push_back(o[i]); break; } else if (o[i] && ObjName(ObjClass(o[i])).find(who) != std::string::npos && ObjName(ObjClass(o[i])).find("Property") == std::string::npos && ObjName(ObjClass(o[i])) != "Class") l.push_back(o[i]); }
    for (UObj* x : l) { fprintf(f, "%p %s %s in %s\n", x, ObjName(ObjClass(x)).c_str(), ObjName(x).c_str(), ObjName(x->At<UObj*>(0x1c)).c_str()); const bool isc = ObjName(ObjClass(x)) == "Class";
        for (UObj* c = isc ? x : ObjClass(x); c; c = SuperOf(c)) for (UObj* p = c->At<UObj*>(S_CHILD); p; p = p->At<UObj*>(F_NEXT)) if (IsProp(p)) { const std::string n = ObjName(p); if (!what.empty() && what != "*" && _stricmp(n.c_str(), what.c_str()) && !(what[0] == '~' && n.find(what.substr(1)) != std::string::npos)) continue;
            if (isc) { fprintf(f, "  +%x %s %s size %d x%d\n", p->At<int>(P_OFF), ObjName(ObjClass(p)).c_str(), n.c_str(), p->At<int>(P_SIZE), p->At<int>(P_DIM)); continue; }
            if (!val.empty()) Put(p, (uint8_t*)x, val); fprintf(f, "  +%x %s = ", p->At<int>(P_OFF), n.c_str()); Show(f, p, (uint8_t*)x, 0); fprintf(f, "\n"); } } }

