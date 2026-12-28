// What the lakes and rivers of water.cpp mean for the game: they rise with the rain, block the way,
// drown plants, slow rovers down and feed pumps. They never touch a building or cut anything off.
#include "sim/sim.h"

namespace rf {
constexpr u32 kLook = kTicksPerSecond; // at most one lake rises in this many steps, as routes change with it

// Once, when everything that has a fixed place has found it.
void Sim::foundWater() {
    const WaterParams& p = data_.water;
    if (!data_.climate.on() || (!p.lakes && !p.rivers)) return;
    wetPlaces_.push_back({terrain_.start(), p.landerDry});
    for (const Building& b : buildings_) wetPlaces_.push_back({b.pos, p.landerDry});
    for (const Deposit& d : deposits_) wetPlaces_.push_back({d.pos, p.depositDry});
    for (const KeySite& k : sites_) wetPlaces_.push_back({k.pos, p.siteDry});
    Terrain bare = terrain_;
    bare.setBlocks({});
    plan_ = WaterPlan::make(bare, wetPlaces_, p);
    wetNow_ = plan_.dry();
}
i32 Sim::waterShare() const {
    const i64 full = i64(data_.water.full) * kSupply;
    return full > 0 ? static_cast<i32>(std::min<i64>(kWaterFull, climate_.water / (full / kWaterFull))) : 0;
}

void Sim::stepWater() {
    if (tick_ % kLook || !hasWater() || !climate_.water) return;
    const i32 share = waterShare();
    const WaterState want = plan_.at(share);
    const auto flowing = [&] { for (u8 r : wetNow_.river) if (r) return true; return false; };
    const auto filled = [&] { for (u8 l : wetNow_.lake) if (l) return true; return false; };
    const size_t n = plan_.lakes().size();
    for (size_t k = 0; k < n; k++) { // a different one first each time, so one that has to wait holds up no other
        const size_t l = (tick_ / kLook + k) % n;
        if (wetNow_.lake[l] >= want.lake[l]) continue;
        std::vector<Block> built;
        std::vector<Vec2i> joined;
        for (const Building& b : buildings_) { // room to drive round everything but pumps
            const Block f = footprint(b.type, b.pos);
            built.push_back(typeOf(b).atWater ? Block{f.x + kShore, f.y + kShore, f.size - 2 * kShore} : f);
            joined.push_back(b.pos);
        }
        for (const Deposit& d : deposits_) if (d.amount > 0) joined.push_back(d.pos);
        for (const KeySite& s : sites_) joined.push_back(s.pos);
        if (plan_.mayRise(terrain_, wetNow_, l, built, kShore, joined) != Rise::Ready) break; // looks again later
        const bool first = !filled();
        wetNow_.lake[l]++;
        blockGround();
        fields_.clear();
        spots_.clear();
        reroute();
        drown(l);
        if (first) tell(EventType::WaterCame, kNobody, 0);
        break;
    }
    const bool dry = !flowing();
    plan_.setRivers(wetNow_, share);
    if (dry && flowing()) tell(EventType::WaterCame, kNobody, 1);
}

// Plants under a lake are gone, and a drone that waits there for the end of a storm finds another place.
void Sim::drown(size_t lake) {
    if (!climate_.plants.empty()) {
        std::map<i32, i32> under;
        for (i32 c : plan_.lakes()[lake].cells) if (plan_.wet(wetNow_, c) == Wet::Lake) under[squareOf(Terrain::cellCentre(c))]++;
        constexpr i32 all = kFogCell / kCellSize * (kFogCell / kCellSize);
        for (const auto& [square, cells] : under) if (cells * 2 >= all) climate_.plants[static_cast<size_t>(square)] = {};
    }
    for (Unit& u : units_) if (u.grounded && wetAt(u.rest) == Wet::Lake) u.rest = landingSpot(u);
}

Wet Sim::wetAt(Vec2i p) const {
    if (!hasWater() || p.x < 0 || p.y < 0 || p.x >= kWorldSize || p.y >= kWorldSize) return Wet::Dry;
    const Vec2i c = Terrain::cellOf(p);
    return plan_.wet(wetNow_, Terrain::cellIndex(c.x, c.y));
}
bool Sim::onRiverBed(const Block& b) const {
    if (hasWater()) for (i32 y = std::max(0, b.y); y < std::min(kCells, b.y + b.size); y++) for (i32 x = std::max(0, b.x); x < std::min(kCells, b.x + b.size); x++) if (plan_.riverBed(Terrain::cellIndex(x, y))) return true;
    return false;
}
bool Sim::onLakeBed(const Block& b) const {
    if (hasWater()) for (i32 y = std::max(0, b.y - kShore); y < std::min(kCells, b.y + b.size + kShore); y++) for (i32 x = std::max(0, b.x - kShore); x < std::min(kCells, b.x + b.size + kShore); x++) if (plan_.lakeAt(Terrain::cellIndex(x, y)) >= 0) return true;
    return false;
}
bool Sim::waterNear(u8 player, const Block& b) const { // for the pipe of a pump
    if (!hasWater()) return false;
    const i32 r = data_.water.pumpReach / kCellSize;
    for (i32 y = std::max(0, b.y - r); y < std::min(kCells, b.y + b.size + r); y++) for (i32 x = std::max(0, b.x - r); x < std::min(kCells, b.x + b.size + r); x++)
        if (const i32 c = Terrain::cellIndex(x, y); plan_.wet(wetNow_, c) != Wet::Dry && explored(player, Terrain::cellCentre(c))) return true;
    return false;
}
// The water this colony knows that is nearest to one of its buildings, for the computer; {-1, -1}: none in reach of a pipe.
Vec2i Sim::shoreFor(u8 player, bool fish) const {
    Vec2i best{-1, -1};
    if (!hasWater() || !climate_.water) return best;
    i64 least = i64(data_.colony.pipeRange) * data_.colony.pipeRange;
    std::vector<u8> room(fish ? plan_.lakes().size() : 0);
    for (size_t l = 0; l < room.size(); l++) room[l] = lakeFeeds(static_cast<i32>(l)) > lakeBoats(static_cast<i32>(l));
    for (i32 y = 0; y < kCells; y += 3) for (i32 x = 0; x < kCells; x += 3) {
        const i32 c = Terrain::cellIndex(x, y);
        if (const Wet w = plan_.wet(wetNow_, c); w == Wet::Dry || (fish && (w != Wet::Lake || !room[static_cast<size_t>(plan_.lakeAt(c))]))) continue;
        const Vec2i p = Terrain::cellCentre(c);
        if (!explored(player, p)) continue;
        for (const Building& b : buildings_) if (b.owner == player && b.linked) if (const i64 d = dist2(b.pos, p); d < least) { least = d; best = p; }
    }
    return best;
}

void Sim::hashWater(Hasher& h) const {
    if (!hasWater()) return;
    for (const Harbour& k : harbours_) { h.add(u64(k.building) | u64(static_cast<u32>(k.lake)) << 32); h.add(k.boats); }
    for (u8 v : wetNow_.lake) h.add(u64(v));
    for (u8 v : wetNow_.river) h.add(u64(v));
}
} // namespace rf
