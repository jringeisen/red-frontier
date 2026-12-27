#define FRAG
#include "common.hlsli"
cbuffer Sky : register(b1, space3) { float4x4 invVP; };
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float4 f = mul(invVP, float4(uv * float2(2, -2) + float2(-1, 1), 0.5, 1));
    float3 d = normalize(f.xyz / f.w - camPos.xyz);
    float3 c = skyColor(d);
    float veil = 0.0;
    if (life.x > 0.0 && d.y > 0.004) { // clouds: thin near the horizon, where one looks along the layer
        float2 p = camPos.xz + d.xz / (d.y + 0.05) * 230.0;
        float thick = cloudAt(p, 0.3), lit = cloudAt(p + sunDir.xz * 60.0, 0.0);
        veil = thick * smoothstep(0.004, 0.09, d.y) * 0.92;
        float3 cloud = skyLow.rgb * 0.86 + sunColor.rgb * (0.13 - 0.10 * lit) * (1.0 - 0.6 * life.x) + float3(0.5, 0.6, 0.8) * life.w * 0.6;
        c = lerp(c, cloud * (1.0 - 0.30 * thick * life.x), veil);
    }
    float disc = smoothstep(0.99992, 0.99996, dot(d, sunDir.xyz)) * step(0.01, skyLow.w);
    if (skyHigh.w > 0.0 && d.y > 0.0) {
        float2 g = float2(atan2(d.z, d.x) * 90.0, asin(d.y) * 120.0), i = floor(g);
        float h = hash21(i), r = length(frac(g) - 0.5 - (float2(hash21(i + 3.1), hash21(i + 7.7)) - 0.5) * 0.6);
        c += step(0.93, h) * smoothstep(0.16, 0.02, r) * skyHigh.w * (1.0 - veil) * (0.3 + 1.2 * hash21(i + 1.3)) * saturate(d.y * 6.0);
    }
    return float4(c + disc * (1.0 - veil) * float3(30, 33, 38), 1);
}
