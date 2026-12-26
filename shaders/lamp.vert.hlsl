#include "common.hlsli"
// Draws lamps into the light map, seen from above. a: centre x,z, reach, 1 for a headlight. b: colour, direction
struct Out { float4 pos : SV_Position; float3 uvk : TEXCOORD0; float3 col : TEXCOORD1; };
Out main(uint id : SV_VertexID, float4 a : TEXCOORD0, float4 b : TEXCOORD1) {
    float2 c = float2(id & 1, id >> 1) * 2.0 - 1.0;
    float s, k; sincos(b.w, s, k);
    float2 q = c * a.z;
    if (a.w > 0.5) q = float2((c.x * 0.5 + 0.5) * a.z, c.y * a.z * 0.5);
    float2 p = (a.xy + float2(q.x * k - q.y * s, q.x * s + q.y * k) - lightArea.xy) * lightArea.z;
    Out o;
    o.pos = float4(p.x, -p.y, 0.5, 1);
    o.uvk = float3(c, a.w); o.col = b.rgb;
    return o;
}
