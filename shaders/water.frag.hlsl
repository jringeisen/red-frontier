#define FRAG
#include "common.hlsli"
Texture2D shadowMap : register(t0, space2); SamplerComparisonState shadowSmp : register(s0, space2);
Texture2D ripple : register(t1, space2); SamplerState rippleSmp : register(s1, space2);
Texture2D deep : register(t2, space2); SamplerState deepSmp : register(s2, space2);
Texture2D lamps : register(t3, space2); SamplerState lampSmp : register(s3, space2);
Texture2D fog : register(t4, space2); SamplerState fogSmp : register(s4, space2);
float2 onMap(float2 xz) { float2 q = xz - 512.0; return 512.0 + q * (512.0 / max(512.0, max(abs(q.x), abs(q.y)))); } // beyond the edge the depth of water is that at the edge
float2 waves(float2 uv) { return ripple.Sample(rippleSmp, uv).rg * 2.0 - 1.0; }
// Lakes and rivers. The sky they mirror is calculated; the scene is not drawn a second time.
float4 main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float2 flow : TEXCOORD1) : SV_Target0 {
    float d = deep.Sample(deepSmp, (onMap(wp.xz) + 0.5) / 1024.0).r;
    if (d <= 0.0) discard;
    float3 v = camPos.xyz - wp; float dist = length(v); v /= dist;
    float t = camPos.w, speed = saturate(length(flow));
    float2 push = flow * 1.5 + life2.xy * 0.07;
    // Two pictures of the waves take turns drifting, so bends in a river never stretch them
    float a = frac(t * 0.22), b = frac(a + 0.5);
    float2 w = lerp(waves(wp.xz / 7.0 - push * a * 0.65), waves(wp.xz / 7.0 + 0.37 - push * b * 0.65), abs(a * 2.0 - 1.0));
    w += waves(float2(wp.x * 0.8 - wp.z * 0.6, wp.x * 0.6 + wp.z * 0.8) / 23.0 + life2.xy * t * 0.004) * 0.7;
    if (dist < 80.0) w += waves(wp.xz / 2.3 - push * t * 0.10) * 0.55 * saturate(1.6 - dist / 50.0); // fine ripples, close by
    w *= 0.11 + 0.10 * speed + 0.05 * life.y;
    if (life.y > 0.0 && dist < 90.0) w += (dropRings(wp.xz, 0.9).xy + dropRings(wp.xz * 1.1 + 4.1, 0.6).xy) * 0.55 * saturate(1.5 - dist / 60.0);
    float3 n = normalize(float3(w.x, 1.0, w.y));
    float s = shadowAt(shadowMap, shadowSmp, wp, float3(0, 1, 0));
    float fresnel = 0.02 + 0.98 * pow(1.0 - saturate(dot(n, v)), 5.0);
    float3 r = reflect(-v, n); r.y = abs(r.y);
    float3 mirror = skyGlow(r, 0.0);
    if (life.x > 0.0) mirror = lerp(mirror, skyLow.rgb * 0.86 + sunColor.rgb * 0.06, cloudAt(wp.xz + r.xz / (r.y + 0.08) * 230.0, 0.0) * 0.75);
    float glint = pow(saturate(dot(r, sunDir.xyz)), 700.0) * 1.3 * s * saturate(d * 4.0) * (1.0 - life.x * life.x);
    // Shallow water shows the ground; deeper it turns from teal to dark blue
    float3 tone = lerp(float3(0.060, 0.115, 0.095), float3(0.014, 0.046, 0.062), 1.0 - exp(-d * 0.55));
    float3 light = float3(0.50, 0.50, 0.50) * ambient.rgb + sunColor.rgb * saturate(sunDir.y) * 0.30 * s;
    float murk = 1.0 - exp(-d * (1.25 + 3.0 * step(0.05, speed) * saturate(1.0 - speed))); // brooks are too shallow to show otherwise
    float3 c = tone * (light + lampLight(lamps, lampSmp, wp, float3(0, 1, 0)) * 0.8) * murk * (1.0 - fresnel) + mirror * fresnel + sunColor.rgb * glint;
    float cover = murk + fresnel - murk * fresnel;
    // Foam: a broken line along the shore, more of it where a river runs
    float edge = smoothstep(0.05 + 0.12 * saturate(speed * 1.5 - 0.2), 0.03 * speed, d + w.x * 0.6 + 0.03 * sin(t * 0.9 + wp.x * 0.7 + wp.z * 0.5));
    float foam = edge * (0.10 + 0.24 * speed * speed);
    c += float3(0.52, 0.52, 0.50) * light * foam; cover = saturate(cover + foam);
    c = applyHaze(c / max(cover, 0.02), wp);
    return float4(fogOfWar(fog, fogSmp, c, wp), cover * smoothstep(0.0, 0.10, d));
}
