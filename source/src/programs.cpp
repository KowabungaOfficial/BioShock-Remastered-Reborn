// The Remaster brings its programs for the graphics card ready made: one for each way its own materials use their pictures, and for each number of lamps. A material of the original game that uses them in another way has none and would stay black.
// The original has such a store of its own, made for its materials, and its programs take what the engine gives them in the same places. So what the Remaster's store lacks is looked for there: in the player's copy of the original.
// Where that has none either, the one that comes nearest has to do. The name of a program is a row of bits, first the slots of the material (which picture, which of its channels), then the rest. So where one is missing, the mod asks for the one that comes nearest: it reads the same pictures from the
// same places, and at most a mask for the shine comes from another channel or is not used. programs.inc: the ways one of the two stores has programs for, 14 slots, 8 channels, two marks.
#include "engine.h"
#include "addr.h"
#include "pictures.h"
#include <string.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <unordered_map>
#include <map>
#include <mutex>
#include <string>
#include <vector>
struct Way { uint8_t slot[14], ch[14], packed, shine; }; static const uint8_t kMask[14] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 1, 1}; enum { DIF, OPA, SUB, SUBM, NRM, EMI, EMIM, ENV, ENVM, SPM, SPC, GLO, CLI, HEI };
static const char* const kWays[] = {
#include "programs.inc"
};
static std::vector<Way> s_ways; static void Ways() { if (!s_ways.empty()) return; for (const char* t : kWays) { Way w = {}; int k = 14; for (int i = 0; i < 14; ++i) { w.slot[i] = (uint8_t)(t[i] <= '9' ? t[i] - '0' : t[i] - 'a' + 10); if (kMask[i]) w.ch[i] = (uint8_t)(t[k++] - '0'); } w.packed = t[k] - '0'; w.shine = t[k + 1] - '0'; s_ways.push_back(w); } }
static __thread Way t_way; static __thread int t_bits = 0;      // the material whose program is looked for just now
static int Bits(const Way& w) { int n = 0; for (int i = 0; i < 14; ++i) n = std::max(n, (int)w.slot[i]); int b = 0; while (n) { n >>= 1; ++b; } return std::max(1, b); }
static int Length(int b) { return 14 * b + 8 * 2 + 2; }
static bool Bit(const uint32_t* k, int i) { return i < 128 && (k[i >> 5] >> (i & 31) & 1); }
static float Far(const Way& a, const Way& b) {      // a: wanted, b: there
    float d = 0; auto P = [&](int i) { return a.slot[i]; }; auto C = [&](int i) { return b.slot[i]; }; auto Same = [&](int i) { return a.slot[i] == b.slot[i] && (!kMask[i] || !a.slot[i] || a.ch[i] == b.ch[i]); };
    if (P(DIF) != C(DIF)) d += 40; if (!Same(OPA)) d += !P(OPA) ? 40 : !C(OPA) ? 25 : P(OPA) != C(OPA) ? 30 : 12; if (!Same(SUB)) d += C(SUB) ? 30 : 4; if (!Same(SUBM)) d += C(SUBM) ? 6 : 3; if (P(NRM) != C(NRM)) d += C(NRM) ? 40 : 5;
    if (P(EMI) != C(EMI)) d += !P(EMI) ? 30 : !C(EMI) ? 8 : 20; if (!Same(EMIM)) d += !P(EMIM) ? 4 : !C(EMIM) ? (C(EMI) ? 9 : 0) : P(EMIM) != C(EMIM) ? 10 : 5; if (P(ENV) != C(ENV)) d += C(ENV) ? 30 : 3; if (!Same(ENVM)) d += 2;
    if (P(SPM) && !P(SPC)) d += Same(SPM) ? (C(SPC) ? 2 : 0) : !C(SPM) ? (C(SPC) == P(SPM) ? 1.f : C(SPC) ? 2.2f : 2.5f) : C(SPM) == P(SPM) && !C(SPC) ? 1.5f : 3;
    else if (!P(SPM) && P(SPC)) d += C(SPC) == P(SPC) ? (C(SPM) ? (b.ch[SPM] == 3 ? 1.2f : 3) : 0) : C(SPC) ? 4 : C(SPM) == P(SPC) ? 1.5f : 2.5f;
    else if (P(SPM) && P(SPC)) d += Same(SPM) && C(SPC) == P(SPC) ? 0 : C(SPC) == P(SPC) ? (C(SPM) ? 1.5f : 1.f) : Same(SPM) && !C(SPC) ? 1.f : 3;
    else d += C(SPC) || C(SPM) ? 1.5f : 0;
    if (!Same(GLO)) d += !C(GLO) ? .6f : !P(GLO) ? 1.2f : P(GLO) != C(GLO) ? 1 : .5f; if (!Same(CLI)) d += !C(CLI) ? 3 : !P(CLI) ? 20 : P(CLI) != C(CLI) ? 8 : 4; if (!Same(HEI)) d += !C(HEI) ? .7f : !P(HEI) ? 10 : P(HEI) != C(HEI) ? 6 : 3;
    if (a.packed != b.packed && C(NRM)) d += 50; if (a.shine != b.shine) d += 2.5f; return d; }
static void (__fastcall* o_Tell)(uint8_t*, void*, int, void*, int, int); static void __fastcall Hk_Tell(uint8_t* f, void* e, int stage, void* list, int x, int y) {      // a material says how it uses its pictures
    static const int at[14] = {0xec, 0xf0, 0xf8, 0xfc, 0x104, 0x108, 0x10c, 0x128, 0x12c, 0x114, 0x11c, 0x120, 0x134, 0x13c}; if (stage == 1) { for (int i = 0; i < 14; ++i) { t_way.slot[i] = (uint8_t)*(int*)(f + at[i]); t_way.ch[i] = kMask[i] ? (uint8_t)*(int*)(f + at[i] + 4) : 0; } t_bits = *(int*)(f + 0xe0); } o_Tell(f, e, stage, list, x, y); }
// ------------------------------------------------------------------ the original's store: a list of names, bits and programs
std::wstring OriginalFile(const wchar_t* path); struct Stored { uint32_t size, stamp; uint8_t* data; }; struct Spot2 { uint32_t at, size; }; static std::unordered_map<uint64_t, Spot2> s_there; static std::unordered_map<uint64_t, Stored*> s_taken; static std::unordered_map<uint64_t, std::string> s_names; static std::mutex s_old, s_nameLock; static int s_read = 0; static HANDLE s_store = INVALID_HANDLE_VALUE; static int s_exact = 0;
static uint64_t Name(const wchar_t* n, const void* bits) { uint64_t h = 1469598103934665603ull; for (; *n; ++n) h = (h ^ (uint8_t)towlower(*n)) * 1099511628211ull; const uint8_t* b = (const uint8_t*)bits; for (int i = 0; i < 16; ++i) h = (h ^ b[i]) * 1099511628211ull; return h; }
static bool Store() {      // (with s_old held) reads where in it everything is
    if (s_read) return s_read > 0; const std::wstring p = OriginalFile(L"Builds\\Release\\ShaderCache.pcs10"); if (p.empty()) return false; s_read = -1; LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a); HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) { Log("%ls is not there", p.c_str()); return false; }
    const uint32_t size = GetFileSize(h, nullptr); std::vector<uint8_t> w(1 << 20); uint32_t from = 0, have = 0, at = 4; auto Get = [&](uint32_t o, uint32_t n) -> const uint8_t* { if (o < from || o + n > from + have) { if (o + n > size || n > w.size()) return nullptr; SetFilePointer(h, o, nullptr, FILE_BEGIN); DWORD got = 0; if (!ReadFile(h, w.data(), (DWORD)w.size(), &got, nullptr) || got < n) return nullptr; from = o; have = got; } return w.data() + (o - from); };
    while (at + 30 < size) { const uint8_t* q = Get(at, 5); if (!q) break; uint32_t n = q[0] & 0x3f, k = 1; if (q[0] & 0x40) for (int s = 6; k < 5; s += 7) { n |= (q[k] & 0x7f) << s; if (!(q[k++] & 0x80)) break; } if (!n || n > 400) break; q = Get(at + k, n * 2 + 24); if (!q) break; std::wstring t(n, L'\0'); memcpy(&t[0], q, n * 2); if (t[n - 1]) break; Spot2 x; memcpy(&x.size, q + n * 2 + 16, 4); x.at = at + k + n * 2 + 24; if (x.size < 40 || x.at + x.size > size) break; s_there[Name(t.c_str(), q + n * 2)] = x; at = x.at + x.size; }
    if (s_there.size() > 1000) { s_store = h; s_read = 1; } else CloseHandle(h); QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); Log("Programs of the original: %zu, %u of %u bytes read (%.0f ms)", s_there.size(), at, size, (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart); return s_read > 0; }
bool ProgramsThere() { std::lock_guard<std::mutex> l(s_old); return Store(); }
bool ProgramName(uint64_t hash, char* to, size_t n) { std::lock_guard<std::mutex> l(s_nameLock); auto i = s_names.find(hash); if (i == s_names.end()) return false; snprintf(to, n, "%s", i->second.c_str()); return true; }      // (the Remaster's programs say themselves what they are for, these do not)
int ProgramOriginal(uint32_t* key) {      // like the engine's own function: where the place of a program is noted
    if (!key[1]) return 0; const wchar_t* name = (const wchar_t*)(uintptr_t)key[0]; std::lock_guard<std::mutex> l(s_old); if (!Store()) return 0; const uint64_t k = Name(name, key + 3); auto t = s_taken.find(k); if (t != s_taken.end()) return (int)(uintptr_t)&t->second; auto i = s_there.find(k); if (i == s_there.end()) return 0;
    Stored* s = new Stored{i->second.size, 0, new uint8_t[i->second.size]}; DWORD got = 0; OVERLAPPED o = {}; o.Offset = i->second.at; if (!ReadFile(s_store, s->data, s->size, &got, &o) || got != s->size || memcmp(s->data, "DXBC", 4)) { delete[] s->data; delete s; s_there.erase(i); return 0; }
    std::string what; for (const wchar_t* c = name; *c && *c != L'.'; ++c) what += (char)*c; what += "_hlsl_"; if (const wchar_t* e = wcsstr(name, L"VertexFactory_")) { if ((e = wcsstr(e, L".hlsl"))) for (e += 5; *e; ++e) what += (char)*e; } uint64_t h = 1469598103934665603ull; for (uint32_t j = 0; j < s->size; ++j) h = (h ^ s->data[j]) * 1099511628211ull; { std::lock_guard<std::mutex> m(s_nameLock); s_names[h] = what; }
    ++s_exact; return (int)(uintptr_t)&(s_taken[k] = s); }
static std::mutex s_m; struct Key { uint32_t k[4]; uint32_t name; bool operator<(const Key& o) const { return memcmp(this, &o, sizeof o) < 0; } }; static std::map<Key, Key> s_known; int g_nearProgram = 0; static float s_farthest = 0;
int ProgramNear(int (__fastcall* find)(int*, void*, uint32_t*), int* store, void* e, uint32_t* key, const char* who) {      // 0: nothing near either
    if (!WholeOn()) return 0; if (const int r = ProgramOriginal(key)) return r; if (!t_bits || !key[1]) return 0; const wchar_t* name = (const wchar_t*)(uintptr_t)key[0]; if (!wcsstr(name, L"MaterialFactory_Shader.hlsl") || !wcsstr(name, L"PS")) return 0; uint32_t h = 2166136261u; for (const wchar_t* c = name; *c; ++c) h = (h ^ *c) * 16777619u;
    uint32_t want[7]; memcpy(want, key, sizeof want); Key k; memcpy(k.k, key + 3, 16); k.name = h; std::lock_guard<std::mutex> l(s_m); auto q = s_known.find(k); if (q != s_known.end()) { if (q->second.name) return 0; memcpy(want + 3, q->second.k, 16); const int r = find(store, e, want); return r ? r : ProgramOriginal(want); }
    Ways(); Way w = t_way; const int len = Length(t_bits); { int p = 0; for (int i = 0; i < 14; ++i) { int v = 0; for (int j = 0; j < t_bits; ++j) v |= Bit(k.k, p++) << j; if (v != w.slot[i]) return 0; if (kMask[i]) p += 2; } } w.packed = Bit(k.k, len - 2); w.shine = Bit(k.k, len - 1); int most = 0; for (int i = 0; i < 14; ++i) most = std::max(most, (int)w.slot[i]);
    std::vector<std::pair<float, const Way*>> rows; for (const Way& x : s_ways) { bool ok = true; for (int i = 0; i < 14 && ok; ++i) ok = x.slot[i] <= most; if (!ok) continue; const float d = Far(w, x); if (d < 24) rows.push_back({d, &x}); } std::sort(rows.begin(), rows.end(), [](const std::pair<float, const Way*>& a, const std::pair<float, const Way*>& b) { return a.first < b.first; });
    for (auto& n : rows) { const Way& x = *n.second; uint32_t b[4] = {}; int p = 0; auto Put = [&](int v, int c) { for (int j = 0; j < c; ++j, ++p) if (p < 128 && (v >> j & 1)) b[p >> 5] |= 1u << (p & 31); }; const int c = Bits(x); for (int i = 0; i < 14; ++i) { Put(x.slot[i], c); if (kMask[i]) Put(x.ch[i], 2); } Put(x.packed, 1); Put(x.shine, 1); for (int i = len; i < 128; ++i) Put(Bit(k.k, i), 1); memcpy(want + 3, b, 16);
        int r = find(store, e, want); if (!r) r = ProgramOriginal(want); if (r) { Key to; memcpy(to.k, b, 16); to.name = 0; s_known[k] = to; ++g_nearProgram; s_farthest = std::max(s_farthest, n.first); if (g_cfg.dbgLog) { std::string s; static const char* const n14[14] = {"D", "O", "Sub", "SubM", "N", "E", "EM", "Env", "EnvM", "SM", "SC", "G", "Clip", "H"}; auto Say = [&](const Way& y) { std::string t; for (int i = 0; i < 14; ++i) if (y.slot[i]) t += std::string(n14[i]) + std::to_string(y.slot[i]) + (kMask[i] ? std::string(".") + "rgba"[y.ch[i]] : "") + " "; return t; }; Log("Program for %s: %sinstead of %s(%.1f)", who, Say(x).c_str(), Say(w).c_str(), n.first); } return r; } }
    Key no = {}; no.name = 1; s_known[k] = no; return 0; }
void ProgramsSaid(FILE* f) { fprintf(f, "programs out of the original's store: %d, nearest ones: %d, the farthest at %.1f; stamps count: %d\n", s_exact, g_nearProgram, s_farthest, !GV<int>(0x11bf1d18)); }
void ProgramsEarly() { if (WholeOn()) std::thread([] { ProgramsThere(); }).detach(); GameCodeHook(G(A::TellSlots), (void*)&Hk_Tell, (void**)&o_Tell, "a material says how it uses its pictures"); }
