#include "shaderinfo.h"
#include <unordered_map>
static uint64_t Fnv(const void* p, size_t n) { uint64_t h = 1469598103934665603ull; const uint8_t* b = (const uint8_t*)p; while (n--) h = (h ^ *b++) * 1099511628211ull; return h; }
ShaderInfo* ShaderRead(const void* code, size_t n, int stage) {
    auto* s = new ShaderInfo(); s->hash = Fnv(code, n); s->stage = (uint8_t)stage; s->kind = SK_OTHER; s->name[0] = 0; s->cbSize = 0; s->fogT = s->distort = s->softFade = s->bloomA = s->maxScale = s->coneEdge = s->coneFace = -1; s->tBloom = s->tK = s->tLut = s->tShadowMask = -1; s->post = PK_NONE; s->wvp = s->l2w = s->screen2cam = s->screenT = s->eye = -1;
    const uint8_t* b = (const uint8_t*)code; auto u = [&](size_t o) { uint32_t v = 0; if (o + 4 <= n) memcpy(&v, b + o, 4); return v; };
    if (n < 40 || memcmp(b, "DXBC", 4)) return s;
    for (uint32_t i = 0, c = u(28); i < c && i < 16; ++i) {
        const uint32_t o = u(32 + 4 * i); if (o + 8 > n || memcmp(b + o, "RDEF", 4)) continue;
        const size_t d = o + 8, dn = std::min<size_t>(u(o + 4), n - d); auto v = [&](size_t x) { uint32_t q = 0; if (x + 4 <= dn) memcpy(&q, b + d + x, 4); return q; };
        auto str = [&](uint32_t x, char* to, size_t cap) { size_t k = 0; while (x + k < dn && b[d + x + k] && k + 1 < cap) { to[k] = (char)b[d + x + k]; ++k; } to[k] = 0; };
        const uint32_t ncb = v(0), ocb = v(4), nr = v(8), orr = v(12), ver = v(16) & 0xffff, step = ver < 0x500 ? 24 : 40;
        for (uint32_t k = 0; k < nr && k < 32; ++k) { ShaderRes r; str(v(orr + 32 * k), r.name, 32); r.type = (uint8_t)v(orr + 32 * k + 4); r.slot = (uint8_t)v(orr + 32 * k + 20); s->res.push_back(r); }
        for (uint32_t k = 0; k < ncb && k < 4; ++k) {
            const uint32_t nv = v(ocb + 24 * k + 4), ov = v(ocb + 24 * k + 8); if (!k) s->cbSize = (uint16_t)v(ocb + 12);
            for (uint32_t j = 0; j < nv && j < 128 && !k; ++j) {
                ShaderVar q; char nm[96]; str(v(ov + step * j), nm, 96); q.off = (uint16_t)v(ov + step * j + 4); q.size = (uint16_t)v(ov + step * j + 8); q.used = (v(ov + step * j + 12) & 2) != 0;
                if (!j) snprintf(s->name, sizeof s->name, "%s", nm);
                snprintf(q.name, 32, "%s", nm); s->vars.push_back(q);
            }
        }
        break;
    }
    bool ProgramName(uint64_t hash, char* to, size_t n); if (!strstr(s->name, "_hlsl")) ProgramName(s->hash, s->name, sizeof s->name);      // (one of the original's)
    static const struct { const char* n; ShaderKind k; } kK[] = {{"Base_hlsl", SK_BASE}, {"GlobalLitLighting_hlsl", SK_GLOBALLIT}, {"PerPixelLighting_hlsl", SK_PERPIXEL}, {"LayerLighting_hlsl", SK_LAYER}, {"Particle_hlsl", SK_PARTICLE}, {"Reflection_hlsl", SK_REFLECT},
        {"DepthShadows_hlsl_ObjectShadowDepth", SK_SHADOWDEPTH}, {"DepthShadows_hlsl_ShadowDepthTest", SK_SHADOWTEST}, {"DepthShadows_hlsl_ShadowDepthStencil", SK_SHADOWSTENCIL}, {"Canvas_hlsl", SK_CANVAS}, {"ImageSpace_hlsl_ToneMap", SK_TONEMAP}, {"ImageSpace_hlsl_Blur", SK_BLUR},
        {"PostProcessEffectCommon", SK_POST}, {"ImageSpace_hlsl", SK_IMAGE}, {"Ripples_hlsl", SK_RIPPLE}, {"DepthWater_hlsl", SK_WATERDEPTH}, {"resolution", SK_FXAA}};
    for (auto& k : kK) if (!strncmp(s->name, k.n, strlen(k.n))) { s->kind = k.k; break; }
    s->wvp = (int16_t)s->Var("worldViewProj"); s->l2w = (int16_t)s->Var("localToWorld"); s->screen2cam = (int16_t)s->Var("screenDataToCamera"); s->screenT = (int16_t)s->Var("screenTransform"); s->eye = (int16_t)s->Var("localEyePos");
    s->shadowMul = s->Var("shadowFadeDistance") >= 0; s->fogT = (int16_t)s->Var("fogTransform"); s->distort = (int16_t)s->Var("distortionStrength"); s->softFade = (int16_t)s->Var("invBackFadeDistance"); s->bloomA = (int16_t)s->Var("bloomAlpha"); s->maxScale = (int16_t)s->Var("maxScale"); s->coneEdge = (int16_t)s->Var("edgeOpacityScale"); s->coneFace = (int16_t)s->Var("facingOpacityScale");
    s->tBloom = (int8_t)s->Tex("s_bloom"); s->tK = (int8_t)s->Tex("s_toneMapK"); s->tLut = (int8_t)s->Tex("s_toneControlMap"); s->tShadowMask = (int8_t)s->Tex("s_shadowMask");
    if (stage == 1 && s->kind == SK_POST) s->post = s->Var("FocalDepth") >= 0 ? PK_DOF : s->Var("DoubleVisionSpinSpeed") >= 0 ? PK_DOUBLE : s->Var("NightVisionBrightness") >= 0 ? PK_NIGHT : s->Var("SaturationLevel") >= 0 || s->Var("Toning") >= 0 ? PK_DESAT : s->Var("ManualToneMapExposure") >= 0 ? PK_TONE : s->Tex("s_framebuffer") >= 0 ? PK_RADIAL : PK_NONE;
    bool WaterIs(const ShaderInfo*); s->water = WaterIs(s); if (s->water && s->code.empty()) s->code.assign((const uint8_t*)code, (const uint8_t*)code + n);
    return s;
}
