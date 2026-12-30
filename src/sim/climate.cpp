// One atmosphere for the planet, plants that grow and spread in it, and rain.
#include "sim/sim.h"

namespace rf {
constexpr i32 kSide = Sim::kFog, kSquare = Sim::kFogCell, kRound = kSide; // steps in which every square is looked at once: a row a step
static Vec2i middle(i32 i) { return {i % kSide * kSquare + kSquare / 2, i / kSide * kSquare + kSquare / 2}; }
static i32 some(Rng& r, i64 n, i64 of) { return static_cast<i32>(n / of + (static_cast<i64>(r.next() % static_cast<u64>(of)) < n % of)); } // n / of on average

i32 Sim::air() const {
    const i64 full = i64(data_.match.terraform) * kSupply * static_cast<i64>(colonies_.size());
    return full > 0 ? static_cast<i32>(std::min<i64>(1000, climate_.air / (full / 1000))) : 0;
}
i32 Sim::rain() const { // comes and goes within ten seconds
    const Shower& s = climate_.shower;
    return raining() ? static_cast<i32>(std::min<u32>(1000, std::min(tick_ - s.from + 1, s.to - tick_) * 5)) : 0;
}
i32 Sim::cloudiness() const {
    if (!stage(SClouds)) return 0;
    const ClimateParams& k = data_.climate;
    const Shower& s = climate_.shower;
    const i32 usual = 150 + 350 * std::max(0, air() - k.at[SClouds]) / std::max(1, 1000 - k.at[SClouds]);
    // They gather while rain is on its way
    const i64 near = !s.to ? 0 : raining() ? std::min<i64>(1000, i64(s.to - tick_) * 3) : tick_ < s.from && s.from - tick_ < static_cast<u32>(k.warning) ? 1000 - i64(s.from - tick_) * 1000 / k.warning : 0;
    return usual + static_cast<i32>((1000 - usual) * near / 1000);
}
i32 Sim::dustForce() const { return 100 - data_.climate.weakPct * air() / 1000; }
i32 Sim::sunPercent(const Colony& c) const {
    const i32 left = storm() ? 100 - (100 - data_.sky.solarPct) * dustForce() / 100 : raining() ? thunder() ? data_.climate.thunderSolar : data_.climate.rainSolar : 100;
    return left + (100 - left) * std::min(100, c.perks[PStorm]) / 100;
}

void Sim::foundClimate(u64 seed) {
    if (!data_.climate.on()) return;
    climate_.plants.assign(size_t(kSide) * kSide, {});
    climate_.rng = seed * 0xE7037ED1A0B428DBull + 13; // its own numbers
}

// What one building at work adds to the air, credited to its colony.
void Sim::breathe(Colony& c, const BuildingType& t, i64 speed) {
    i64 made = i64(t.terraform) * speed;
    if (data_.climate.on() && t.foodMake) made += data_.climate.greenhouse * speed / 1000;
    addAir(c, made);
}
void Sim::addAir(Colony& c, i64 made) {
    if (!made) return;
    if (match_) c.terraform += made;
    if (data_.climate.on()) climate_.air = std::min(climate_.air + made, i64(data_.match.terraform) * kSupply * static_cast<i64>(colonies_.size()));
}
void Sim::stepLeaves(Colony& c, u8 player) {
    const Leaves& l = climate_.leaves[player];
    if (!l.squares) return;
    addAir(c, l.air);
    c.oxygen = std::min(std::max(c.oxygen, c.oxygenCapacity * kSupply), c.oxygen + l.oxygen);
    c.oxygenMake += l.oxygen / 1000;
}

// ---- planting -------------------------------------------------------------------
// Most of the square can be driven on, and nothing stands in it.
Placing Sim::openSquare(i32 square) const {
    const i32 x0 = square % kSide * kSquare / kCellSize, y0 = square / kSide * kSquare / kCellSize, n = kSquare / kCellSize;
    if (roadAt(square)) return Placing::HasRoad;
    i32 free = 0;
    for (i32 y = y0; y < y0 + n; y++) for (i32 x = x0; x < x0 + n; x++) free += terrain_.region(Terrain::cellIndex(x, y)) == terrain_.mainRegion();
    if (free * 8 < n * n * 5) return Placing::Occupied;
    for (const Building& b : buildings_) if (const Block f = footprint(b); f.x < x0 + n && f.x + f.w > x0 && f.y < y0 + n && f.y + f.h > y0) return Placing::Occupied;
    for (const Deposit& d : deposits_) if (d.amount > 0 && dist(d.pos, middle(square)) < 9 * kMetre) return Placing::OnDeposit;
    return Placing::Ok;
}
Placing Sim::canPlant(u8 player, u8 kind, Vec2i at) const {
    const ClimateParams& k = data_.climate;
    if (!k.on() || player >= colonies_.size() || kind == NoPlant || kind >= kPlantKinds) return Placing::Locked;
    if (at.x < 0 || at.y < 0 || at.x >= kWorldSize || at.y >= kWorldSize) return Placing::Outside;
    if (!stage(static_cast<Stage>(SMoss + kind - Moss))) return Placing::ThinAir;
    const i32 i = squareOf(at);
    const Vec2i p = middle(i);
    if (!explored(player, p)) return Placing::Unseen;
    const Plant& had = climate_.plants[static_cast<size_t>(i)];
    if (had.kind && (had.owner != player || had.kind >= kind)) return Placing::Planted; // bushes may follow moss
    bool near = false;
    for (const Building& b : buildings_) near = near || (b.owner == player && b.done && b.linked && dist(b.pos, p) <= k.reach);
    if (!near && !skill(player, PWild)) return Placing::TooFarOut;
    if (const Placing open = openSquare(i); open != Placing::Ok) return open;
    if (!sandbox_ && !colonies_[player].kits[KSeeds]) for (size_t r = 0; r < kResources; r++) if (colonies_[player].stock[r] < k.plants[kind].cost[r] * kSupply) return static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r);
    return Placing::Ok;
}
void Sim::plant(const Command& c) {
    if (c.building == NoPlant || c.building >= kPlantKinds) return;
    const Placing ok = canPlant(c.player, c.building, c.target);
    if (ok != Placing::Ok) { tell(EventType::Refused, c.player, 0, static_cast<u8>(ok)); return; }
    if (u16& seeds = colonies_[c.player].kits[KSeeds]) seeds--;
    else if (!sandbox_) pay(c.player, data_.climate.plants[c.building].cost);
    climate_.plants[static_cast<size_t>(squareOf(c.target))] = {c.building, 1, c.player};
}
void Sim::clearPlants(const Block& f) { // a building goes up here
    if (climate_.plants.empty()) return;
    const i32 n = kSquare / kCellSize;
    for (i32 y = std::max(0, f.y / n); y <= std::min(kSide - 1, (f.y + f.h - 1) / n); y++) for (i32 x = std::max(0, f.x / n); x <= std::min(kSide - 1, (f.x + f.w - 1) / n); x++) climate_.plants[static_cast<size_t>(y * kSide + x)] = {};
}

// What a saved game says about the climate has to make sense.
bool Sim::climateSound() const {
    const Climate& c = climate_;
    if (!data_.climate.on() || colonies_.empty()) return c.plants.empty() && !c.air && !c.water && !c.stages && !c.shower.to;
    if (c.plants.size() != size_t(kSide) * kSide || c.air < 0 || c.air > i64(data_.match.terraform) * kSupply * static_cast<i64>(colonies_.size()) || c.water < 0 || c.water > INT64_MAX / 4) return false;
    if (c.stages >> kStages || c.shower.from > c.shower.to) return false;
    for (const Leaves& l : c.leaves) if (l.air < 0 || l.air > data_.climate.airMost * 11 || l.oxygen < 0 || l.oxygen > data_.climate.oxygenMost * 1000 || l.squares < 0 || l.squares > kSide * kSide) return false;
    for (const Plant& p : c.plants) if (p.kind >= kPlantKinds || !p.kind != !p.growth || (p.kind ? p.owner >= colonies_.size() : p.owner != 0)) return false;
    return true;
}

// ---- every step -------------------------------------------------------------------
void Sim::stepClimate() {
    const ClimateParams& k = data_.climate;
    if (!k.on()) return;
    for (size_t s = 0; s < kStages; s++) if (!(climate_.stages >> s & 1) && air() >= k.at[s]) {
        climate_.stages |= static_cast<u8>(1 << s);
        tell(EventType::StageReached, kNobody, static_cast<u32>(s));
    }
    if (data_.sky.dayTicks) stepRain();
    if (tick_ % kRound == 0) countLeaves();
    growRow(static_cast<i32>(tick_ % kRound));
}
// Rain and dust never come together: whichever was announced first keeps its time, the other one waits.
void Sim::stepRain() {
    const ClimateParams& k = data_.climate;
    Shower& s = climate_.shower;
    Weather& w = weather_;
    if (!stage(SRain)) return;
    const u32 warn = static_cast<u32>(k.warning), dustWarn = static_cast<u32>(data_.sky.warning);
    if (tick_ >= s.to) { // plan the next one; the first comes soon
        if (s.to) tell(EventType::RainOver, kNobody);
        Rng r{climate_.rng};
        s.from = tick_ + warn + 1 + static_cast<u32>(s.to ? r.range(k.gapMin, k.gapMax) : 0);
        s.to = s.from + static_cast<u32>(r.range(k.rainMin, k.rainMax));
        s.thunder = stage(SThunder) && r.range(0, 99) < k.thunderPct;
        climate_.rng = r.state;
    }
    if (tick_ + warn == s.from) {
        if (tick_ + dustWarn >= w.from && tick_ < w.to) { const u32 length = s.to - s.from; s.from = w.to + warn + 1; s.to = s.from + length; }
        else tell(EventType::RainSoon, kNobody, 0, s.thunder);
    } else if (tick_ + dustWarn == w.from && tick_ + warn > s.from) { const u32 length = w.to - w.from; w.from = s.to + dustWarn + 1; w.to = w.from + length; }
    if (tick_ == s.from) tell(EventType::RainBegan, kNobody, !climate_.water, s.thunder);
    climate_.water += i64(rain()) * k.water;
}

void Sim::countLeaves() {
    std::array<i64, 4> airs{}, oxygen{};
    std::array<i32, 4> n{};
    for (const Plant& p : climate_.plants) if (p.kind) {
        const PlantType& t = data_.climate.plants[p.kind];
        airs[p.owner] += t.air * p.growth; oxygen[p.owner] += t.oxygen * p.growth; n[p.owner]++;
    }
    // A thousandth of a point a minute is one small part a step; a unit a minute is a thousand
    for (size_t p = 0; p < 4; p++) climate_.leaves[p] = {static_cast<i32>(std::min<i64>(i64(data_.climate.airMost) * (100 + (p < colonies_.size() ? skill(static_cast<u8>(p), PWild) : 0)) / 100, airs[p] / 25500)), static_cast<i32>(std::min<i64>(data_.climate.oxygenMost * 1000, oxygen[p] * 10 / 255)), n[p]};
}
void Sim::growRow(i32 row) {
    const ClimateParams& k = data_.climate;
    const bool dust = storm();
    const i64 pace = dust ? 0 : i64(night() ? k.nightPct : 100) * (raining() ? k.rainPct : 100) / 100;
    Rng r{climate_.rng};
    for (i32 i = row * kSide; i < (row + 1) * kSide; i++) {
        Plant& p = climate_.plants[static_cast<size_t>(i)];
        if (!p.kind) continue;
        const PlantType& t = k.plants[p.kind];
        if (p.growth < 255) {
            if (dust) p.growth = static_cast<u8>(std::max(1, p.growth - some(r, i64(k.stormHarm) * dustForce() * kRound, 100 * 60 * kTicksPerSecond)));
            else p.growth = static_cast<u8>(std::min(255, p.growth + some(r, 255 * kRound * pace, i64(t.growTicks) * 100)));
            continue;
        }
        if (dust || !some(r, kRound * pace, i64(t.spreadTicks) * 100)) continue;
        // A seed lands up to two squares away. How good the soil is there never changes
        const i32 x = i % kSide + r.range(-2, 2), y = row + r.range(-2, 2), to = y * kSide + x;
        if (x < 0 || y < 0 || x >= kSide || y >= kSide) continue;
        Plant& o = climate_.plants[static_cast<size_t>(to)];
        if (o.kind && (o.owner != p.owner || o.kind >= p.kind)) continue;
        if (Rng{seed_ * 0x9E3779B97F4A7C15ull + static_cast<u64>(to)}.range(0, 99) < t.share && openSquare(to) == Placing::Ok) o = {p.kind, 1, p.owner};
    }
    climate_.rng = r.state;
}

// ---- the computer's garden ----------------------------------------------------------
// Now and then a square, from what is left over.
void Sim::tendGarden(const Brain& b, const Amounts& goal) {
    const ClimateParams& k = data_.climate;
    const Colony& c = colonies_[b.player];
    if (!k.on() || !stage(SMoss)) return;
    Rng r{(u64(tick_) << 8 | b.player) * 0xA0761D6478BD642Full};
    const bool wild = skill(b.player, PWild), town = skill(b.player, PGarden);
    if (r.range(0, k.rivalGap - 1) >= data_.match.levels[b.level].thinkTicks * (wild || town ? 3 : 1)) return;
    const auto spare = [&](u8 kind) { // the best that grows here and leaves enough to live on
        if (!stage(static_cast<Stage>(SMoss + kind - Moss))) return false;
        if (c.kits[KSeeds]) return true;
        for (size_t s = 0; s < kResources; s++) if (const i32 cost = k.plants[kind].cost[s]; cost && c.whole(static_cast<Resource>(s)) < cost + (s == Ice ? 45 + c.people : 30) + (kind > Moss ? goal[s] : 0)) return false;
        return true;
    };
    u8 kind = Trees;
    while (kind && !spare(kind)) kind--;
    if (!kind || (kind == Moss && climate_.leaves[b.player].squares >= k.rivalMost * (wild ? 3 : 1))) return; // moss gets on by itself; bigger plants take its place
    std::vector<Vec2i> homes;
    for (const Building& o : buildings_) if (o.owner == b.player && o.done) homes.push_back(o.pos);
    if (town && kind == Trees) for (const Building& o : buildings_) if (o.owner == b.player && o.done && typeOf(o).housing && o.type && !o.green) { // a tree beside each home first
        const Block f = footprint(o);
        for (i32 n = 0; n < 6; n++) {
            const Vec2i at{(f.x - 3 + r.range(0, f.w + 5)) * kCellSize, (f.y - 3 + r.range(0, f.h + 5)) * kCellSize};
            if (plantAt(squareOf({std::clamp(at.x, 0, kWorldSize - 1), std::clamp(at.y, 0, kWorldSize - 1)})).kind == Trees || canPlant(b.player, kind, at) != Placing::Ok) continue;
            Command t;
            t.tick = tick_ + 1; t.player = b.player; t.type = CommandType::Plant; t.target = at; t.building = kind;
            queue(std::move(t));
            return;
        }
    }
    for (i32 n = 0; n < 12 && !homes.empty(); n++) {
        const Vec2i by = homes[static_cast<size_t>(r.range(0, static_cast<i32>(homes.size()) - 1))], at{by.x + r.range(-40, 40) * kMetre, by.y + r.range(-40, 40) * kMetre};
        if (canPlant(b.player, kind, at) != Placing::Ok) continue;
        Command o;
        o.tick = tick_ + 1; o.player = b.player; o.type = CommandType::Plant; o.target = at; o.building = kind;
        queue(std::move(o));
        return;
    }
}

void Sim::hashClimate(Hasher& h) const {
    if (!data_.climate.on()) return;
    const Climate& c = climate_;
    h.add(static_cast<u64>(c.air)); h.add(static_cast<u64>(c.water)); h.add(c.rng);
    h.add(u64(c.shower.from) | u64(c.shower.to) << 32); h.add(u64(c.stages) | u64(c.shower.thunder) << 8);
    for (const Leaves& l : c.leaves) { h.add(l.air); h.add(l.oxygen); h.add(l.squares); }
    for (size_t i = 0; i < c.plants.size(); i++) if (const Plant& p = c.plants[i]; p.kind) h.add(u64(i) | u64(p.kind) << 32 | u64(p.growth) << 40 | u64(p.owner) << 48);
}
} // namespace rf
