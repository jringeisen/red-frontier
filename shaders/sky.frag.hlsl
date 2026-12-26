#define FRAG
#include "common.hlsli"
cbuffer Sky : register(b1, space3) { float4x4 invVP; };
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float4 f = mul(invVP, float4(uv * float2(2, -2) + float2(-1, 1), 0.5, 1));
    float3 d = normalize(f.xyz / f.w - camPos.xyz);
    float3 c = skyColor(d);
    float disc = smoothstep(0.99992, 0.99996, dot(d, sunDir.xyz));
    return float4(c + disc * float3(30, 33, 38), 1);
}
