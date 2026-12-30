// The last five saves are kept a second time, in Documents\BioshockHD\Bioshock\Save Backups: "Backup 1" is the newest. A save that the
// game writes over or leaves empty (that happens) is still there. To use one, copy it into the SaveGames folder next to it.
#include "common.h"
static std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
#include <shlobj.h>
#include <algorithm>
struct Save { std::wstring name; FILETIME t; uint64_t size; };
static std::vector<Save> List(const std::wstring& dir, const wchar_t* what) { std::vector<Save> l; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((dir + what).c_str(), &d); if (h == INVALID_HANDLE_VALUE) return l; do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) l.push_back({d.cFileName, d.ftLastWriteTime, ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow}); while (FindNextFileW(h, &d)); FindClose(h);
    std::sort(l.begin(), l.end(), [](const Save& a, const Save& b) { return CompareFileTime(&a.t, &b.t) > 0; }); return l; }
static std::wstring Root() { wchar_t p[MAX_PATH] = L""; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, p))) return L""; return std::wstring(p) + L"\\BioshockHD\\Bioshock\\"; }
static void Keep(const std::wstring& root, const Save& s) {
    const std::wstring to = root + L"Save Backups\\"; CreateDirectoryW(to.c_str(), nullptr); const std::wstring tmp = to + L"new.tmp"; if (!CopyFileW((root + L"SaveGames\\" + s.name).c_str(), tmp.c_str(), FALSE)) { Log("Save backup: the save could not be read (%lu)", GetLastError()); return; }
    auto l = List(to, L"Backup ?*.bsb"); auto num = [](const std::wstring& n) { return n.size() > 7 && iswdigit(n[7]) ? n[7] - L'0' : 0; }; auto rest = [](const std::wstring& n) { const size_t k = n.find(L" - "); return k == std::wstring::npos ? n : n.substr(k + 3); };
    std::sort(l.begin(), l.end(), [&](const Save& a, const Save& b) { return num(a.name) > num(b.name); });      // from the last one: each moves on by one
    for (auto& b : l) { const int n = num(b.name); if (n < 1) continue; if (n >= 5) DeleteFileW((to + b.name).c_str()); else { wchar_t p[24]; swprintf(p, 24, L"Backup %d - ", n + 1); MoveFileExW((to + b.name).c_str(), (to + p + rest(b.name)).c_str(), MOVEFILE_REPLACE_EXISTING); } }
    if (MoveFileExW(tmp.c_str(), (to + L"Backup 1 - " + s.name).c_str(), MOVEFILE_REPLACE_EXISTING)) Log("Save backup: %ls (%llu bytes)", s.name.c_str(), (unsigned long long)s.size); else { Log("Save backup: could not be put in place (%lu)", GetLastError()); DeleteFileW(tmp.c_str()); } }
struct Watcher { std::wstring root; FILETIME kept; Save last; };
// At the start: a save made just before the game was closed is newer than the newest backup (a copy has the time of what it was made from).
static void Begin(Watcher& w) {
    auto l = List(w.root + L"SaveGames\\", L"*.bsb"); if (l.empty()) return; w.kept = l[0].t; if (!g_cfg.saveBackups || l[0].size < 1024) return;
    auto b = List(w.root + L"Save Backups\\", L"Backup ?*.bsb"); if (b.empty() || CompareFileTime(&l[0].t, &b[0].t) > 0) Keep(w.root, l[0]); }
static void Step(Watcher& w) {
    if (!g_cfg.saveBackups) return; auto l = List(w.root + L"SaveGames\\", L"*.bsb"); if (l.empty() || CompareFileTime(&l[0].t, &w.kept) <= 0) return;
    if (l[0].name != w.last.name || l[0].size != w.last.size || CompareFileTime(&l[0].t, &w.last.t)) { w.last = l[0]; return; }      // it is still being written
    w.kept = l[0].t; if (l[0].size < 1024) { Log("The game left an empty save: %ls. The one before it is in the Save Backups folder", l[0].name.c_str()); return; } Keep(w.root, l[0]); }
static DWORD WINAPI Watch(LPVOID) { static Watcher w = {}; w.root = Root(); if (w.root.empty()) return 0; Begin(w); for (;;) { Sleep(1500); Step(w); } }
void SavesDelete(FILE* f, const std::string& n) { const std::wstring r = Root(), p = r + L"SaveGames\\" + Wide(n) + L".bsb"; if (n.find("RebornTest") != 0 || r.empty()) { fprintf(f, "only the tests' own saves\n"); return; } fprintf(f, DeleteFileW(p.c_str()) ? "removed\n" : "nothing there\n"); for (auto& x : List(r + L"SaveGames\\", L"*")) if (n == "RebornTest?") fprintf(f, "  %ls %llu\n", x.name.c_str(), (unsigned long long)x.size);  WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((r + L"Save Backups\\Backup * - RebornTest*.bsb").c_str(), &d); int c = 0; if (h != INVALID_HANDLE_VALUE) { do c += DeleteFileW((r + L"Save Backups\\" + d.cFileName).c_str()) != 0; while (FindNextFileW(h, &d)); FindClose(h); } fprintf(f, "%d backups of it removed\n", c); }
// For tests: the same with made-up saves, in a folder of the mod's own that goes again afterwards
void SavesTest(FILE* f) {
    Watcher w = {}; w.root = g_modDir + L"savetest\\"; const std::wstring g = w.root + L"SaveGames\\", b = w.root + L"Save Backups\\"; CreateDirectoryW(w.root.c_str(), nullptr); CreateDirectoryW(g.c_str(), nullptr);
    auto Make = [&](const wchar_t* n, int size) { Sleep(30); if (FILE* o = _wfopen((g + n).c_str(), L"wb")) { for (int i = 0; i < size; ++i) fputc(size & 255, o); fclose(o); } }; auto Show = [&](const char* what) { fprintf(f, "%s:", what); auto l = List(b, L"*"); std::sort(l.begin(), l.end(), [](const Save& x, const Save& y) { return x.name < y.name; }); for (auto& x : l) fprintf(f, " [%ls, %llu]", x.name.c_str(), (unsigned long long)x.size); fprintf(f, "\n"); };
    Begin(w); Show("no saves"); for (int i = 1; i <= 7; ++i) { Make(i == 4 ? L"Other.bsb" : L"QuickSave.bsb", 2000 + i); Step(w); Step(w); if (i == 1 || i == 5 || i == 7) { char t[30]; snprintf(t, sizeof t, "after %d saves", i); Show(t); } } Step(w); Step(w); Show("nothing new");
    Make(L"QuickSave.bsb", 0); Step(w); Step(w); Show("an empty save"); Make(L"QuickSave.bsb", 3000); { Watcher v = {}; v.root = w.root; Begin(v); Show("saved just before the end, seen at the next start"); Watcher u = {}; u.root = w.root; Begin(u); Show("and at the start after that"); }
    for (const std::wstring& d : {g, b}) { for (auto& x : List(d, L"*")) DeleteFileW((d + x.name).c_str()); RemoveDirectoryW(d.c_str()); } RemoveDirectoryW(w.root.c_str()); }
void SavesStart() { if (HANDLE h = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)) { SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(h); } }
