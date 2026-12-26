#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2DArray albedoT : register(t1, space2); SamplerState albedoS : register(s1, space2);
Texture2DArray detailT : register(t2, space2); SamplerState detailS : register(s2, space2); // normal.xy, roughness, ao
Texture2D lamps : register(t3, space2); SamplerState lampSmp : register(s3, space2);
Texture2D fog : register(t4, space2); SamplerState fogSmp : register(s4, space2);

struct Layer { float3 c; float3 n; float rough; float ao; };
Layer layer(float2 uv, float i) {
    float4 d = detailT.Sample(detailS, float3(uv, i));
    Layer l; l.c = albedoT.Sample(albedoS, float3(uv, i)).rgb;
    l.n = float3(d.xy * 2.0 - 1.0, 0); l.rough = d.z; l.ao = d.w; return l;
}
Layer mixL(Layer a, Layer b, float t) {
    a.c = lerp(a.c, b.c, t); a.n = lerp(a.n, b.n, t); a.rough = lerp(a.rough, b.rough, t); a.ao = lerp(a.ao, b.ao, t); return a;
}
// Two sizes of the same texture, the larger one turned, hide the repeat.
Layer ground(float2 xz, float i, float scale, float mixv) {
    Layer a = layer(xz * scale, i);
    float2 r = float2(xz.x * 0.809 - xz.y * 0.588, xz.x * 0.588 + xz.y * 0.809);
    Layer b = layer(r * scale * 0.31 + 0.37, i);
    b.n.xy = float2(b.n.x * 0.809 + b.n.y * -0.588, b.n.x * 0.588 + b.n.y * 0.809);
    return mixL(a, b, mixv);
}
float3 tint(float3 c, float3 target, float avg) { // keep the photo's detail, move its overall colour
    float l = dot(c, float3(0.3, 0.55, 0.15)) / avg;
    return lerp(c * target / max(avg, 1e-3), target * l, 0.72);
}
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float4 nao : TEXCOORD1) : SV_Target0 {
    float3 n = normalize(nao.xyz);
    float2 xz = wp.xz;
    float fine = vnoise(xz / 2.3 + 9.1) * 0.6 + vnoise(xz / 0.7) * 0.4;
    float m1 = vnoise(xz / 53.0) * 0.40 + vnoise(xz / 19.0) * 0.27 + vnoise(xz / 7.1 + 4.4) * 0.18 + fine * 0.15, m2 = vnoise(xz / 96.0 + 7.3), m3 = vnoise(xz / 6.3 + 3.1);
    float mixv = saturate(0.35 + (m3 - 0.5) * 0.9);
    Layer sand = ground(xz, 1.0, 1.0 / 7.0, mixv), grit = ground(xz, 0.0, 1.0 / 6.0, mixv), red = ground(xz, 2.0, 1.0 / 5.0, mixv);
    sand.c = tint(sand.c, float3(0.375, 0.182, 0.098), 0.24);
    grit.c = tint(grit.c, float3(0.315, 0.143, 0.077), 0.20);
    red.c  = tint(red.c,  float3(0.245, 0.102, 0.058), 0.075);
    float slope = 1.0 - n.y;
    // Heavier gravel on slopes and in patches, fine dust on the flats
    float wRed = smoothstep(0.42, 0.74, m1 + slope * 1.6 + (grit.ao - 0.8) * 0.4);
    float wGrit = smoothstep(0.30, 0.72, m2 * 0.6 + m3 * 0.2 + fine * 0.2 + slope);
    Layer g = mixL(mixL(sand, grit, wGrit), red, wRed);
    float3 gn = normalize(float3(n.x + g.n.x * 0.9, n.y, n.z - g.n.y * 0.9));

    float cliff = smoothstep(0.17, 0.30, slope + (m3 - 0.5) * 0.09);
    if (cliff > 0.001) {
        // Rock face projected from the two sides, so its layers stay level
        float2 w = pow(abs(n.xz), 3.0); w /= max(w.x + w.y, 1e-4);
        Layer a = layer(float2(wp.z, -wp.y) / 11.0, 3.0), b = layer(float2(wp.x, -wp.y) / 11.0 + 0.41, 3.0);
        Layer c = mixL(b, a, w.x);
        c.c = tint(c.c, float3(0.285, 0.130, 0.074), 0.17);
        float3 cn = normalize(n + float3(b.n.x * w.y, (a.n.y * w.x + b.n.y * w.y), a.n.x * w.x) * 1.1);
        g.c = lerp(g.c, c.c, cliff); gn = normalize(lerp(gn, cn, cliff));
        g.rough = lerp(g.rough, c.rough, cliff); g.ao = lerp(g.ao, c.ao, cliff);
    }
    g.c *= 0.80 + 0.40 * vnoise(xz / 140.0 + 1.7);
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    float ao = nao.w * lerp(1.0, g.ao, 0.8);
    float3 col = shade(wp, gn, g.c, clamp(g.rough, 0.88, 1.0), 0.0, ao, s * lerp(0.6, 1.0, nao.w));
    col += g.c * lampLight(lamps, lampSmp, wp, gn) * ao;
    if (ambient.w > 0.0) { // storm: sheets of dust racing over the ground
        float2 w = float2(0.91, 0.41), q = float2(dot(xz, w), dot(xz, float2(-w.y, w.x)));
        float a = vnoise(float2(q.x * 0.022 - camPos.w * 0.42, q.y * 0.11)) * 0.6 + vnoise(float2(q.x * 0.05 - camPos.w * 1.15, q.y * 0.30 + 7.0)) * 0.4;
        col = lerp(col, (skyLow.rgb * 0.62 + sunColor.rgb * 0.02), ambient.w * smoothstep(0.42, 0.80, a) * 0.55);
    }
    return float4(fogOfWar(fog, fogSmp, applyHaze(col, wp), wp), 1);
}
