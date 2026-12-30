// The game's rendering as the mod sees it: which texture is which, what is bound, where in the frame we are
#pragma once
#include "common.h"
#include "shaderinfo.h"
enum TexRole : uint8_t { TR_NONE, TR_HDR, TR_DEPTH, TR_DEPTHCOPY, TR_SUB, TR_SUBDEPTH, TR_SUBDEPTHCOPY, TR_SMALL, TR_BLOOM, TR_DISTORT, TR_TRANS, TR_SUBCOPY, TR_MASK, TR_SHADOW, TR_SHADOWDEPTH, TR_EDGE, TR_BACKCOPY, TR_BACK, TR_WATER, TR_COUNT };
struct TexInfo { TexRole role; uint16_t w, h, rw, rh; ID3D11Texture2D* tex; DXGI_FORMAT fmt; };
struct BufInfo { uint32_t size; uint8_t bind; bool dyn; uint8_t* copy; void* mapped; uint32_t gen; };       // copy: constant buffers' contents as the game wrote them
struct Mat { double m[4][4]; };
struct Bound {
    ShaderInfo *vs, *ps; ID3D11VertexShader* vso; ID3D11PixelShader* pso; TexInfo *rt0, *ds; ID3D11RenderTargetView* rtv[4]; ID3D11DepthStencilView* dsv; UINT nrt;
    D3D11_VIEWPORT vp; bool vpSet; D3D11_RECT sc; bool scSet; BufInfo *vscb, *pscb; ID3D11Buffer *vscbo, *pscbo;
    ID3D11Buffer* vb[2]; UINT stride[2], voff[2]; ID3D11Buffer* ib; DXGI_FORMAT ibf; UINT iboff; ID3D11InputLayout* il;
    D3D11_BLEND_DESC* blend; D3D11_DEPTH_STENCIL_DESC* depth;
};
extern Bound g_b; extern bool g_mine;             // g_mine: the mod draws, the hooks pass everything on
extern int g_bbW, g_bbH, g_rW, g_rH;              // the picture's size, and the size the scene is drawn at
extern TexInfo* g_tex[TR_COUNT];                  // the latest texture of each role
struct FrameState { bool scene, ao, resolved, toned, final; int layer; bool camOk; Mat vp; float jx, jy; int index; };
extern FrameState g_f;
void GfxHook(ID3D11Device* d, ID3D11DeviceContext* c); void GfxFrameEnd(IDXGISwapChain* s); void GfxBackBuffer(IDXGISwapChain* s, bool lost);
bool MatInv(const Mat& a, Mat& o); Mat MatMul(const Mat& a, const Mat& b);
// motion.cpp: what moves by itself
void MotionDraw(ID3D11DeviceContext* c, UINT n, UINT first, INT base); void MotionRender(ID3D11DeviceContext* c, ID3D11RenderTargetView* vel, const Mat& cur, const Mat& prev); void MotionFrame(); void MotionLost(); extern int g_motionStat[4];
// post.cpp: the mod's passes
void PostInit(); void PostLost(); void PostAo(ID3D11DeviceContext* c); void PostScene(ID3D11DeviceContext* c); void PostToned(ID3D11DeviceContext* c); void PostFinal(ID3D11DeviceContext* c); void PostFrame(); bool PostJitter(float& x, float& y); ID3D11ShaderResourceView* PostToneInput();
extern "C" HRESULT WINAPI BsrCompile(const char* src, size_t n, const char* entry, const char* target, const D3D_SHADER_MACRO* m, ID3DBlob** out, std::string* err);
// all of the state a pass of the mod's changes, put back afterwards
struct StateKeep { ID3D11DeviceContext* c; ID3D11RenderTargetView* rtv[4]; ID3D11DepthStencilView* dsv; ID3D11BlendState* bs; float bf[4]; UINT bm; ID3D11DepthStencilState* ds; UINT sr; ID3D11RasterizerState* rs; ID3D11InputLayout* il; D3D11_PRIMITIVE_TOPOLOGY pt; ID3D11Buffer* vb[2]; UINT st[2], of[2]; ID3D11Buffer* ib; DXGI_FORMAT ibf; UINT ibo; ID3D11VertexShader* vs; ID3D11PixelShader* ps; ID3D11Buffer *vcb, *pcb; ID3D11ShaderResourceView* srv[8]; ID3D11SamplerState* sm[4]; D3D11_VIEWPORT vp[2]; UINT nvp; bool was; CRITICAL_SECTION* hold;      // hold: the game's own lock for the context, which every call of the game has too
    explicit StateKeep(ID3D11DeviceContext* c); ~StateKeep(); };
