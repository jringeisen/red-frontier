#include "common.hlsli"
struct In {
    float3 pos : TEXCOORD0; float3 normal : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float4 pivot : TEXCOORD4;
    float4 iPos : TEXCOORD5;   // w: scale
    float4 iRot : TEXCOORD6;   // quaternion
    float4 iTint : TEXCOORD7;  // w: wheel angle, for people 10 * pose + step, or for buildings 100 + visible height + 1000 lit + 2000 clean + 4000 plan + 8000 home + 16000 street
};
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float4 color : TEXCOORD2; float4 mat : TEXCOORD3; float3 tint : TEXCOORD4; float3 lp : TEXCOORD5; float3 ln : TEXCOORD6; float4 ex : TEXCOORD7; };
float3 rotq(float4 q, float3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
// ---- people. A model has its body, legs and arms as stiff parts; here they get hips, knees, ankles and elbows, measured as in tools/make_living.py
static const float kHip = 0.92, kKnee = 0.51, kAnkle = 0.095, kShoulder = 1.46, kElbow = 1.17;
float2 spin(float2 v, float a) { float s, c; sincos(a, s, c); return float2(v.x * c - v.y * s, v.x * s + v.y * c); } // above 0: what hangs down moves forward
float2 hang(float a) { return float2(sin(a), -cos(a)); }
// Where the ankle of one leg is during a walk, and how the foot is tilted. u: 0 the heel comes down, 0.6 the toes leave the ground, 1 the heel again
float3 stepAt(float u) {
    if (u < 0.6) { // the foot stands still while the body passes over it: the heel first, then flat, then it rolls off over the toes
        float s = u / 0.6, r = saturate(s * 2.0 - 1.0), off = 0.9 * r * r, on = 0.32 * saturate(1.0 - s / 0.17);
        return float3(lerp(0.30, -0.54, s) + 0.13 * (1.0 - cos(off)) + kAnkle * sin(off) - 0.105 * (1.0 - cos(on)) - kAnkle * sin(on), kAnkle * cos(off + on) + 0.13 * sin(off) + 0.105 * sin(on), on - off);
    }
    float w = (u - 0.6) / 0.4; // and swings through, the knee bent
    return float3(lerp(-0.416, 0.265, w * w * (3.0 - 2.0 * w)), lerp(0.161, 0.123, w) + 0.075 * sin(w * PI) * (1.0 - 0.5 * w), lerp(-0.9, 0.32, smoothstep(0.0, 0.75, w)));
}
void person(float joint, float3 at, float code, float who, inout float3 p, inout float3 n) {
    const float pose = floor(code / 10.0), t = code - pose * 10.0;
    const bool walk = pose == 1.0 || pose == 3.0, dig = pose == 2.0, leg = joint < 3.5, tool = joint > 5.5 && joint < 6.5, body = joint > 7.5;
    if (tool && !dig) { p = at; return; } // the pick is put away
    const float side = joint == 2.0 || joint == 4.0 ? 1.0 : -1.0, h = p.y, beat = cos(t - 0.3), own = who * 2.0 - 1.0; // side: 1 left. own: everybody a little different
    float hips = 0.905, sway = 0.022 * own + 0.010 * sin(t), low = 0.05 * own, high = -0.07 * own + 0.05 * sin(t + who * 6.0), lean = 0.01;
    if (walk) { hips = 0.878 - 0.020 * cos(2.0 * t - 0.63); sway = -0.022 * sin(t - 0.31); low = 0.09 * beat; high = -(0.11 + 0.04 * own) * beat; lean = 0.045 + 0.03 * who; }
    if (dig) { hips = 0.86; sway = 0.0; low = high = 0.0; lean = 0.15 - 0.11 * sin(t); }
    const float up = body ? h : leg ? kHip : kShoulder; // a leg goes with the hips, an arm with the shoulders
    const float twist = lerp(lerp(low, high, smoothstep(0.98, 1.32, up)), 0.25 * high, smoothstep(1.47, 1.57, up) * (body ? 1.0 : 0.0));
    const float3 root = float3(lean * max(up - 0.95, 0.0), hips - kHip, sway);
    if (leg) {
        float3 a = float3(0.04 * side * own, kAnkle, 0.0);
        if (walk) a = stepAt(frac(t / (2.0 * PI) + (side > 0.0 ? 0.0 : 0.5)));
        if (dig) a.x = 0.17 * side;
        const float L1 = kHip - kKnee, L2 = kKnee - kAnkle;
        const float2 H = float2(-at.z * twist, hips), v = a.xy - H; const float D = min(length(v), L1 + L2 - 0.001), aim = atan2(v.x, -v.y);
        const float thigh = aim + acos(clamp((L1 * L1 + D * D - L2 * L2) / (2.0 * L1 * D), -1.0, 1.0));
        const float2 K = H + hang(thigh) * L1, A = H + hang(aim) * D; const float shin = atan2(A.x - K.x, K.y - A.y);
        const float knee = smoothstep(kKnee + 0.07, kKnee - 0.07, h), ankle = smoothstep(kAnkle + 0.07, kAnkle - 0.01, h);
        const float2 q = lerp(lerp(H + spin(p.xy - float2(0, kHip), thigh), K + spin(p.xy - float2(0, kKnee), shin), knee), A + spin(p.xy - float2(0, kAnkle), a.z), ankle);
        n.xy = spin(n.xy, lerp(lerp(thigh, shin, knee), a.z, ankle));
        p = float3(q, p.z + sway * saturate(h / kHip) + (walk ? side * 0.030 * (1.0 - saturate(h / kHip)) : 0.0)); // feet fall nearly on one line
        return;
    }
    if (!body) {
        float arm = 0.04 + 0.05 * own, bend = 0.22 + 0.16 * who;
        if (pose < 0.5 && t > 0.0 && who > 0.86 && side < 0.0) { arm = 0.75; bend = 1.55; } // some hold up a phone
        if (walk) { const float s = -beat * side; arm = 0.05 + (0.34 + 0.08 * own) * s; bend = 0.34 + 0.18 * s; }
        if (pose == 3.0) { arm = 0.80 + 0.02 * beat; bend = 0.70; }
        if (dig) { arm = 1.15 + 0.85 * sin(t); bend = 0.0; }
        const float fore = tool ? 0.0 : smoothstep(kElbow + 0.05, kElbow - 0.05, h);
        const float reach = saturate(length(p.xy - at.xy) / 0.55); // the hands come together: at the load, or on the handle of the pick
        p.z -= at.z * reach * (dig ? 0.85 : pose == 3.0 ? 0.42 : 0.0);
        const float2 S = at.xy, E = S + spin(float2(0, kElbow) - S, arm);
        p.xy = lerp(S + spin(p.xy - S, arm), E + spin(p.xy - float2(0, kElbow), arm + bend), fore); n.xy = spin(n.xy, arm + bend * fore);
    }
    p = float3(p.x - p.z * twist, p.y, p.z + p.x * twist) + root; n = float3(n.x - n.z * twist, n.y, n.z + n.x * twist);
}
Out main(In i) {
    float3 p = i.pos, n = i.normal;
    if (i.pivot.w > 7.5 || (i.pivot.w > 1.5 && i.pivot.w < 6.5)) {
        const float code = i.iTint.w, still = code < 10.0 ? dot(i.iPos.xz, float2(3.17, 7.31)) : 0.0; // who stands may differ by place; who walks must stay the same
        person(i.pivot.w, i.pivot.xyz, code, frac(dot(i.iTint.rgb, float3(17.3, 31.7, 53.1)) + i.iPos.w * 23.0 + still), p, n);
        n = normalize(n);
    } else if (i.pivot.w > 0.5) { // wheels turn about their axle
        float turn = i.pivot.w > 6.5 ? (i.iPos.w - 1.0) * 1000.0 : -i.iTint.w; // the bed of a truck: raised by what its size is over 1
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
