#include "client/ground.h"
#include <algorithm>
#include <cmath>
#include <glm/gtx/quaternion.hpp>

namespace rf {
static float hash1(int x, int y, uint32_t s) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffffff) / float(0xffffff);
}
static float vnoise(float x, float y, uint32_t s) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    float fx = x - float(ix), fy = y - float(iy);
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return glm::mix(glm::mix(hash1(ix, iy, s), hash1(ix + 1, iy, s), fx), glm::mix(hash1(ix, iy + 1, s), hash1(ix + 1, iy + 1, s), fx), fy) * 2 - 1;
}
static float cubic(float a, float b, float c, float d, float t) { // B-spline: rounds off the 2 m facets
    const float t2 = t * t, t3 = t2 * t;
    return (a * (1 - 3 * t + 3 * t2 - t3) + b * (4 - 6 * t2 + 3 * t3) + c * (1 + 3 * t + 3 * t2 - 3 * t3) + d * t3) / 6;
}

void Ground::build(const Terrain& t, u64 seed) {
    made = seed * 2 + 1;
    const auto s = static_cast<uint32_t>(seed * 2654435761u);
    const size_t n = size_t(kSide) * kSide;
    h_.resize(n);
    const auto sim = [&](int x, int z) { return float(t.vertex(std::clamp(x, 0, kCells), std::clamp(z, 0, kCells))) / kMetre; };
    for (int z = 0; z < kSide; z++) for (int x = 0; x < kSide; x++) {
        const int cx = x / 2, cz = z / 2;
        float r[4];
        for (int j = 0; j < 4; j++) r[j] = cubic(sim(cx - 1, cz + j - 1), sim(cx, cz + j - 1), sim(cx + 1, cz + j - 1), sim(cx + 2, cz + j - 1), (x & 1) * 0.5f);
        float h = cubic(r[0], r[1], r[2], r[3], (z & 1) * 0.5f);
        h += 0.10f * vnoise(float(x) / 5.f, float(z) / 5.f, s) + 0.05f * vnoise(float(x) / 2.1f, float(z) / 2.1f, s + 1);
        h_[size_t(z) * kSide + size_t(x)] = h;
    }
    Rng rng{seed ^ 0xC4A7E45ull};
    for (int i = 0; i < 1500; i++) { // shallow little craters, too small to matter for driving
        const float r = 1.6f + 3.8f * std::pow(float(rng.range(0, 1000)) / 1000.f, 3.f), depth = r * 0.13f;
        const float px = float(rng.range(10, kQuads - 10)), pz = float(rng.range(10, kQuads - 10));
        for (int z = int(pz - r * 2); z <= int(pz + r * 2); z++) for (int x = int(px - r * 2); x <= int(px + r * 2); x++) {
            if (x < 0 || z < 0 || x > kQuads || z > kQuads) continue;
            const float d = std::hypot(float(x) - px, float(z) - pz) / r;
            h_[size_t(z) * kSide + size_t(x)] += d < 1 ? depth * (1.3f * d * d - 1) : d < 2 ? depth * 0.3f * (2 - d) * (2 - d) : 0;
        }
    }
    // Hollows get less sky light: compare each point with the average height around it.
    const auto blur = [&](int radius) {
        std::vector<float> tmp(n), out(n);
        for (int z = 0; z < kSide; z++) {
            const auto H = [&](int x) { return double(at(std::clamp(x, 0, kQuads), z)); };
            double sum = 0;
            for (int x = -radius; x <= radius; x++) sum += H(x);
            for (int x = 0; x < kSide; x++) { tmp[size_t(z) * kSide + size_t(x)] = float(sum / (2 * radius + 1)); sum += H(x + radius + 1) - H(x - radius); }
        }
        for (int x = 0; x < kSide; x++) {
            const auto T = [&](int z) { return double(tmp[size_t(std::clamp(z, 0, kQuads)) * kSide + size_t(x)]); };
            double sum = 0;
            for (int z = -radius; z <= radius; z++) sum += T(z);
            for (int z = 0; z < kSide; z++) { out[size_t(z) * kSide + size_t(x)] = float(sum / (2 * radius + 1)); sum += T(z + radius + 1) - T(z - radius); }
        }
        return out;
    };
    const auto small = blur(3), large = blur(13);
    verts.resize(n);
    lowest = 1e9f; highest = -1e9f;
    for (int z = 0; z < kSide; z++) for (int x = 0; x < kSide; x++) {
        const size_t i = size_t(z) * kSide + size_t(x);
        GroundVertex& v = verts[i];
        v.pos = {float(x), h_[i], float(z)};
        v.normal = normal(float(x), float(z));
        v.ao = std::clamp(1.f - 0.30f * std::max(0.f, small[i] - h_[i]) - 0.055f * std::max(0.f, large[i] - h_[i]), 0.35f, 1.f);
        lowest = std::min(lowest, h_[i]); highest = std::max(highest, h_[i]);
    }
    for (int cz = 0; cz < kChunks; cz++) for (int cx = 0; cx < kChunks; cx++) {
        Bounds b{1e9f, -1e9f};
        for (int z = 0; z <= kChunk; z++) for (int x = 0; x <= kChunk; x++) { const float h = at(cx * kChunk + x, cz * kChunk + z); b.lo = std::min(b.lo, h); b.hi = std::max(b.hi, h); }
        bounds[cz * kChunks + cx] = b;
    }

    // Scenery beyond the edge: rings that start exactly on the border and rise into far hills.
    outerVerts.clear(); outerIndices.clear();
    const int per = 4 * kQuads, rings = 26;
    const auto border = [&](int i) { i %= per; const int e = i / kQuads, k = i % kQuads;
        return e == 0 ? glm::ivec2(k, 0) : e == 1 ? glm::ivec2(kQuads, k) : e == 2 ? glm::ivec2(kQuads - k, kQuads) : glm::ivec2(0, kQuads - k); };
    const float c = kQuads / 2.f;
    for (int r = 0; r <= rings; r++) for (int i = 0; i < per; i++) {
        const glm::ivec2 b = border(i);
        const float u = float(r) / rings, grow = 1 + 5.5f * u * u * (0.4f + 0.6f * u);
        const glm::vec2 p = glm::vec2(c) + (glm::vec2(b) - c) * grow;
        const float out = glm::length(p - glm::vec2(b));
        const float hills = 26 * vnoise(p.x / 420, p.y / 420, s + 5) + 9 * vnoise(p.x / 130, p.y / 130, s + 6) + 2.5f * vnoise(p.x / 45, p.y / 45, s + 7);
        const float far = 95 * glm::smoothstep(500.f, 2200.f, out) * (0.35f + 0.65f * std::abs(vnoise(p.x / 700, p.y / 700, s + 8)));
        const float w = glm::smoothstep(0.f, 160.f, out);
        GroundVertex v{{p.x, glm::mix(at(b.x, b.y), hills + far, w), p.y}, {0, 1, 0}, 1};
        if (r == 0) { v.normal = normal(float(b.x), float(b.y)); }
        outerVerts.push_back(v);
    }
    for (int r = 0; r < rings; r++) for (int i = 0; i < per; i++) {
        const auto a = uint32_t(r * per + i), b = uint32_t(r * per + (i + 1) % per), d = a + uint32_t(per), e = b + uint32_t(per);
        for (uint32_t k : {a, b, d, b, e, d}) outerIndices.push_back(k);
    }
    for (int r = 1; r <= rings; r++) for (int i = 0; i < per; i++) {
        const auto P = [&](int rr, int ii) { return outerVerts[size_t(std::min(rr, rings)) * size_t(per) + size_t((ii + per) % per)].pos; };
        const glm::vec3 a = P(r, i + 6) - P(r, i - 6), b = P(r + 1, i) - P(r - 1, i);
        glm::vec3 nn = glm::normalize(glm::cross(a, b));
        outerVerts[size_t(r) * size_t(per) + size_t(i)].normal = nn.y < 0 ? -nn : nn;
    }

    // Rocks
    const auto rot = [&](float x, float z) {
        const glm::vec3 up = glm::normalize(glm::mix(glm::vec3(0, 1, 0), normal(x, z), 0.7f));
        const glm::quat q = glm::rotation(glm::vec3(0, 1, 0), up) * glm::angleAxis(float(rng.range(0, 6283)) / 1000.f, glm::vec3(0, 1, 0));
        return glm::vec4(q.x, q.y, q.z, q.w);
    };
    const auto tint = [&] { const float v = 0.75f + float(rng.range(0, 500)) / 1000.f; return glm::vec4(v, v, v, 0); };
    boulders.clear();
    for (const Boulder& b : t.boulders()) {
        const glm::vec2 p = toMetres(b.pos);
        const float r = float(b.radius) / kMetre;
        boulders.push_back({{p.x, height(p.x, p.y) + r * 0.18f, p.y}, r * 1.1f, rot(p.x, p.y), tint(), b.variant % 5});
        for (int k = 0; k < 7; k++) { // broken pieces round each boulder
            const float a = float(rng.range(0, 6283)) / 1000.f, d = r * float(rng.range(100, 260)) / 100.f, q = r * float(rng.range(6, 20)) / 100.f;
            const float x = p.x + std::cos(a) * d, z = p.y + std::sin(a) * d;
            if (x > 1 && z > 1 && x < kQuads - 1 && z < kQuads - 1)
                pebbles[int(z) / kChunk * kChunks + int(x) / kChunk].push_back({{x, height(x, z) + q * 0.2f, z}, std::min(q, 0.5f), rot(x, z), tint(), rng.range(0, 4)});
        }
    }
    for (int i = 0; i < 34000; i++) {
        const float x = float(rng.range(2000, (kQuads - 2) * 1000)) / 1000.f, z = float(rng.range(2000, (kQuads - 2) * 1000)) / 1000.f;
        const float density = 0.45f + 0.75f * vnoise(x / 60, z / 60, s + 21) + 0.35f * vnoise(x / 13, z / 13, s + 22);
        if (float(rng.range(0, 1000)) / 1000.f > density) continue;
        const float u = float(rng.range(0, 1000)) / 1000.f, r = 0.07f + 0.33f * u * u * u * u;
        pebbles[int(z) / kChunk * kChunks + int(x) / kChunk].push_back({{x, height(x, z) + r * 0.15f, z}, r, rot(x, z), tint(), rng.range(0, 4)});
    }
}

float Ground::height(float x, float z) const {
    x = std::clamp(x, 0.f, kQuads - 0.001f); z = std::clamp(z, 0.f, kQuads - 0.001f);
    const int ix = int(x), iz = int(z);
    const float fx = x - float(ix), fz = z - float(iz);
    return glm::mix(glm::mix(at(ix, iz), at(ix + 1, iz), fx), glm::mix(at(ix, iz + 1), at(ix + 1, iz + 1), fx), fz);
}
glm::vec3 Ground::normal(float x, float z) const {
    const float hx = height(x + 1, z) - height(x - 1, z), hz = height(x, z + 1) - height(x, z - 1);
    return glm::normalize(glm::vec3(-hx, 2.f, -hz));
}
bool Ground::raycast(glm::vec3 o, glm::vec3 d, glm::vec3& hit) const {
    const auto above = [&](float t) { const glm::vec3 p = o + d * t; return p.y - height(p.x, p.z); };
    float t = 0, step = 1;
    if (o.y > highest && d.y < 0) t = (highest - o.y) / d.y;
    for (float prev = t; t < 6000; prev = t, t += step) {
        const float a = above(t);
        if (a <= 0) {
            float lo = prev, hi = t;
            for (int i = 0; i < 24; i++) { const float m = (lo + hi) / 2; (above(m) > 0 ? lo : hi) = m; }
            hit = o + d * hi;
            return true;
        }
        if (d.y >= 0 && (o + d * t).y > highest) return false;
        step = std::clamp(a * 0.4f, 0.25f, 40.f);
    }
    return false;
}

std::vector<uint32_t> Ground::chunkIndices(int s) {
    std::vector<uint32_t> out;
    const auto id = [](int x, int z) { return uint32_t(z * kSide + x); };
    for (int z = 0; z < kChunk; z += s) for (int x = 0; x < kChunk; x += s) {
        const bool edge = x == 0 || z == 0 || x + s == kChunk || z + s == kChunk;
        if (s == 1 || !edge) {
            for (uint32_t k : {id(x, z), id(x, z + s), id(x + s, z), id(x + s, z), id(x, z + s), id(x + s, z + s)}) out.push_back(k);
            continue;
        }
        std::vector<uint32_t> loop; // outline, with every fine vertex on the chunk border
        for (int k = 0; k < s; k += (x == 0 ? 1 : s)) loop.push_back(id(x, z + k));
        for (int k = 0; k < s; k += (z + s == kChunk ? 1 : s)) loop.push_back(id(x + k, z + s));
        for (int k = 0; k < s; k += (x + s == kChunk ? 1 : s)) loop.push_back(id(x + s, z + s - k));
        for (int k = 0; k < s; k += (z == 0 ? 1 : s)) loop.push_back(id(x + s - k, z));
        const uint32_t mid = id(x + s / 2, z + s / 2);
        for (size_t k = 0; k < loop.size(); k++) for (uint32_t v : {mid, loop[k], loop[(k + 1) % loop.size()]}) out.push_back(v);
    }
    return out;
}
} // namespace rf
