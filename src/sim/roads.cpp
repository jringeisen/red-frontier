// Roads: squares that the player lays in a city. They change nothing but the look of the ground.
#include "sim/sim.h"

namespace rf {
constexpr i32 kSide = Sim::kFog, kCellsIn = Sim::kFogCell / kCellSize;

Placing Sim::canRoad(u8 player, bool lay, Vec2i at) const {
    if (!data_.climate.on() || player >= colonies_.size()) return Placing::Locked;
    if (at.x < 0 || at.y < 0 || at.x >= kWorldSize || at.y >= kWorldSize) return Placing::Outside;
    const i32 i = squareOf(at);
    if (!lay) return roadAt(i) == player + 1 ? Placing::Ok : Placing::NoRoad;
    if (!breathable()) return Placing::ThinAir;
    const Block f{i % kSide * kCellsIn, i / kSide * kCellsIn, kCellsIn};
    const Vec2i p{i % kSide * kFogCell + kFogCell / 2, i / kSide * kFogCell + kFogCell / 2};
    if (!explored(player, p)) return Placing::Unseen;
    if (roadAt(i)) return Placing::HasRoad;
    bool near = false;
    for (const Building& b : buildings_) {
        if (const Block o = footprint(b.type, b.pos); o.x < f.x + f.size && o.x + o.size > f.x && o.y < f.y + f.size && o.y + o.size > f.y) return Placing::Occupied;
        near = near || (b.owner == player && b.done && b.linked && dist(b.pos, p) <= data_.climate.reach);
    }
    if (!near) return Placing::TooFarOut;
    if (const Plant& had = plantAt(i); had.kind && had.owner != player) return Placing::Planted;
    if (onRiverBed(f)) return Placing::RiverBed;
    for (const Deposit& d : deposits_) if (d.amount > 0 && dist(d.pos, p) < 9 * kMetre) return Placing::OnDeposit;
    for (i32 y = f.y; y < f.y + f.size; y++) for (i32 x = f.x; x < f.x + f.size; x++) {
        const i32 c = Terrain::cellIndex(x, y);
        if (hasWater() && plan_.lakeAt(c) >= 0) return Placing::LakeBed;
        // The ground itself: not whether a truck fits, which also keeps clear of the buildings beside a road
        const auto [low, high] = std::minmax({terrain_.vertex(x, y), terrain_.vertex(x + 1, y), terrain_.vertex(x, y + 1), terrain_.vertex(x + 1, y + 1)});
        if (high - low > data_.world.maxStep) return Placing::Uneven;
    }
    const auto touches = [&](Vec2i o, i32 r) { const i64 dx = std::max(0, std::abs(o.x - p.x) - kFogCell / 2), dy = std::max(0, std::abs(o.y - p.y) - kFogCell / 2); return dx * dx + dy * dy < i64(r) * r; };
    for (const Boulder& o : terrain_.boulders()) if (touches(o.pos, o.radius)) return Placing::Uneven;
    for (const KeySite& o : sites_) if (touches(o.pos, 2 * kMetre)) return Placing::KeySite;
    if (!sandbox_) for (size_t r = 0; r < kResources; r++) if (colonies_[player].stock[r] < data_.colony.roadCost[r] * kSupply) return static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r);
    return Placing::Ok;
}
void Sim::road(const Command& c) {
    if (c.building > 1) return;
    if (const Placing ok = canRoad(c.player, c.building, c.target); ok != Placing::Ok) { tell(EventType::Refused, c.player, 0, static_cast<u8>(ok)); return; }
    const auto i = static_cast<size_t>(squareOf(c.target));
    if (!c.building) { roads_[i] = 0; return; }
    if (!sandbox_) pay(c.player, data_.colony.roadCost);
    if (roads_.empty()) roads_.assign(size_t(kSide) * kSide, 0);
    roads_[i] = static_cast<u8>(c.player + 1);
    climate_.plants[i] = {};
}
void Sim::clearRoads(const Block& f) { // a building goes up here
    if (roads_.empty()) return;
    for (i32 y = std::max(0, f.y / kCellsIn); y <= std::min(kSide - 1, (f.y + f.size - 1) / kCellsIn); y++) for (i32 x = std::max(0, f.x / kCellsIn); x <= std::min(kSide - 1, (f.x + f.size - 1) / kCellsIn); x++) roads_[static_cast<size_t>(y * kSide + x)] = 0;
}
void Sim::hashRoads(Hasher& h) const {
    for (size_t i = 0; i < roads_.size(); i++) if (roads_[i]) h.add(u64(i) << 8 | roads_[i]);
}
} // namespace rf
