#include "common.hlsli"
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float2 flow : TEXCOORD1; };
Out main(float3 p : TEXCOORD0, float2 flow : TEXCOORD1) {
    Out o; float3 v = camPos.xyz - p; float d = length(v);
    o.wp = p; o.flow = flow;
    o.pos = mul(viewProj, float4(p + v / d * min(0.01 + d * 0.0012, 0.4), 1)); // the ground is drawn coarser far away
    return o;
}
