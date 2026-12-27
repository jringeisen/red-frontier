#include "common.hlsli"
// Drops in a box round the camera that is always full: whatever falls out below comes in again above. No buffers.
struct Out { float4 pos : SV_Position; float3 uva : TEXCOORD0; float3 col : TEXCOORD1; };
float rnd(float n) { return frac(sin(n * 12.9898) * 43758.5453); }
Out main(uint id : SV_VertexID, uint drop : SV_InstanceID) {
    float k = float(drop) + 1.0;
    float3 box = float3(34, 26, 34), fall = float3(life2.x * 0.55, -15.0 - 4.0 * rnd(k * 1.7), life2.y * 0.55);
    float3 p = float3(rnd(k), rnd(k + 0.31), rnd(k + 0.67)) * box + fall * camPos.w - camPos.xyz;
    p = (frac(p / box) - 0.5) * box;                       // from the camera
    float d = max(length(p), 0.5);
    float2 c = float2(id & 1, id >> 1);
    float3 along = normalize(fall), side = normalize(cross(along, p / d));
    float wide = max(0.0055, d * misc.z * 0.55);           // never thinner than a pixel; paler instead
    float3 wp = camPos.xyz + p + along * (c.y - 0.5) * 0.85 + side * (c.x - 0.5) * 2.0 * wide;
    Out o;
    o.pos = mul(viewProj, float4(wp, 1));
    o.uva = float3(c, 0.34 * saturate((d - 2.0) / 3.0) * saturate((17.0 - d) / 5.0) * min(1.0, 0.0085 / wide + 0.35));
    o.col = skyLow.rgb * 0.75 + float3(0.10, 0.11, 0.13) * ambient.rgb + float3(0.4, 0.45, 0.6) * life.w;
    return o;
}
