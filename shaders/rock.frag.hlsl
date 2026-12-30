#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2DArray albedoT : register(t1, space2); SamplerState albedoS : register(s1, space2);
Texture2DArray detailT : register(t2, space2); SamplerState detailS : register(s2, space2);
Texture2D lamps : register(t3, space2); SamplerState lampSmp : register(s3, space2);
Texture2D fog : register(t4, space2); SamplerState fogSmp : register(s4, space2);
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6) : SV_Target0 {
    n = normalize(n);
    float3 w = pow(abs(ln), 4.0); w /= w.x + w.y + w.z;
    float3 q = lp * 0.34;
    float3 a = albedoT.Sample(albedoS, float3(q.zy, 3)).rgb * w.x + albedoT.Sample(albedoS, float3(q.xz, 3)).rgb * w.y + albedoT.Sample(albedoS, float3(q.xy, 3)).rgb * w.z;
    float4 d = detailT.Sample(detailS, float3(q.zy, 3)) * w.x + detailT.Sample(detailS, float3(q.xz, 3)) * w.y + detailT.Sample(detailS, float3(q.xy, 3)) * w.z;
    float l = dot(a, float3(0.3, 0.55, 0.15)) / 0.17;
    float3 base = lerp(a, float3(0.25, 0.118, 0.07) * l, 0.75) * tint;
    float2 dn = (d.xy * 2.0 - 1.0) * 0.8;
    float3 t = normalize(cross(n, float3(0.31, 0.2, 0.93)));
    n = normalize(n + t * dn.x + cross(n, t) * dn.y);
    base = lerp(base, float3(0.42, 0.19, 0.095), smoothstep(0.55, 0.95, n.y) * 0.6); // dust on top
    base *= soil.rgb;
    base *= lerp(1.0, float3(0.42, 0.46, 0.50), life.z); // wet
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    return float4(fogOfWar(fog, fogSmp, applyHaze(shade(wp, n, base, 0.9, 0.0, d.w * saturate(0.75 + ln.y * 0.35), s) + base * lampLight(lamps, lampSmp, wp, n), wp), wp), 1);
}
