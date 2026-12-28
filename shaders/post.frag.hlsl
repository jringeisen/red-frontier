Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
Texture2D b : register(t1, space2); SamplerState bs : register(s1, space2);
cbuffer U : register(b0, space3) { float4 u; }; // x exposure, y 1: neither glow nor darker corners
float3 curve(float3 x) { return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14)); }
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float3 c = t.Sample(s, uv).rgb + b.Sample(bs, uv).rgb * 0.35 * (1.0 - u.y);
    float2 q = (uv - 0.5) * float2(1.0, 0.8);
    c *= u.x * (1.0 - dot(q, q) * 0.55 * (1.0 - u.y));
    float l = dot(c, float3(0.2126, 0.7152, 0.0722));
    c = lerp(curve(c), curve(l.xxx) * c / max(l, 1e-4), 0.25);
    c = pow(saturate(c), 1.0 / 2.2);
    c += (frac(sin(dot(sp.xy, float2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0; // hides banding
    return float4(c, 1);
}
