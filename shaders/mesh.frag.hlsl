#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
// color: rgb base, a ambient occlusion. mat: roughness, metal, glow / 8, team flag
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6) : SV_Target0 {
    n = normalize(n);
    float3 base = color.rgb * color.rgb;                  // stored as square root
    base = lerp(base, tint, mat.a);
    // Red dust settles low down and on upward faces
    float d = saturate(saturate(1.25 - lp.y * 0.75) * 0.75 + ln.y * 0.16) * (0.55 + 0.45 * vnoise(lp.xz * 5.0 + lp.y * 7.0));
    d *= 1.0 - saturate(mat.b * 8.0);
    base = lerp(base, float3(0.30, 0.143, 0.080), d * 0.85);
    float rough = lerp(mat.r, 0.95, d), metal = mat.g * (1.0 - d);
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    float3 c = shade(wp, n, base, rough, metal, color.a, s) + base * mat.b * 8.0;
    return float4(applyHaze(c, wp), 1);
}
