Texture2D t0 : register(t0, space2); SamplerState s0 : register(s0, space2);
Texture2D t1 : register(t1, space2); SamplerState s1 : register(s1, space2);
cbuffer U : register(b0, space3) { float4 tint; };
float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    return (uv.x < 0.5 ? t0.Sample(s0, uv) : t1.Sample(s1, uv)) * tint;
}
