#define FRAG
#include "common.hlsli"
Texture2D fog : register(t0, space2); SamplerState fogSmp : register(s0, space2);
// Glass, and the see-through plan of a building about to be placed.
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6, float4 ex : TEXCOORD7) : SV_Target0 {
    if (lp.y > ex.x) discard;
    float3 v = normalize(camPos.xyz - wp);
    n = normalize(n);
    if (dot(n, v) < 0.0) n = -n;
    float f = pow(1.0 - saturate(dot(n, v)), 4.0);
    if (ex.w > 0.5) {
        float band = 0.85 + 0.15 * sin(lp.y * 9.0 - camPos.w * 3.0);
        return float4(tint * (0.7 + 1.1 * f + 0.4 * saturate(n.y)) * band / misc.w, 0.30 + 0.45 * f);
    }
    float3 r = reflect(-v, n);
    float3 sun = sunColor.rgb * pow(saturate(dot(r, sunDir.xyz)), 700.0) * 5.0;
    float3 c = skyGlow(float3(r.x, abs(r.y), r.z), 0.4) * 0.9 + sun;
    return float4(fogOfWar(fog, fogSmp, applyHaze(c, wp), wp), saturate(0.17 + 0.66 * f + sun.r * 0.4));
}
