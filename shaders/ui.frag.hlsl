Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0, float4 color : TEXCOORD1) : SV_Target0 {
    return float4(color.rgb, color.a * t.Sample(s, uv).r);
}
