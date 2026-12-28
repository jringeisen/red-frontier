// Soft shade where things meet: how much of the space around a point is filled by its neighbours.
Texture2D depthT : register(t0, space2); SamplerState depthS : register(s0, space2);
cbuffer U : register(b0, space3) { float4x4 invVP; float4 eye; float4 px; }; // eye.w: pixels of this picture per metre at 1 m; px: 1/size, size
float3 at(float2 uv, float z) { float4 p = mul(invVP, float4(uv * float2(2, -2) + float2(-1, 1), z, 1)); return p.xyz / p.w; }
float zAt(float2 uv) { return depthT.SampleLevel(depthS, uv, 0).r; }
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float z = zAt(uv);
    if (z <= 0.0) return 1.0;
    float3 p = at(uv, z);
    // The surface here, from whichever neighbours lie on it
    float3 r = at(uv + float2(px.x, 0), zAt(uv + float2(px.x, 0))) - p, l = p - at(uv - float2(px.x, 0), zAt(uv - float2(px.x, 0)));
    float3 d = at(uv + float2(0, px.y), zAt(uv + float2(0, px.y))) - p, u = p - at(uv - float2(0, px.y), zAt(uv - float2(0, px.y)));
    float3 n = normalize(cross(dot(d, d) < dot(u, u) ? d : u, dot(r, r) < dot(l, l) ? r : l));
    float dist = length(p - eye.xyz);
    if (dot(n, eye.xyz - p) < 0.0) n = -n;
    const float reach = 1.7;
    float size = min(eye.w * reach / dist, 90.0);
    if (size < 1.5) return 1.0;
    float turn = frac(52.9829189 * frac(dot(floor(sp.xy), float2(0.06711056, 0.00583715)))) * 6.2831853, sum = 0.0;
    [loop] for (int i = 0; i < 14; i++) {
        float k = (float(i) + 0.5) / 14.0, a = turn + float(i) * 2.39996;
        float2 q = uv + float2(cos(a), sin(a)) * k * size * px.xy;
        float3 v = at(q, zAt(q)) - p;
        float len = length(v) + 1e-4;
        sum += saturate(dot(n, v) / len - 0.10 - dist * 0.0006) * saturate(1.0 - len * len / (reach * reach));
    }
    float open = pow(saturate(1.0 - sum / 14.0 * 2.7), 1.25);
    return lerp(1.0, open, saturate((size - 1.5) / 5.0)); // fades out where it would be a pixel or two
}
