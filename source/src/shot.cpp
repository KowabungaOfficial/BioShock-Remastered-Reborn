// Pictures of what the graphics card holds, as BMP files (debug commands only).
#include "common.h"
#include <math.h>
#include <algorithm>
static float Half(uint16_t h) { const int s = h >> 15, e = h >> 10 & 31, m = h & 1023; const float v = e == 0 ? ldexpf((float)m, -24) : e == 31 ? 65504.f : ldexpf((float)(m + 1024), e - 25); return s ? -v : v; }
static float Small(uint32_t v, int mb) { const int e = v >> mb & 31, m = v & ((1 << mb) - 1); return e == 0 ? ldexpf((float)m, -14 - mb) : ldexpf((float)(m + (1 << mb)), e - 15 - mb); }
bool SaveTexture(ID3D11Resource* res, const wchar_t* path, UINT maxW, const RECT* crop) {
    ID3D11Texture2D *t = nullptr, *st = nullptr; if (FAILED(res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) || !t) return false;
    D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); D3D11_TEXTURE2D_DESC s = d; s.Usage = D3D11_USAGE_STAGING; s.BindFlags = 0; s.CPUAccessFlags = D3D11_CPU_ACCESS_READ; s.MiscFlags = 0; s.MipLevels = 1; s.ArraySize = 1;
    bool ok = false; if (d.SampleDesc.Count > 1) { t->Release(); return false; }
    if (SUCCEEDED(g_dev->CreateTexture2D(&s, nullptr, &st)) && st) {
        g_ctx->CopySubresourceRegion(st, 0, 0, 0, 0, t, 0, nullptr); D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            UINT x0 = 0, y0 = 0, w = d.Width, h = d.Height, k = 1;
            if (crop) { x0 = std::min<UINT>(crop->left, d.Width - 1); y0 = std::min<UINT>(crop->top, d.Height - 1); w = std::min<UINT>(crop->right - crop->left, d.Width - x0); h = std::min<UINT>(crop->bottom - crop->top, d.Height - y0); } else while (w / k > maxW) ++k;
            const UINT W = w / k, H = h / k, row = (W * 3 + 3) & ~3u; std::vector<uint8_t> line(row);
            if (FILE* f = _wfopen(path, L"wb")) {
                BITMAPFILEHEADER fh = {0x4D42, (DWORD)(54 + row * H), 0, 0, 54}; BITMAPINFOHEADER ih = {40, (LONG)W, (LONG)H, 1, 24, 0, row * H, 0, 0, 0, 0}; fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f);
                auto px = [&](UINT x, UINT y, float* c) {
                    const uint8_t* p = (const uint8_t*)m.pData + y * m.RowPitch; c[0] = c[1] = c[2] = 0;
                    switch (d.Format) {
                    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: for (int i = 0; i < 3; ++i) c[i] = p[x * 4 + i] / 255.f; break;
                    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8X8_UNORM: for (int i = 0; i < 3; ++i) c[i] = p[x * 4 + 2 - i] / 255.f; break;
                    case DXGI_FORMAT_R10G10B10A2_UNORM: case DXGI_FORMAT_R10G10B10A2_TYPELESS: { uint32_t v = ((uint32_t*)p)[x]; for (int i = 0; i < 3; ++i) c[i] = (v >> (10 * i) & 1023) / 1023.f; break; }
                    case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16G16B16A16_TYPELESS: for (int i = 0; i < 3; ++i) c[i] = Half(((uint16_t*)p)[x * 4 + i]); break;
                    case DXGI_FORMAT_R16G16B16A16_UNORM: for (int i = 0; i < 3; ++i) c[i] = ((uint16_t*)p)[x * 4 + i] / 65535.f; break;
                    case DXGI_FORMAT_R11G11B10_FLOAT: { uint32_t v = ((uint32_t*)p)[x]; c[0] = Small(v & 2047, 6); c[1] = Small(v >> 11 & 2047, 6); c[2] = Small(v >> 22, 5); break; }
                    case DXGI_FORMAT_R16G16_FLOAT: case DXGI_FORMAT_R16G16_TYPELESS: c[0] = Half(((uint16_t*)p)[x * 2]) * .5f + .5f; c[1] = Half(((uint16_t*)p)[x * 2 + 1]) * .5f + .5f; break;
                    case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_D32_FLOAT: case DXGI_FORMAT_R32_TYPELESS: { float v = ((float*)p)[x]; v = v > 1.f ? v / 4096.f : v; c[0] = c[1] = c[2] = v; break; }
                    case DXGI_FORMAT_R24G8_TYPELESS: case DXGI_FORMAT_D24_UNORM_S8_UINT: { uint32_t v = ((uint32_t*)p)[x]; c[0] = c[1] = (v & 0xffffff) / 16777215.f; c[2] = (v >> 24) / 255.f; break; }
                    case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_D16_UNORM: case DXGI_FORMAT_R16_TYPELESS: c[0] = c[1] = c[2] = ((uint16_t*)p)[x] / 65535.f; break;
                    case DXGI_FORMAT_R16_FLOAT: c[0] = c[1] = c[2] = Half(((uint16_t*)p)[x]); break;
                    case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_A8_UNORM: c[0] = c[1] = c[2] = p[x] / 255.f; break;
                    default: break; } };
                for (UINT y = H; y-- > 0;) { for (UINT x = 0; x < W; ++x) { float a[3] = {}; for (UINT j = 0; j < k; ++j) for (UINT i = 0; i < k; ++i) { float c[3]; px(x0 + x * k + i, y0 + y * k + j, c); for (int q = 0; q < 3; ++q) a[q] += c[q]; }
                        for (int q = 0; q < 3; ++q) line[x * 3 + 2 - q] = (uint8_t)std::max(0.f, std::min(255.f, a[q] / (k * k) * 255.f + .5f)); } fwrite(line.data(), 1, row, f); }
                fclose(f); ok = true;
            }
            g_ctx->Unmap(st, 0);
        }
        st->Release();
    }
    t->Release(); return ok;
}
