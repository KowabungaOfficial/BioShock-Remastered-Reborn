#include "common.h"
#include <stddef.h>
Settings g_cfg; bool g_freshRun = false, g_oldFov = false; std::wstring g_original;      // where the original game of 2007 lies, if the player wrote it down (films.cpp)
struct Key { const char* sec; const char* name; int type; size_t off; };       // type 0 int, 1 float
#define KI(s, n) {s, #n, 0, offsetof(Settings, n)}
#define KF(s, n) {s, #n, 1, offsetof(Settings, n)}
static const Key kKeys[] = {
#include "cfg_names.inc"
};
static std::wstring Ini() { return g_modDir + L"BioShockReborn.ini"; }
static std::string Text(const Key& k) { char b[48]; const uint8_t* p = (const uint8_t*)&g_cfg + k.off; if (k.type) snprintf(b, 48, "%g", *(const float*)p); else snprintf(b, 48, "%d", *(const int*)p); return b; }
static void Put(const Key& k, const char* v) { uint8_t* p = (uint8_t*)&g_cfg + k.off; if (k.type) *(float*)p = (float)atof(v); else *(int*)p = atoi(v); }
void SettingsLoad() {
    char ini[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, Ini().c_str(), -1, ini, MAX_PATH, nullptr, nullptr);
    g_freshRun = GetFileAttributesW(Ini().c_str()) == INVALID_FILE_ATTRIBUTES;
    for (const Key& k : kKeys) { char b[64]; if (GetPrivateProfileStringA(k.sec, k.name, "", b, 64, ini)) Put(k, b); }
    // 1.00 and 1.01 came with a field of view of 75. The game's own is 100: whoever never changed it gets that now
    if (FILE* f = _wfopen(Ini().c_str(), L"rb")) { char l[96] = ""; if (fgets(l, sizeof l, f) && (strstr(l, "Reborn 1.00") || strstr(l, "Reborn 1.01")) && g_cfg.fov == 75.f) { g_cfg.fov = 100.f; g_oldFov = true; } fclose(f); }
    { char a[8], b[8]; if (!GetPrivateProfileStringA("Graphics", "textures", "", b, 8, ini)) { GetPrivateProfileStringA("Graphics", "lostTextures", "1", a, 8, ini); GetPrivateProfileStringA("Graphics", "fixMaterials", "1", b, 8, ini); if (!atoi(a) || !atoi(b)) g_cfg.textures = 0; } }      // (what "Remake Lost Textures" and "Fix Wrong Textures" were up to 1.03)
    wchar_t w[MAX_PATH] = L""; GetPrivateProfileStringW(L"Sound", L"originalGame", L"", w, MAX_PATH, Ini().c_str()); g_original = w;
}
void SettingsSave() {
    FILE* f = _wfopen((Ini() + L".tmp").c_str(), L"wb"); if (!f) return;
    fprintf(f, "; %s %s. The game's own Options menu changes all of this.\r\n", BSR_NAME, BSR_VERSION);
    const char* sec = "";
    for (const Key& k : kKeys) {
        if (!strcmp(k.sec, "Debug") && Text(k) == "0") continue;
        if (strcmp(sec, k.sec)) fprintf(f, "\r\n[%s]\r\n", sec = k.sec);
        fprintf(f, "%s=%s\r\n", k.name, Text(k).c_str());
        if (!strcmp(k.name, "filmSound") && !g_original.empty()) { char b[MAX_PATH * 2] = ""; WideCharToMultiByte(CP_ACP, 0, g_original.c_str(), -1, b, sizeof b, nullptr, nullptr); fprintf(f, "originalGame=%s\r\n", b); }
    }
    const bool ok = !ferror(f); fclose(f);
    if (ok) MoveFileExW((Ini() + L".tmp").c_str(), Ini().c_str(), MOVEFILE_REPLACE_EXISTING);
}
bool SettingsSet(const char* key, const char* val) { for (const Key& k : kKeys) if (!_stricmp(k.name, key)) { Put(k, val); return true; } return false; }
std::string SettingsGet(const char* key) { for (const Key& k : kKeys) if (!_stricmp(k.name, key)) return Text(k); return "?"; }
