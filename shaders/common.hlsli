// Shared by all world shaders. Define FRAG before including from a fragment shader.
#ifdef FRAG
cbuffer Frame : register(b0, space3)
#else
cbuffer Frame : register(b0, space1)
#endif
{
    float4x4 viewProj;
    float4x4 lightVP;
    float4 camPos;    // w: time
    float4 sunDir;    // towards the sun. w: shadow texel in uv
    float4 sunColor;  // w: shadow texel in metres
    float4 misc;      // x: haze per metre, y,z: 1/size, w: exposure
    float4 skyLow;    // sky at the horizon. w: strength of the glow round the sun
    float4 skyHigh;   // sky overhead. w: stars
    float4 ambient;   // light from all around, 1 in daylight. w: storm
    float4 place;     // x: 0 on Mars, 1 on Earth or in space: no red dust, white smoke. z: 0 to 1, paved ways are city streets. w: above 0 for the pictures of the menus
    float4 lightArea; // map of lamp light: centre x,z, 1/half size, strength (0 by day)
    float4 life;      // clouds, rain, wet ground, lightning; all 0 on the red Mars
    float4 life2;     // xy: wind, z: air
    float4 soil;      // the colour of the ground in this region, 1 on usual Mars
};

static const float PI = 3.14159265;

// Mars by day: butterscotch sky, and a cool blue glow around the low sun.
// glow: 1 for the sky itself, less for a reflection in something rough
float3 skyGlow(float3 d, float glow) {
    float up = saturate(d.y);
    float3 c = lerp(skyLow.rgb, skyHigh.rgb, pow(up, 0.55)) * 0.95;
    float s = saturate(dot(d, sunDir.xyz));
    c = lerp(c, float3(0.55, 0.68, 0.86) * 1.35, pow(s, 7.0) * 0.55 * skyLow.w);
    c += float3(0.60, 0.80, 1.05) * (pow(s, 60.0) * 0.9 + pow(s, 900.0) * 10.0) * glow * skyLow.w;
    return c;
}
float3 skyColor(float3 d) { return skyGlow(d, 1.0); }
float3 applyHaze(float3 c, float3 wp) {
    float3 v = wp - camPos.xyz;
    float dist = length(v);
    float3 d = v / max(dist, 1e-3);
    // Dust thins out with height
    float hm = max((wp.y + camPos.y) * 0.5, 0.0);
    float a = 1.0 - exp(-max(dist - 20.0, 0.0) * misc.x * exp(-hm / 220.0));
    float3 h = skyColor(normalize(float3(d.x, abs(d.y) * 0.15 + 0.02, d.z)));
    return lerp(c, h * 0.86, a);
}
#ifdef FRAG
float hash21(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
float vnoise(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(hash21(i), hash21(i + float2(1, 0)), f.x), lerp(hash21(i + float2(0, 1)), hash21(i + float2(1, 1)), f.x), f.y);
}
// Clouds drift 260 m up. p: a place in their layer, in metres. 0 clear, 1 thick
float cloudAt(float2 p, float torn) { // torn: finer edges, for the sky itself
    float2 q = (p - life2.xy * camPos.w) / 150.0;
    float n = vnoise(q) * 0.62 + vnoise(q * 2.6 + 5.2) * 0.38, edge = lerp(0.76, 0.02, life.x * life.x);
    if (torn > 0.0) n += (vnoise(q * 6.1 + 1.7) - 0.5) * torn;
    return smoothstep(edge, edge + 0.24, n) * saturate(life.x * 5.0);
}
float cloudShade(float3 wp) { return life.x > 0.0 ? 1.0 - (0.70 + 0.20 * life.x * life.x) * cloudAt(wp.xz + sunDir.xz / max(sunDir.y, 0.25) * 260.0, 0.0) : 1.0; }
float shadowMapAt(Texture2D shadowMap, SamplerComparisonState shadowSmp, float3 wp, float3 n) {
    float3 p = wp + n * sunColor.w * 2.0 + sunDir.xyz * sunColor.w * 1.2;
    float4 s = mul(lightVP, float4(p, 1));
    float2 uv = s.xy * float2(0.5, -0.5) + 0.5;
    if (any(uv < 0.002) || any(uv > 0.998) || s.z > 1.0) return 1.0;
    float r = 0.0;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)
        r += shadowMap.SampleCmpLevelZero(shadowSmp, uv + float2(x, y) * sunDir.w * 1.25, s.z);
    float2 e = saturate((0.5 - abs(uv - 0.5)) * 14.0);
    return lerp(1.0, r / 9.0, e.x * e.y);
}
float shadowAt(Texture2D shadowMap, SamplerComparisonState shadowSmp, float3 wp, float3 n) { return shadowMapAt(shadowMap, shadowSmp, wp, n) * cloudShade(wp); }
float3 shade(float3 wp, float3 n, float3 albedo, float rough, float metal, float ao, float shadow) {
    float3 v = normalize(camPos.xyz - wp), l = sunDir.xyz, h = normalize(v + l);
    float nl = saturate(dot(n, l)), nv = saturate(dot(n, v)) + 1e-3, nh = saturate(dot(n, h)), vh = saturate(dot(v, h));
    float3 f0 = lerp(0.04, albedo, metal);
    float a = max(rough * rough, 0.02), a2 = a * a;
    float D = a2 / (PI * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
    float k = (rough + 1.0) * (rough + 1.0) / 8.0;
    float G = 1.0 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k) * 4.0);
    float3 F = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    float3 direct = (albedo * (1.0 - metal) / PI + min(D * G, 30.0) * F) * nl * sunColor.rgb * shadow;
    // Sky above, light bounced off red ground below
    float3 sky = float3(0.50, 0.40, 0.35) * ambient.rgb, ground = lerp(float3(0.30, 0.135, 0.07), float3(0.13, 0.12, 0.11), place.x) * ambient.rgb;
    sky = lerp(sky, float3(0.34, 0.42, 0.52) * ambient.rgb, place.x);
    float3 amb = lerp(ground, sky, n.y * 0.5 + 0.5) + float3(0.10, 0.13, 0.17) * ambient.rgb * saturate(dot(n, l) * 0.5 + 0.5);
    float3 r = reflect(-v, n);
    float3 env = r.y > 0.0 ? skyGlow(r, saturate(1.0 - rough * 1.6)) : ground;
    env = lerp(env, amb, rough * rough);
    float3 Fa = f0 + (max(1.0 - rough, f0) - f0) * pow(1.0 - nv, 5.0);
    return direct + (albedo * (1.0 - metal) * amb + env * Fa) * ao;
}
// Soft shade where things meet, worked out beforehand (contact.frag)
float contactAt(Texture2D t, SamplerState s, float4 sp) { return t.SampleLevel(s, sp.xy * misc.yz, 0).r; }
// Lamps at night: light that falls on the ground here, from a map drawn from above
float3 lampLight(Texture2D lamps, SamplerState smp, float3 wp, float3 n) {
    if (lightArea.w <= 0.0) return 0.0;
    float2 q = (wp.xz - lightArea.xy) * lightArea.z, e = saturate((1.0 - abs(q)) * 8.0);
    float3 l = lamps.SampleLevel(smp, q * 0.5 + 0.5, 0).rgb * 0.55;
    l /= 1.0 + 0.45 * max(l.r, max(l.g, l.b)); // many lamps together do not burn out
    return l * lightArea.w * e.x * e.y * (0.45 + 0.55 * saturate(n.y));
}
// Fog of war, for matches. t: r is what is seen now, g is what has ever been seen; all 1 without a match
float3 fogOfWar(Texture2D t, SamplerState s, float3 c, float3 wp) {
    float2 f = t.SampleLevel(s, wp.xz / 1024.0, 0).rg;
    if (f.x >= 0.999) return c;
    f = f * f * (3.0 - 2.0 * f);
    float l = dot(c, float3(0.3, 0.55, 0.15));
    float3 known = lerp(l * float3(0.92, 0.96, 1.10), c, 0.35) * 0.34;     // remembered: grey and dim
    return lerp(lerp(float3(0.011, 0.009, 0.010) + l * 0.012, known, f.y), c, f.x);
}
// Rings where drops hit water: xy tilts the surface, z is brightness
float3 dropRings(float2 xz, float size) {
    float2 q = xz / size, i = floor(q), f = frac(q) - 0.5;
    float h = hash21(i + 0.37), t = camPos.w * 1.15 + h * 7.0, age = frac(t);
    f -= (float2(hash21(i + floor(t) * 1.7), hash21(i + 9.1 + floor(t) * 2.3)) - 0.5) * 0.44;
    float r = length(f), k = (r - age * 0.26) * 26.0, ring = exp(-k * k) * (1.0 - age) * step(h, life.y);
    return float3(f / max(r, 0.01) * ring, ring);
}
#endif
