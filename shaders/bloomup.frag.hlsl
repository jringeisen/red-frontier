Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
cbuffer U : register(b0, space3) { float4 px; };
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float3 c = 0.0;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)
        c += t.Sample(s, uv + float2(x, y) * px.xy).rgb * ((x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0) / 16.0);
    return float4(c, 0.6);
}
