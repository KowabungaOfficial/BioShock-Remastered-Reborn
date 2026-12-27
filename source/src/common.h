// BioShock Remastered Reborn - shared declarations
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dinput.h>
#include <xinput.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

#define BSR_NAME    "BioShock Remastered Reborn"
#define BSR_VERSION "1.00"
#define BSR_VERSION_W L"1.00"
#define BSR_EXE_TIME 0x5bbd3a7a
#define BSR_EXE_SIZE 0x1716000

void Log(const char* fmt, ...);

extern std::wstring g_gameDir;   // folder that holds BioshockHD.exe (with trailing backslash)
extern std::wstring g_modDir;    // g_gameDir + L"BioShockReborn\\"
extern bool g_isGame;            // the version of the game the mod knows
extern uint32_t g_delta;         // where the program was loaded, less where it was linked for (0x10900000)
template <class T = void*> inline T G(uint32_t a) { return (T)(uintptr_t)(a + g_delta); }        // an address of the game's as the disassembly has it
template <class T> inline T& GV(uint32_t a) { return *(T*)(uintptr_t)(a + g_delta); }

#include "cfg.h"
extern Settings g_cfg;
extern bool g_freshRun;
void SettingsLoad();
void SettingsSave();
bool SettingsSet(const char* key, const char* val);
std::string SettingsGet(const char* key);

// ---------------------------------------------------------------- hooks
void  HooksTogether(bool on);
bool  IatHook(HMODULE mod, const char* dll, const char* func, void* hook, void** orig);
void* VtableHook(void* obj, int index, void* hook);
bool  InGameCode(void* p);
bool  CodeHook(void* target, void* detour, void** orig, const char* what);
bool  GameCodeHook(void* target, void* detour, void** orig, const char* what);
bool  ApiHook(const wchar_t* dll, const char* func, void* detour, void** orig);
bool  ApiUnhook(const wchar_t* dll, const char* func);
uint8_t* PatternScan(HMODULE mod, const char* pattern, uint8_t* start = nullptr);
bool  WriteMem(void* dst, const void* src, size_t len);
bool  ReadMem(uint32_t a, void* o, size_t n);

// ---------------------------------------------------------------- d3d (d3d.cpp)
extern HWND g_hwnd;
extern bool g_usingDxvk;
extern const char* g_rendererNote;
extern ID3D11Device* g_dev; extern ID3D11DeviceContext* g_ctx; extern IDXGISwapChain* g_swap;
void HookDevice(ID3D11Device* dev, ID3D11DeviceContext* ctx);
extern volatile LONG g_frameNo;

// ---------------------------------------------------------------- the rest
void RemoteStart();
void RemoteFrame(IDXGISwapChain* sc);
bool RemotePad(XINPUT_GAMEPAD& g);
void CaptureCommand(FILE* f, const std::string& line);
void RestartGame();
