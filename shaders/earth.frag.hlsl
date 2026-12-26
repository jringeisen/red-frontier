// Everything that is not Mars: the ground, sky and clouds of Earth from any height, and planets seen from space.
#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2D lamps : register(t1, space2); SamplerState lampSmp : register(s1, space2);
cbuffer Scene : register(b1, space3) {
    float4x4 invVP;
    float4 what;     // 1 launch pad, 2 city, 3 dry land, 4 space; height of the camera, km; angle of a pixel; smog
    float4 where_;   // metres to add to the drawn place; turn of the planets; lamps
    float4 ball[2];  // planets of radius 1: centre from the camera; 1 for Mars
};
static const float R = 6371.0, H = 8.0; // km: Earth, and how fast its air thins out
float rnd2(int2 p) { uint2 q = uint2(p); uint n = (q.x * 1597334673u) ^ (q.y * 3812015801u); n = (n ^ (n >> 15)) * 2246822519u; n ^= n >> 13; return float(n & 0xffffffu) / 16777216.0; }
float rnd3(int3 p) { return rnd2(int2(p.x + p.z * 7919, p.y - p.z * 5381)); }
float noise2(float2 p) {
    float2 i = floor(p), f = frac(p); int2 c = int2(i);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(rnd2(c), rnd2(c + int2(1, 0)), f.x), lerp(rnd2(c + int2(0, 1)), rnd2(c + int2(1, 1)), f.x), f.y);
}
float noise3(float3 p) {
    float3 i = floor(p), f = frac(p); int3 c = int3(i);
    f = f * f * (3.0 - 2.0 * f);
    float4 a = float4(rnd3(c), rnd3(c + int3(1, 0, 0)), rnd3(c + int3(0, 1, 0)), rnd3(c + int3(1, 1, 0)));
    float4 b = float4(rnd3(c + int3(0, 0, 1)), rnd3(c + int3(1, 0, 1)), rnd3(c + int3(0, 1, 1)), rnd3(c + int3(1, 1, 1)));
    a = lerp(a, b, f.z); a.xy = lerp(a.xy, a.zw, f.y); return lerp(a.x, a.y, f.x);
}
// w: size of a pixel in the same measure as p; what is smaller fades to its average
float fbm(float2 p, float w) {
    float s = 0.0, a = 0.5;
    [loop] for (int k = 0; k < 6; k++) { float see = saturate(1.6 - w * 2.4); s += a * (see > 0.0 ? lerp(0.5, noise2(p), see) : 0.5); p = float2(p.x * 1.62 - p.y * 1.26, p.x * 1.26 + p.y * 1.62) + 17.3; w *= 2.05; a *= 0.5; }
    return s;
}
float fbm3(float3 p, int n) { float s = 0.0, a = 0.5; [loop] for (int k = 0; k < n; k++) { s += a * noise3(p); p = p.zxy * 2.03 + 11.7; a *= 0.5; } return s; }

float3 stars(float3 d) {
    float3 a = abs(d); float m = max(a.x, max(a.y, a.z));
    float2 u = m == a.x ? d.yz / d.x : m == a.y ? d.xz / d.y : d.xy / d.z;
    int side = m == a.x ? (d.x > 0.0 ? 1 : 2) : m == a.y ? (d.y > 0.0 ? 3 : 4) : (d.z > 0.0 ? 5 : 6);
    float3 c = 0.0;
    [unroll] for (int k = 0; k < 2; k++) {
        float n = k ? 60.0 : 170.0; float2 g = u * n; int2 i = int2(floor(g));
        int2 q = i + side * 1013 + k * 77;
        float h = rnd2(q);
        float2 at = 0.12 + 0.76 * float2(rnd2(q + 191), rnd2(q + 557));
        float r = length(frac(g) - at) / n, size = max(what.z * 0.8, 0.00035);
        c += step(k ? 0.96 : 0.94, h) * smoothstep(size * 1.7, size * 0.4, r) * (k ? 1.6 : 0.35 + rnd2(q + 31)) * lerp(float3(0.75, 0.85, 1.2), float3(1.2, 0.95, 0.75), rnd2(q + 901));
    }
    float band = exp(-pow(dot(d, normalize(float3(0.4, 0.75, 0.5))) * 3.5, 2.0)); // the Milky Way
    return c + band * (0.4 + 0.6 * fbm3(d * 6.0, 4)) * float3(0.020, 0.021, 0.028);
}
float air(float mu) { return 1.0 / (max(mu, 0.0) + 0.030 * exp(-max(mu, 0.0) * 9.0)); } // how much more air there is along a slanted look

float3 dryLand(float2 m, float px) { // m: metres
    float a = fbm(m / 9000.0, px / 9000.0), b = fbm(m / 700.0 + 40.0, px / 700.0), c = fbm(m / 45.0, px / 45.0), e = fbm(m / 3.0, px / 3.0);
    float3 col = lerp(float3(0.25, 0.185, 0.115), float3(0.40, 0.31, 0.19), saturate(a * 1.7 - 0.35));
    col = lerp(col, float3(0.16, 0.125, 0.085), saturate(b * 2.4 - 1.05));
    col = lerp(col, float3(0.115, 0.13, 0.055), saturate((fbm(m / 5200.0 + 90.0, px / 5200.0) - 0.56) * 6.0) * 0.6); // what is left of the green
    return col * (0.72 + 0.34 * c + 0.22 * e);
}
float3 earthGround(float2 m, float t, float mu, float3 wp, float3 d, float3 sun, out float shine) {
    float px = t * what.z / max(-mu, 0.03) * 0.55;
    shine = 0.0;
    float3 c = dryLand(m, px);
    if (what.x > 2.5) { // the bed of a lake that is gone
        float2 g = m / 2.6 + 0.5 * float2(noise2(m / 3.0), noise2(m / 3.0 + 9.0)); int2 i = int2(floor(g)); float2 f = frac(g); float d1 = 9.0, d2 = 9.0;
        [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) { int2 o = int2(x, y); float2 q = float2(o) + float2(rnd2(i + o), rnd2(i + o + 333)) - f; float l = dot(q, q); if (l < d1) { d2 = d1; d1 = l; } else d2 = min(d2, l); }
        float crack = smoothstep(0.02 + px * 0.2, 0.10 + px * 0.4, sqrt(d2) - sqrt(d1)), bed = smoothstep(150.0, 70.0, abs(m.x + 30.0 * sin(m.y / 90.0)));
        c = lerp(c, float3(0.42, 0.35, 0.25) * (0.82 + 0.3 * rnd2(i)) * lerp(1.0, 0.30, (1.0 - crack) * saturate(1.4 - px * 0.9)), bed);
    } else if (what.x > 1.5) { // streets between the blocks of the city, on a grid of 40 m
        float2 g = abs(frac(m / 40.0) - 0.5) * 40.0; float road = smoothstep(14.0, 14.4 + px, max(g.x, g.y));
        c = lerp(float3(0.10, 0.098, 0.095), float3(0.045, 0.045, 0.05), road) * (0.8 + 0.4 * fbm(m / 4.0, px / 4.0));
        float2 lane = m / float2(3.2, 3.2); float2 in_ = abs(frac(lane) - 0.5); // lamps of cars, one behind the other
        float car = step(0.62, rnd2(int2(floor(lane)))) * road * smoothstep(0.30, 0.14, max(in_.x, in_.y)) * saturate(1.5 - px * 0.5);
        c += car * lerp(float3(2.4, 1.9, 1.2), float3(2.0, 0.18, 0.08), step(0.0, frac(m.x / 40.0) - 0.5)) * 0.8;
    } else { // the coast, and the launch pad
        float sea = smoothstep(-25.0 - px * 1.5, 25.0 + px * 1.5, m.x - 2600.0 - 5200.0 * (fbm(float2(m.y / 9000.0, 3.0), px / 9000.0) - 0.5) - 900.0 * (fbm(m / 1100.0, px / 1100.0) - 0.5));
        float3 water = lerp(float3(0.020, 0.050, 0.060), float3(0.035, 0.075, 0.070), fbm(m / 6000.0, px / 6000.0));
        c = lerp(c, water, sea); shine = sea;
        float r = length(m), way = min(abs(m.x) + step(m.y, 0.0) * 1e4, abs(m.y + 60.0) + step(0.0, m.x) * 1e4);
        float slab = smoothstep(56.0 + px, 55.0, r), track = smoothstep(4.6 + px, 4.3, way);
        float joint = smoothstep(0.16 + px, 0.05, min(abs(frac(m.x / 8.0) - 0.5), abs(frac(m.y / 8.0) - 0.5)) * 8.0) * saturate(1.0 - px * 2.0);
        float3 stone = float3(0.33, 0.315, 0.29) * (0.80 + 0.30 * fbm(m / 6.0, px / 6.0)) * (1.0 - 0.35 * joint) * lerp(0.40, 1.0, smoothstep(9.0, 30.0, r + 6.0 * noise2(m / 5.0)));
        c = lerp(c, stone, max(slab, track * 0.92));
    }
    return c;
}
float cloud(float2 km, float px, float much) { return smoothstep(0.60 - much, 0.80 - much * 0.6, fbm(km / 14.0 + 5.0, px / 14.0) * 0.75 + fbm(km / 90.0, px / 90.0) * 0.45); }

float3 fromEarth(float3 d, float t, out float dark) {
    float h = max(what.y, 0.001), mu = d.y, b = (R + h) * mu, c = h * (2.0 * R + h), disc = b * b - c;
    bool hit = mu < 0.0 && disc > 0.0;
    float3 sun = sunDir.xyz, tr = float3(0.050, 0.115, 0.270), tm = what.w * float3(0.75, 0.95, 1.25);  // blue air, brown smog: straight up
    float here = exp(-h / H), low = exp(-h / 1.6), sa = air(sun.y);
    float3 sunlit = sunColor.rgb;                                                       // already reddened by the caller
    // How much air lies along this look
    float dist = 0.0, ma, ms;
    if (hit) {
        dist = c / (-b + sqrt(disc));
        float g = -((R + h) * mu + dist) / R;                                           // steepness at the ground
        ma = H * max(air(g) - here * air(-mu), 0.0); ms = 1.6 * max(air(g) - low * air(-mu), 0.0);
        ma = min(ma, dist); ms = min(ms, dist);
    } else if (mu >= 0.0) { ma = H * here * air(mu); ms = 1.6 * low * air(mu); }
    else { float a = max((R + h) * sqrt(max(1.0 - mu * mu, 0.0)) - R, 0.0); ma = H * max(2.0 * exp(-a / H) * air(0.0) - here * air(-mu), 0.0); ms = 1.6 * max(2.0 * exp(-a / 1.6) * air(0.0) - low * air(-mu), 0.0); }
    float3 tau = tr * ma / H + tm * ms / 1.6, clear = exp(-tau);
    float s = dot(d, sun), up = saturate(sun.y * 6.0 + 0.35);
    float3 blue = tr / max(tr + tm * 0.35, 1e-4);
    float3 scatter = sunlit * 0.105 * lerp(float3(0.80, 0.74, 0.66), float3(0.42, 0.72, 1.25), blue * saturate(ma / H * 0.2 + 0.75) * exp(-ma / H * 0.02)) * (0.75 + 0.35 * s * s) * up;
    float mie = pow(saturate(s), 8.0) * 0.22 + pow(saturate(s), 90.0) * 0.8;
    float3 sky = (scatter + sunlit * mie * 0.35) * (1.0 - clear);
    dark = saturate(dot(clear, 0.333)) * (hit ? 0.0 : 1.0);
    float3 col = 0.0;
    float2 km0 = (camPos.xz + where_.xy) / 1000.0;
    if (hit) {
        float2 m = camPos.xz + where_.xy + d.xz * dist * 1000.0; float3 wp = camPos.xyz + d * dist * 1000.0; float shine;
        float3 g = earthGround(m, dist * 1000.0, mu, wp, d, sun, shine);
        float sh = dist < 1.5 && h < 1.5 ? shadowAt(shadowMap, shadowSmp, wp, float3(0, 1, 0)) : 1.0;
        float shade = h > 1.0 ? 1.0 - 0.55 * cloud(m / 1000.0 + sun.xz * 3.0, dist * what.z * 3.0, 0.10) : 1.0;
        col = g * (sunlit * saturate(sun.y) / PI * sh * shade + float3(0.34, 0.42, 0.52) * ambient.rgb);
        float3 hv = normalize(sun - d); col += shine * (sunlit * pow(saturate(hv.y), 220.0) * 1.6 + float3(0.10, 0.14, 0.18) * ambient.rgb * pow(1.0 - saturate(-mu), 4.0));
        if (h < 1.5) col += g * lampLight(lamps, lampSmp, wp, float3(0, 1, 0));
        col = col * clear;
    } else {
        if (sunDir.y > -0.05) col += float3(1.0, 0.92, 0.80) * 26.0 * smoothstep(0.99990, 0.99995, s) * clear * step(0.001, sunColor.r);
    }
    col += sky;
    // One layer of clouds, seen from below or from above
    const float hc = 4.5; float cc = (h - hc) * (2.0 * R + h + hc), cd = b * b - cc;
    if (cd > 0.0 && what.x < 1.5) {
        float tc = h > hc ? (mu < 0.0 ? cc / (-b + sqrt(cd)) : -1.0) : -cc / (b + sqrt(cd));
        if (tc > 0.0 && (h > hc || !hit) && tc < 1800.0) {
            float2 k = km0 + d.xz * tc; float a = cloud(k, tc * what.z / max(abs(mu), 0.05) * 0.5, 0.10);
            float self = cloud(k + sun.xz * 1.4, tc * what.z * 3.0, 0.10);
            float3 white = sunlit * lerp(0.27, 0.15, self) * (h > hc ? 1.0 : 0.62) + float3(0.34, 0.42, 0.52) * ambient.rgb * 0.8;
            float far = exp(-tc * lerp(0.022, 0.0016, saturate((h - hc) / 30.0)));
            col = lerp(col, lerp(sky * 1.05, white, far), a * saturate(0.25 + far) * (h > hc ? 0.92 : 0.7) * saturate(abs(h - hc) * 1.5));
        }
    }
    return col;
}
float3 turn(float3 p, float a) { float s, c; sincos(a, s, c); return float3(p.x * c - p.z * s, p.y, p.x * s + p.z * c); }
float3 planet(int k, float3 d, float3 behind) {
    float3 C = ball[k].xyz; bool mars = ball[k].w > 0.5;
    float along = dot(C, d); if (along <= 0.0) return behind;
    float miss2 = dot(C, C) - along * along, miss = sqrt(max(miss2, 0.0)), px = what.z * along;
    float3 sun = sunDir.xyz, near = normalize(d * along - C);
    float thick = mars ? 0.010 : 0.022, lit = smoothstep(-0.25, 0.35, dot(near, sun));
    float3 tint = mars ? float3(1.0, 0.62, 0.38) * 0.25 : float3(0.30, 0.62, 1.30) * 0.9;
    float3 c = behind + tint * lit * sunColor.rgb * 0.16 * exp(-max(miss - 1.0, 0.0) / thick) * step(1.0, miss);
    float cover = saturate((1.0 - miss) / max(px, 1e-5) + 0.5);
    if (cover <= 0.0) return c;
    float3 n = d * (along - sqrt(max(1.0 - miss2, 0.0))) - C; n = normalize(n);
    float3 p = turn(n, where_.z * (mars ? 0.6 : 1.0)); float day = saturate(dot(n, sun)), edge = pow(1.0 - saturate(dot(n, -d)), 3.0);
    int fine = px > 0.05 ? 3 : 6;
    float3 g;
    if (mars) {
        float a = fbm3(p * 2.1 + 3.0, fine), b = fbm3(p * 5.0 + 20.0, fine), e = fbm3(p * float3(14.0, 22.0, 14.0), fine);
        g = lerp(float3(0.46, 0.205, 0.095), float3(0.62, 0.34, 0.18), saturate(b * 2.2 - 0.6));
        g = lerp(g, float3(0.175, 0.090, 0.060), smoothstep(0.47, 0.60, a) * 0.85) * (0.75 + 0.5 * e);
        float gash = smoothstep(0.035, 0.0, abs(p.y + 0.13 + 0.05 * sin(p.x * 5.0) + (b - 0.5) * 0.10)) * smoothstep(0.75, 0.35, length(p - float3(0.25, -0.12, 0.95)));
        g *= 1.0 - 0.60 * gash;                                                         // the great canyon
        g = lerp(g, float3(0.85, 0.84, 0.82), smoothstep(0.90, 0.93, abs(p.y) + (b - 0.5) * 0.10));
        g = g * (day * sunColor.rgb / PI) + edge * day * float3(0.55, 0.32, 0.2) * 0.8;
    } else {
        float a = fbm3(p * 1.55 + 7.0, fine), b = fbm3(p * 7.0, fine), land = smoothstep(0.485, 0.497, a);
        float3 soil = lerp(float3(0.30, 0.215, 0.125), float3(0.42, 0.33, 0.20), saturate(b * 2.0 - 0.5)); // brown nearly everywhere
        soil = lerp(soil, float3(0.10, 0.125, 0.045), saturate((fbm3(p * 4.0 + 30.0, fine) - 0.55) * 8.0) * 0.55);
        g = lerp(float3(0.014, 0.042, 0.075), soil, land);
        g = lerp(g, float3(0.75, 0.77, 0.80), smoothstep(0.955, 0.975, abs(p.y) + (b - 0.5) * 0.08));
        float3 hv = normalize(sun - d); float spec = (1.0 - land) * pow(saturate(dot(n, hv)), 60.0) * 0.35;
        float cl = smoothstep(0.52, 0.72, fbm3(float3(p.x, p.y * 2.2, p.z) * 3.2 + 50.0 + 0.7 * fbm3(p * 5.0, 3), fine));
        g = lerp(g, float3(0.72, 0.70, 0.66), cl * 0.85);
        float night = smoothstep(0.10, -0.10, dot(n, sun));
        float town = land * saturate((fbm3(p * 9.0 + 70.0, fine) - 0.43) * 7.0), spark = pow(noise3(p * 230.0), 3.0) * 2.6 + pow(noise3(p * 95.0), 3.0) * 1.3; // cities without end
        g = g * (smoothstep(-0.06, 0.9, dot(n, sun)) * sunColor.rgb / PI) + spec * sunColor.rgb * day + edge * lit * float3(0.30, 0.55, 1.05) * 0.9 + night * town * spark * (1.0 - 0.7 * cl) * float3(1.9, 1.05, 0.42);
    }
    return lerp(c, g, cover);
}
float4 main(float4 sp : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float4 f = mul(invVP, float4(uv * float2(2, -2) + float2(-1, 1), 0.5, 1));
    float3 d = normalize(f.xyz / f.w - camPos.xyz), c;
    if (what.x > 3.5) {
        c = stars(d);
        float s = dot(d, sunDir.xyz); c += sunColor.rgb * (smoothstep(0.99985, 0.9999, s) * 12.0 + pow(saturate(s), 900.0) * 0.9 + pow(saturate(s), 60.0) * 0.03);
        c = planet(0, d, c); c = planet(1, d, c);
    } else {
        float dark; c = fromEarth(d, 0.0, dark);
        float deep = saturate((what.y - 18.0) / 45.0) ; if (deep > 0.0) c += stars(d) * dark * dark * deep;
    }
    return float4(c, 1);
}
