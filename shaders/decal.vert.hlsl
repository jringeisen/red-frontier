#include "common.hlsli"
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float4 uvk : TEXCOORD1; float4 color : TEXCOORD2; };
Out main(float3 p : TEXCOORD0, float4 uvk : TEXCOORD1, float4 color : TEXCOORD2) {
    Out o; float3 v = camPos.xyz - p; float d = length(v);
    o.wp = p; o.pos = mul(viewProj, float4(p + v / d * min(0.06 + d * 0.0016, 0.6), 1)); // pull forward to avoid z-fighting
    o.uvk = uvk; o.color = color; return o;
}
