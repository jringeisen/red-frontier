#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2DArray albedoT : register(t1, space2); SamplerState albedoS : register(s1, space2);
Texture2DArray detailT : register(t2, space2); SamplerState detailS : register(s2, space2); // normal.xy, roughness, ao
Texture2D lamps : register(t3, space2); SamplerState lampSmp : register(s3, space2);
Texture2D fog : register(t4, space2); SamplerState fogSmp : register(s4, space2);
Texture2D town : register(t5, space2); SamplerState townSmp : register(s5, space2); // what people did to the ground: trodden, paved, green, burnt
#ifdef LIVING
Texture2D contact : register(t8, space2); SamplerState contactSmp : register(s8, space2);
Texture2D deep : register(t6, space2); SamplerState deepSmp : register(s6, space2);   // metres of water over the ground, below 0 on the shore
float2 onMap(float2 xz) { float2 q = xz - 512.0; return 512.0 + q * (512.0 / max(512.0, max(abs(q.x), abs(q.y)))); } // beyond the edge the depth of water is that at the edge
Texture2D cover : register(t7, space2); SamplerState coverSmp : register(s7, space2); // green, shade under plants
#else
Texture2D contact : register(t6, space2); SamplerState contactSmp : register(s6, space2);
#endif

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
    g.c *= (0.80 + 0.40 * vnoise(xz / 140.0 + 1.7)) * soil.rgb;
    float bare = 1.0 - cliff;
    float4 made = town.Sample(townSmp, (xz + 0.5) / 1024.0);
    if (dot(made, 1.0) > 0.002) {
        float rough = (fine - 0.5) * 0.7;
        float trod = smoothstep(0.30, 0.70, made.r + rough * step(0.01, made.r)) * (1.0 - cliff);
        g.c = lerp(g.c, g.c * float3(0.50, 0.47, 0.48) + 0.008, trod * 0.85);
        float pave = smoothstep(0.42, 0.58, made.g + rough * 0.35 * step(0.01, made.g)) * (1.0 - cliff);
        if (pave > 0.0) { // slabs of baked soil, dust in the joints
            float2 q = xz / 2.0; q.x += 0.5 * fmod(floor(q.y), 2.0);
            float2 c = abs(frac(q) - 0.5), w = fwidth(q) + 0.012;
            float joint = max(smoothstep(0.485 - w.x, 0.485, c.x), smoothstep(0.485 - w.y, 0.485, c.y)) * saturate(1.3 - max(w.x, w.y) * 6.0);
            float3 slab = float3(0.315, 0.262, 0.228) * (0.82 + 0.36 * vnoise(floor(q) * 7.3 + 0.5)) * (0.86 + 0.28 * fine);
            float dust = saturate(joint * 0.8 + smoothstep(0.55, 0.85, m3) * 0.45);
            if (place.z > 0.0) { // a city: asphalt where people drive, pale pavement beside it with a kerb between
                float road = smoothstep(0.44, 0.56, made.r), kerb = smoothstep(0.30, 0.44, made.r) * (1.0 - road);
                float2 t = abs(frac(xz / 1.1) - 0.5), tw = fwidth(xz / 1.1) + 0.02;
                float gap = max(smoothstep(0.48 - tw.x, 0.48, t.x), smoothstep(0.48 - tw.y, 0.48, t.y)) * saturate(1.2 - max(tw.x, tw.y) * 5.0);
                float3 walk = float3(0.30, 0.285, 0.265) * (0.88 + 0.24 * fine) * (1.0 - 0.28 * gap) * (1.0 + 0.25 * kerb), tar = float3(0.058, 0.060, 0.066) * (0.80 + 0.30 * fine + 0.30 * m3);
                slab = lerp(slab, lerp(walk, tar, road), place.z); dust *= 1.0 - 0.92 * place.z;
            }
            g.c = lerp(g.c, lerp(slab, g.c * 0.8, dust), pave * 0.92);
            gn = normalize(lerp(gn, n, pave * 0.75));
        }
        bare *= (1.0 - pave * 0.85) * (1.0 - trod * 0.8);
        float moss = smoothstep(0.40, 0.62, made.b + (vnoise(xz / 1.3) * 0.55 + vnoise(xz / 0.33) * 0.45 - 0.5) * 1.1 * step(0.01, made.b)) * (1.0 - cliff) * (1.0 - pave * 0.75);
        g.c = lerp(g.c, lerp(float3(0.085, 0.135, 0.028), float3(0.175, 0.200, 0.055), fine), moss * 0.85);
        g.c *= 1.0 - 0.86 * smoothstep(0.10, 0.90, made.a + rough * 0.5 * step(0.01, made.a));
    }
    float smoothest = 0.88;
#ifdef LIVING
    float2 grown = cover.Sample(coverSmp, 1.0 - abs(frac(xz / 2048.0) * 2.0 - 1.0)).rg; // beyond the edge the land is a mirror of what lies inside
    float under = deep.Sample(deepSmp, (onMap(xz) + 0.5) / 1024.0).r;
    float far = distance(wp, camPos.xyz);
    float g1 = 0.0;
    if (grown.r > 0.004) {
        float ragged = (fine * 0.55 + m3 * 0.45 - 0.5) * 1.15;
        g1 = smoothstep(0.26, 0.62, grown.r + ragged * saturate(grown.r * 5.0)) * bare * smoothstep(0.02, -0.20, under);
        float3 grass = lerp(float3(0.060, 0.088, 0.024), float3(0.150, 0.172, 0.050), saturate(fine * 1.5 - 0.25));
        grass = lerp(grass, float3(0.215, 0.185, 0.078), smoothstep(0.52, 0.80, m2 * 0.7 + m3 * 0.3) * 0.65);         // dry patches
        grass = lerp(grass, float3(0.062, 0.060, 0.026), saturate(grown.g * 0.75 + (0.5 - fine) * 0.3) * grown.g);     // needles and moss in the shade
        g.c = lerp(g.c * lerp(1.0, float3(0.66, 0.70, 0.62), saturate(grown.r * 1.4) * bare), grass * (0.62 + 0.42 * g.ao), g1 * 0.92); // soil darkens before it greens
    }
    float shore = smoothstep(-0.50, -0.04, under + (fine - 0.5) * 0.34);
    float wet = max(shore, life.z * (0.82 + 0.18 * m3));
    g.c = lerp(g.c, g.c * float3(0.42, 0.50, 0.58), wet * 0.92);
    g.c = lerp(g.c, g.c * float3(0.62, 0.80, 0.78), saturate(under * 2.0));  // silt on the bed
    float shine = wet * (1.0 - 0.75 * g1) * step(under, 0.0);
    g.rough = lerp(g.rough, 0.55, shine); smoothest = lerp(0.88, 0.48, shine);
    if (life.z > 0.02 && under < 0.0) { // puddles in the hollows
        float flat = smoothstep(0.965, 0.990, n.y) * (1.0 - 0.5 * saturate(grown.r * 2.0));
        float lie = m3 * 0.68 + (1.0 - nao.w) * 1.4 + (0.5 - fine) * 0.34 + 0.05;
        float pool = smoothstep(0.66, 0.75, lie + life.z * 0.10) * flat * smoothstep(0.35, 0.9, life.z);
        float near = saturate(1.6 - far / 55.0) * life.y;
        float3 drop = near > 0.0 ? dropRings(xz, 0.42) : 0.0;
        g.c = lerp(g.c, g.c * 0.55, pool); g.rough = lerp(g.rough, 0.09, pool); smoothest = lerp(smoothest, 0.09, pool); g.ao = lerp(g.ao, 1.0, pool);
        gn = normalize(lerp(gn, n * 0.2 + float3(drop.x * near * 0.5, 0.8, drop.y * near * 0.5), pool));
        g.c += drop.z * near * 0.05 * (1.0 - pool);                          // drops bursting on the soil
    }
#endif
    float s = shadowAt(shadowMap, shadowSmp, wp, n);
    float ao = nao.w * lerp(1.0, g.ao, 0.8);
    float close = contactAt(contact, contactSmp, sp);
    float3 col = shade(wp, gn, g.c, clamp(g.rough, smoothest, 1.0), 0.0, ao * close, s * lerp(0.6, 1.0, nao.w) * lerp(0.72, 1.0, close));
    col += g.c * lampLight(lamps, lampSmp, wp, gn) * ao;
    if (ambient.w > 0.0) { // storm: sheets of dust racing over the ground
        float2 w = float2(0.91, 0.41), q = float2(dot(xz, w), dot(xz, float2(-w.y, w.x)));
        float a = vnoise(float2(q.x * 0.022 - camPos.w * 0.42, q.y * 0.11)) * 0.6 + vnoise(float2(q.x * 0.05 - camPos.w * 1.15, q.y * 0.30 + 7.0)) * 0.4;
        col = lerp(col, (skyLow.rgb * 0.62 + sunColor.rgb * 0.02), ambient.w * smoothstep(0.42, 0.80, a) * 0.55);
    }
    return float4(fogOfWar(fog, fogSmp, applyHaze(col, wp), wp), 1);
}
