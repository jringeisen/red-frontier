#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2D lamps : register(t1, space2); SamplerState lampSmp : register(s1, space2);
#ifndef ROVER
Texture2D fog : register(t2, space2); SamplerState fogSmp : register(s2, space2);
#endif
// color: rgb base, a ambient occlusion. mat: roughness, metal, glow / 8, team flag
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6, float4 ex : TEXCOORD7) : SV_Target0 {
#ifndef ROVER
    if (lp.y > ex.x) discard;                             // not built yet
#endif
    n = normalize(n);
    float3 base = color.rgb * color.rgb;                  // stored as square root
    base = lerp(base, tint, mat.a);
    // Red dust settles low down and on upward faces
    float d = saturate(saturate(1.25 - lp.y * 0.75) * 0.75 + ln.y * 0.16) * (0.55 + 0.45 * vnoise(lp.xz * 5.0 + lp.y * 7.0));
    d *= 1.0 - saturate(mat.b * 8.0);
    d = lerp(d, saturate(0.55 - lp.y * 1.4) * 0.8, min(ex.z, 1.0)) * (1.0 - step(1.5, ex.z));
    d *= 1.0 - place.x;
#ifndef ROVER
    if (ex.w < -0.5) { // an old building in a city: its slab of baked red soil is concrete now, and the dust is gone
        float slab = (1.0 - smoothstep(0.42, 0.50, lp.y)) * step(base.b * 1.35, base.r) * step(mat.g, 0.5) * (1.0 - step(0.01, mat.b)) * (1.0 - mat.a);
        base = lerp(base, float3(0.36, 0.35, 0.33) * (0.88 + 0.24 * vnoise(wp.xz * 2.3)), slab * place.z);
        d *= 1.0 - 0.94 * place.z;
    }
#endif
    base = lerp(base, float3(0.30, 0.143, 0.080), d * 0.85);
    float rough = lerp(mat.r, 0.95, d), metal = mat.g * (1.0 - d);
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    float3 c = shade(wp, n, base, rough, metal, color.a, s) + base * mat.b * 8.0 * lerp(0.05, 1.0, max(ex.y, ex.z * (1.0 - step(1.5, ex.z))));
    c += base * (1.0 - metal * 0.6) * lampLight(lamps, lampSmp, wp, n) * color.a;
    c += float3(2.6, 1.1, 0.25) * smoothstep(0.14, 0.0, ex.x - lp.y); // work edge
#ifndef ROVER
    return float4(fogOfWar(fog, fogSmp, applyHaze(c, wp), wp), 1);
#else
    return float4(applyHaze(c, wp), 1);
#endif
}
