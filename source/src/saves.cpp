// The last five saves are kept a second time, in Documents\BioshockHD\Bioshock\Save Backups: "Backup 1" is the newest. A save that the
// game writes over or leaves empty (that happens) is still there. To use one, copy it into the SaveGames folder next to it.
#include "common.h"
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
static DWORD WINAPI Watch(LPVOID) {
    const std::wstring root = Root(), dir = root + L"SaveGames\\"; if (root.empty()) return 0; FILETIME kept = {}; { auto l = List(dir, L"*.bsb"); if (!l.empty()) { kept = l[0].t; if (g_cfg.saveBackups && l[0].size && List(root + L"Save Backups\\", L"Backup 1*.bsb").empty()) Keep(root, l[0]); } }
    Save last = {}; for (;;) { Sleep(1500); if (!g_cfg.saveBackups) continue; auto l = List(dir, L"*.bsb"); if (l.empty() || CompareFileTime(&l[0].t, &kept) <= 0) continue;
        if (l[0].name != last.name || l[0].size != last.size || CompareFileTime(&l[0].t, &last.t)) { last = l[0]; continue; }      // it is still being written
        kept = l[0].t; if (l[0].size < 1024) { Log("The game left an empty save: %ls. The one before it is in the Save Backups folder", l[0].name.c_str()); continue; } Keep(root, l[0]); } }
void SavesStart() { if (HANDLE h = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr)) { SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(h); } }
