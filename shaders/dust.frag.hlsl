#define FRAG
#include "common.hlsli"
float4 main(float4 sp : SV_Position, float4 uva : TEXCOORD0, float4 col : TEXCOORD1) : SV_Target0 {
    float r = dot(uva.xy, uva.xy);
    if (r >= 1.0) discard;
    float2 uv = uva.xy * 0.5 + 0.5 + uva.w;
    float n = vnoise(uv * 5.0) * 0.6 + vnoise(uv * 11.0 + 5.0) * 0.4;
    float a = 1.0 - r;
    return float4(col.rgb, a * a * saturate(n * 1.9 - 0.25) * uva.z * saturate(col.a));
}
