#include "common.hlsli"
struct In {
    float3 pos : TEXCOORD0; float3 normal : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float4 pivot : TEXCOORD4;
    float4 iPos : TEXCOORD5;   // w: scale
    float4 iRot : TEXCOORD6;   // quaternion
    float4 iTint : TEXCOORD7;  // w: wheel angle
};
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float3 tint : TEXCOORD4; float3 lp : TEXCOORD5; float3 ln : TEXCOORD6; };
float3 rotq(float4 q, float3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
Out main(In i) {
    float3 p = i.pos, n = i.normal;
    if (i.pivot.w > 0.5) { // wheels turn about their axle
        float s, c; sincos(-i.iTint.w, s, c);
        float2 d = p.xy - i.pivot.xy;
        p.xy = i.pivot.xy + float2(d.x * c - d.y * s, d.x * s + d.y * c);
        n.xy = float2(n.x * c - n.y * s, n.x * s + n.y * c);
    }
    Out o;
    o.wp = rotq(i.iRot, p * i.iPos.w) + i.iPos.xyz;
    o.n = rotq(i.iRot, n);
    o.pos = mul(viewProj, float4(o.wp, 1));
    o.color = i.color; o.mat = i.mat; o.tint = i.iTint.rgb; o.lp = i.pos * i.iPos.w; o.ln = i.normal;
    return o;
}
