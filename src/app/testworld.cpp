// A made-up living Mars for --shot and --bench (--green), to look at the plants, the weather and the water without playing for hours.
#include "app/testworld.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace rf {
void greenWorld(Renderer& r, const Terrain& t, const Ground& g, int green, float rain, std::vector<glm::vec4> keepOut) {
    const float k = float(green) / 1000;
    r.climate = {k, std::min(1.f, 0.55f * k + 0.45f * rain), rain, rain > 0.7f ? 1.f : 0.f};
    r.snapClimate();
    if (green <= 0) return;
    // Fill the land with water from the edges inwards: whatever stays above the ground is a hollow. `from` leads downhill to the edge.
    constexpr int n = kCells;
    const auto at = [](int x, int z) { return size_t(z) * n + size_t(x); };
    std::vector<float> low(size_t(n) * n), fill(size_t(n) * n, 1e9f);
    std::vector<i32> from(size_t(n) * n, -1);
    for (int z = 0; z < n; z++) for (int x = 0; x < n; x++) low[at(x, z)] = float(t.heightAt(Terrain::cellCentre(Terrain::cellIndex(x, z)))) / kMetre;
    using Item = std::pair<float, i32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    const auto enter = [&](int x, int z, float level, i32 parent) { const size_t i = at(x, z); if (fill[i] < 1e8f) return; fill[i] = std::max(low[i], level); from[i] = parent; open.push({fill[i], i32(i)}); };
    for (int i = 0; i < n; i++) for (const glm::ivec2 e : {glm::ivec2(i, 0), {i, n - 1}, {0, i}, {n - 1, i}}) enter(e.x, e.y, -1e8f, -1);
    while (!open.empty()) {
        const auto [level, i] = open.top(); open.pop();
        const int x = i % n, z = i / n;
        for (const glm::ivec2 d : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) if (Terrain::inside(x + d.x, z + d.y)) enter(x + d.x, z + d.y, level, i);
    }
    // Lakes: hollows more than a metre deep, never where people live
    const glm::vec2 home = toMetres(t.start());
    std::vector<float> water(size_t(n) * n, Renderer::kDry);
    std::vector<uint8_t> seen(size_t(n) * n, 0);
    for (size_t s = 0; s < low.size(); s++) {
        if (seen[s] || fill[s] - low[s] < 0.3f) continue;
        std::vector<size_t> pool{s}; seen[s] = 1; float deepest = 0; bool away = true;
        for (size_t q = 0; q < pool.size(); q++) {
            const int x = int(pool[q] % n), z = int(pool[q] / n);
            deepest = std::max(deepest, fill[pool[q]] - low[pool[q]]);
            const glm::vec2 m(float(x) * 2 + 1, float(z) * 2 + 1);
            away = away && glm::length(m - home) > 42;
            for (const glm::vec4& c : keepOut) away = away && !(m.x > c.x - 4 && m.y > c.y - 4 && m.x < c.z + 4 && m.y < c.w + 4);
            for (const glm::ivec2 d : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) if (Terrain::inside(x + d.x, z + d.y)) { const size_t i = at(x + d.x, z + d.y); if (!seen[i] && fill[i] - low[i] > 0.05f) { seen[i] = 1; pool.push_back(i); } }
        }
        if (!away || deepest < 1.2f) continue;
        for (size_t i : pool) if (const float top = fill[i] - 0.15f - (1 - k) * deepest * 0.8f; top > low[i]) water[i] = top;
    }
    // One river: downhill from a high place, by the way that comes closest to 75 m from home
    std::vector<i32> best; float score = 1e9f;
    for (int a = 0; a < 64; a++) {
        const float turn = float(a) * 0.0982f; const glm::vec2 q = home + glm::vec2(std::cos(turn), std::sin(turn)) * (170 + 40 * float(a % 3));
        if (q.x < 20 || q.y < 20 || q.x > 1000 || q.y > 1000) continue;
        std::vector<i32> way; float close = 1e9f;
        for (i32 i = i32(at(int(q.x) / 2, int(q.y) / 2)); i >= 0; i = from[size_t(i)]) { way.push_back(i); close = std::min(close, glm::length(glm::vec2(float(i % n), float(i / n)) * 2.f + 1.f - home)); }
        if (const float s = std::abs(close - 75) - std::min(400.f, float(way.size())) * 0.1f; close > 45 && s < score) { score = s; best = way; }
    }
    Stream river;
    if (best.size() > 40) {
        std::vector<glm::vec4> p;
        for (size_t i = 0; i < best.size(); i += 6) { const float wide = 3.5f + 5.5f * std::min(1.f, float(i) / 220); p.push_back({float(best[i] % n) * 2 + 1, fill[size_t(best[i])] - 0.25f, float(best[i] / n) * 2 + 1, wide * (0.4f + 0.6f * k)}); }
        for (int round = 0; round < 3; round++) for (size_t i = 1; i + 1 < p.size(); i++) { const glm::vec4 m = (p[i - 1] + p[i] * 2.f + p[i + 1]) / 4.f; p[i] = {m.x, p[i].y, m.z, p[i].w}; }
        for (size_t i = 0; i < p.size(); i++) p[i].y = std::min({p[i].y, g.height(p[i].x, p[i].z) - 0.15f, i ? p[i - 1].y : 1e9f});
        river.points = p;
    }
    // Patches of moss, bushes and trees, more of them near water and as it gets greener
    std::vector<PlantCell> cells(size_t(Renderer::kPlantSide) * Renderer::kPlantSide);
    for (int z = 0; z < int(Renderer::kPlantSide); z++) for (int x = 0; x < int(Renderer::kPlantSide); x++) {
        float damp = 0;
        for (int dz = -6; dz < 10; dz += 3) for (int dx = -6; dx < 10; dx += 3) if (Terrain::inside(x * 4 + dx, z * 4 + dz) && water[at(x * 4 + dx, z * 4 + dz)] > -1e3f) damp = 0.16f;
        for (const glm::vec4& p : river.points) if (glm::length(glm::vec2(p.x, p.z) - glm::vec2(x, z) * 8.f - 4.f) < 26) damp = 0.16f;
        const float land = float(noise2(x, z, 13, 11)) / 46000 * 0.36f + float(noise2(x, z, 5, 12)) / 46000 * 0.16f + damp, rich = land + (k - 0.62f) * 0.95f; // about -1..1
        const uint8_t kind = rich > 0.36f ? 3 : rich > 0.17f ? 2 : rich > -0.06f ? 1 : 0;
        const float since = rich - (kind == 3 ? 0.36f : kind == 2 ? 0.17f : -0.06f);
        cells[size_t(z) * Renderer::kPlantSide + size_t(x)] = {kind, uint8_t(std::clamp(95 + since * 850, 0.f, 255.f)), uint8_t(std::clamp((rich + 0.30f) * 700, 0.f, 255.f))};
    }
    r.setWater(std::move(water), river.points.empty() ? std::vector<Stream>{} : std::vector<Stream>{river});
    r.setPlants(std::move(cells), std::move(keepOut));
}
} // namespace rf
