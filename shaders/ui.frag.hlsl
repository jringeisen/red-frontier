Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0, float4 color : TEXCOORD1) : SV_Target0 {
    float4 x = t.Sample(s, uv); // colour already multiplied by coverage
    return float4(color.rgb * x.rgb / max(x.a, 1e-4), color.a * x.a);
}
