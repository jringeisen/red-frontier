#define FRAG
#include "common.hlsli"
// uvk: u,v, kind (0 ring, 1 track), birth time
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float4 uvk : TEXCOORD1, float4 color : TEXCOORD2) : SV_Target0 {
    if (uvk.z < 0.5) {
        float e = abs(uvk.y * 2.0 - 1.0), w = fwidth(uvk.y * 2.0 - 1.0);
        float a = 1.0 - smoothstep(0.55 - w, 0.95 + w, e);
        return float4(color.rgb / misc.w, color.a * a);
    }
    float age = camPos.w - uvk.w;
    float x = abs(uvk.x * 2.0 - 1.0);                       // two wheel lines
    float w = fwidth(x);
    float lane = smoothstep(0.64 - w, 0.68 + w, x) * (1.0 - smoothstep(0.94 - w, 0.98 + w, x));
    float cleat = lerp(0.62 + 0.38 * step(0.5, frac(uvk.y * 4.5)), 0.8, saturate(fwidth(uvk.y) * 9.0));
    float a = lane * cleat * color.a * saturate(1.0 - age / 55.0) * saturate(age * 4.0) * exp(-distance(wp, camPos.xyz) * 0.004);
    return float4(color.rgb * ambient.rgb, a);
}
