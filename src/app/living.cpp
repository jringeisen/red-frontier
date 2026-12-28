// A Mars that comes alive: plants, clouds, rain, lightning, lakes and rivers. Drawing only; the rules fill it in.
#include "app/renderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/packing.hpp>

namespace rf {
constexpr int kSide = Ground::kSide, kQuads = Ground::kQuads, kWet = int(Renderer::kWaterSide), kGrow = int(Renderer::kPlantSide);
static float hash3(int x, int y, uint32_t s) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffffff) / float(0x1000000);
}
static float soft(float x, float y, uint32_t s) { // value noise, 0..1
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    float fx = x - float(ix), fy = y - float(iy);
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return glm::mix(glm::mix(hash3(ix, iy, s), hash3(ix + 1, iy, s), fx), glm::mix(hash3(ix, iy + 1, s), hash3(ix + 1, iy + 1, s), fx), fy);
}

void Renderer::initLiving() {
    // Ripples: a tile of waves, stored as a slope. Made of whole waves, so it repeats without a seam.
    constexpr int n = 256;
    float wave[n];
    for (int i = 0; i < n; i++) wave[i] = std::cos(float(i) / n * glm::two_pi<float>());
    std::vector<glm::vec2> slope(size_t(n) * n, glm::vec2(0));
    for (int k = 0; k < 30; k++) {
        const float a = hash3(k, 1, 5) * glm::two_pi<float>(), len = 2 + 15 * hash3(k, 2, 5);
        const glm::ivec2 f(int(std::lround(std::cos(a) * len)), int(std::lround(std::sin(a) * len)));
        const int at = int(hash3(k, 3, 5) * n);
        const glm::vec2 d = glm::vec2(f) / std::pow(std::max(1.f, glm::length(glm::vec2(f))), 1.25f) * 0.24f;
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) slope[size_t(y * n + x)] += d * wave[(f.x * x + f.y * y + at) & (n - 1)];
    }
    std::vector<uint8_t> px(size_t(n) * n * 4, 255);
    for (size_t i = 0; i < slope.size(); i++) for (int c = 0; c < 2; c++) px[i * 4 + size_t(c)] = uint8_t(std::clamp(slope[i][c] * 0.5f + 0.5f, 0.f, 1.f) * 255 + 0.5f);
    ripple_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, n, n, {px.data()}, 4, true);
    const std::vector<uint8_t> none(size_t(kPlantSide) * kPlantSide * 2, 0), dry = allDry();
    deepMap_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R16_FLOAT, kQuads, kQuads, {dry.data()}, 2, false);
    coverMap_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, kPlantSide, kPlantSide, {none.data()}, 2, false);
}

// The two pictures the ground is coloured by keep what they were last given, so nothing left over may stay in them.
std::vector<uint8_t> Renderer::allDry() {
    std::vector<uint8_t> v(size_t(kQuads) * kQuads * 2);
    const uint16_t h = glm::packHalf1x16(-3);
    for (size_t i = 0; i < v.size(); i += 2) std::memcpy(&v[i], &h, 2);
    return v;
}
void Renderer::clearLiving() {
    climate = {}; climateNew_ = true;
    cells_.clear(); cellsNew_.clear(); keepOut_.clear(); stood_.clear(); grown_.clear(); plantsNew_.clear(); plantCount_ = 0;
    surface_.clear(); rivers_.clear(); sceneryCut_ = false; deep_.clear(); carve_.clear(); cut_.clear(); deepNew_ = allDry(); coverNew_.assign(size_t(kPlantSide) * kPlantSide * 2, 0);
    for (SDL_GPUBuffer* old : {water_.vb, water_.ib}) if (old) SDL_ReleaseGPUBuffer(gpu.dev, old);
    water_ = {};
    plantsStale_ = plantsAll_ = waterStale_ = false;
}

// ---- sky and weather ------------------------------------------------------------------
// At most one soft flash in every seven seconds, and never two closer than two and a half.
float Renderer::lightning(float time, float thunder, float* since) {
    constexpr float every = 7;
    const auto start = [&](int i) { return hash3(i, 1, 77) < thunder ? (float(i) + 0.64f * hash3(i, 2, 77)) * every : -1e6f; };
    const int i = int(std::floor(time / every));
    float at = start(i);
    if (at > time) at = -1e6f;
    if (at < 0) at = start(i - 1);
    const float t = time - at;
    if (since) *since = t;
    if (thunder <= 0 || t > 3) return 0;
    return (t < 0.12f ? t / 0.12f : std::exp((0.12f - t) * 4.2f)) * (0.55f + 0.45f * hash3(int(at), 3, 77));
}

void Renderer::updateClimate(float time, float zoom, Atmosphere& a) {
    const float dt = time - lastTime_;
    lastTime_ = time;
    const float soak = std::min(1.f, climate.rain * 1.6f);
    if (climateNew_ || dt < 0 || dt > 5) { now_ = climate; wet_ = soak; climateNew_ = false; }
    else {
        const float k = 1 - std::exp(-dt * 0.8f);
        const auto ease = [&](float& x, float to) { x += (to - x) * k; if (std::abs(x - to) < 0.002f) x = to; };
        ease(now_.air, climate.air); ease(now_.cloud, climate.cloud); ease(now_.rain, climate.rain); ease(now_.thunder, climate.thunder);
        wet_ += std::clamp(soak - wet_, -dt / 50, dt / 12); // soaks quickly, dries slowly
    }
    flash_ = lightning(time, now_.thunder);
    if (now_.air <= 0 && now_.cloud <= 0 && now_.rain <= 0 && flash_ <= 0) return;
    // `light` and `up` keep the time of day: how bright the horizon and the top of the sky are now
    const float light = std::max({a.low.x, a.low.y, a.low.z}) / 0.80f, up = std::max({a.high.x, a.high.y, a.high.z}) / 0.30f;
    const float k = now_.air * (1 - a.storm), c = now_.cloud * (1 - a.storm), sunset = 1 - glm::smoothstep(0.10f, 0.50f, a.sunDir.y);
    a.low = glm::mix(a.low, glm::mix(glm::vec3(0.58f, 0.73f, 0.92f), glm::vec3(0.88f, 0.68f, 0.56f), sunset * a.glow) * light, k * 0.92f);
    a.high = glm::mix(a.high, glm::vec3(0.10f, 0.23f, 0.54f) * up, k * 0.95f);
    a.ambient *= glm::mix(glm::vec3(1), glm::vec3(0.92f, 1.03f, 1.16f), k);
    a.sun *= glm::mix(glm::vec3(1), glm::vec3(1.06f, 1.14f, 1.15f), k);
    a.haze *= 1 - 0.30f * k;                                        // less dust in the air
    a.glow *= 1 - 0.55f * k;
    // Clouds: grey light from everywhere. Their shadows are made in the shaders.
    const glm::vec3 grey = glm::vec3(0.62f, 0.67f, 0.72f) * light;
    a.low = glm::mix(a.low, grey, c * c * 0.85f);
    a.high = glm::mix(a.high, grey * 0.55f, c * c * 0.9f);
    a.ambient *= glm::mix(glm::vec3(1), glm::vec3(2.05f, 2.00f, 1.88f), c * c);
    a.glow *= 1 - c * c; a.stars *= 1 - c;
    a.low *= 1 - 0.20f * now_.rain; a.high *= 1 - 0.28f * now_.rain; a.ambient *= 1 - 0.06f * now_.rain;
    a.haze += now_.rain * std::min(0.0022f, 0.22f / std::max(zoom, 60.f));
    const glm::vec3 bolt = glm::vec3(0.50f, 0.58f, 0.78f) * flash_;
    a.ambient += bolt * 1.1f; a.low += bolt * 0.55f; a.high += bolt * 0.40f;
}

// ---- water ----------------------------------------------------------------------------
void Renderer::setWater(std::vector<float> surface, std::vector<Stream> rivers) {
    if (surface.size() != size_t(kWet) * kWet) surface.clear();
    std::erase_if(rivers, [](const Stream& r) { return r.points.size() < 2; });
    if (surface.empty() && rivers.empty() && surface_.empty() && rivers_.empty()) return;
    surface_ = std::move(surface); rivers_ = std::move(rivers); waterStale_ = true;
}

void Renderer::updateWater(const Ground& g) {
    waterStale_ = false;
    plantsStale_ = plantsAll_ = !cells_.empty() || !cellsNew_.empty();
    const size_t n = size_t(kSide) * kSide;
    const auto at = [](int x, int z) { return size_t(z) * kSide + size_t(x); };
    // Rivers first: they cut a bed into the ground that is drawn. The rules know nothing of it.
    struct Bank { float side = -99, top = 0; glm::vec2 flow{0}; float steep = 0.55f; }; // side: metres inside the bank, below 0 outside
    std::vector<Bank> bank;
    std::vector<glm::ivec3> cut;
    std::vector<float> carve;
    if (!rivers_.empty()) {
        constexpr float reach = 7;
        bank.resize(n); carve.assign(n, 0);
        std::vector<glm::ivec2> row(size_t(kSide), {kSide, -1});
        for (const Stream& r : rivers_) for (size_t i = 0; i + 1 < r.points.size(); i++) {
            const glm::vec4 a = r.points[i], b = r.points[i + 1];
            const glm::vec2 p(a.x, a.z), d = glm::vec2(b.x, b.z) - p;
            const float len = glm::length(d), most = std::max(a.w, b.w) / 2 + reach;
            if (!(len > 0.01f) || !(most < 60)) continue;
            const glm::vec2 lo = glm::min(p, p + d) - most, hi = glm::max(p, p + d) + most;
            for (int z = std::max(0, int(lo.y)); z <= std::min(kQuads, int(hi.y)); z++) for (int x = std::max(0, int(lo.x)); x <= std::min(kQuads, int(hi.x)); x++) {
                const glm::vec2 q = glm::vec2(x, z) - p;
                const float t = std::clamp(glm::dot(q, d) / (len * len), 0.f, 1.f), half = glm::mix(a.w, b.w, t) / 2;
                const float side = half - glm::length(q - d * t) + (soft(float(x) / 5, float(z) / 5, 9) - 0.5f) * std::min(2.4f, half * 0.8f); // ragged banks
                Bank& k = bank[at(x, z)];
                if (side <= k.side || side < -reach) continue;
                k = {side, glm::mix(a.y, b.y, t), d / len * std::clamp(half / 2, 0.3f, 1.f), half < 1.6f ? 1.3f - half * 0.47f : 0.55f}; // a brook has a narrow bed and little foam
                row[size_t(z)] = {std::min(row[size_t(z)].x, x), std::max(row[size_t(z)].y, x)};
            }
        }
        for (int z = 0; z < kSide; z++) {
            if (row[size_t(z)].y < 0) continue;
            for (int x = row[size_t(z)].x; x <= row[size_t(z)].y; x++) {
                const Bank& k = bank[at(x, z)];
                if (k.side < -90) continue;
                const float h = g.verts[at(x, z)].pos.y, want = k.side > 0 ? k.top - std::min(1.1f, k.side * k.steep) : k.top + 0.04f - k.side * 0.42f;
                carve[at(x, z)] = std::clamp(h - want, 0.f, 6.f);
            }
            cut.push_back({z, std::max(0, row[size_t(z)].x - 1), std::min(kQuads, row[size_t(z)].y + 1)});
        }
    }
    if (!cut.empty() || !cut_.empty()) { // the rows changed now, and those changed before
        std::vector<GroundVertex> out;
        std::vector<glm::uvec3> where;                              // first vertex, count, place in the upload
        const auto rows = [&](const std::vector<glm::ivec3>& list, bool cutting) {
            for (const glm::ivec3& r : list) for (int side = 0; side < (cutting ? 3 : 1); side += 1) {
                const int z = r.x + (side == 1 ? -1 : side == 2 ? 1 : 0);
                if (z < 0 || z > kQuads) continue;
                if (side && std::any_of(list.begin(), list.end(), [&](const glm::ivec3& o) { return o.x == z; })) continue; // has its own row
                where.push_back({uint32_t(at(r.y, z)), uint32_t(r.z - r.y + 1), uint32_t(out.size())});
                for (int x = r.y; x <= r.z; x++) {
                    GroundVertex v = g.verts[at(x, z)];
                    if (!carve.empty()) {
                        const auto H = [&](int i, int j) { i = std::clamp(i, 0, kQuads); j = std::clamp(j, 0, kQuads); return g.verts[at(i, j)].pos.y - carve[at(i, j)]; };
                        v.pos.y -= carve[at(x, z)];
                        v.normal = glm::normalize(glm::vec3(H(x - 1, z) - H(x + 1, z), 2, H(x, z - 1) - H(x, z + 1)));
                        v.ao *= 1 - std::min(0.35f, carve[at(x, z)] * 0.12f);
                    }
                    out.push_back(v);
                }
            }
        };
        rows(cut_, true); rows(cut, true);
        const uint32_t bytes = uint32_t(out.size() * sizeof(GroundVertex));
        SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(gpu.dev, &ti);
        void* p = SDL_MapGPUTransferBuffer(gpu.dev, tb, false);
        if (!p) fatal("Map");
        std::memcpy(p, out.data(), bytes);
        SDL_UnmapGPUTransferBuffer(gpu.dev, tb);
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.dev);
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
        for (const glm::uvec3& r : where) {
            const SDL_GPUTransferBufferLocation src{tb, r.z * uint32_t(sizeof(GroundVertex))};
            const SDL_GPUBufferRegion dst{terrainVb_, r.x * uint32_t(sizeof(GroundVertex)), r.y * uint32_t(sizeof(GroundVertex))};
            SDL_UploadToGPUBuffer(cp, &src, &dst, false);
        }
        SDL_EndGPUCopyPass(cp);
        SDL_SubmitGPUCommandBuffer(cb);
        SDL_ReleaseGPUTransferBuffer(gpu.dev, tb);
        cut_ = std::move(cut); carve_ = std::move(carve);
        uploadPebbles(g);
    }

    // Lakes: the surface goes on a little under the shore, so that the ground itself draws the edge.
    std::vector<uint8_t> ring(size_t(kWet) * kWet, 9);              // 0 water, 1..3 cells away from it
    std::vector<float> top = surface_;
    if (top.empty()) top.assign(ring.size(), kDry);
    bool any = !bank.empty();
    for (size_t i = 0; i < top.size(); i++) if (top[i] > kDry / 2 && std::isfinite(top[i])) { ring[i] = 0; any = true; }
    for (uint8_t k = 1; k <= 3; k++) for (int z = 0; z < kWet; z++) for (int x = 0; x < kWet; x++) {
        const size_t i = size_t(z) * kWet + size_t(x);
        if (ring[i] != 9) continue;
        for (const glm::ivec2 d : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}}) {
            const int u = x + d.x, v = z + d.y;
            if (u < 0 || v < 0 || u >= kWet || v >= kWet || ring[size_t(v) * kWet + size_t(u)] != k - 1) continue;
            ring[i] = k; top[i] = top[size_t(v) * kWet + size_t(u)];
            break;
        }
    }
    for (SDL_GPUBuffer* old : {water_.vb, water_.ib}) if (old) SDL_ReleaseGPUBuffer(gpu.dev, old);
    water_ = {}; deep_.clear();
    if (!any) { deepNew_ = allDry(); return; }
    deep_.assign(n, -3);
    static constexpr float most[4] = {99, 0.12f, -0.15f, -0.45f};
    std::vector<uint8_t> isLake(n, 0);
    for (int z = 0; z < kSide; z++) for (int x = 0; x < kSide; x++) {
        const size_t i = at(x, z), c = size_t(std::min(z / 2, kWet - 1)) * kWet + size_t(std::min(x / 2, kWet - 1));
        const float h = g.verts[i].pos.y - (carve_.empty() ? 0 : carve_[i]);
        if (ring[c] < 4) { deep_[i] = std::min(top[c] - h, most[ring[c]]); isLake[i] = ring[c] < 2; }
        if (!bank.empty() && bank[i].side > -90) deep_[i] = std::max(deep_[i], std::min(bank[i].top - h, bank[i].side * bank[i].steep * 0.82f));
    }
    deepNew_.resize(size_t(kQuads) * kQuads * 2);
    for (int z = 0; z < kQuads; z++) for (int x = 0; x < kQuads; x++) { const uint16_t h = glm::packHalf1x16(std::min(deep_[at(x, z)], 60.f)); std::memcpy(&deepNew_[(size_t(z) * kQuads + size_t(x)) * 2], &h, 2); }

    struct WaterVertex { glm::vec3 pos; glm::vec2 flow; };
    std::vector<WaterVertex> v; std::vector<uint32_t> idx;
    std::vector<uint32_t> id(size_t(kWet + 1) * (kWet + 1), UINT32_MAX);
    const auto corner = [&](int x, int z) {
        uint32_t& k = id[size_t(z) * (kWet + 1) + size_t(x)];
        if (k != UINT32_MAX) return k;
        float sum = 0, count = 0; glm::vec2 flow(0);
        for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) {
            const int u = x + dx, w = z + dz;
            if (u < 0 || w < 0 || u >= kWet || w >= kWet) continue;
            const size_t c = size_t(w) * kWet + size_t(u);
            if (ring[c] < 2) { const float s = ring[c] ? 0.01f : 1.f; sum += top[c] * s; count += s; } // cells with water count
        }
        const size_t i = at(std::min(x * 2, kQuads), std::min(z * 2, kQuads));
        if (count > 0) sum /= count;
        if (!bank.empty() && bank[i].side > -90) { if (count <= 0) sum = bank[i].top; flow = bank[i].flow * std::clamp(bank[i].side * 0.4f + 0.5f, 0.f, 1.f) * (count > 0.9f ? 0.35f : 1.f); }
        k = uint32_t(v.size()); v.push_back({{float(x * 2), sum, float(z * 2)}, flow});
        return k;
    };
    for (int z = 0; z < kWet; z++) for (int x = 0; x < kWet; x++) {
        bool in = ring[size_t(z) * kWet + size_t(x)] < 2;
        if (!in && !bank.empty()) for (int k = 0; k < 4; k++) in = in || bank[at(x * 2 + (k & 1) * 2, z * 2 + (k >> 1) * 2)].side > 0;
        if (!in) continue;
        const uint32_t a = corner(x, z), b = corner(x + 1, z), c = corner(x, z + 1), d = corner(x + 1, z + 1);
        for (uint32_t k : {a, c, b, b, c, d}) idx.push_back(k);
    }
    // Beyond the edge of the map: the river flows on through a valley, until the far hills hide it
    constexpr int per = 4 * kQuads, last = 15;
    std::vector<GroundVertex> scenery;
    const auto border = [&](int i) { const glm::vec3 p = g.outerVerts[size_t(i)].pos; return at(int(p.x), int(p.z)); };
    if (!bank.empty()) for (int i = 0; i < per; i++) if (bank[border(i)].side > 0) {
        if (scenery.empty()) scenery = g.outerVerts;
        const Bank& k = bank[border(i)];
        const auto out = [&](int ring_, int j) -> glm::vec3 { return g.outerVerts[size_t(ring_) * per + size_t((j + per) % per)].pos; };
        for (int q = 0; q <= last + 3; q++) for (int j = i - 260; j <= i + 260; j++) { // slopes on either side; at the end the valley floor rises
            const glm::vec3 p = out(q, j);
            const float away = glm::length(p - out(q, i)), rise = glm::smoothstep(float(last - 3), float(last + 3), float(q)) * 60;
            const size_t b = border((j + per) % per);
            float want = k.top + rise + (j == i ? 0 : 0.05f + std::max(0.f, away - 2) * 0.24f);
            if (bank[b].side > -7) want = std::min(want, g.verts[b].pos.y - carve_[b] + rise);
            GroundVertex& v2 = scenery[size_t(q) * per + size_t((j + per) % per)];
            if (q || bank[b].side > -7) v2.pos.y = std::min(v2.pos.y, q ? want : g.verts[b].pos.y - carve_[b]);
        }
        if (bank[border((i + 1) % per)].side > 0) for (int q = 0; q < last; q++) {
            const uint32_t n0 = uint32_t(v.size());
            for (const glm::ivec2 e : {glm::ivec2(q, i), {q, i + 1}, {q + 1, i}, {q + 1, i + 1}}) v.push_back({{out(e.x, e.y).x, k.top, out(e.x, e.y).z}, k.flow});
            for (uint32_t t : {0u, 1u, 2u, 2u, 1u, 3u}) idx.push_back(n0 + t);
        }
    }
    if (!scenery.empty()) for (int q = 1; q <= last + 4; q++) for (int i = 0; i < per; i++) {
        const auto P = [&](int ring_, int j) { return scenery[size_t(ring_) * per + size_t((j + per) % per)].pos; };
        const glm::vec3 m = glm::cross(P(q, i + 3) - P(q, i - 3), P(q + 1, i) - P(q - 1, i));
        if (glm::length(m) > 0) scenery[size_t(q) * per + size_t(i)].normal = glm::normalize(m.y < 0 ? -m : m);
    }
    if (!scenery.empty() || sceneryCut_) {
        sceneryCut_ = !scenery.empty();
        const std::vector<GroundVertex>& use = sceneryCut_ ? scenery : g.outerVerts;
        SDL_ReleaseGPUBuffer(gpu.dev, outer_.vb);
        outer_.vb = gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, use.data(), use.size() * sizeof(GroundVertex));
    }
    if (idx.empty()) return;
    water_ = {gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, v.data(), v.size() * sizeof(WaterVertex)), gpu.buffer(SDL_GPU_BUFFERUSAGE_INDEX, idx.data(), idx.size() * 4), uint32_t(idx.size())};
}

// ---- plants ---------------------------------------------------------------------------
void Renderer::setPlants(std::vector<PlantCell> cells, std::vector<glm::vec4> keepOut) {
    if (cells.size() != size_t(kGrow) * kGrow || std::none_of(cells.begin(), cells.end(), [](const PlantCell& c) { return (c.kind && c.growth) || c.grass; })) cells.clear();
    if (cells.empty() && cells_.empty() && cellsNew_.empty()) return;
    keepOut_ = std::move(keepOut);
    cellsNew_ = std::move(cells); plantsStale_ = true;
}

void Renderer::updatePlants(const Ground& g) {
    plantsStale_ = false;
    std::vector<PlantCell> old = std::move(cells_);
    cells_ = cellsNew_;                                             // kept: water may ask for all of it again
    const bool all = plantsAll_ || old.size() != cells_.size();
    plantsAll_ = false;
    if (cells_.empty()) { grown_.clear(); plantCount_ = 0; coverNew_.assign(size_t(kPlantSide) * kPlantSide * 2, 0); return; }
    grown_.resize(size_t(kPatches) * kPatches);
    coverNew_.assign(cells_.size() * 2, 0);                         // moss and grass under all of it; shade under bushes and trees
    for (size_t i = 0; i < cells_.size(); i++) {
        const PlantCell c = cells_[i];
        if (c.grass) coverNew_[i * 2] = uint8_t(std::min(225.f, 30 + float(c.grass) * 0.76f));
        if (!c.kind || c.kind > 3) continue;
        coverNew_[i * 2] = std::max(coverNew_[i * 2], uint8_t(std::min(255.f, 40 + float(c.growth) * (c.kind == 1 ? 0.84f : 0.72f))));
        coverNew_[i * 2 + 1] = c.kind == 1 ? 0 : uint8_t(float(c.growth) * (c.kind == 3 ? 1.f : 0.5f));
    }
    constexpr int per = kPatch / 8;
    constexpr float metres = float(kQuads) / kGrow;
    // What stands in or near each patch: only where that changed do its plants have to be placed again
    std::vector<std::vector<glm::vec4>> stands(size_t(kPatches) * kPatches);
    for (const glm::vec4& k : keepOut_) {
        const auto patch = [](float v) { return std::clamp(int(std::floor(v / kPatch)), 0, kPatches - 1); };
        for (int z = patch(k.y - 4); z <= patch(k.w + 4); z++) for (int x = patch(k.x - 4); x <= patch(k.z + 4); x++) stands[size_t(z) * kPatches + size_t(x)].push_back(k);
    }
    stood_.resize(stands.size());
    std::vector<glm::vec4> close;
    const auto covered = [&](float x, float z, float r) {
        for (const glm::vec4& k : close) if (x > k.x - r && z > k.y - r && x < k.z + r && z < k.w + r) return true;
        return false;
    };
    for (int pz = 0; pz < kPatches; pz++) for (int px = 0; px < kPatches; px++) {
        const size_t p = size_t(pz) * kPatches + size_t(px);
        bool changed = all || stands[p] != stood_[p];
        close = stands[p];
        for (int z = pz * per; z < (pz + 1) * per && !changed; z++) for (int x = px * per; x < (px + 1) * per; x++) {
            const PlantCell a = cells_[size_t(z) * kGrow + size_t(x)], b = old[size_t(z) * kGrow + size_t(x)];
            changed = changed || a.kind != b.kind || a.growth / 8 != b.growth / 8 || a.grass / 64 != b.grass / 64;
        }
        if (!changed) continue;
        for (auto& v : grown_[p]) v.clear();
        for (int z = pz * per; z < (pz + 1) * per; z++) for (int x = px * per; x < (px + 1) * per; x++) {
            const PlantCell c = cells_[size_t(z) * kGrow + size_t(x)];
            float grow = float(c.growth / 8 * 8 + 7) / 255;
            const auto put = [&](int k, int sort, float full) { // k: which of the plants of this square; always the same place for it
                const uint32_t s = 100 + uint32_t(k) * 7;
                const glm::vec2 q((float(x) + (float(k & 1) + 0.08f + 0.84f * hash3(x, z, s)) / 2) * metres + (hash3(x, z, s + 1) - 0.5f) * 1.5f, (float(z) + (float((k >> 1) & 1) + 0.08f + 0.84f * hash3(x, z, s + 2)) / 2) * metres);
                if (q.x < 2 || q.y < 2 || q.x > kQuads - 2 || q.y > kQuads - 2 || g.normal(q.x, q.y).y < 0.88f) return;
                const size_t i = size_t(q.y + .5f) * kSide + size_t(q.x + .5f);
                if ((!deep_.empty() && deep_[i] > -0.18f) || covered(q.x, q.y, sort == kTuft ? 0.5f : sort < 3 ? 0.9f : 1.6f)) return;
                const float cut = carve_.empty() ? 0 : carve_[i], size = full * (0.72f + 0.56f * hash3(x, z, s + 3)) * (0.22f + 0.78f * grow);
                grown_[p][size_t(sort)].push_back({{q.x, g.height(q.x, q.y) - cut - 0.05f, q.y, size}, {hash3(x, z, s + 4) * glm::two_pi<float>(), hash3(x, z, s + 5), hash3(x, z, s + 6) * glm::two_pi<float>(), 0}});
            };
            const float stand = soft(float(x) / 6.5f, float(z) / 6.5f, 41), any = hash3(x, z, 42); // one sort leads in a stand, others mix in
            const auto pick = [&](int k) { const float w = glm::mix(stand, hash3(x, z, 50 + uint32_t(k)), 0.45f); return w < 0.42f ? 0 : w < 0.58f ? 1 : 2; };
            if (c.kind < 2 && c.grass) { // tufts stand closer as it thickens
                const float moss = grow;
                grow = float(c.grass / 64 + 1) / 4;
                for (int k = 0; k < 2 + c.grass / 64 * 2; k++) if (hash3(x, z, 80 + uint32_t(k)) < 0.85f) put(8 + k, kTuft, 1.f);
                grow = moss;
            }
            if (!c.kind || c.kind > 3 || !c.growth) continue;
            if (c.kind == 1) { if (grow > 0.35f && any < 0.7f) put(int(any * 5.7f), 2, 0.85f); }
            else if (c.kind == 2) { for (int k = 0; k < 4; k++) if (grow > 0.18f * float(k) && (k < 3 || any > 0.4f)) put(k, pick(k), 1.15f); }
            else {
                const int first = int(any * 3.99f);
                put(first, 3 + pick(0), 1.0f);
                if (grow > 0.25f) put(first ^ 3, 3 + pick(1), 0.92f);
                if (grow > 0.5f && stand > 0.42f) put(first ^ 1, 3 + pick(2), 0.8f);
                if (grow > 0.35f) put(first ^ 2, pick(3), 0.9f);
            }
        }
    }
    stood_ = std::move(stands);
    // One list for all: by sort, then by row, so neighbours can be drawn together
    plantsNew_.clear();
    for (int s = 0; s < kSorts; s++) {
        plantRange_[s].resize(grown_.size());
        for (size_t p = 0; p < grown_.size(); p++) {
            const auto& v = grown_[p][size_t(s)];
            plantRange_[s][p] = {uint32_t(plantsNew_.size()), uint32_t(v.size())};
            plantsNew_.insert(plantsNew_.end(), v.begin(), v.end());
        }
    }
    plantCount_ = uint32_t(plantsNew_.size());
}

void Renderer::drawPlants(SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* light) {
    int8_t lod[kPatches * kPatches], low[kPatches * kPatches], turf[kPatches * kPatches]; // of trees, of bushes and of grass; -1: not drawn
    for (int z = 0; z < kPatches; z++) for (int x = 0; x < kPatches; x++) {
        const auto& b = g.bounds[z * kPatch / Ground::kChunk * Ground::kChunks + x * kPatch / Ground::kChunk];
        const glm::vec2 m((float(x) + .5f) * kPatch, (float(z) + .5f) * kPatch);
        const float h = std::clamp(g.height(m.x, m.y), b.lo, b.hi);
        const glm::vec3 c(m.x, h + 2, m.y);
        const float r = kPatch * 0.7072f + 5, d = std::max(1.f, glm::length(c - cam.eye) - r);
        const size_t i = size_t(z * kPatches + x);
        int l = d < (low_ ? 8 : 24) ? 0 : d < (low_ ? 45 : 120) ? 1 : 2;
        if (light) {
            // Something behind the camera can still throw a shadow into the picture
            l = d > 650 || !cam.visible(c, r + 10) || light == nullptr ? -1 : std::min(2, l + (d < 60 ? 0 : 1));
            if (l == 0) l = 1;
            const glm::vec4 p = *light * glm::vec4(c, 1);
            const float k = glm::length(glm::vec3((*light)[0][0], (*light)[1][0], (*light)[2][0])) * r + 1;
            if (std::abs(p.x) > k || std::abs(p.y) > k) l = -1;
            low[i] = int8_t(d > 170 ? -1 : l);
        } else {
            if (d > 1500 || !cam.visible(c, r)) l = -1;
            low[i] = int8_t(d > 480 ? -1 : l);
        }
        lod[i] = int8_t(l);
        turf[i] = int8_t(light || d > 150 ? -1 : l < 0 ? -1 : d < 16 ? 0 : d < 60 ? 1 : 2); // too small to throw shadows; far away the colour of the ground does
    }
    for (int s = 0; s < kSorts; s++) for (int l = 0; l < 3; l++) {
        const int8_t* const use = s == kTuft ? turf : s < 3 ? low : lod;
        const Mesh& m = plant_[s][l];
        bool bound = false;
        for (size_t p = 0; p < grown_.size();) {
            if (use[p] != l || !plantRange_[s][p].count) { p++; continue; }
            Range r = plantRange_[s][p];
            for (p++; p < grown_.size() && (use[p] == l || !plantRange_[s][p].count); p++) r.count += plantRange_[s][p].count; // neighbours in one go
            if (!bound) {
                SDL_GPUBufferBinding b[2] = {{m.vb, 0}, {dPlants_.buf, 0}}, i{m.ib, 0};
                SDL_BindGPUVertexBuffers(rp, 0, b, 2);
                SDL_BindGPUIndexBuffer(rp, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
                bound = true;
            }
            drawIndexed(rp, m, r.count, r.first);
            if (!light) stats_.plants += r.count;
        }
    }
}
} // namespace rf
