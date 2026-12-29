// What a compiled shader says about itself: the engine's shaders keep their constants' names, and the first constant's name
// holds the shader's file and entry ("PerPixelLighting_hlsl_PSMain016270930177073_44bits").
#pragma once
#include "common.h"
struct ShaderVar { char name[32]; uint16_t off, size; bool used; };
struct ShaderRes { char name[32]; uint8_t type, slot; };
enum ShaderKind : uint8_t { SK_OTHER, SK_BASE, SK_GLOBALLIT, SK_PERPIXEL, SK_LAYER, SK_PARTICLE, SK_REFLECT, SK_SHADOWDEPTH, SK_SHADOWTEST, SK_SHADOWSTENCIL, SK_CANVAS, SK_TONEMAP, SK_BLUR, SK_FXAA, SK_POST, SK_IMAGE, SK_RIPPLE, SK_WATERDEPTH };
enum PostKind : uint8_t { PK_NONE, PK_DOF, PK_DOUBLE, PK_DESAT, PK_NIGHT, PK_TONE, PK_RADIAL };
struct ShaderInfo {
    uint64_t hash; uint8_t stage; ShaderKind kind; char name[72];
    uint16_t cbSize; int16_t wvp, l2w, screen2cam, screenT, eye;      // offsets of worldViewProj, localToWorld, screenDataToCamera, screenTransform, localEyePos (-1: not there or not read)
    int16_t fogT, distort, softFade, bloomA, maxScale, coneEdge, coneFace; int8_t tBloom, tK, tLut, tShadowMask; PostKind post;      // what the switches need
    bool water;                 // water with a fixed picture in its waves (water.cpp)
    bool shadowMul;             // a shadow that darkens the finished picture and fades with the distance; the others take light away
    std::vector<ShaderVar> vars; std::vector<ShaderRes> res; std::vector<uint8_t> code;
    int Var(const char* n, bool used = true) const { for (auto& v : vars) if (!strcmp(v.name, n)) return used && !v.used ? -1 : v.off; return -1; }
    int Tex(const char* n) const { for (auto& r : res) if (r.type == 2 && !strcmp(r.name, n)) return r.slot; return -1; }
};
ShaderInfo* ShaderRead(const void* code, size_t n, int stage);
ShaderInfo* ShaderOf(void* shader);
