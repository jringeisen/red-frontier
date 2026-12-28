#include "common.hlsli"
struct In {
    float3 pos : TEXCOORD0; float3 normal : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float4 pivot : TEXCOORD4;
    float4 iPos : TEXCOORD5;   // w: scale
    float4 iRot : TEXCOORD6;   // quaternion
    float4 iTint : TEXCOORD7;  // w: wheel angle, for people 10 * pose + step, or for buildings 100 + visible height + 1000 lit + 2000 clean + 4000 plan + 8000 home + 16000 street
};
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float3 tint : TEXCOORD4; float3 lp : TEXCOORD5; float3 ln : TEXCOORD6; float4 ex : TEXCOORD7; };
float3 rotq(float4 q, float3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
Out main(In i) {
    float3 p = i.pos, n = i.normal;
    if (i.pivot.w > 0.5) { // wheels turn about their axle, arms and legs about their joint
        float turn = -i.iTint.w;
        if (i.pivot.w > 6.5) turn = (i.iPos.w - 1.0) * 1000.0; // the bed of a truck: raised by what its size is over 1
        else if (i.pivot.w > 1.5) { // 2,3 left and right leg; 4,5 left and right arm; 6 tool. Pose: 0 stand, 1 walk, 2 dig, 3 carry
            float pose = floor(i.iTint.w / 10.0), t = i.iTint.w - pose * 10.0, side = frac(i.pivot.w * 0.5) > 0.25 ? -1.0 : 1.0;
            bool leg = i.pivot.w < 3.5, tool = i.pivot.w > 5.5, dig = pose > 1.5 && pose < 2.5, carry = pose > 2.5;
            turn = dig || pose < 0.5 ? 0.0 : sin(t) * 0.62 * side;
            if (!leg) turn = carry ? 1.15 : dig ? 1.15 + 0.85 * sin(t) : -turn * 0.8;
            if (leg && dig) turn = 0.16 * side;
            if (tool && !dig) p = i.pivot.xyz;       // the pick is put away
        }
        float s, c; sincos(turn, s, c);
        float2 d = p.xy - i.pivot.xy;
        p.xy = i.pivot.xy + float2(d.x * c - d.y * s, d.x * s + d.y * c);
        n.xy = float2(n.x * c - n.y * s, n.x * s + n.y * c);
    }
    Out o;
    o.wp = rotq(i.iRot, p * i.iPos.w) + i.iPos.xyz;
    o.n = rotq(i.iRot, n);
    o.pos = mul(viewProj, float4(o.wp, 1));
    o.color = i.color; o.mat = i.mat; o.tint = i.iTint.rgb; o.lp = i.pos * i.iPos.w; o.ln = i.normal;
    float e = i.iTint.w;
    o.ex = float4(1e6, 1, 0, 0); // visible height, lit, clean, plan
    if (e > 50.0) {
        float street = step(16000.0, e); e -= 16000.0 * street;
        float home = step(8000.0, e); e -= 8000.0 * home;
        o.ex.w = step(4000.0, e); e -= 4000.0 * o.ex.w;
        o.ex.z = step(2000.0, e); e -= 2000.0 * o.ex.z;
        o.ex.y = step(1000.0, e); e -= 1000.0 * o.ex.y;
        o.ex.w -= 2.0 * street; // below 0: stands in a city
        o.ex.x = e - 100.0;
        o.ex.z = max(o.ex.z, 2.0 * home); // clean: 1 hardly any dust, and always lit; 2 no dust at all
    }
    return o;
}
