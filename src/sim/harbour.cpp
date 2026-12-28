// Marinas: they stand by a lake, order boats, and the boats bring home fish. The boats are only counted here;
// where each of them sails is a matter of looks (client/boats.h).
#include "sim/sim.h"

namespace rf {
const Harbour* Sim::harbour(u32 building) const {
    for (const Harbour& h : harbours_) if (h.building == building) return &h;
    return nullptr;
}
i32 Sim::lakeFeeds(i32 lake) const {
    if (lake < 0 || static_cast<size_t>(lake) >= plan_.lakes().size() || !data_.colony.boatWater) return 0;
    i32 wet = 0;
    for (i32 c : plan_.lakes()[static_cast<size_t>(lake)].cells) wet += plan_.wet(wetNow_, c) == Wet::Lake;
    return wet / data_.colony.boatWater;
}
i32 Sim::lakeBoats(i32 lake) const {
    i32 n = 0;
    for (const Harbour& h : harbours_) if (h.lake == lake) { n += h.boats; if (const Building* b = findBuilding(h.building)) n += b->queue; }
    return n;
}
i32 Sim::boatRoom(const Building& marina) const {
    const Harbour* h = harbour(marina.id);
    return h ? std::max(0, std::min(data_.colony.boatMost - h->boats - marina.queue, lakeFeeds(h->lake) - lakeBoats(h->lake))) : 0;
}
i32 Sim::lakeFor(u8 player, const Block& b) const {
    if (!hasWater()) return -1;
    const i32 r = data_.colony.boatShore / kCellSize;
    i64 least = INT64_MAX;
    i32 best = -1;
    std::array<int8_t, kMostLakes> fit{}; // 1: large enough, -1: not
    for (i32 y = std::max(0, b.y - r); y < std::min(kCells, b.y + b.size + r); y++) for (i32 x = std::max(0, b.x - r); x < std::min(kCells, b.x + b.size + r); x++) {
        const i32 c = Terrain::cellIndex(x, y);
        if (plan_.wet(wetNow_, c) != Wet::Lake) continue;
        const i64 dx = 2 * x - 2 * b.x - b.size + 1, dy = 2 * y - 2 * b.y - b.size + 1, d = dx * dx + dy * dy;
        if (d >= least) continue;
        const i32 lake = plan_.lakeAt(c);
        int8_t& f = fit[static_cast<size_t>(lake)];
        if (!f) f = lakeFeeds(lake) > 0 ? 1 : -1;
        if (f < 0 || !explored(player, Terrain::cellCentre(c))) continue;
        least = d; best = lake;
    }
    return best;
}
} // namespace rf
