#include "common.hlsli"
// Plants. a: place, size. b: turn, tint, moment of the sway
struct Out { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float4 color : TEXCOORD2; };
Out main(float3 p : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 a : TEXCOORD3, float4 b : TEXCOORD4) {
    float s, c; sincos(b.x, s, c);
    float3 q = float3(p.x * c - p.z * s, p.y, p.x * s + p.z * c) * a.w;
    float t = camPos.w, h = max(q.y, 0.0), wind = 0.5 + 0.9 * life.y;
    float gust = sin(t * 0.55 + dot(a.xz, float2(0.021, 0.013))) * 0.5 + 0.5;                              // passes over the land
    float2 lean = life2.xy * 0.16 * (0.006 + 0.010 * gust + 0.007 * sin(t * 1.7 + b.z)) * h * h;            // bends as a whole
    float3 shake = float3(sin(t * 3.7 + b.z + p.y * 5.0 + p.x * 7.0), sin(t * 4.3 + p.z * 9.0 + b.z) * 0.5, cos(t * 3.1 + b.z + p.z * 6.0)) * 0.012 * min(h, 2.0) * (length(p.xz) + 0.1);
    q.xz += lean * wind; q += shake * wind * (0.4 + gust);
    Out o;
    o.wp = a.xyz + q;
    o.pos = mul(viewProj, float4(o.wp, 1));
    o.n = float3(n.x * c - n.z * s, n.y, n.x * s + n.z * c);
    float3 k = color.rgb * color.rgb;                                                                        // stored as square root
    float v = b.y * 2.0 - 1.0;
    o.color = float4(k * (1.0 + v * float3(0.30, 0.16, 0.10)), color.a);                                     // each a little browner or greener
    return o;
}
