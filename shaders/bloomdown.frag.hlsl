Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
cbuffer U : register(b0, space3) { float4 px; }; // xy: source texel, z: first pass
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float3 c = 0.0;
    c += t.Sample(s, uv + px.xy * float2(-1, -1)).rgb; c += t.Sample(s, uv + px.xy * float2(1, -1)).rgb;
    c += t.Sample(s, uv + px.xy * float2(-1, 1)).rgb;  c += t.Sample(s, uv + px.xy * float2(1, 1)).rgb;
    c *= 0.25;
    if (px.z > 0.5) { float l = max(c.r, max(c.g, c.b)); c *= saturate((l - 1.1) / 1.5); c = min(c, 12.0); }
    return float4(c, 1);
}
