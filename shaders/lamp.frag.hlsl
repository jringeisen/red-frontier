float4 main(float4 sp : SV_Position, float3 uvk : TEXCOORD0, float3 col : TEXCOORD1) : SV_Target0 {
    float a;
    if (uvk.z > 0.5) {
        float f = uvk.x * 0.5 + 0.5, w = 0.12 + f * 0.80;  // widens and fades with distance
        float e = saturate(1.0 - abs(uvk.y) / w);
        a = smoothstep(0.0, 0.7, e) * (1.0 - f) * (1.0 - f) * saturate(f * 14.0) * 1.6;
    } else { float r = saturate(1.0 - dot(uvk.xy, uvk.xy)); a = r * r; }
    return float4(col * a, 1);
}
