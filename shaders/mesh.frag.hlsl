#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2D lamps : register(t1, space2); SamplerState lampSmp : register(s1, space2);
#ifndef ROVER
Texture2D fog : register(t2, space2); SamplerState fogSmp : register(s2, space2);
Texture2D contact : register(t3, space2); SamplerState contactSmp : register(s3, space2);
Texture2DArray skinT : register(t4, space2); SamplerState skinS : register(s4, space2);     // colour, its average is 0.4
Texture2DArray reliefT : register(t5, space2); SamplerState reliefS : register(s5, space2); // normal.xy, roughness, ao
#endif

// Surfaces a material can have; its name ends in @panel and so on (see assets.cpp). x: picture, y: metres it covers, z: depth of the relief, w: how much of the picture's colour is kept
static const int kPanel = 1, kRibs = 2, kConcrete = 3, kBrick = 4, kStucco = 5, kSlate = 6, kPaving = 7, kRound = 8, kWindow = 9, kTurf = 10, kLeaves = 11, kSoil = 12, kCells = 13, kSand = 14, kFoil = 15, kScorch = 16, kWorn = 17, kCloth = 18;
static const float4 kSkin[9] = {float4(0, 1, 0, 0), float4(0, 2.4, 0.8, 0.12), float4(1, 1.6, 1.3, 0.25), float4(2, 2.7, 1.0, 0.9), float4(3, 1.4, 1.3, 1.0), float4(4, 1.8, 1.0, 0.9), float4(5, 2.6, 1.3, 1.0), float4(6, 1.8, 1.0, 1.0), float4(0, 2.4, 0.8, 0.12)};

// Where on the picture a point lies: every flat face is papered straight, upright walls with their tops up.
float2 paper(float3 lp, float3 g, bool round) {
    if (abs(g.y) > 0.92) return lp.xz;
    if (round) { // round a middle axis: the seam lies where the jumps are smaller
        float r = length(lp.xz), a = atan2(lp.z, lp.x), b = atan2(-lp.z, -lp.x);
        return float2((fwidth(a) < fwidth(b) ? a : b + PI) * max(floor(r * 2.0 + 0.5) * 0.5, 0.5), -lp.y);
    }
    float3 u = normalize(cross(float3(0, 1, 0), g)), v = cross(g, u);
    return float2(dot(lp, u), -dot(lp, v));
}
// Tilts a normal by a relief picture, from how the place on the picture changes across the screen.
float3 relief(float3 n, float3 wp, float2 uv, float2 t) {
    float3 px = ddx(wp), py = ddy(wp), a = cross(py, n), b = cross(n, px);
    float2 ux = ddx(uv), uy = ddy(uv);
    float3 T = a * ux.x + b * uy.x, B = a * ux.y + b * uy.y;
    float k = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-20));
    return normalize(n + T * k * t.x - B * k * t.y);
}
// color: rgb base, a ambient occlusion. mat: roughness, metal, glow / 8, surface + 128 for the colour of the colony
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6, float4 ex : TEXCOORD7) : SV_Target0 {
#ifndef ROVER
    if (lp.y > ex.x) discard;                             // not built yet
#endif
    n = normalize(n);
    float3 base = color.rgb * color.rgb;                  // stored as square root
    int code = int(mat.a * 255.0 + 0.5), skin = code & 127;
    base = code > 127 ? tint : base;
    // Red dust settles low down and on upward faces
    float d = saturate(saturate(1.25 - lp.y * 0.75) * 0.75 + ln.y * 0.16) * (0.55 + 0.45 * vnoise(lp.xz * 5.0 + lp.y * 7.0));
    d *= 1.0 - saturate(mat.b * 8.0);
    d = lerp(d, saturate(0.55 - lp.y * 1.4) * 0.8, min(ex.z, 1.0)) * (1.0 - step(1.5, ex.z));
    d *= 1.0 - place.x;
#ifndef ROVER
    if (ex.w < -0.5) { // an old building in a city: its slab of baked red soil is concrete now, and the dust is gone
        float slab = (1.0 - smoothstep(0.42, 0.50, lp.y)) * step(base.b * 1.35, base.r) * step(mat.g, 0.5) * (1.0 - step(0.01, mat.b)) * (code > 127 ? 0.0 : 1.0);
        base = lerp(base, float3(0.36, 0.35, 0.33) * (0.88 + 0.24 * vnoise(wp.xz * 2.3)), slab * place.z);
        d *= 1.0 - 0.94 * place.z;
    }
#endif
    float rough = mat.r, metal = mat.g, ao = color.a, sunny = 1.0;
    float3 shine = base * mat.b * 8.0;
#ifndef ROVER
    float close = contactAt(contact, contactSmp, sp);
    ao *= close; sunny = lerp(0.72, 1.0, close);
    if (skin == kSand && ex.w < -0.5) discard; // a city sweeps its yards
    const bool scorch = skin == kScorch;
    if (scorch) skin = kConcrete;
#endif
    if (skin > 0) {
        float3 g = normalize(cross(ddy(lp), ddx(lp)));
        g *= dot(g, ln) < 0.0 ? -1.0 : 1.0;
        float2 q = paper(lp, g, skin == kRound);
#ifdef ROVER
        const float2 wide = fwidth(q);
        const bool fineOn = max(wide.x, wide.y) < 0.016; // smaller marks than a pixel are not worth working out
        float broad = vnoise(q * 1.4 + 8.1), grain = 0.5;
        if (skin == kFoil || skin == kSand || skin == kSoil) grain = vnoise(q * 9.0);
#else
        const bool fineOn = true;
        float broad = vnoise(q * 0.55 + 3.7) * 0.6 + vnoise(q * 1.9 + 8.1) * 0.4, grain = vnoise(q * 9.0);
#endif
#ifndef ROVER // rovers, trucks and people do without pictures
        if (skin <= kRound) {
            float4 k = kSkin[skin];
            float2 uv = q / k.y;
            float2 at = uv, ux = ddx(uv), uy = ddy(uv);
            if (skin == kSlate) at.y = 0.134 + frac(uv.y) * 0.866; // the picture has a ridge along its top: left out
            float3 c = skinT.SampleGrad(skinS, float3(at, k.x), ux, uy).rgb * 2.5;
            float4 r = reliefT.SampleGrad(reliefS, float3(at, k.x), ux, uy);
            float l = dot(c, float3(0.3, 0.55, 0.15));
            base *= max(lerp(l.xxx, c, k.w) + (1.0 - l) * (skin == kPanel || skin == kRound ? 0.62 : skin == kRibs ? 0.3 : 0.0), 0.0); // painted metal is more even than the picture
            rough = saturate(lerp(rough, r.z, skin == kPanel || skin == kRound ? 0.25 : 0.55));
            ao *= lerp(1.0, r.w, 0.8);
            n = relief(n, wp, uv, (r.xy * 2.0 - 1.0) * k.z);
            // Age: broad patches, and streaks that rain or dust left on upright faces
            float wall = 1.0 - smoothstep(0.25, 0.7, abs(g.y));
            float streak = vnoise(float2(q.x * 3.1, q.y * 0.22)) * vnoise(float2(q.x * 11.0 + 4.0, q.y * 0.5));
            float worn = smoothstep(0.35, 0.8, broad) * 0.22 + wall * smoothstep(0.22, 0.62, streak) * (ex.z > 1.5 ? 0.14 : 0.30); // a city washes its walls
            base *= 1.0 - worn * (metal > 0.5 ? 0.6 : 1.0);
            base *= lerp(1.0, 0.72 + 0.28 * smoothstep(0.0, 0.9, lp.y + (broad - 0.5) * 0.7), wall); // splashed at the foot
            rough = saturate(rough + worn * 0.4);
            if (scorch) { // burnt by the engines of many landings, darkest in the middle and in rays
                float a = atan2(lp.z, lp.x), far = length(lp.xz);
                float burnt = saturate(1.15 - far / (3.4 + 2.2 * vnoise(float2(a * 5.0 + 20.0, 1.5)) + 1.2 * vnoise(float2(a * 17.0 + 60.0, 4.0))));
                base *= 1.0 - 0.72 * smoothstep(0.0, 0.7, burnt); d *= 1.0 - burnt;
            }
        } else if (skin == kWindow) { // dark glass by day; behind some of it a lamp after dark
            float blind = smoothstep(0.42, 0.58, vnoise(q * float2(0.9, 0.35) + 2.3));
            shine = base * mat.b * 8.0 * (0.55 + 0.45 * vnoise(q * 1.7)) * lerp(0.03, 0.34, saturate(lightArea.w));
            base = lerp(float3(0.030, 0.044, 0.056), float3(0.20, 0.19, 0.17), blind * 0.45);
            rough = 0.06; ao = lerp(ao, 1.0, 0.5);
        } else if (skin == kTurf) {
            base *= 0.62 + 0.55 * vnoise(q * 1.3) + 0.45 * vnoise(q * 14.0) * grain;
            base = lerp(base, base * float3(1.5, 1.12, 0.75), smoothstep(0.5, 0.85, broad) * 0.6);
        } else if (skin == kLeaves) {
            base *= 0.6 + 0.8 * hash21(floor(q * 5.0) + floor(lp.y * 5.0));
        } else
#endif
        if (skin == kWorn) { // paint of a machine at work: faded, scratched, chipped down to the steel
            float fine = 0.5, bare = 0.0;
            if (fineOn) {
                fine = vnoise(q * 31.0);
                if (metal < 0.5) bare = 0.6 * saturate(smoothstep(0.76, 0.82, vnoise(q * 9.0 + 1.3) * 0.62 + fine * 0.38) * smoothstep(0.42, 0.70, broad) + 0.4 * smoothstep(0.80, 0.95, vnoise(float2(q.x * 2.3 + q.y * 1.1, q.y * 70.0))) * smoothstep(0.5, 0.75, broad));
            }
            base *= 0.84 + 0.22 * broad + 0.10 * (fine - 0.5);
            if (metal > 0.5) base = lerp(base, float3(0.17, 0.095, 0.055), smoothstep(0.45, 0.75, broad) * 0.55); // bare steel rusts in patches
            base = lerp(base, float3(0.13, 0.115, 0.105), bare); rough = saturate(rough + 0.25 * (broad - 0.4) + 0.2 * bare); metal = lerp(metal, 0.5, bare * 0.6);
        } else if (skin == kCloth) { // folds
            float2 f = q * float2(9.0, 15.0); float e = 0.3, h = vnoise(f);
            if (fineOn) {
                float hx = vnoise(f + float2(e, 0)), hy = vnoise(f + float2(0, e));
                n = relief(n, wp, q, float2(hx - h, hy - h) * 1.5);
            }
            base *= 0.80 + 0.36 * h; ao *= 0.82 + 0.20 * h; d *= 0.6;
        } else if (skin == kFoil) { // blankets of thin gold foil: every crease catches the light differently
            float2 f = q * 2.4; float2 e = 0.35;
            float h = vnoise(f) + 0.5 * vnoise(f * 2.7 + 5.0), hx = vnoise(f + float2(e.x, 0)) + 0.5 * vnoise((f + float2(e.x, 0)) * 2.7 + 5.0), hy = vnoise(f + float2(0, e.y)) + 0.5 * vnoise((f + float2(0, e.y)) * 2.7 + 5.0);
            n = relief(n, wp, q, float2(hx - h, hy - h) * 0.55);
            base *= 0.75 + 0.35 * h; rough = 0.36;
        } else if (skin == kSoil || skin == kSand) {
            base *= 0.78 + 0.3 * grain + 0.25 * broad;
        } else if (skin == kCells) { // solar cells: thin silver lines round dark squares
            float2 f = abs(frac(q / 0.16) - 0.5), w = fwidth(q / 0.16);
            float l = max(smoothstep(0.5 - 0.012 - w.x, 0.5, f.x), smoothstep(0.5 - 0.012 - w.y, 0.5, f.y)) * saturate(1.2 - 2.0 * max(w.x, w.y));
            base = lerp(base * (0.8 + 0.5 * hash21(floor(q / 0.16))), float3(0.22, 0.23, 0.26), l * 0.45);
        }
        d *= 0.55 + 0.75 * broad;
    }
    base = lerp(base, float3(0.30, 0.143, 0.080), saturate(d) * 0.85);
    rough = lerp(rough, 0.95, saturate(d)); metal *= 1.0 - saturate(d);
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    float3 c = shade(wp, n, base, rough, metal, ao, s * sunny) + shine * lerp(0.05, 1.0, max(ex.y, ex.z * (1.0 - step(1.5, ex.z))));
    c += base * (1.0 - metal * 0.6) * lampLight(lamps, lampSmp, wp, n) * ao;
    c += float3(2.6, 1.1, 0.25) * smoothstep(0.14, 0.0, ex.x - lp.y); // work edge
#ifndef ROVER
    return float4(fogOfWar(fog, fogSmp, applyHaze(c, wp), wp), 1);
#else
    return float4(applyHaze(c, wp), 1);
#endif
}
