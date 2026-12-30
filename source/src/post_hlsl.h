// The mod's shaders. Compiled on the player's PC once and kept in BioShockReborn\cache.
#pragma once
static const char kCommon[] = R"(
cbuffer C : register(b0) {
    row_major float4x4 cM;      // from this picture's place and depth to the last one's
    float4 cS;                  // the scene's size, 1 / size
    float4 cJ;                  // this picture's step, first picture, longest memory
    float4 cZ;                  // depth to distance: A, B; half the view's width and height at distance 1
    float4 cP;                  // for each pass
    float4 cQ;
    float4 cR;
    float4 cO;                  // the output's size, 1 / size
    row_major float4x4 cN;      // the camera itself, for what looks things up on the screen
};
SamplerState sP : register(s0); SamplerState sL : register(s1);
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
bool Hand(float d) { return d < 0.01; }         // the hands and the weapon are drawn into the nearest hundredth
float Dist(float d) { return cZ.y / ((d < 0.01 ? d * 100 : d) - cZ.x); }
float3 ToY(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 ToRgb(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
float Lum(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
// the scene's light goes far above white: it is brought near to what the screen will show before pictures are mixed
static const float kExp = 0.35;
float3 Down(float3 c) { c = max(c, 0) * kExp; return c / (1 + max(c.r, max(c.g, c.b))); }
float3 Up(float3 c) { c = clamp(c, 0, 0.9995); return c / (1 - max(c.r, max(c.g, c.b))) / kExp; }
)";
static const char kVs[] = R"(
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V main(uint i : SV_VertexID) { V o; o.uv = float2((i << 1) & 2, i & 2); o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
)";
static const char kCopy[] = R"(
Texture2D t0 : register(t0);
float4 main(V i) : SV_Target { return t0.Load(int3(i.p.xy, 0)); }
)";
// SMAA looks for edges in a picture as the screen shows it
static const char kSmaaIn[] = R"(
Texture2D t0 : register(t0);
float4 main(V i) : SV_Target { return float4(pow(saturate(Down(t0.Load(int3(i.p.xy, 0)).rgb) * 1.6), 1 / 2.2), 1); }
)";
static const char kTaa[] = R"(
Texture2D tCur : register(t0); Texture2D<float> tDepth : register(t1); Texture2D tHist : register(t2); Texture2D<float2> tVel : register(t3); Texture2D<float> tThen : register(t4); Texture2D tEdge : register(t5);
struct O { float4 hist : SV_Target0; float4 col : SV_Target1; float z : SV_Target2; };
float4 Past(float2 uv) {                       // Catmull-Rom: the past stays as sharp as it was while everything moves
    float2 pos = uv * cS.xy, tc = floor(pos - 0.5) + 0.5, f = pos - tc;
    float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    float2 t0 = (tc - 1) * cS.zw, t3 = (tc + 2) * cS.zw, t12 = (tc + w2 / w12) * cS.zw;
    float a = w12.x * w0.y, b = w0.x * w12.y, c = w12.x * w12.y, d = w3.x * w12.y, e = w12.x * w3.y;
    float4 m = tHist.SampleLevel(sL, t12, 0);
    float3 r = Down(tHist.SampleLevel(sL, float2(t12.x, t0.y), 0).rgb) * a + Down(tHist.SampleLevel(sL, float2(t0.x, t12.y), 0).rgb) * b + Down(m.rgb) * c + Down(tHist.SampleLevel(sL, float2(t3.x, t12.y), 0).rgb) * d + Down(tHist.SampleLevel(sL, float2(t12.x, t3.y), 0).rgb) * e;
    return float4(max(r / (a + b + c + d + e), 0), m.a);
}
float3 Smooth(int2 p) {                        // SMAA's last step on this picture alone, for places that have no past
    float4 a = float4(tEdge.Load(int3(min(p + int2(1, 0), int2(cS.xy) - 1), 0)).a, tEdge.Load(int3(min(p + int2(0, 1), int2(cS.xy) - 1), 0)).g, tEdge.Load(int3(p, 0)).zx);
    float2 uv = (p + 0.5) * cS.zw; if (dot(a, 1) < 1e-5) return Down(tCur.Load(int3(p, 0)).rgb);
    bool h = max(a.x, a.z) > max(a.y, a.w); float4 o = h ? float4(a.x, 0, a.z, 0) : float4(0, a.y, 0, a.w); float2 w = h ? a.xz : a.yw; w /= dot(w, 1);
    float4 q = o * float4(cS.zw, -cS.zw) + uv.xyxy; return Down(tCur.SampleLevel(sL, q.xy, 0).rgb) * w.x + Down(tCur.SampleLevel(sL, q.zw, 0).rgb) * w.y;
}
O main(V i) {
    O o; int x, y; int2 p = int2(i.p.xy), hi = int2(cS.xy) - 1; float2 uv = i.p.xy * cS.zw;
    // the nearest thing around this place decides the way back, so outlines go with what they belong to
    float best = 1; int2 bo = 0; float dc = tDepth.Load(int3(p, 0)), far = 0;
    [unroll] for (y = -1; y <= 1; ++y) [unroll] for (x = -1; x <= 1; ++x) { float d = tDepth.Load(int3(clamp(p + int2(x, y), 0, hi), 0)); far = max(far, d); if (d < best) { best = d; bo = int2(x, y); } }
    o.z = Dist(dc);
    float2 v = tVel.Load(int3(clamp(p + bo, 0, hi), 0)); bool own = v.x < 500;
    float4 q = mul(cM, float4(uv.x * 2 - 1, 1 - uv.y * 2, best, 1)); float2 cam = q.xy / q.w * float2(0.5, -0.5) + 0.5; float2 back = own ? uv - v : Hand(best) ? uv : cam;
    float2 mv = (uv - back) * cS.xy; float speed = length(mv);
    // this picture around the place, each dot weighed by how near it really was (the camera made a small step)
    float3 m1 = 0, m2 = 0, lo = 1e9, hi3 = -1e9, c = 0; float cw = 0;
    [unroll] for (y = -1; y <= 1; ++y) [unroll] for (x = -1; x <= 1; ++x) {
        float3 s = ToY(Down(tCur.Load(int3(clamp(p + int2(x, y), 0, hi), 0)).rgb)); float2 e = float2(x, y) - cJ.xy; float w = exp(-5 * dot(e, e)); c += s * w; cw += w; m1 += s; m2 += s * s; lo = min(lo, s); hi3 = max(hi3, s); }
    c /= cw; m1 /= 9; float3 sd = sqrt(max(m2 / 9 - m1 * m1, 0));
    float4 h4 = Past(back); float3 h = ToY(h4.rgb); float n = h4.a * 64;
    // was something else in front of it then? Compared with the distance it should have had
    bool gone = any(back < 0) || any(back > 1) || cJ.z > 0;
    float want = Hand(best) ? Dist(best) * 0.9 : q.w * Dist(best); float4 was = tThen.GatherRed(sL, back); float was1 = max(max(was.x, was.y), max(was.z, was.w));
    if (!own && was1 < want * 0.94) gone = true;
    if (own) { float d = Dist(best); if (was1 < d * 0.75) gone = true; }
    float g = lerp(cP.x, cP.y, saturate(speed * 0.5)); float3 a = max(lo, m1 - sd * g), b = min(hi3, m1 + sd * g), ce = 0.5 * (a + b), ex = 0.5 * (b - a) + 1e-4, u = abs((h - ce) / ex); float k = max(u.x, max(u.y, u.z));
    float3 hc = k > 1 ? ce + (h - ce) / k : h;
    n *= saturate(1.25 - 0.25 * k); if (gone) n = 0;
    float most = lerp(cJ.w, cP.z, saturate(speed * 2)); n = min(n, most);      // while it moves, a short memory: each look back costs a little sharpness
    float one = max(0.15, 2.2 * exp(-5 * dot(cJ.xy, cJ.xy))), w = one / (n + one);      // a picture that hit the middle of the dot counts more; without a past only this one counts
    float3 now = c; if (n < 1.5 && cP.w > 0) now = lerp(ToY(Smooth(p)), c, saturate(n / 1.5));
    float3 r = lerp(hc, now, w); r = max(ToRgb(r), 0);
    if (cQ.x == 1) r = gone ? float3(1, 0, 0) : own ? float3(0, 1, 0) * 0.5 + r * 0.5 : r; if (cQ.x == 2) r = saturate(abs(float3(mv, 0)) * 0.1); if (cQ.x == 3) r = saturate(n / most).xxx; if (cQ.x == 4) r = saturate(k - 1) .xxx;
    float3 l = Up(r); o.hist = float4(l, (n + one) / 64); o.col = float4(l, 1); return o;
}
)";
static const char kSmaaBlend[] = R"(
Texture2D tCur : register(t0); Texture2D tEdge : register(t1);
float4 main(V i) : SV_Target {
    int2 p = int2(i.p.xy), hi = int2(cS.xy) - 1; float4 c = tCur.Load(int3(p, 0));
    float4 a = float4(tEdge.Load(int3(min(p + int2(1, 0), hi), 0)).a, tEdge.Load(int3(min(p + int2(0, 1), hi), 0)).g, tEdge.Load(int3(p, 0)).zx); if (dot(a, 1) < 1e-5) return c;
    bool h = max(a.x, a.z) > max(a.y, a.w); float4 o = h ? float4(a.x, 0, a.z, 0) : float4(0, a.y, 0, a.w); float2 w = h ? a.xz : a.yw; w /= dot(w, 1);
    float4 q = o * float4(cS.zw, -cS.zw) + i.uv.xyxy; return float4(Up(Down(tCur.SampleLevel(sL, q.xy, 0).rgb) * w.x + Down(tCur.SampleLevel(sL, q.zw, 0).rgb) * w.y), c.a);
}
)";
// Ambient occlusion: how much of the sky over a place is hidden by what is near it (after "Practical Realtime Strategies for
// Accurate Indirect Occlusion", Jimenez et al.), for every dot of the scene. What is far from the place on the screen is looked up in smaller
// copies of the distances, one place of four each time (after "Scalable Ambient Obscurance", McGuire et al.): the graphics card finds those
// in its cache, which makes the whole four times as fast
static const char kAoZ[] = R"(
Texture2D<float> t0 : register(t0);
float main(V i) : SV_Target { int2 p = int2(i.p.xy), q = min(p * 2 + int2(p.y & 1, p.x & 1), int2(cP.xy) - 1); float d = t0.Load(int3(q, 0)); return cP.z > 0 ? Dist(d) : d; }
)";
static const char kAo[] = R"(
Texture2D<float> tDepth : register(t0); Texture2D<float> tFar : register(t1);
float3 At(float2 uv) { float z = Dist(tDepth.SampleLevel(sP, uv, 0)); return float3((uv.x * 2 - 1) * cZ.z * z, (1 - uv.y * 2) * cZ.w * z, z); }
float3 Far(float2 uv, float dots) { float z; [branch] if (dots < 16 || cQ.w > 0) z = Dist(tDepth.SampleLevel(sP, uv, 0)); else z = tFar.SampleLevel(sP, uv, min(floor(log2(dots)) - 4, 4)); return float3((uv.x * 2 - 1) * cZ.z * z, (1 - uv.y * 2) * cZ.w * z, z); }
float Noise(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
float4 main(V i) : SV_Target {
    float2 uv = i.uv, px = cS.zw; float3 p = At(uv); if (p.z > cP.z) return float4(1, p.z, 0, 0);
    float3 r = At(uv + float2(px.x, 0)) - p, l = p - At(uv - float2(px.x, 0)), u = p - At(uv - float2(0, px.y)), d = At(uv + float2(0, px.y)) - p;
    float3 dx = abs(r.z) < abs(l.z) ? r : l, dy = abs(d.z) < abs(u.z) ? d : u, n = normalize(cross(dy, dx)); float3 view = normalize(-p); if (dot(n, view) < 0) n = -n;
    float rad = cP.x, reach = min(rad * 0.5 / (cZ.w * p.z), 0.12) ; if (reach * cS.y < 1.5) return float4(1, p.z, 0, 0);
    float spin = Noise(i.p.xy + 5.588238 * cQ.y), hop = Noise(i.p.yx + 17.0 + 3.1 * cQ.y), vis = 0;
    const int S = 3, T = 5;
    [loop] for (int s = 0; s < S; ++s) {
        float a = (s + spin) * 3.14159265 / S; float2 dir = float2(cos(a), sin(a)); float3 dv = float3(dir.x, dir.y, 0);
        float3 od = dv - dot(dv, view) * view, ax = normalize(cross(dv, view)), pn = n - ax * dot(n, ax); float pl = length(pn) + 1e-5; float sg = sign(dot(od, pn)), cn = saturate(dot(pn, view) / pl), an = sg * acos(cn);
        float hz[2]; int e;
        [unroll] for (e = 0; e < 2; ++e) {
            float sd = e ? 1 : -1, low = cos(an + sd * 1.5707963), hor = low;
            [loop] for (int t = 0; t < T; ++t) {
                float k = (t + hop) / T; k = k * k + 1.3 / (reach * cS.y); float2 at = uv + sd * dir * float2(1, -1) * float2(cZ.w / cZ.z, 1) * reach * k; if (any(at < 0) || any(at > 1)) continue;
                float3 q = Far(at, reach * cS.y * k) - p; float len = length(q), fall = saturate(1.6 - 1.6 * len / rad); hor = max(hor, lerp(low, dot(q / len, view), fall)); }
            hz[e] = sd * acos(clamp(hor, -1, 1)); }
        [unroll] for (e = 0; e < 2; ++e) { float h = an + clamp(hz[e] - an, -1.5707963, 1.5707963); vis += pl * (cn + 2 * h * sin(an) - cos(2 * h - an)) * 0.25; }
    }
    return float4(saturate(vis / S), p.z, 0, 0);
}
)";
static const char kAoBlur[] = R"(
Texture2D<float2> tAo : register(t0);
float2 main(V i) : SV_Target {
    int2 p = int2(i.p.xy), hi = int2(cP.xy) - 1; float2 c = tAo.Load(int3(p, 0)); float s = c.x, w = 1;
    [unroll] for (int k = -4; k <= 4; ++k) { if (!k) continue; float2 q = tAo.Load(int3(clamp(p + k * int2(cP.zw), 0, hi), 0)); float g = exp(-k * k * 0.09) * saturate(1 - abs(q.y - c.y) / (0.02 * c.y + 1.5)); s += q.x * g; w += g; }
    return float2(s / w, c.y);
}
)";
static const char kAoApply[] = R"(
Texture2D<float2> tAo : register(t0); Texture2D tCur : register(t1);
float4 main(V i) : SV_Target {
    float2 q = tAo.Load(int3(i.p.xy, 0)); float a = lerp(1, q.x, cQ.x); a = lerp(a, 1, saturate((q.y - cP.z) / cP.w));
    // what shines by itself (lamps, signs) is not darkened
    float l = Lum(tCur.Load(int3(i.p.xy, 0)).rgb); a = lerp(a, 1, saturate((l - 2.0) / 6.0));
    if (cQ.z > 0) return float4(a.xxx, 1);
    return float4(a.xxx, 1);
}
)";
// The scene from the size it was drawn at to the picture's size: a wide, exact filter (Lanczos when it gets smaller, Catmull-Rom when larger)
static const char kResize[] = R"(
Texture2D t0 : register(t0);
float Lz(float x) { x = abs(x); if (x < 1e-4) return 1; if (x >= 2) return 0; float a = 3.14159265 * x; return 2 * sin(a) * sin(a * 0.5) / (a * a); }
float4 main(V i) : SV_Target {
    float2 r = max(cS.xy * cO.zw, 1), c = i.uv * cS.xy; int2 a = int2(ceil(c - 2 * r - 0.5)), b = int2(floor(c + 2 * r - 0.5)); int2 hi = int2(cS.xy) - 1; float3 s = 0, lo = 1e9, up = 0; float w = 0;
    [loop] for (int y = a.y; y <= b.y; ++y) { float wy = Lz((y + 0.5 - c.y) / r.y); [loop] for (int x = a.x; x <= b.x; ++x) { float2 e = abs(float2(x, y) + 0.5 - c) / r; float g = wy * Lz((x + 0.5 - c.x) / r.x); float3 q = Down(t0.Load(int3(clamp(int2(x, y), 0, hi), 0)).rgb); s += q * g; w += g; if (max(e.x, e.y) <= 1.01) { lo = min(lo, q); up = max(up, q); } } }
    return float4(Up(clamp(s / w, lo, up)), 1);
}
)";
// The finished picture, before the HUD: sharpness and what a lens and a film add
static const char kFinal[] = R"(
Texture2D t0 : register(t0); Texture2D tNear : register(t1); Texture2D tFar : register(t2); Texture2D tDust : register(t3); Texture2D tRays : register(t4); Texture2D tEye : register(t5);
// cP: sharpness of TAA, sharpening, vignette, chromatic aberration; cQ: grain, halo, flare, dirt; cR: bend, contrast, saturation, vibrance; cM[0]: gamma, warmth, brightness, seed
float In(float2 uv) { float2 e = saturate((0.5 - abs(uv - 0.5)) * 8.0); return e.x * e.y; }
float Hash(float2 p, float s) { float3 q = frac(float3(p.xyx) * float3(0.1031, 0.1030, 0.0973) + s); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
float4 main(V i) : SV_Target {
    float2 at = i.uv, asp = float2(cO.x * cO.w, 1); int2 p = int2(i.p.xy), hi = int2(cO.xy) - 1;
    if (cR.x > 0) { float2 s = (at - 0.5) * asp; float r = dot(s, s) / dot(0.5 * asp, 0.5 * asp); at = 0.5 + (at - 0.5) * (1 + cR.x * r) / (1 + cR.x); }
    float3 c; const bool moved = cR.x > 0;
    if (moved) c = t0.SampleLevel(sL, at, 0).rgb; else c = t0.Load(int3(p, 0)).rgb;
    float k = cP.x + cP.y; if (k > 0 && !moved) {      // sharper, but never brighter or darker than what is around
        float3 a = t0.Load(int3(max(p - int2(0, 1), 0), 0)).rgb, b = t0.Load(int3(max(p - int2(1, 0), 0), 0)).rgb, d = t0.Load(int3(min(p + int2(1, 0), hi), 0)).rgb, e = t0.Load(int3(min(p + int2(0, 1), hi), 0)).rgb;
        float3 lo = min(c, min(min(a, b), min(d, e))), up = max(c, max(max(a, b), max(d, e))); float3 room = saturate(min(lo, 1 - up) / max(up, 1e-3)); float3 w = sqrt(room) * k * 0.6;
        c = clamp(c + (4 * c - a - b - d - e) * w * 0.25, lo - (up - lo) * 0.06, up + (up - lo) * 0.06); }
    if (cP.w > 0) { float2 d = (at - 0.5) * dot(at - 0.5, at - 0.5) * cP.w * 0.03; c.r = t0.SampleLevel(sL, at - d, 0).r; c.b = t0.SampleLevel(sL, at + d, 0).b; }
    if (cQ.y + cQ.z + cQ.w + cJ.w > 0) {
        float3 near = tNear.SampleLevel(sL, at, 0).rgb, wide = tFar.SampleLevel(sL, at, 0).rgb, add = (near * 0.35 + wide * float3(1, 0.86, 0.72)) * cQ.y;
        if (cQ.z > 0) { float2 m = 1 - at, v = 0.5 - m; float3 f = 0; const float k4[4] = {0.45, 0.8, 1.35, 1.75}; const float3 ti[4] = {float3(1, 0.75, 0.5), float3(0.6, 0.9, 0.7), float3(0.6, 0.7, 1), float3(1, 0.6, 0.75)};
            [unroll] for (int j = 0; j < 4; ++j) { float2 g = m + v * k4[j]; float3 n = tNear.SampleLevel(sL, g, 0).rgb; f += n * n * ti[j] * In(g); } add += f * cQ.z; }
        if (cQ.w > 0) add += (wide + near * 0.3 + 0.02 * dot(wide, 1)) * tDust.SampleLevel(sL, i.uv, 0).r * cQ.w;
        if (cJ.w > 0) add += tRays.SampleLevel(sL, at, 0).rgb * cJ.w;
        c = 1 - (1 - c) * (1 - saturate(add)); }
    if (cJ.z > 0) { float e = tEye.Load(int3(0, 0, 0)).r; c = c * e / (1 + (e - 1) * saturate(c)); }      // black stays black and white stays white
    if (cM[0].y != 0) { float w = cM[0].y; c *= float3(1 + 0.10 * w, 1 + 0.01 * w, 1 - 0.10 * w); }
    c = (c - 0.5) * cR.y + 0.5 + cM[0].z; float l = Lum(c); float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b)); c = lerp(l.xxx, c, cR.z * (1 + cR.w * (1 - saturate(mx - mn)))); c = pow(saturate(c), 1 / cM[0].x);
    if (cP.z > 0) { float2 s = (i.uv - 0.5) * asp / length(0.5 * asp); c *= 1 - cP.z * smoothstep(0.35, 1.05, length(s)); }
    if (cQ.x > 0) { float g = Hash(i.p.xy, cM[0].w) + Hash(i.p.yx + 7, cM[0].w * 1.7) - 1; c += g * cQ.x * 0.12 * (1 - 0.6 * Lum(c)); }
    return float4(c, 1);
}
)";
static const char kBright[] = R"(
Texture2D t0 : register(t0);
float4 main(V i) : SV_Target { float3 c = 0; [unroll] for (int y = 0; y < 2; ++y) [unroll] for (int x = 0; x < 2; ++x) c += t0.SampleLevel(sL, i.uv + (float2(x, y) * 2 - 1) * cS.zw, 0).rgb; c *= 0.25; float l = max(c.r, max(c.g, c.b)), k = saturate((l - 0.72) / 0.28); return float4(c * k * k, 1); }
)";
static const char kBlur[] = R"(
Texture2D t0 : register(t0);
float4 main(V i) : SV_Target { float2 d = cP.xy; float3 c = t0.SampleLevel(sL, i.uv, 0).rgb * 0.1965; c += (t0.SampleLevel(sL, i.uv + d * 1.4118, 0).rgb + t0.SampleLevel(sL, i.uv - d * 1.4118, 0).rgb) * 0.2969; c += (t0.SampleLevel(sL, i.uv + d * 3.2941, 0).rgb + t0.SampleLevel(sL, i.uv - d * 3.2941, 0).rgb) * 0.0945; c += (t0.SampleLevel(sL, i.uv + d * 5.1765, 0).rgb + t0.SampleLevel(sL, i.uv - d * 5.1765, 0).rgb) * 0.0104; return float4(c, 1); }
)";
// The eye: how bright the picture is on the whole, the middle counting more, and how far the eye has got used to it. cP: how much of the way in this picture, seconds
static const char kMeter[] = R"(
Texture2D t0 : register(t0); Texture2D tWas : register(t1);
float4 main(V i) : SV_Target {
    float s = 0, w = 0; [loop] for (int y = 0; y < 24; ++y) [loop] for (int x = 0; x < 32; ++x) { float2 u = (float2(x, y) + 0.5) / float2(32, 24), d = (u - 0.5) * 2; float k = 1.2 - 0.5 * dot(d, d); float3 c = t0.SampleLevel(sL, u, 0).rgb; s += log2(Lum(c * c) + 0.0005) * k; w += k; }
    float want = clamp(pow(0.035 / exp2(s / w), 0.22), 0.72, 1.75), was = tWas.Load(int3(0, 0, 0)).r; float e = was > 0 ? lerp(was, want, want < was ? cP.y : cP.x) : want; return float4(e, exp2(s / w), want, 1); }
)";
// Motion blur along the way everything went since the last picture, as long as a film camera's shutter would be open
static const char kMotion[] = R"(
Texture2D tCur : register(t0); Texture2D<float> tDepth : register(t1); Texture2D<float2> tVel : register(t2);
float2 Way(int2 p) { float d = tDepth.Load(int3(p, 0)); float2 v = tVel.Load(int3(p, 0)); if (v.x < 500) return v; if (Hand(d)) return 0; float2 uv = (p + 0.5) * cS.zw; float4 q = mul(cM, float4(uv.x * 2 - 1, 1 - uv.y * 2, d, 1)); return uv - (q.xy / q.w * float2(0.5, -0.5) + 0.5); }
float4 main(V i) : SV_Target {
    int2 p = int2(i.p.xy); float4 c = tCur.Load(int3(p, 0)); float d0 = tDepth.Load(int3(p, 0)); if (Hand(d0)) return c; float2 v = Way(p) * cP.x; float l = length(v * cS.xy); if (l < 0.75) return c; v *= min(1, cP.y / l);
    float n = frac(52.9829189 * frac(dot(i.p.xy, float2(0.06711056, 0.00583715)))) - 0.5; float3 s = Down(c.rgb); float w = 1; const int N = 12;
    [loop] for (int k = 0; k < N; ++k) { float2 u = i.uv + v * ((k + 0.5 + n) / N - 0.5); if (any(u < 0) || any(u > 1)) continue; float d = tDepth.SampleLevel(sP, u, 0); if (Hand(d)) continue; s += Down(tCur.SampleLevel(sL, u, 0).rgb); w += 1; }
    return float4(Up(s / w), c.a);
}
)";
// Floors that mirror what is on the screen
static const char kSsr[] = R"(
Texture2D tCur : register(t0); Texture2D<float> tDepth : register(t1);
float3 World(float2 uv, float d) { float4 q = mul(cM, float4(uv.x * 2 - 1, 1 - uv.y * 2, d, 1)); return q.xyz / q.w; }
float4 main(V i) : SV_Target {
    float d = tDepth.SampleLevel(sP, i.uv, 0); if (Hand(d) || d >= 1) return 0; float z = Dist(d); if (z > 3500) return 0; float2 px = cS.zw;
    float3 p = World(i.uv, d), r = World(i.uv + float2(px.x, 0), tDepth.SampleLevel(sP, i.uv + float2(px.x, 0), 0)) - p, l = p - World(i.uv - float2(px.x, 0), tDepth.SampleLevel(sP, i.uv - float2(px.x, 0), 0)), u = p - World(i.uv - float2(0, px.y), tDepth.SampleLevel(sP, i.uv - float2(0, px.y), 0)), b = World(i.uv + float2(0, px.y), tDepth.SampleLevel(sP, i.uv + float2(0, px.y), 0)) - p;
    float3 dx = dot(r, r) < dot(l, l) ? r : l, dy = dot(b, b) < dot(u, u) ? b : u, n = normalize(cross(dx, dy)); float3 eye = cR.xyz, v = normalize(p - eye); if (dot(n, v) > 0) n = -n; float up = saturate((n.z - 0.9) * 12); if (up <= 0) return 0;
    float3 dir = reflect(v, float3(0, 0, 1)); float noise = frac(52.9829189 * frac(dot(i.p.xy + 5.588238 * cQ.y, float2(0.06711056, 0.00583715)))); float len = 6 + z * 0.02, t = len * (0.5 + noise); float2 hit = -1; float last = 0;
    [loop] for (int k = 0; k < 28; ++k) { float4 q = mul(cN, float4(p + dir * t, 1)); if (q.w <= 1) break; float2 s = q.xy / q.w * float2(0.5, -0.5) + 0.5; if (any(s < 0) || any(s > 1)) break; float sd = tDepth.SampleLevel(sP, s, 0); float g = q.w - Dist(sd); if (!Hand(sd) && g > 0.5 && g < len * 1.6 + 6) { hit = s; break; } last = t; t += len; len *= 1.16; }
    if (hit.x < 0) return 0; float a = last, e = t; [unroll] for (int j = 0; j < 4; ++j) { float m = (a + e) * 0.5; float4 q = mul(cN, float4(p + dir * m, 1)); float2 s = q.xy / q.w * float2(0.5, -0.5) + 0.5; if (q.w > Dist(tDepth.SampleLevel(sP, s, 0))) { e = m; hit = s; } else a = m; }
    float2 edge = saturate((0.5 - abs(hit - 0.5)) * 10); float f = pow(1 - saturate(-dot(v, float3(0, 0, 1))), 3); float3 c = tCur.SampleLevel(sL, hit, 0).rgb; return float4(c, up * edge.x * edge.y * (0.08 + 0.92 * f) * cP.x * saturate((3500 - z) / 1000));
}
)";
static const char kSsrPut[] = R"(
Texture2D t0 : register(t0);
float4 main(V i) : SV_Target { float4 s = 0; [unroll] for (int y = -1; y <= 1; ++y) [unroll] for (int x = -1; x <= 1; ++x) { float4 q = t0.SampleLevel(sL, i.uv + float2(x, y) * cS.zw * 1.5, 0); s += float4(q.rgb * q.a, q.a); } s /= 9; return float4(s.rgb, saturate(s.a)); }
)";
// Rays that spread from what shines (cP.x: how strong), and the short rays of a glare around the strongest lights (cP.y)
static const char kRays[] = R"(
Texture2D t0 : register(t0); Texture2D t1 : register(t1);
float3 Glare(V i) { float3 s = 0; const float2 a[4] = {float2(0.94, 0.34), float2(-0.94, -0.34), float2(0.34, -0.94), float2(-0.34, 0.94)}; float n = frac(52.9829189 * frac(dot(i.p.xy, float2(0.06711056, 0.00583715))));
    [unroll] for (int j = 0; j < 4; ++j) { float2 d = a[j] * cO.zw * cO.y * 0.0036, u = i.uv + d * n; float w = 1; [loop] for (int k = 0; k < 28; ++k) { float3 b = t1.SampleLevel(sL, u, 0).rgb; s += b * b * w; w *= 0.87; u += d; } } return s / 9; }
float3 Rays(V i) { float2 c = float2(0.5, 0.45), d = (c - i.uv) * 0.55 / 40; float n = frac(52.9829189 * frac(dot(i.p.xy, float2(0.06711056, 0.00583715)))); float2 u = i.uv + d * n; float3 s = 0; float w = 1; [loop] for (int k = 0; k < 40; ++k) { s += t0.SampleLevel(sL, u, 0).rgb * w; w *= 0.955; u += d; } return s / 17; }
float4 main(V i) : SV_Target { float3 s = 0; [branch] if (cP.x > 0) s += Rays(i) * cP.x; [branch] if (cP.y > 0) s += Glare(i) * cP.y; return float4(s, 1); }
)";
// The engine's test of a place against a light's shadow map with sixteen turned samples in place of its nine fixed ones
static const char kShadow[] = R"(
cbuffer G : register(b0) { float4 g[26]; }; cbuffer M : register(b1) { float4 m, box; };       // m: radius, turn, kind, 1: this one darkens the picture itself and fades with the distance; box: this light's part of the map
Texture2D tD : register(t0); Texture2D tE : register(t1); Texture2D<float> tS : register(t2); SamplerState s0 : register(s0); SamplerComparisonState sC : register(s1); SamplerState sQ : register(s5);
float4 Out(float s, float z) { s *= g[22].x; if (m.w > 0) return 1 - s * saturate(1 - (z - 1) / g[24].x) * (1 - g[23]); return s * g[21]; }
float4 main(float4 a : TEXCOORD0, float4 b : TEXCOORD1, float4 pos : SV_Position) : SV_Target {
    float d = tD.Sample(s0, b.xy / b.w).x; float z = g[7].y / (d - g[7].x); float4 q = float4(a.xy / a.w * z, z, 1); float w = dot(q, g[20]); float3 r = float3(dot(q, g[17]), dot(q, g[18]), dot(q, g[19])) / w; float ref = saturate(r.z);
    float turn = 6.2831853 * frac(52.9829189 * frac(dot(pos.xy, float2(0.06711056, 0.00583715))) + m.y), rad = m.x, s = 0; int i;
    if (m.z > 1) { float bl = 0, c = 0; [unroll] for (i = 0; i < 10; ++i) { float t = i * 2.3999632 + turn; float h = tS.SampleLevel(sQ, clamp(r.xy + sqrt((i + 0.5) / 10) * rad * 2.2 * float2(cos(t), sin(t)), box.xy, box.zw), 0); if (h < ref) { bl += h; c += 1; } } if (c < 0.5) return Out(0, r.z); if (c > 9.5) return Out(1, r.z); bl /= c; rad *= clamp((ref - bl) / max(1 - ref, 0.02) * 6, 0.35, 2.2); }
    // the outer eight first: where they agree (nearly everywhere) the place is wholly in the light or wholly in the shadow
    [unroll] for (i = 8; i < 16; ++i) { float t = i * 2.3999632 + turn; s += tS.SampleCmpLevelZero(sC, clamp(r.xy + sqrt((i + 0.5) / 16) * rad * float2(cos(t), sin(t)), box.xy, box.zw), ref); }
    [branch] if (s > 0.001 && s < 7.999) { [unroll] for (i = 0; i < 8; ++i) { float t = i * 2.3999632 + turn; s += tS.SampleCmpLevelZero(sC, clamp(r.xy + sqrt((i + 0.5) / 16) * rad * float2(cos(t), sin(t)), box.xy, box.zw), ref); } s *= 0.5; }
    return Out(s / 8, r.z);
}
)";
