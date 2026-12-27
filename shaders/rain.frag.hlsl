float4 main(float4 sp : SV_Position, float3 uva : TEXCOORD0, float3 col : TEXCOORD1) : SV_Target0 {
    float x = 1.0 - abs(uva.x * 2.0 - 1.0);
    return float4(col, uva.z * x * saturate(uva.y * 1.6) * saturate((1.0 - uva.y) * 6.0));
}
