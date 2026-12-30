#include "common.hlsli"
struct Out { float4 pos : SV_Position; float4 uva : TEXCOORD0; float4 col : TEXCOORD1; };
// a: centre, size. b: rotation, opacity, ground height, seed (from 2 on: white vapour, not dust)
// Puffs overlap many times over, so light and haze are worked out here, per corner, not per pixel.
Out main(uint id : SV_VertexID, float4 a : TEXCOORD0, float4 b : TEXCOORD1) {
    float2 c = float2(id & 1, id >> 1) * 2.0 - 1.0;
    float3 f = normalize(camPos.xyz - a.xyz), r = normalize(cross(float3(0, 1, 0), f)), u = cross(f, r);
    float s, k; sincos(b.x, s, k);
    float2 q = float2(c.x * k - c.y * s, c.x * s + c.y * k);
    float3 wp = a.xyz + (r * q.x + u * q.y) * a.w;
    float fwd = pow(saturate(dot(-f, sunDir.xyz)), 4.0);
    float3 lit = float3(0.375, 0.195, 0.110) * soil.rgb * (float3(0.62, 0.5, 0.45) * ambient.rgb + sunColor.rgb * 0.22) + float3(0.30, 0.32, 0.36) * fwd * skyLow.w;
    lit = lerp(lit, float3(0.80, 0.80, 0.80) * (float3(0.34, 0.38, 0.46) * ambient.rgb + sunColor.rgb * 0.17) + float3(5.0, 1.9, 0.5) * saturate(place.y), place.x);
    if (b.w >= 2) lit = float3(0.74, 0.77, 0.80) * (float3(0.40, 0.43, 0.48) * ambient.rgb + sunColor.rgb * 0.17);
    Out o;
    o.pos = mul(viewProj, float4(wp + f * a.w * 0.5, 1));
    o.uva = float4(c, b.y, floor(b.w * 7.0));
    o.col = float4(applyHaze(lit, wp), (wp.y - b.z) * 1.4 + 0.15);
    return o;
}
