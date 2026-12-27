// The prompts' buttons. The game has one picture for every button of an Xbox controller; where it would show one of these, it gets the
// mod's picture of the button that does that job on the controller in the player's hands, after any change of the layout.
#include "gfx.h"
#include "buttons_png.h"
#include <SDL3/SDL.h>
#include <unordered_map>
#include <mutex>
int PadStyleShown(); int PadButtonFor(int job);
static std::unordered_map<ID3D11Resource*, int> s_tex; static std::unordered_map<ID3D11ShaderResourceView*, int> s_srv; static std::mutex s_m; static ID3D11ShaderResourceView* s_pic[4][17]; static bool s_tried[4][17]; static volatile LONG s_any = 0;
static uint32_t Hash(const uint8_t* p, UINT pitch, UINT w, UINT h) { uint32_t a = 2166136261u; for (UINT y = 0; y < h; ++y) for (UINT x = 0; x < w * 4; ++x) a = (a ^ p[y * pitch + x]) * 16777619u; return a; }
#include "buttons_known.inc"
void ButtonTexture(ID3D11Texture2D* t, const D3D11_TEXTURE2D_DESC* q, const D3D11_SUBRESOURCE_DATA* i) {      // a texture of the size of the game's buttons was made
    std::lock_guard<std::mutex> l(s_m); if (!s_tex.empty()) s_tex.erase(t); if (q->Width != 64 || q->Height != 64 || !i || !i->pSysMem || (q->Format != DXGI_FORMAT_R8G8B8A8_UNORM && q->Format != DXGI_FORMAT_B8G8R8A8_UNORM && q->Format != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)) return;
    const uint32_t h = Hash((const uint8_t*)i->pSysMem, i->SysMemPitch, 64, 64); int job = -1; for (auto& k : kKnown) if (k.hash == h) job = k.job; if (g_cfg.dbgLog) Log("Texture 64x64 format %d hash %08x%s", q->Format, h, job >= 0 ? ": a button" : ""); if (job >= 0) { s_tex[t] = job; InterlockedExchange(&s_any, 1); } }
void ButtonView(ID3D11Resource* t, ID3D11ShaderResourceView* v) { if (!s_any) return; std::lock_guard<std::mutex> l(s_m); s_srv.erase(v); auto i = s_tex.find(t); if (i != s_tex.end()) s_srv[v] = i->second; }
static ID3D11ShaderResourceView* Picture(ID3D11Device* d, ID3D11DeviceContext* c, int style, int b) {
    if (s_tried[style][b]) return s_pic[style][b]; s_tried[style][b] = true; const uint32_t* at = kButtonAt[style][b]; SDL_Surface* a = SDL_LoadPNG_IO(SDL_IOFromConstMem(kButtonPng + at[0], at[1]), true); SDL_Surface* s = a ? SDL_ConvertSurface(a, SDL_PIXELFORMAT_RGBA32) : nullptr; if (a) SDL_DestroySurface(a); if (!s) { Log("A button's picture could not be read: %s", SDL_GetError()); return nullptr; }
    SDL_PremultiplySurfaceAlpha(s, false); D3D11_TEXTURE2D_DESC q = {(UINT)s->w, (UINT)s->h, 0, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS}; g_mine = true; ID3D11Texture2D* t = nullptr;
    if (SUCCEEDED(d->CreateTexture2D(&q, nullptr, &t))) { c->UpdateSubresource(t, 0, nullptr, s->pixels, s->pitch, 0); if (SUCCEEDED(d->CreateShaderResourceView(t, nullptr, &s_pic[style][b]))) c->GenerateMips(s_pic[style][b]); t->Release(); } g_mine = false; SDL_DestroySurface(s); return s_pic[style][b]; }
ID3D11ShaderResourceView* ButtonSwap(ID3D11DeviceContext* c, ID3D11ShaderResourceView* v) {
    if (!s_any || !v || !g_cfg.pad) return v; int job; { std::lock_guard<std::mutex> l(s_m); auto i = s_srv.find(v); if (i == s_srv.end()) return v; job = i->second; } ID3D11ShaderResourceView* p = Picture(g_dev, c, PadStyleShown(), job > 15 ? 16 : PadButtonFor(job)); return p ? p : v; }
