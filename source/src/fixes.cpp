// Mistakes of the game that can stop a playthrough, put right.
#include "engine.h"
#include <vector>
#include <string>
#include <d3d9.h>

// Searching again (the Scrounger tonic) rolls new contents for a container. A thing there is only one of is gone then, even one the story needs: Langford's safe
// in Arcadia is the known case. A container with such a thing in it cannot be searched again until the thing was taken out.
static bool IsClassOf(UObj* c, const char* name) { for (int i = 0; c && i < 40; ++i, c = SuperOf(c)) if (ObjName(c) == name) return true; return false; }
static bool HoldsQuestItem(UObj* box) {
    static const Field lo = FieldIn("LootSlot", "Loot"), ic = FieldIn("ItemStack", "ItemClass"); if (!box || !lo.ok() || !ic.ok()) return false;
    for (int i = 0; i < 3; ++i) { UObj* s = box->At<UObj*>(0x40 + i * 4); UObj* l = s ? s->At<UObj*>(lo.off) : nullptr; UObj* c = l ? l->At<UObj*>(ic.off) : nullptr; if (c) for (const char* w : {"QuestItem", "QuestLog", "CraftingFormula", "Plasmid", "Freebie"}) if (IsClassOf(c, w)) return true; }
    return false; }
static int (__fastcall* o_CanReRoll)(UObj*);
static int __fastcall Hk_CanReRoll(UObj* m) { const int r = o_CanReRoll(m); if (r && HoldsQuestItem(m->At<UObj*>(0x50))) { if (g_cfg.dbgLog) Log("This container holds something the story needs: it is not rolled again"); return 0; } return r; }

static UObj* Manager() { extern UObj* Player(); static const Field pw = FieldIn("Controller", "Pawn"), im = FieldIn("ShockPlayer", "InventoryManager"); UObj* c = Player(); UObj* p = c && pw.ok() ? c->At<UObj*>(pw.off) : nullptr; return p && im.ok() ? p->At<UObj*>(im.off) : nullptr; }
void LootList(FILE* f, const std::string& what) {      // tests: what the containers of the level hold
    int n = 0, k = 0; UObj** o = Objects(&n); const Field lo = FieldIn("LootSlot", "Loot"), ic = FieldIn("ItemStack", "ItemClass"), ow = FieldIn("Container", "Owner"), sp = FieldIn("LootSlot", "LootSpec");
    for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])) == "Container") { std::string s; bool q = HoldsQuestItem(o[i]); for (int j = 0; j < 3; ++j) { UObj* t = o[i]->At<UObj*>(0x40 + j * 4); UObj* l = t ? t->At<UObj*>(lo.off) : nullptr; UObj* c = l ? l->At<UObj*>(ic.off) : nullptr; UObj* p = t ? t->At<UObj*>(sp.off) : nullptr; static const Field si = FieldIn("LootItemSpecification", "ItemClass"); UObj* pc = p && IsA(p, "LootItemSpecification") && si.ok() ? p->At<UObj*>(si.off) : nullptr; s += " | " + (c ? ObjName(c) : std::string("-")) + (pc ? " (always " + ObjName(pc) + " < " + (SuperOf(pc) ? ObjName(SuperOf(pc)) : std::string()) + ")" : p ? " (" + ObjName(ObjClass(p)) + ")" : ""); if (c) { UObj* u = SuperOf(c); if (u) s += " < " + ObjName(u); } }
        UObj* w = o[i]->At<UObj*>(ow.off); const std::string line = (w ? ObjName(w) : std::string("?")) + s; if (!what.empty() && line.find(what) == std::string::npos && !(what == "quest" && q)) continue; uint8_t fake[0x100] = {}; UObj* im = Manager(); if (!im) continue; memcpy(fake, im, sizeof fake); *(UObj**)(fake + 0x50) = o[i]; const int was = o_CanReRoll ? o_CanReRoll((UObj*)fake) : -1, now = o_CanReRoll ? Hk_CanReRoll((UObj*)fake) : -1; fprintf(f, "%p %ssearch again: the game %d, now %d; %s\n", o[i], q ? "QUEST " : "", was, now, line.c_str()); if (++k > 60) break; }
    fprintf(f, "%d\n", k); }
// tests: "safe <label>": opens a container as the player does and searches it again, as with the tonic: with the mod, and as the game does it
bool CallScript(UObj* o, const char* name, void* parms);
void SafeTest(FILE* f, const std::string& label) {
    extern UObj* Player(); UObj *who = nullptr, *box = nullptr; int n = 0; UObj** o = Objects(&n); const Field la = FieldIn("Actor", "Label"), ow = FieldIn("Container", "Owner"), ti = FieldIn("Container", "NumTimesRolled"), im = FieldIn("ShockPlayer", "InventoryManager"), pw = FieldIn("Controller", "Pawn");
    for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])) == "Container") { UObj* w = ow.ok() ? o[i]->At<UObj*>(ow.off) : nullptr; if (w && IsA(w, "Actor") && la.ok() && NameOf(w->At<uint32_t>(la.off), w->At<uint32_t>(la.off + 4)) == label) { who = w; box = o[i]; } }
    UObj* pc = Player(); UObj* p = pc ? pc->At<UObj*>(pw.off) : nullptr; UObj* m = p && im.ok() ? p->At<UObj*>(im.off) : nullptr; if (!who || !box || !m || !ti.ok()) { fprintf(f, "not there (%p %p %p %d)\n", who, box, m, ti.ok()); return; }
    struct { UObj *c, *mat; uint8_t rest[64]; } a = {box, nullptr, {}}; CallScript(p, "OpenContainer", (uint8_t*)&a); const std::string me = ObjName(who); fprintf(f, "opened: "); LootList(f, me); box->At<int>(ti.off) = 0;
    const int game = o_CanReRoll(m), now = Hk_CanReRoll(m); fprintf(f, "with the tonic: the game would search again %d, with the mod %d\n", game, now); uint8_t none[64] = {}; CallScript(p, "ReRollContainer", none); fprintf(f, "searched again, with the mod: "); LootList(f, me);
    box->At<int>(ti.off) = 0; uint8_t no2[64] = {}; CallScript(m, "ReRollContainer", no2); fprintf(f, "searched again, as the game does it: "); LootList(f, me); uint8_t no3[64] = {}; CallScript(m, "CloseContainer", no3); }
// The engine keeps a list of the pictures it draws into. One that is thrown away (a change of the resolution) stays in the list, and is found
// again when its number turns up a second time: the game then works with something that is gone, and crashes.
static void (__fastcall* o_TargetGone)(void*);
static void __fastcall Hk_TargetGone(void* t) { void**& a = GV<void**>(0x11c34d74); void**& b = GV<void**>(0x11c34d78); if (a && b) { void** to = a; for (void** i = a; i != b; ++i) if (*i != t) *to++ = *i; b = to; } o_TargetGone(t); }
// In the first picture after a change of the resolution the view has no target yet. The passes that tint and blur the whole picture (the pause
// menu's, a wound's) look it up all the same and crash: changing the resolution in the pause menu could end the game. They wait for a picture.
static bool TargetKnown(void** pass) { uint8_t* v = pass ? (uint8_t*)*pass : nullptr; if (!v) return false; const uint32_t id = *(uint32_t*)(v + 4); void **a = GV<void**>(0x11c34d74), **b = GV<void**>(0x11c34d78); if (id && a) for (; a != b; ++a) if (*a && *(uint32_t*)((uint8_t*)*a + 0x24) == id) return true; return false; }
static void (__fastcall *o_Tints)(void**), (__fastcall *o_Copies)(void**);
static void __fastcall Hk_Tints(void** p) { if (TargetKnown(p)) o_Tints(p); }
static void __fastcall Hk_Copies(void** p) { if (TargetKnown(p)) o_Copies(p); }
// At the start the game opens Direct3D 9 to ask the graphics card one thing (can it draw with eight textures at once?) and closes it again. The old
// driver this loads stays, with threads of its own that have nothing to do, in the game's 4 GB. Every card with DirectX 11 has the same answer, so it is given here.
struct Ask9 : IDirect3D9 {
    HRESULT WINAPI QueryInterface(REFIID, void** o) override { if (o) *o = nullptr; return E_NOINTERFACE; } ULONG WINAPI AddRef() override { return 1; } ULONG WINAPI Release() override { return 0; }
    HRESULT WINAPI RegisterSoftwareDevice(void*) override { return D3DERR_NOTAVAILABLE; } UINT WINAPI GetAdapterCount() override { return 1; } HRESULT WINAPI GetAdapterIdentifier(UINT, DWORD, D3DADAPTER_IDENTIFIER9*) override { return D3DERR_NOTAVAILABLE; }
    UINT WINAPI GetAdapterModeCount(UINT, D3DFORMAT) override { return 0; } HRESULT WINAPI EnumAdapterModes(UINT, D3DFORMAT, UINT, D3DDISPLAYMODE*) override { return D3DERR_NOTAVAILABLE; } HRESULT WINAPI GetAdapterDisplayMode(UINT, D3DDISPLAYMODE*) override { return D3DERR_NOTAVAILABLE; }
    HRESULT WINAPI CheckDeviceType(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL) override { return D3DERR_NOTAVAILABLE; } HRESULT WINAPI CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT) override { return D3DERR_NOTAVAILABLE; }
    HRESULT WINAPI CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE, DWORD*) override { return D3DERR_NOTAVAILABLE; } HRESULT WINAPI CheckDepthStencilMatch(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT) override { return D3DERR_NOTAVAILABLE; } HRESULT WINAPI CheckDeviceFormatConversion(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT) override { return D3DERR_NOTAVAILABLE; }
    HRESULT WINAPI GetDeviceCaps(UINT, D3DDEVTYPE, D3DCAPS9* c) override { if (!c) return D3DERR_INVALIDCALL; memset(c, 0, sizeof *c); c->DeviceType = D3DDEVTYPE_HAL; c->DevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_PUREDEVICE; c->MaxTextureWidth = c->MaxTextureHeight = 16384; c->MaxAnisotropy = 16; c->MaxTextureBlendStages = c->MaxSimultaneousTextures = 8; c->MaxStreams = 16; c->VertexShaderVersion = D3DVS_VERSION(3, 0); c->PixelShaderVersion = D3DPS_VERSION(3, 0); return D3D_OK; }
    HMONITOR WINAPI GetAdapterMonitor(UINT) override { return nullptr; } HRESULT WINAPI CreateDevice(UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**) override { return D3DERR_NOTAVAILABLE; } };
static IDirect3D9* WINAPI Hk_Create9(UINT) { static Ask9 a; return &a; }
// When the resolution changes, the pictures the scene is drawn into are given back and made anew. Two of them, the mirror's picture and its depth, are
// forgotten: they stay for good, 16 MB at 4K with every change, until there is no room left.
static void (__fastcall* o_Buffers)(void**); static void** (__fastcall* o_NewBuffers)(void**, void*, void*); static bool s_clean = false;
static void** __fastcall Hk_NewBuffers(void** m, void* e, void* dev) { void** r = o_NewBuffers(m, e, dev); m[9] = m[10] = nullptr; s_clean = true; return r; }      // the game never looks at them, so it does not clear them either
static void __fastcall Hk_Buffers(void** m) { if (s_clean) for (int i : {9, 10}) if (void* p = m[i]) { m[i] = nullptr; (*(void (__thiscall***)(void*, int))p)[0](p, 1); } o_Buffers(m); }
// A film's picture that is not there (any more), or is smaller than the film
static int (WINAPI* o_BinkCopy)(uint8_t*, uint8_t*, int, uint32_t, uint32_t, uint32_t, uint32_t);
static bool Room(uint8_t* p, uint64_t n) { while (n) { MEMORY_BASIC_INFORMATION q; if (!VirtualQuery(p, &q, sizeof q) || q.State != MEM_COMMIT || !(q.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) || (q.Protect & PAGE_GUARD)) return false; const uint64_t k = (uint8_t*)q.BaseAddress + q.RegionSize - p; if (k >= n) return true; n -= k; p += k; } return true; }
static int WINAPI Hk_BinkCopy(uint8_t* bink, uint8_t* to, int pitch, uint32_t h, uint32_t x, uint32_t y, uint32_t fl) {
    if (!bink || !to || pitch <= 0 || !Room(to, (uint64_t)pitch * h)) { static int n = 0; if (n++ < 10) Log("A film's picture has no place to go: left out"); return 0; } return o_BinkCopy(bink, to, pitch, h, x, y, fl); }
void FixesEarly() { static void* was = nullptr; IatHook(GetModuleHandleW(nullptr), "bink2w32.dll", "_BinkCopyToBuffer@28", (void*)&Hk_BinkCopy, (void**)&o_BinkCopy); if (!IatHook(GetModuleHandleW(nullptr), "d3d9.dll", "Direct3DCreate9", (void*)&Hk_Create9, &was)) Log("Direct3D 9 is not asked for");  GameCodeHook(G(0x10e4ad00), (void*)&Hk_Tints, (void**)&o_Tints, "the passes over the whole picture"); GameCodeHook(G(0x10e4aee0), (void*)&Hk_Copies, (void**)&o_Copies, "the copy of the whole picture"); GameCodeHook(G(0x10e0b9b0), (void*)&Hk_NewBuffers, (void**)&o_NewBuffers, "the list of pictures"); GameCodeHook(G(0x10e0ba30), (void*)&Hk_Buffers, (void**)&o_Buffers, "the pictures given back"); GameCodeHook(G(0x10e36180), (void*)&Hk_TargetGone, (void**)&o_TargetGone, "a picture that goes"); GameCodeHook(G(0x109ba2d0), (void*)&Hk_CanReRoll, (void**)&o_CanReRoll, "searching again"); }
