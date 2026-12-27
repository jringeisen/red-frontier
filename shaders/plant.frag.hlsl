#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2D lamps : register(t1, space2); SamplerState lampSmp : register(s1, space2);
Texture2D fog : register(t2, space2); SamplerState fogSmp : register(s2, space2);
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2) : SV_Target0 {
    n = normalize(n);
    float3 v = normalize(camPos.xyz - wp), base = color.rgb * (1.0 - 0.28 * life.z);
    float nl = dot(n, sunDir.xyz), s = shadowAt(shadowMap, shadowSmp, wp, n * 0.5);
    float through = pow(saturate(-dot(v, sunDir.xyz)), 3.0) * 0.5 * color.a;                 // light shining through leaves
    float3 sun = sunColor.rgb / PI * s * lerp(0.45, 1.0, color.a);
    float3 sky = lerp(float3(0.17, 0.12, 0.07), float3(0.50, 0.46, 0.43), n.y * 0.5 + 0.5) * ambient.rgb * color.a;
    float3 c = base * (sun * saturate(nl * 0.80 + 0.20) + sky) + base * float3(1.25, 1.35, 0.55) * sun * through;
    c += base * lampLight(lamps, lampSmp, wp, float3(0, 1, 0)) * color.a * 0.8;
    return float4(fogOfWar(fog, fogSmp, applyHaze(c, wp), wp), 1);
}
