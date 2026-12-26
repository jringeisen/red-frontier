#include "common.hlsli"
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float4 nao : TEXCOORD1; };
Out main(float3 p : TEXCOORD0, float4 nao : TEXCOORD1) {
    Out o; o.pos = mul(viewProj, float4(p, 1)); o.wp = p; o.nao = nao; return o;
}
