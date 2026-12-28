Texture2D t : register(t0, space2); SamplerState s : register(s0, space2);
Texture2D depthT : register(t1, space2); SamplerState depthS : register(s1, space2);
cbuffer U : register(b0, space3) { float4 px; };
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 { // four by four, not across edges
    float z = depthT.SampleLevel(depthS, uv, 0).r, sum = 0.0, all = 0.0;
    [unroll] for (int y = -2; y <= 1; y++) [unroll] for (int x = -2; x <= 1; x++) {
        float2 q = uv + (float2(x, y) + 0.5) * px.xy;
        float w = saturate(1.05 - abs(depthT.SampleLevel(depthS, q, 0).r / max(z, 1e-7) - 1.0) * 40.0) + 1e-3;
        sum += t.SampleLevel(s, q, 0).r * w; all += w;
    }
    return sum / all;
}
