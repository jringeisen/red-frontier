// A made-up living Mars for --shot and --bench (--green), to look at the plants, the weather and the water without playing for hours.
#include "app/testworld.h"
#include <algorithm>
#include <cmath>

namespace rf {
void greenWorld(Renderer& r, const Terrain& t, const WaterPlan& given, int green, float rain, std::vector<glm::vec4> keepOut) {
    const float k = float(green) / 1000;
    r.climate = {k, std::min(1.f, 0.55f * k + 0.45f * rain), rain, rain > 0.7f ? 1.f : 0.f};
    r.snapClimate();
    if (green <= 0) return;
    // Water where the game itself would have it
    const WaterPlan plan = given.lakes().empty() && given.rivers().empty() ? WaterPlan::make(t, {{t.start(), 45 * kMetre}}, {}) : given;
    const WaterState wet = plan.at(green);
    std::vector<float> water = lakesOf(plan, wet, Renderer::kDry);
    std::vector<Stream> rivers = streamsOf(plan, wet, findBrooks(t, plan), keepOut);
    constexpr int n = kCells;
    const auto at = [](int x, int z) { return size_t(z) * n + size_t(x); };
    std::vector<uint8_t> beside(size_t(Renderer::kPlantSide) * Renderer::kPlantSide, 0);
    for (const Stream& s : rivers) for (const glm::vec4& p : s.points) for (int z = -3; z <= 3; z++) for (int x = -3; x <= 3; x++) {
        const int i = int(p.x / 8) + x, j = int(p.z / 8) + z;
        if (i >= 0 && j >= 0 && i < int(Renderer::kPlantSide) && j < int(Renderer::kPlantSide) && glm::length(glm::vec2(i, j) * 8.f + 4.f - glm::vec2(p.x, p.z)) < 26) beside[size_t(j) * Renderer::kPlantSide + size_t(i)] = 1;
    }
    // Patches of moss, bushes and trees, more of them near water and as it gets greener
    std::vector<PlantCell> cells(size_t(Renderer::kPlantSide) * Renderer::kPlantSide);
    for (int z = 0; z < int(Renderer::kPlantSide); z++) for (int x = 0; x < int(Renderer::kPlantSide); x++) {
        float damp = 0;
        for (int dz = -6; dz < 10; dz += 3) for (int dx = -6; dx < 10; dx += 3) if (Terrain::inside(x * 4 + dx, z * 4 + dz) && water[at(x * 4 + dx, z * 4 + dz)] > -1e3f) damp = 0.16f;
        if (beside[size_t(z) * Renderer::kPlantSide + size_t(x)]) damp = 0.16f;
        const float land = float(noise2(x, z, 13, 11)) / 46000 * 0.36f + float(noise2(x, z, 5, 12)) / 46000 * 0.16f + damp, rich = land + (k - 0.62f) * 0.95f; // about -1..1
        const uint8_t kind = rich > 0.36f ? 3 : rich > 0.17f ? 2 : rich > -0.06f ? 1 : 0;
        const float since = rich - (kind == 3 ? 0.36f : kind == 2 ? 0.17f : -0.06f);
        cells[size_t(z) * Renderer::kPlantSide + size_t(x)] = {kind, uint8_t(std::clamp(95 + since * 850, 0.f, 255.f)), uint8_t(std::clamp((rich + 0.30f) * 700, 0.f, 255.f))};
    }
    r.setWater(std::move(water), std::move(rivers));
    r.setPlants(std::move(cells), std::move(keepOut));
}
} // namespace rf
