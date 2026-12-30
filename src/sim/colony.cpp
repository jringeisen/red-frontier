#include "sim/sim.h"
#include <algorithm>

namespace rf {
const Building* Sim::findBuilding(u32 id) const {
    const auto it = std::lower_bound(buildings_.begin(), buildings_.end(), id, [](const Building& b, u32 v) { return b.id < v; });
    return it != buildings_.end() && it->id == id ? &*it : nullptr;
}
const Deposit* Sim::findDeposit(u32 id) const { return id && id <= deposits_.size() ? &deposits_[id - 1] : nullptr; }

// ---- start --------------------------------------------------------------------
size_t Sim::foundColony(u64 seed) {
    Rng rng{seed * 0x9E3779B97F4A7C15ull + 77}; // its own numbers, so maps stay the same as without a colony
    colonies_.resize(1);
    Colony& c = colonies_[0];
    for (size_t r = 0; r < kResources; r++) c.stock[r] = data_.colony.start[r] * kSupply;
    c.oxygen = data_.colony.startOxygen * kSupply;
    c.people = data_.colony.startPeople;
    c.food = data_.colony.startFood * kSupply;
    if (sandbox_) while (c.age + 1u < data_.ages.size() && !data_.ages[c.age + 1u].air) c.age++; // the last one that does not wait for the air
    weather_.rng = seed * 0xD1B54A32D192ED03ull + 5;
    if (data_.sky.dayTicks) {
        Rng r{weather_.rng};
        weather_.from = static_cast<u32>(data_.sky.firstStorm);
        weather_.to = weather_.from + static_cast<u32>(r.range(data_.sky.stormMin, data_.sky.stormMax));
        weather_.rng = r.state;
    }
    foundClimate(seed);
    if (meteors()) meteor_ = {static_cast<u32>(data_.sky.meteorFirst), {}, seed * 0x8CB92BA72F3D8DD7ull + 11}; // its own numbers again

    // The lander stands a little way from the rovers, on the flattest free side
    const Vec2i st = terrain_.start();
    const i32 half = data_.buildings[0].size * kCellSize / 2;
    i32 crowd = 0;
    for (const Unit& u : units_) crowd = std::max(crowd, dist(u.pos, st));
    Vec2i best = st;
    i32 bestRough = INT32_MAX;
    for (i32 far = 0; far < 8 && bestRough == INT32_MAX; far++) {
        const i64 r = crowd + half + (9 + far * 8) * kMetre;
        static constexpr i32 kAround[8][2] = {{0, -100}, {-71, -71}, {71, -71}, {-100, 0}, {100, 0}, {-71, 71}, {71, 71}, {0, 100}};
        for (const auto& a : kAround) {
            const Vec2i p = snap(0, {static_cast<i32>(st.x + r * a[0] / 100), static_cast<i32>(st.y + r * a[1] / 100)});
            const Placing ok = canPlace(0, 0, p);
            if (ok != Placing::Ok) continue;
            const Block b = footprint(0, p);
            i32 lo = INT32_MAX, hi = INT32_MIN;
            for (i32 y = b.y; y <= b.y + b.h; y++) for (i32 x = b.x; x <= b.x + b.w; x++) { lo = std::min(lo, terrain_.vertex(x, y)); hi = std::max(hi, terrain_.vertex(x, y)); }
            if (hi - lo < bestRough) { bestRough = hi - lo; best = p; }
        }
    }
    addBuilding(0, 0, best, 0, true);

    // Deposits: one of each kind near the lander, a bigger one a little further out, the rest in fields anywhere reachable
    const auto free = [&](Vec2i p, i32 apart) {
        if (p.x < 20 * kMetre || p.y < 20 * kMetre || p.x > kWorldSize - 20 * kMetre || p.y > kWorldSize - 20 * kMetre) return false;
        const Vec2i k = Terrain::cellOf(p);
        for (i32 y = -4; y <= 4; y++) for (i32 x = -4; x <= 4; x++) if (terrain_.region(Terrain::cellIndex(k.x + x, k.y + y)) != terrain_.mainRegion()) return false;
        for (const Deposit& d : deposits_) if (dist(d.pos, p) < apart) return false;
        return dist(p, st) > crowd + 12 * kMetre && dist(p, best) > 34 * kMetre;
    };
    const auto add = [&](Resource kind, Vec2i p, i32 amount) {
        const Vec2i k = Terrain::cellOf(p);
        deposits_.push_back({static_cast<u32>(deposits_.size() + 1), kind, {k.x * kCellSize, k.y * kCellSize}, rich(kind, amount), rich(kind, amount), 0});
    };
    for (i32 r = 0; r < kResources; r++) for (i32 n = 0; n < 4000; n++) {
        const i64 reach = crowd / kMetre + 45 + n / 40;
        const Vec2i d = normalize(rng.range(-1000, 1000), rng.range(-1000, 1000));
        const i64 m = rng.range(static_cast<i32>(reach) - 8, static_cast<i32>(reach) + 14) * i64(kMetre);
        const Vec2i p{static_cast<i32>(st.x + d.x * m / kDirOne), static_cast<i32>(st.y + d.y * m / kDirOne)};
        if (!free(p, 38 * kMetre)) continue;
        add(static_cast<Resource>(r), p, data_.colony.nearAmount);
        break;
    }
    const auto around = [&](Vec2i c, i32 lo, i32 hi) { // somewhere between lo and hi metres from c
        const Vec2i d = normalize(rng.range(-1000, 1000), rng.range(-1000, 1000));
        const i64 m = rng.range(lo, hi) * i64(kMetre);
        return Vec2i{static_cast<i32>(c.x + d.x * m / kDirOne), static_cast<i32>(c.y + d.y * m / kDirOne)};
    };
    if (data_.colony.homeAmount) for (i32 r = 0; r < kResources; r++) for (i32 n = 0; n < 4000; n++) {
        const Vec2i p = around(best, 80, 120 + n / 40);
        if (!free(p, 38 * kMetre)) continue;
        add(static_cast<Resource>(r), p, data_.colony.homeAmount);
        break;
    }
    const size_t far = deposits_.size(), all = far + static_cast<size_t>(data_.colony.farDeposits);
    for (i32 f = 0, tries = 0; deposits_.size() < all && tries < 6000; tries++) {
        const Vec2i mid{rng.range(0, kWorldSize - 1), rng.range(0, kWorldSize - 1)};
        if (!free(mid, 60 * kMetre)) continue;
        add(static_cast<Resource>(f % kResources), mid, data_.colony.farAmount);
        for (i32 i = 1; i < data_.colony.fieldDeposits && deposits_.size() < all; i++) for (i32 n = 0; n < 60; n++) {
            const Vec2i p = around(mid, 24, 36);
            if (!free(p, 24 * kMetre)) continue;
            add(static_cast<Resource>((i % 3 == 2 ? f + 1 + f / kResources % 2 : f) % kResources), p, data_.colony.farAmount); // every third is of another kind
            break;
        }
        f++;
    }
    fillFields(far, deposits_.size(), 100);
    stepEconomy(colonies_[0], 0);
    return far;
}
i32 Sim::rich(Resource kind, i32 amount) const { return std::max(1, static_cast<i32>(i64(amount) * data_.colony.riches[kind] / 100)); }
// Where much of something lies, a rover brings more of it at a time
i32 Sim::loadPct(const Deposit& d) const { return left(d) ? data_.colony.pileLoad : data_.colony.loads[d.kind]; }
// In some regions a meteor leaves metals: a pile like any other, on open ground beside where it struck
void Sim::meteorPile() {
    if (!data_.colony.meteorMetals || deposits_.size() >= 2000) return;
    for (i32 r = 0; r < 14; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i k = Terrain::cellOf(meteor_.where), c{k.x + x * 2, k.y + y * 2}, p{c.x * kCellSize, c.y * kCellSize};
        bool ok = true;
        for (i32 j = -3; j <= 3 && ok; j++) for (i32 i = -3; i <= 3; i++) ok = ok && Terrain::inside(c.x + i, c.y + j) && terrain_.region(Terrain::cellIndex(c.x + i, c.y + j)) == terrain_.mainRegion();
        ok = ok && !onLakeBed({c.x - 2, c.y - 2, 4});
        for (const Deposit& d : deposits_) ok = ok && dist(d.pos, p) >= 16 * kMetre;
        for (const Building& b : buildings_) if (ok) { const Block f = footprint(b); ok = c.x < f.x - 4 || c.y < f.y - 4 || c.x > f.x + f.w + 4 || c.y > f.y + f.h + 4; }
        if (!ok) continue;
        deposits_.push_back({static_cast<u32>(deposits_.size() + 1), Metals, p, data_.colony.meteorMetals, data_.colony.meteorMetals, 0});
        tell(EventType::PileLeft, kNobody, deposits_.back().id);
        return;
    }
}
void Sim::fillFields(size_t from, size_t to, i32 percent) {
    const ColonyParams& p = data_.colony;
    for (size_t i = from; i < to; i++) {
        i32 away = INT32_MAX;
        for (const Building& b : buildings_) away = std::min(away, dist(b.pos, deposits_[i].pos)); // only landers stand at the start
        const i64 more = i64(p.fieldFarPct - 100) * std::clamp(away - p.fieldNear, 0, p.fieldFar - p.fieldNear) / (p.fieldFar - p.fieldNear);
        deposits_[i].amount = deposits_[i].full = static_cast<i32>(std::clamp<i64>(i64(p.farAmount) * (100 + more) / 100 * percent / 100 * p.riches[deposits_[i].kind] / 100, 1, 100000000));
    }
}

// ---- placing ------------------------------------------------------------------
Vec2i Sim::snap(u8 type, Vec2i p) const {
    if (type < data_.buildings.size() && data_.buildings[type].onIce)
        for (const Deposit& d : deposits_) if (dist(d.pos, p) < 14 * kMetre) return d.pos;
    p.x = std::clamp(p.x, 0, kWorldSize - 1);
    p.y = std::clamp(p.y, 0, kWorldSize - 1);
    return {(p.x + kCellSize / 2) / kCellSize * kCellSize, (p.y + kCellSize / 2) / kCellSize * kCellSize};
}

Placing Sim::canPlace(u8 player, u8 type, Vec2i want) const { return canPlace(player, type, want, false); }
Placing Sim::canPlace(u8 player, u8 type, Vec2i want, bool quick, i32 turn) const {
    const BuildingType& t = data_.buildings[type];
    const bool kit = kitFor(player, type);
    if (t.age > colonies_[player].age && !kit) return Placing::Locked;
    if (t.terraform && breathable()) return Placing::AirDone;
    if (t.airport) for (const Building& o : buildings_) if (o.owner == player && typeOf(o).airport) return Placing::OneAirport;
    if (t.launch && launchSite(player)) return Placing::OneSite;
    if (t.arrivePct && !t.airport && airportOf(player)) return Placing::PadOver;
    const Vec2i p = snap(type, want);
    const Block b = footprint(type, p, turn);
    const bool square = b.w == b.h, camp = t.dropOff && skill(player, PCamps);
    const auto off = [&](Vec2i q) { const i32 x = std::max(0, std::abs(q.x - p.x) - b.w * kCellSize / 2), y = std::max(0, std::abs(q.y - p.y) - b.h * kCellSize / 2); return dist({x, y}, {0, 0}); }; // from its edge
    if (b.x < 4 || b.y < 4 || b.x + b.w > kCells - 4 || b.y + b.h > kCells - 4) return Placing::Outside;
    if (quick && !camp) { // cheapest question first when many places are tried
        bool reach = false;
        for (const Building& o : buildings_) reach = reach || (o.owner == player && !o.camp() && dist(o.pos, p) <= data_.colony.pipeRange);
        if (!reach) return Placing::TooFar;
    }
    if (match_) { // unknown ground is all the answer there is: nothing hidden may show through
        bool any = false;
        for (const Building& o : buildings_) any = any || o.owner == player;
        if (any && !explored(player, p)) return Placing::Unseen;
        for (const KeySite& s : sites_) if (square ? dist(s.pos, p) < b.w * kCellSize / 2 + 14 * kMetre : off(s.pos) < 14 * kMetre) return Placing::KeySite;
    }
    if (t.onIce) {
        const Deposit* on = nullptr;
        for (const Deposit& d : deposits_) if (d.pos == p && (d.kind == Ice || skill(player, PPits)) && d.amount > 0 && !d.extractor) on = &d;
        if (!on) return Placing::NeedsIce;
    }
    for (i32 y = b.y; y < b.y + b.h; y++) for (i32 x = b.x; x < b.x + b.w; x++)
        if (terrain_.region(Terrain::cellIndex(x, y)) != terrain_.mainRegion()) return Placing::Occupied;
    if (onRiverBed(b)) return Placing::RiverBed;
    if (t.harbour ? lakeFor(player, b) < 0 : t.atWater && !waterNear(player, b)) return t.harbour ? Placing::NeedsLake : Placing::NeedsWater;
    i32 lo = INT32_MAX, hi = INT32_MIN;
    for (i32 y = b.y; y <= b.y + b.h; y++) for (i32 x = b.x; x <= b.x + b.w; x++) { lo = std::min(lo, terrain_.vertex(x, y)); hi = std::max(hi, terrain_.vertex(x, y)); }
    if (hi - lo > (t.flat ? t.flat : data_.colony.flat)) return Placing::Uneven;
    if (!t.onIce) for (const Deposit& d : deposits_)
        if (d.amount > 0 && std::max(std::abs(d.pos.x - p.x) - b.w * kCellSize / 2, std::abs(d.pos.y - p.y) - b.h * kCellSize / 2) < 9 * kMetre) return Placing::OnDeposit;
    bool first = true, near = false;
    for (const Building& o : buildings_) if (o.owner == player) { first = false; near = near || camp || (!o.camp() && dist(o.pos, p) <= data_.colony.pipeRange); }
    if (!first && !near) return Placing::TooFar;
    if (!first && !sandbox_ && !kit) for (size_t r = 0; r < kResources; r++) if (colonies_[player].stock[r] < t.cost[r] * kSupply) return static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r);
    if (quick) return Placing::Ok;
    // Must not cut a part of the map off. Only the plot and its margin may stop being drivable.
    // A building closes ground at most 4 cells around it, so an open ring further out means
    // everyone can still drive round it. Only crowded places need the full test.
    bool ring = true;
    const i32 lo5 = -5, right = b.w + 4, low = b.h + 4;
    const auto free = [&](i32 x, i32 y) { return Terrain::inside(x, y) && terrain_.region(Terrain::cellIndex(x, y)) == terrain_.mainRegion(); };
    for (i32 k = lo5; k <= right && ring; k++) ring = free(b.x + k, b.y + lo5) && free(b.x + k, b.y + low);
    for (i32 k = lo5; k <= low && ring; k++) ring = free(b.x + lo5, b.y + k) && free(b.x + right, b.y + k);
    if (ring) return Placing::Ok;
    Terrain after = terrain_;
    std::vector<Block> blocks = obstacles();
    blocks.push_back(b);
    after.setBlocks(std::move(blocks));
    if (after.mainCells() < terrain_.mainCells() - (b.w + 9) * (b.h + 9)) return Placing::BlocksWay;
    return Placing::Ok;
}

void Sim::addBuilding(u8 player, u8 type, Vec2i p, u8 turn, bool done) {
    Building b;
    b.id = nextBuilding_++;
    b.owner = player; b.type = type; b.turn = turn & 3; b.pos = p;
    b.done = done;
    if (done) b.progress = data_.buildings[type].buildTicks * 100;
    if (data_.buildings[type].onIce) for (Deposit& d : deposits_) if (d.pos == p) { d.extractor = b.id; b.deposit = d.id; }
    buildings_.push_back(b);
    if (data_.buildings[type].harbour) harbours_.push_back({b.id, lakeFor(player, footprint(type, p)), 0});
    if (data_.buildings[type].airport) { airfields_.push_back({}); airfields_.back().building = b.id; }
    clearPlants(footprint(b));
    clearRoads(footprint(b));
    buildingsChanged();
}

// Routes and pipes after a building appears or goes.
void Sim::blockGround() { terrain_.setBlocks(obstacles()); }
std::vector<Block> Sim::obstacles() const {
    std::vector<Block> blocks = hasWater() ? plan_.blocks(wetNow_) : std::vector<Block>{};
    for (const Building& b : buildings_) blocks.push_back(footprint(b));
    for (const KeySite& k : sites_) blocks.push_back({k.pos.x / kCellSize - 1, k.pos.y / kCellSize - 1, 2}); // the mast
    return blocks;
}
void Sim::buildingsChanged() {
    blockGround();
    fields_.clear();
    spots_.clear();

    // Pipes: grow outwards from the lander, always taking the shortest next pipe
    for (Building& b : buildings_) { b.linked = b.type == 0; b.pipeTo = 0; }
    for (;;) {
        Building* add = nullptr;
        u32 to = 0;
        i64 best = i64(data_.colony.pipeRange) * data_.colony.pipeRange + 1;
        for (Building& b : buildings_) if (!b.linked) for (const Building& o : buildings_)
            if (o.linked && o.owner == b.owner && dist2(o.pos, b.pos) < best) { best = dist2(o.pos, b.pos); add = &b; to = o.id; }
        if (!add) break;
        add->linked = true;
        add->pipeTo = to;
    }
    for (Building& b : buildings_) if (!b.linked && typeOf(b).dropOff && skill(b.owner, PCamps)) b.linked = true; // out in the field
    stepBeside();

    reroute();
}
void Sim::reroute() {
    const i32 main = terrain_.mainRegion();
    std::vector<i32> goals;
    for (const Unit& u : units_) if (u.state == UnitState::Moving && !flies(u)) {
        i32 reach = 0;
        const bool work = u.work.job != Job::None && (u.work.phase == Phase::Go || u.work.phase == Phase::Home) && ((u.work.site & kDepositSite) || findBuilding(u.work.site));
        goals.push_back(terrain_.nearestInRegion(work ? sitePos(u.work.site, reach) : Terrain::cellCentre(u.field->goal()), main));
    }
    fields_.prepare(terrain_, std::move(goals));
    for (Unit& u : units_) {
        if (u.state != UnitState::Moving || flies(u)) continue;
        if (u.work.job != Job::None && (u.work.phase == Phase::Go || u.work.phase == Phase::Home)) { sendTo(u, u.work.site); continue; }
        const i32 goal = terrain_.nearestInRegion(Terrain::cellCentre(u.field->goal()), main);
        if (!terrain_.passableAt(u.slot)) u.slot = Terrain::cellCentre(terrain_.nearestInRegion(u.slot, main));
        u.field = fields_.get(terrain_, goal);
        u.aiming = false;
        u.bestDistance = INT32_MAX;
        u.stuckTicks = 0;
    }
}

// ---- commands -------------------------------------------------------------------
void Sim::executeColony(const Command& c, const std::vector<size_t>& who) {
    const bool crews = skill(c.player, PFlyers); // drones that build
    if (c.type <= CommandType::Place) for (size_t i : who) recall(units_[i]);
    if (c.type == CommandType::Send) {
        const Building* b = findBuilding(c.object);
        if (!team_ || !b || b->owner == c.player || !b->done || !typeOf(*b).dropOff || c.building >= kResources) return;
        for (size_t i : who) if (!flies(units_[i])) { recall(units_[i]); giveHaul(units_[i], b->id, static_cast<Resource>(c.building), false); }
        return;
    }
    if (c.type == CommandType::Plant) { plant(c); return; }
    if (c.type == CommandType::Road) { road(c); return; }
    if (c.type == CommandType::Cargo) {
        if (const Building* b = findBuilding(c.object); b && b->owner == c.player && c.building < kResources) for (Airfield& f : airfields_) if (f.building == b->id) f.cargo = c.building;
        return;
    }
    if (c.type == CommandType::Overdrive) {
        if (const Building* b = findBuilding(c.object); b && b->owner == c.player && typeOf(*b).terraform && b->type && (!c.building || skill(c.player, POverdrive))) buildings_[static_cast<size_t>(b - buildings_.data())].boost = c.building != 0;
        return;
    }
    if (c.type == CommandType::Order) { orderOffer(c.player, c.building); return; }
    if (c.type == CommandType::Ship && c.building == 2) { launch(c.player); return; }
    if (c.type == CommandType::Ship) { colonies_[c.player].shipRest = c.building ? 1 : 0; return; }
    if (c.type == CommandType::Advance) {
        if (canAdvance(c.player) != Blocked::No) return;
        Colony& col = colonies_[c.player];
        pay(c.player, data_.ages[col.age + 1u].cost);
        col.advancing = std::max(1, data_.ages[col.age + 1u].ticks);
        return;
    }
    if (c.type == CommandType::Research) {
        if (canResearch(c.player, c.object) != Blocked::No) return;
        pay(c.player, data_.techs[c.object].cost);
        colonies_[c.player].tech = static_cast<i32>(c.object);
        colonies_[c.player].techDone = 0;
        return;
    }
    if (c.type == CommandType::Train) {
        const Building* b = findBuilding(c.object);
        if (!b || b->owner != c.player || !b->done || !(typeOf(*b).garage || typeOf(*b).drones || typeOf(*b).harbour) || b->queue >= 5 || !affords(c.player, unitCost(typeOf(*b)))) return;
        if (typeOf(*b).harbour && boatRoom(*b) <= 0) return;
        const bool drones = typeOf(*b).drones;
        if (!typeOf(*b).harbour && fleet(c.player, drones) >= (drones ? data_.colony.droneMost : data_.colony.roverMost)) return;
        pay(c.player, unitCost(typeOf(*b)));
        buildings_[static_cast<size_t>(b - buildings_.data())].queue++;
        return;
    }
    if (c.type == CommandType::Move || c.type == CommandType::Stop) {
        for (size_t i : who) { Work& w = units_[i].work; w = Work{Job::None, Phase::Go, 0, 0, 0, 0, w.cargoKind, w.cargo, w.boarding}; }
    } else if (c.type == CommandType::Gather) {
        const Deposit* d = findDeposit(c.object);
        if (d && d->amount > 0 && !d->extractor && explored(c.player, d->pos)) for (size_t i : who) giveGather(units_[i], d->id);
    } else if (c.type == CommandType::Build) {
        const Building* b = findBuilding(c.object);
        if (b && (b->owner == c.player || team_) && !b->done) { for (size_t i : who) if (!flies(units_[i]) || crews) giveBuild(units_[i], b->id); } // drones go on with what they do
        else if (b && b->owner == c.player && typeOf(*b).dropOff) for (size_t i : who) { // finished stores: bring the load here
            Unit& u = units_[i];
            if (!u.work.cargo) continue;
            u.work.job = Job::Gather;
            u.work.phase = Phase::Home;
            u.work.deposit = u.work.building = 0;
            sendTo(u, b->id);
        }
        else if (b && team_ && typeOf(*b).dropOff) for (size_t i : who) if (!flies(units_[i]) && units_[i].work.cargo) giveHaul(units_[i], b->id, units_[i].work.cargoKind, true); // a present
    } else if (c.type == CommandType::Place) {
        if (c.building == 0 || c.building >= data_.buildings.size()) return;
        const Placing ok = canPlace(c.player, c.building, c.target, false, c.turn & 3);
        if (ok != Placing::Ok) { tell(EventType::Refused, c.player, 0, static_cast<u8>(ok)); return; }
        const bool kit = kitFor(c.player, c.building);
        if (kit) colonies_[c.player].kits[KReactor]--;
        else if (!sandbox_) pay(c.player, data_.buildings[c.building].cost);
        addBuilding(c.player, c.building, snap(c.building, c.target), c.turn, sandbox_);
        buildings_.back().kit = kit;
        const u32 id = buildings_.back().id;
        if (!sandbox_) for (size_t i : who) if (!flies(units_[i]) || crews) giveBuild(units_[i], id);
    } else if (c.type == CommandType::Demolish) {
        const Building* b = findBuilding(c.object);
        if (!b || b->owner != c.player || b->type == 0) return;
        Colony& col = colonies_[c.player];
        // All of it back while nothing was built yet, half afterwards
        if (b->kit && !b->progress && !b->done) col.kits[KReactor]++; // packed up again
        for (size_t r = 0; r < kResources; r++) col.stock[r] += (b->kit ? 0 : typeOf(*b).cost[r] * kSupply / (b->progress ? 2 : 1)) + unitCost(typeOf(*b))[r] * kSupply * b->queue; // rovers on order in full
        for (Deposit& d : deposits_) if (d.extractor == b->id) d.extractor = 0;
        const u32 id = b->id;
        buildings_.erase(buildings_.begin() + (b - buildings_.data()));
        std::erase_if(harbours_, [&](const Harbour& h) { return h.building == id; });
        std::erase_if(airfields_, [&](const Airfield& f) { return f.building == id; });
        for (Unit& u : units_) {
            if (u.work.job == Job::Build && u.work.building == id) nextBuild(u);
            else if (u.work.job == Job::Gather && u.work.site == id) bringHome(u);
            else if (u.work.job == Job::Haul && (u.work.building == id || u.work.site == id)) {
                const Building* to = u.work.building == id ? storeOf(c.player, u.pos) : findBuilding(u.work.building);
                if (to) giveHaul(u, to->id, u.work.cargoKind, u.work.phase >= Phase::Home); else goOn(u);
            }
        }
        buildingsChanged();
    }
}

void Sim::giveGather(Unit& u, u32 deposit) {
    u.work.job = Job::Gather;
    u.work.deposit = deposit;
    u.work.building = 0;
    // A different load on board goes home first, or is dropped if the stores have no room for it
    if (const Colony& c = colonies_[u.owner]; u.work.cargo && u.work.cargoKind != findDeposit(deposit)->kind && c.stock[u.work.cargoKind] >= (c.capacity - 1) * kSupply) u.work.cargo = 0;
    if (u.work.cargo >= loadSize(u) || (u.work.cargo && u.work.cargoKind != findDeposit(deposit)->kind)) bringHome(u);
    else backToDeposit(u);
}
void Sim::giveBuild(Unit& u, u32 building) {
    if (u.work.job != Job::Gather && u.work.job != Job::Build) u.work.deposit = 0;
    u.work.job = Job::Build;
    u.work.building = building;
    u.work.phase = Phase::Go;
    sendTo(u, building);
}

// ---- rovers at work ---------------------------------------------------------------
Vec2i Sim::sitePos(u32 site, i32& reach) const {
    if (site & kDepositSite) { reach = 20 * kMetre; return findDeposit(site & ~kDepositSite)->pos; }
    const Building* b = findBuilding(site);
    if (!b) { reach = 0; return {}; }
    reach = typeOf(*b).size * kCellSize / 2 + 17 * kMetre;
    return b->pos;
}
bool Sim::atSite(const Unit& u) const {
    i32 reach = 0;
    const Vec2i p = sitePos(u.work.site, reach);
    return dist(u.pos, p) <= reach;
}

// Parking places round a site, nearest first.
const std::vector<Vec2i>& Sim::spots(u32 site) {
    const auto it = spots_.find(site);
    if (it != spots_.end()) return it->second;
    i32 reach = 0;
    const Vec2i p = sitePos(site, reach);
    const auto field = fields_.get(terrain_, terrain_.nearestInRegion(p, terrain_.mainRegion()));
    std::vector<Vec2i> out;
    for (const Vec2i& s : arrivalSlots(*field, p, {kDirOne, 0}, 40, 2 * data_.units[0].radius + cm(140)))
        if (dist(s, p) < reach - 3 * kMetre && (!(site & kDepositSite) || dist(s, p) > 5 * kMetre) && terrain_.passableAt(s)) out.push_back(s);
    if (out.empty()) out.push_back(Terrain::cellCentre(field->goal()));
    return spots_[site] = std::move(out);
}

void Sim::sendTo(Unit& u, u32 site) {
    u.work.site = site;
    u.work.timer = 0;
    i32 reach = 0;
    const Vec2i p = sitePos(site, reach);
    if (flies(u)) { flyToSite(u, p); return; }
    const auto& all = spots(site);
    // The least taken place; the nearest to this rover among equals
    std::vector<i32> taken(all.size(), 0);
    for (const Unit& o : units_) if (o.id != u.id && o.work.site == site && o.work.job != Job::None)
        for (size_t k = 0; k < all.size(); k++) taken[k] += o.slot == all[k];
    size_t best = 0;
    for (size_t k = 1; k < all.size(); k++)
        if (taken[k] < taken[best] || (taken[k] == taken[best] && dist2(all[k], u.pos) < dist2(all[best], u.pos))) best = k;
    u.slot = all[best];
    u.field = fields_.get(terrain_, terrain_.nearestInRegion(p, terrain_.mainRegion()));
    u.state = UnitState::Moving;
    u.bestDistance = INT32_MAX;
    u.stuckTicks = 0;
    u.aiming = false;
    u.trades = 0;
    u.order = nextOrder_++;
}

void Sim::bringHome(Unit& u) {
    u.work.phase = Phase::Home;
    if (const Building* best = storeOf(u.owner, u.pos)) sendTo(u, best->id);
    else u.work.job = Job::None;
}
const Building* Sim::storeOf(u8 player, Vec2i near) const {
    const Building* best = nullptr;
    for (const Building& b : buildings_)
        if (b.done && b.owner == player && typeOf(b).dropOff && (!best || dist2(b.pos, near) < dist2(best->pos, near))) best = &b;
    return best;
}

// ---- helping partners ---------------------------------------------------------------
void Sim::giveHaul(Unit& u, u32 store, Resource kind, bool asItIs) {
    Work& w = u.work;
    if (w.job == Job::None) w.deposit = 0;
    const Building* own = storeOf(u.owner, u.pos);
    if (!asItIs && !own) return;
    if (!asItIs && w.cargo && w.cargoKind != kind) { // that goes into the own stores first, as far as there is room
        Colony& c = colonies_[u.owner];
        c.stock[w.cargoKind] += std::min(i64(w.cargo), std::max<i64>(0, c.capacity * kSupply - c.stock[w.cargoKind]) / kSupply) * kSupply;
        w.cargo = 0;
    }
    w.job = Job::Haul;
    w.building = store;
    w.cargoKind = kind;
    w.phase = asItIs || w.cargo >= loadSize(u) ? Phase::Home : Phase::Go;
    sendTo(u, w.phase == Phase::Home ? store : own->id);
}
void Sim::goOn(Unit& u) {
    u.work.job = Job::Gather;
    u.work.building = 0;
    if (u.work.cargo || !u.work.deposit) bringHome(u); else backToDeposit(u);
}
void Sim::stepHaul(Unit& u) {
    Work& w = u.work;
    const Building* to = findBuilding(w.building);
    if (!to) { goOn(u); return; }
    if (w.phase == Phase::Load) {
        Colony& c = colonies_[u.owner];
        const i32 take = static_cast<i32>(std::clamp<i64>(c.stock[w.cargoKind] / kSupply, 0, std::max(0, loadSize(u) - w.cargo)));
        c.stock[w.cargoKind] -= take * kSupply;
        w.cargo += take;
        if (!w.cargo) { goOn(u); return; } // nothing left to give
        w.phase = Phase::Home;
        sendTo(u, w.building);
        return;
    }
    Colony& c = colonies_[to->owner];
    const i32 put = static_cast<i32>(std::min<i64>(std::max<i64>(0, c.capacity * kSupply - c.stock[w.cargoKind]) / kSupply, w.cargo));
    c.stock[w.cargoKind] += put * kSupply;
    w.cargo -= put;
    if (put) tell(EventType::Supplied, to->owner, static_cast<u32>(put), static_cast<u8>(w.cargoKind + 4 * u.owner));
    goOn(u); // what they have no room for comes back
}
void Sim::backToDeposit(Unit& u) {
    const Deposit* d = findDeposit(u.work.deposit);
    if (d && (d->amount <= 0 || d->extractor)) { // used up: carry on at the nearest of the same kind
        const Deposit* next = nullptr;
        for (const Deposit& o : deposits_)
            if (o.kind == d->kind && o.amount > 0 && !o.extractor && explored(u.owner, o.pos) && dist(o.pos, d->pos) < 200 * kMetre && (!next || dist2(o.pos, d->pos) < dist2(next->pos, d->pos))) next = &o;
        d = next;
    }
    if (!d) { u.work.job = Job::None; u.work.deposit = 0; return; }
    u.work.job = Job::Gather;
    u.work.deposit = d->id;
    u.work.phase = Phase::Go;
    sendTo(u, d->id | kDepositSite);
}
void Sim::nextBuild(Unit& u) {
    recall(u);
    const Building* const last = findBuilding(u.work.building);
    const u8 whose = last ? last->owner : u.owner; // who helps a partner stays until all there is done
    const Building* best = nullptr;
    for (const Building& b : buildings_)
        if (!b.done && b.owner == whose && dist(b.pos, u.pos) < 90 * kMetre && (!best || dist2(b.pos, u.pos) < dist2(best->pos, u.pos))) best = &b;
    if (best) { giveBuild(u, best->id); return; }
    if (whose != u.owner) { goOn(u); return; }
    u.work.building = 0;
    u.work.job = Job::None;
    if (!u.work.deposit) { if (u.state == UnitState::Moving) { u.state = UnitState::Idle; u.speed = 0; u.field.reset(); } return; }
    u.work.job = Job::Gather;
    if (u.work.cargo) bringHome(u); else backToDeposit(u);
}

void Sim::stepWorker(Unit& u) {
    Work& w = u.work;
    if (u.grounded) return;
    const auto stop = [&] { u.state = UnitState::Idle; u.speed = 0; u.stuckTicks = 0; u.field.reset(); };
    if (w.phase == Phase::Go || w.phase == Phase::Home) {
        if (w.job == Job::Gather && w.phase == Phase::Go) {
            const Deposit* d = findDeposit(w.deposit);
            if (!d || d->amount <= 0 || d->extractor) { if (w.cargo) bringHome(u); else { backToDeposit(u); if (w.job == Job::None) stop(); } return; }
        }
        // "Stopped" is not "arrived": a rover may have given up in a crowd. Close counts, else try again.
        if (u.state == UnitState::Moving && !(u.stuckTicks > kTicksPerSecond && atSite(u))) return;
        if (atSite(u)) {
            stop();
            w.phase = w.phase == Phase::Go ? Phase::Load : Phase::Unload;
            w.timer = w.phase == Phase::Unload || w.job == Job::Haul ? data_.colony.unloadTicks : w.job == Job::Build ? 0 : flies(u) ? data_.colony.droneLoadTicks : data_.colony.loadTicks;
        } else if (++w.timer > 2 * kTicksPerSecond) sendTo(u, w.site);
        return;
    }
    // Drones charge while they hover at work, so too little power slows them down like everything else
    if (const i64 pace = colonies_[u.owner].speed; flies(u) && pace < 1000 && i64(tick_) * pace / 1000 == (i64(tick_) + 1) * pace / 1000) return;
    if (w.phase == Phase::Load && w.job == Job::Build) {
        const auto it = std::lower_bound(buildings_.begin(), buildings_.end(), w.building, [](const Building& b, u32 v) { return b.id < v; });
        if (it == buildings_.end() || it->id != w.building || it->done) { nextBuild(u); return; }
        u.heading = normalize(i64(it->pos.x) - u.pos.x, i64(it->pos.y) - u.pos.y);
        if (w.timer < kCrewWalk) { w.timer++; return; }          // the crew walks over
        if (!flies(u) && slowed(u)) return;
        it->progress += 100 + colonies_[u.owner].perks[PBuild];
        if (it->progress < typeOf(*it).buildTicks * 100) return;
        it->done = true;
        it->hurt = false;
        stepBeside();
        tell(EventType::Finished, it->owner, it->id);
        nextBuild(u);
        return;
    }
    if (w.job == Job::Haul) { if (--w.timer <= 0) stepHaul(u); return; }
    if (w.phase == Phase::Load) {
        Deposit& d = deposits_[w.deposit - 1];
        if (d.extractor || d.amount <= 0) { // someone else took the last of it
            recall(u);
            if (w.cargo) bringHome(u); else { backToDeposit(u); if (w.job == Job::None) stop(); }
            return;
        }
        if (!flies(u) && slowed(u)) return;
        w.timer--;
        // Each person makes two trips; the load grows as each one gets back
        const i32 half = data_.colony.loadTicks / 2;
        const i32 left = flies(u) ? w.timer <= 0 : w.timer == half + kCrewGap ? 4 : w.timer == half ? 3 : w.timer == kCrewGap ? 2 : w.timer <= 0 ? 1 : 0;
        if (left) {
            if (!w.cargo) w.cargoKind = d.kind;
            const i32 room = std::max(0, loadSize(u) * loadPct(d) / 100 - w.cargo), take = std::min((room + left - 1) / left, d.amount);
            w.cargo += take;
            d.amount -= take;
            if (take && !d.amount) tell(EventType::DepositEmpty, u.owner, d.id);
        }
        if (w.timer <= 0) { if (w.cargo) bringHome(u); else backToDeposit(u); }
        return;
    }
    if (--w.timer > 0) return;
    {
        Colony& c = colonies_[u.owner];
        const i64 room = std::max<i64>(0, c.capacity * kSupply - c.stock[w.cargoKind]) / kSupply;
        const i32 put = static_cast<i32>(std::min<i64>(room, w.cargo));
        c.stock[w.cargoKind] += put * kSupply;
        w.cargo -= put;
        if (w.cargo) { w.timer = kTicksPerSecond; return; } // full: wait here
        backToDeposit(u);
    }
}

Amounts Sim::makes(const Building& b) const {
    const BuildingType& t = typeOf(b);
    const Deposit* d = findDeposit(b.deposit);
    if (!d || d->kind == Ice) return t.make;
    Amounts a{};
    a[d->kind] = t.make[Ice] * skill(b.owner, PPits) / 100;
    return a;
}

// ---- power, oxygen, people --------------------------------------------------------
constexpr i64 kRestart = 5; // units
void Sim::stepEconomy(Colony& c, u8 player) {
    c.foodCapacity = c.foodMake = c.buildings = c.arrivePct = 0;
    c.energyCapacity = 0;
    c.capacity = c.oxygenCapacity = c.housing = c.crew = c.powerMake = c.powerUse = c.oxygenMake = 0;
    c.perks = {};
    for (size_t i = 0; i < data_.techs.size(); i++) if (c.has(i)) c.perks[data_.techs[i].effect] += data_.techs[i].percent;
    if (c.crews) c.perks[PSeals] += 1;
    const i32 stormPct = sunPercent(c), heat = heatPct(), farms = brings(FHarvest) ? data_.window.forecasts[FHarvest].amount : 100;
    i64 solar = 0;
    const bool dark = night(), airDone = breathable(), planes = airportOf(player);
    bool changed = false; // trees have grown beside a home
    for (Building& b : buildings_) if (b.owner == player && b.done && b.linked) {
        const BuildingType& t = typeOf(b);
        c.buildings += b.type != 0; c.foodCapacity += t.foodStore; c.energyCapacity += t.battery * i64(60 * kTicksPerSecond) * 1000 * (100 + c.perks[PBattery]) / 100;
        solar += t.solar;
        if (t.housing && c.perks[PGarden] && (tick_ + b.id) % kTicksPerSecond == 0) if (const bool green = b.type && greenAt(footprint(b)); green != b.green) { b.green = green; changed = true; }
        c.capacity += t.store; c.oxygenCapacity += t.oxygenStore; c.housing += homesIn(b); c.powerMake += t.powerMake;
    }
    if (changed) stepBeside();
    c.powerMake += static_cast<i32>(solar * sunlight() / 1000 * stormPct / 100 * (100 + c.perks[PSolar]) / 100);
    // Who can run? Crews go to the oldest buildings first.
    // Buildings leave everyone two minutes of drinking water.
    const std::array<i64, kResources> spareStock{c.stock[Ice] - i64(c.people) * data_.colony.waterUse * 2 * kSupply, c.stock[Regolith], c.stock[Metals]};
    c.taught = c.cared = 0;
    const i32 saveSoil = soilKept(player);
    std::array<i32, 3> kinds{}; // what farms, orchards and boats can bring a minute; also while the stores are full or a storm keeps the boats in
    for (Building& b : buildings_) {
        if (b.owner != player || !b.done) continue;
        const BuildingType& t = typeOf(b);
        // What has stopped waits until there is a little more than the limit, or it would start and stop at every step
        const Running was = b.running;
        const auto more = [&](Running why) { return was == why ? kRestart * kSupply : 0; };
        b.running = Running::Working;
        if (!b.linked) { b.running = Running::Cut; continue; }
        const Deposit* d = findDeposit(b.deposit);
        const Harbour* const port = t.harbour ? harbour(b.id) : nullptr;
        const i32 boats = port ? port->boats : 0, crew = t.crew + boats;
        if (d && d->amount <= 0) { b.running = Running::Empty; continue; }
        if ((t.lab && c.tech < 0) || ((t.garage || t.drones || (t.harbour && !boats)) && !b.queue) || (airDone && t.terraform && b.type) || (planes && t.arrivePct && !t.airport)) { b.running = Running::Resting; continue; } // atmosphere plants have done their work
        if (c.crew + crew > c.people) { b.running = Running::NoCrew; continue; }
        c.crew += crew;
        bool input = true;
        // Something that makes both air and food stops only when both are full
        const i64 full = was == Running::Full ? 95 : 100, reserve = was == Running::Saving ? 8 : 9; // percent; half minutes
        const bool airFull = c.oxygen >= c.oxygenCapacity * kSupply * full / 100, foodFull = !t.foodMake || !data_.colony.foodUse || c.food >= c.foodCapacity * kSupply * full / 100;
        bool room = !(t.oxygenMake && airFull && foodFull) && !(t.orchard() && c.food >= (c.foodCapacity * kSupply - i64(c.people) * data_.colony.foodUse * 1000) * full / 100) && !(port && !b.queue && c.food >= c.foodCapacity * kSupply * full / 100);
        const Amounts make = makes(b);
        for (size_t r = 0; r < kResources; r++) {
            if (t.use[r] && spareStock[r] < t.use[r] * i64(1000) + more(Running::NoInput)) input = false;
            if (make[r] && c.stock[r] >= c.capacity * kSupply - more(Running::Full)) room = false;
        }
        if (!room) b.running = Running::Full;
        else if (!input) b.running = Running::NoInput;
        else if (t.use[Regolith] && c.stock[Regolith] < saveSoil * kSupply + more(Running::Saving)) b.running = Running::Saving;
        else if ((t.oxygenMake || t.foodMake) && c.stock[Ice] < data_.colony.saveIce * kSupply + more(Running::Saving) && (breathable() || c.oxygen > i64(c.people) * data_.colony.oxygenUse * reserve * kSupply / 2) && c.food >= i64(c.people) * data_.colony.foodUse * reserve * kSupply / 2) b.running = Running::Saving;
        else { c.powerUse += t.powerUse * (t.terraform ? drive(b) : 100) / 100 + (dark ? t.heat * heat / 100 : 0); c.arrivePct += t.arrivePct; }
        if (b.running == Running::Working) { c.taught += t.teach; c.cared += t.care; }
        if (b.running != Running::NoInput) { kinds[t.orchard()] += t.foodMake * (100 + c.perks[PFood]) / 100 * (100 + b.fit) / 100; kinds[2] += boats * data_.colony.boatFood; }
    }
    if (data_.colony.dronePower) for (const Unit& u : units_) if (u.owner == player && flies(u) && u.work.job != Job::None && !u.grounded) c.powerUse += data_.colony.dronePower;
    // Too little power slows everything down by the same share.
    // Batteries fill with what is left over and step in first.
    const i64 spare = i64(c.powerMake - c.powerUse) * 1000;
    c.speed = 1000;
    if (spare >= 0 || c.energy >= -spare) c.energy = std::min(c.energyCapacity, c.energy + spare);
    else { c.speed = static_cast<i32>((i64(c.powerMake) * 1000 + c.energy) / c.powerUse); c.energy = 0; }
    for (Building& b : buildings_) {
        if (b.owner != player || !b.done || b.running != Running::Working) continue;
        const BuildingType& t = typeOf(b);
        const i32 times = t.terraform ? drive(b) : 100;
        const Amounts make = makes(b);
        i64 speed = c.speed;
        for (size_t r = 0; r < kResources; r++) if (t.use[r]) { // several users may share the last bit
            const i64 take = std::min(c.stock[r], t.use[r] * speed * times / 100);
            c.stock[r] -= take;
            if (take < t.use[r] * speed * times / 100) speed = take * 100 / (t.use[r] * times);
        }
        for (size_t r = 0; r < kResources; r++) if (make[r]) {
            i64 made = make[r] * speed * (100 + c.perks[PMining]) / 100 * (100 + b.fit) / 100;
            if (b.deposit) {
                // Take whole units from the ground each time the running total passes one
                Deposit& d = deposits_[b.deposit - 1];
                b.progress += static_cast<i32>(made);
                while (b.progress >= typeOf(b).buildTicks * 100 + kSupply && d.amount > 0) { b.progress -= static_cast<i32>(kSupply); d.amount--; if (!d.amount) tell(EventType::DepositEmpty, player, d.id); }
            }
            c.stock[r] = std::min(std::max(c.stock[r], c.capacity * kSupply), c.stock[r] + made);
        }
        breathe(c, t, speed * times / 100);
        if (const Harbour* h = t.harbour && !boatsIn() ? harbour(b.id) : nullptr) { const i64 made = i64(h->boats) * data_.colony.boatFood * speed; c.food = std::min(std::max(c.food, c.foodCapacity * kSupply), c.food + made); c.foodMake += static_cast<i32>(made / 1000); }
        if (t.foodMake) { const i64 made = t.foodMake * speed * (100 + c.perks[PFood]) / 100 * (100 + b.fit) / 100 * farms / 100; c.food = std::min(std::max(c.food, c.foodCapacity * kSupply), c.food + made); c.foodMake += static_cast<i32>(made / 1000); }
        if (t.oxygenMake) { const i64 made = t.oxygenMake * speed * (100 + b.fit) / 100; c.oxygen = std::min(std::max(c.oxygen, c.oxygenCapacity * kSupply), c.oxygen + made); c.oxygenMake += static_cast<i32>(made / 1000); }
    }
    stepLeaves(c, player);
    c.oxygenUse = breathable() ? 0 : static_cast<i32>(i64(c.people) * data_.colony.oxygenUse * (100 - std::min(90, c.perks[POxygen])) / 100);
    c.foodUse = static_cast<i32>(i64(c.people) * data_.colony.foodUse);
    c.food = std::max<i64>(0, c.food - i64(c.foodUse) * 1000);
    // A city that lacks something still keeps everybody, but nobody new comes
    c.foodOther = kinds[0] + kinds[1] + kinds[2] - *std::max_element(kinds.begin(), kinds.end());
    c.limit = INT32_MAX; c.waits = CNone;
    if (const ColonyParams& p = data_.colony; c.age >= p.cityAge) {
        const std::array<i32, 3> most{std::max(p.schoolFrom, c.taught), std::max(p.clinicFrom, c.cared), p.foodUse ? std::max(p.foodFrom, c.foodOther * 100 / (p.foodShare * p.foodUse)) : INT32_MAX};
        const size_t first = static_cast<size_t>(std::min_element(most.begin(), most.end()) - most.begin());
        c.limit = most[first];
        if (c.people >= c.limit) c.waits = static_cast<CityNeed>(CSchool + first);
    }
    c.stock[Ice] = std::max<i64>(0, c.stock[Ice] - i64(c.people) * data_.colony.waterUse * 1000);
    c.oxygen = std::max<i64>(0, c.oxygen - i64(c.oxygenUse) * 1000);
}

void Sim::stepColony() {
    stepClimate();
    stepWater();
    stepWindow();
    stepWeather();
    if (meteors()) stepMeteors();
    stepDrones();
    for (Unit& u : units_) { if (u.work.boarding) u.work.boarding--; if (u.work.job != Job::None) stepWorker(u); }
    const ColonyParams& p = data_.colony;
    for (size_t i = 0; i < colonies_.size(); i++) {
        Colony& c = colonies_[i];
        const u8 player = static_cast<u8>(i);
        if (c.out) continue;
        stepEconomy(c, player);
        // Needs. Homes without enough power get cold at night; the lander keeps its own few warm.
        const std::array<bool, kNeeds> met{c.oxygen > 0 || breathable(), !p.waterUse || c.stock[Ice] > 0, !p.foodUse || c.food > 0, !night() || c.speed >= 500 || c.people <= data_.buildings[0].housing};
        for (size_t n = 0; n < kNeeds; n++) {
            if (met[n] || !c.people) { c.lack[n] = 0; continue; }
            if (!c.lack[n]) tell(EventType::Lacking, player, 0, static_cast<u8>(n));
            c.lack[n]++;
            if (c.lack[n] >= p.grace[n] && (c.lack[n] - p.grace[n]) % p.lossTicks == 0) { c.people--; c.before.lost++; tell(EventType::Lost, player, 0, static_cast<u8>(n)); }
        }
        // Newcomers need a free bed, a safe reserve of oxygen (or air outside) and something to eat. If everyone is
        // lost, a relief crew comes with its own supplies, so a colony can always recover.
        const bool relief = c.people == 0;
        if (relief && match_ && !team_ && c.reliefs >= data_.match.relief) continue; // stepMatch ends this colony
        const bool welcome = relief || (c.people < std::min(c.housing, c.limit) && (breathable() || c.oxygen * 4 > c.oxygenCapacity * kSupply) && c.speed >= 500 && (!p.foodUse || c.food > i64(c.people) * kSupply) && met[NWater]);
        if (!relief) if (const Building* a = airportOf(player)) {
            if (a->running == Running::Working || airfield(a->id)->coming) { stepAirport(c, player, welcome); stepProgress(c, player); continue; }
            for (Airfield& f : airfields_) if (f.building == a->id) f.since++;
        }
        c.arriving = welcome ? c.arriving + (100 + c.arrivePct) * (100 + c.perks[PArrive]) / 100 : 0;
        if (c.arriving >= p.arriveTicks * 100) {
            c.arriving = 0;
            c.people += relief ? 2 : 1;
            c.reliefs += relief;
            if (relief) {
                c.oxygen = std::max(c.oxygen, p.startOxygen * kSupply / 2);
                c.food = std::max(c.food, p.startFood * kSupply / 2);
                c.stock[Ice] = std::max(c.stock[Ice], p.start[Ice] * kSupply / 2);
            }
            tell(EventType::Arrived, player);
        }
        stepProgress(c, player);
    }
    stepShip();
}

// ---- sky ------------------------------------------------------------------------------
i32 Sim::sunlight() const {
    const SkyParams& k = data_.sky;
    if (!k.dayTicks) return 1000;
    const i64 t = timeOfDay(), up = k.sunTicks;
    return t >= up ? 0 : static_cast<i32>(std::min<i64>(1000, 6400 * t * (up - t) / (up * up)));
}
void Sim::stepWeather() {
    const SkyParams& k = data_.sky;
    if (!k.dayTicks) return;
    if (tick_ + static_cast<u32>(k.warning) == weather_.from) tell(EventType::StormSoon, kNobody);
    if (tick_ == weather_.from) tell(EventType::StormBegan, kNobody);
    if (timeOfDay() == k.sunTicks) tell(EventType::Nightfall, kNobody);
    if (tick_ < weather_.to) return;
    tell(EventType::StormOver, kNobody);
    Rng r{weather_.rng};
    weather_.from = tick_ + static_cast<u32>(i64(std::max(k.gapMin, 1) + r.range(0, k.gapMax - k.gapMin)) * (1000 + data_.climate.calmPct * air() / 100) / 1000); // later as the air thickens
    weather_.to = weather_.from + static_cast<u32>(r.range(k.stormMin, k.stormMax));
    weather_.rng = r.state;
}
// Meteors come down near somebody's buildings, about equally often for every colony. The place is
// known a little earlier. Buildings that are hit must be repaired; the lander is built for worse.
void Sim::stepMeteors() {
    const SkyParams& k = data_.sky;
    Rng r{meteor_.rng};
    if (tick_ + static_cast<u32>(k.meteorWarning) == meteor_.at) {
        std::vector<Vec2i> homes, near;
        for (const Building& b : buildings_) if (b.type == 0 && !colonies_[b.owner].out) homes.push_back(b.pos);
        const u8 whose = static_cast<u8>(r.range(0, static_cast<i32>(colonies_.size()) - 1));
        for (const Building& b : buildings_) if (b.owner == whose && b.type != 0) near.push_back(b.pos);
        if (near.empty()) near = homes;
        Vec2i by = near.empty() ? terrain_.start() : near[static_cast<size_t>(r.range(0, static_cast<i32>(near.size()) - 1))];
        const Vec2i dense = window_.shower ? crowded(whose, r.range(0, 99)) : Vec2i{-1, -1}; // a shower finds where buildings stand closest
        const i32 off = dense.x >= 0 ? k.meteorRadius / 2 : 2 * k.meteorRadius, edge = kWorldSize - 20 * kMetre;
        if (dense.x >= 0) by = dense;
        meteor_.where = {std::clamp(by.x + r.range(-off, off), 20 * kMetre, edge), std::clamp(by.y + r.range(-off, off), 20 * kMetre, edge)};
        tell(EventType::MeteorSoon, kNobody);
    } else if (tick_ == meteor_.at) {
        for (Building& b : buildings_) {
            const BuildingType& t = typeOf(b);
            const Block f = footprint(b);
            const auto far = [&] { // from its edge, when it is long
                const Vec2i d{std::max(0, std::abs(meteor_.where.x - b.pos.x) - f.w * kCellSize / 2), std::max(0, std::abs(meteor_.where.y - b.pos.y) - f.h * kCellSize / 2)};
                return f.w == f.h ? dist(b.pos, meteor_.where) - t.size * kCellSize / 2 : dist(d, {0, 0});
            };
            if (b.type == 0 || !b.done || far() > k.meteorRadius) continue;
            b.done = false; b.hurt = true;
            b.running = Running::Site; // nothing goes on in it until it is repaired
            b.progress = t.buildTicks * (100 - k.meteorDamage);
            colonies_[b.owner].before.hurt++;
            tell(EventType::Damaged, b.owner, b.id);
        }
        stepBeside(); // nobody has anything of a ruin
        meteorPile();
        for (Unit& u : units_) if (dist(u.pos, meteor_.where) <= k.meteorRadius) u.work.cargo = 0; // rovers and drones are tough, but the load is gone
        tell(EventType::MeteorFell, kNobody);
        const i32 share = static_cast<i32>(colonies_.size());
        meteor_.at = tick_ + static_cast<u32>(std::max(r.range(k.meteorGapMin, k.meteorGapMax) / share, 2 * k.meteorWarning)); // where stays, for the picture
        if (window_.shower && --window_.shower) meteor_.at = tick_ + static_cast<u32>(k.meteorWarning * 3 / 2);
    } else return;
    meteor_.rng = r.state;
}
i32 Sim::topSpeed(const Unit& u) const {
    const Colony& c = colonies_[u.owner];
    i32 v = static_cast<i32>(i64(typeOf(u).speed) * (100 + c.perks[PSpeed]) / 100);
    if (!flies(u) && storm() && !c.perks[PSeals]) v = v * (100 - (100 - data_.sky.speedPct) * dustForce() / 100) / 100;
    if (!flies(u) && wetAt(u.pos) == Wet::River) v = v * data_.water.fordPct / 100;
    return v;
}
bool Sim::slowed(const Unit& u) const {
    if (colonies_[u.owner].perks[PSeals]) return false;
    return storm() ? tick_ % 2 && dustForce() > 50 : thunder() && static_cast<i32>(tick_ * 37 % 100) >= data_.climate.thunderWork;
}
i32 Sim::loadSize(const Unit& u) const { return flies(u) ? data_.colony.droneLoad : data_.colony.load * (100 + colonies_[u.owner].perks[PLoad]) / 100; } // carts are for crews

// ---- crews ----------------------------------------------------------------------------
CrewPose crewPose(const Work& w, i32 person, i32 loadTicks) {
    if (w.phase != Phase::Load || w.job == Job::None || w.job == Job::Haul) return {};
    if (w.job == Job::Build) {
        const i32 out = std::clamp((w.timer - person * 8) * 1000 / (kCrewWalk - 8), 0, 1000);
        return {out, out >= 1000 ? CrewPose::Working : CrewPose::Walking, false};
    }
    const i32 trip = loadTicks / 2, len = std::max(3, trip - kCrewGap), third = len / 3;
    const i32 t = (loadTicks - w.timer) % trip - person * kCrewGap;
    if (t <= 0 || t >= len) return {};
    if (t < third) return {t * 1000 / third, CrewPose::Walking, false};
    if (t < 2 * third) return {1000, CrewPose::Working, false};
    return {std::max(0, 1000 - (t - 2 * third) * 1000 / third), CrewPose::Walking, true};
}
void Sim::recall(Unit& u) {
    if (flies(u)) return; // nobody on board
    i32 out = 0;
    for (i32 k = 0; k < kCrew; k++) out = std::max(out, crewPose(u.work, k, data_.colony.loadTicks).out);
    if (!out) return;
    i32 reach = 0;
    const Vec2i p = sitePos(u.work.site, reach);
    const i64 way = reach ? std::clamp(dist(u.pos, p) - 4 * kMetre, 2 * kMetre, 14 * kMetre) : 8 * kMetre;
    u.work.boarding = std::max(u.work.boarding, std::min(kBoardMost, static_cast<i32>(way * out / 1000 * kTicksPerSecond / (6 * kMetre)) + 4)); // at a run
}

// ---- ages, research, rovers ---------------------------------------------------------------
bool Sim::affords(u8 player, const Amounts& cost) const {
    for (size_t r = 0; r < kResources; r++) if (colonies_[player].stock[r] < cost[r] * kSupply) return false;
    return true;
}
void Sim::pay(u8 player, const Amounts& cost) { for (size_t r = 0; r < kResources; r++) colonies_[player].stock[r] -= cost[r] * kSupply; }
Sim::Blocked Sim::canAdvance(u8 player) const {
    const Colony& c = colonies_[player];
    if (c.age + 1u >= data_.ages.size()) return Blocked::Last;
    if (c.advancing) return Blocked::Busy;
    const AgeType& a = data_.ages[c.age + 1u];
    if (air() < a.air) return Blocked::Air;
    if (c.buildings < a.buildings) return Blocked::Buildings;
    if (crowdOf(player, a) < crowdFor(a)) return Blocked::People;
    if (c.techCount() < a.techs) return Blocked::Techs;
    return affords(player, a.cost) ? Blocked::No : Blocked::Supplies;
}
Sim::Blocked Sim::canResearch(u8 player, size_t i) const {
    const Colony& c = colonies_[player];
    if (i >= data_.techs.size()) return Blocked::Last;
    const TechType& t = data_.techs[i];
    if (c.has(i)) return Blocked::Known;
    if (t.withdrawn) return Blocked::Withdrawn;
    if (t.closes >= 0 && c.has(static_cast<size_t>(t.closes))) return Blocked::Closed;
    if (t.age > c.age) return Blocked::Age;
    if (t.effect == POxygen && breathable()) return Blocked::Needless;
    if (t.after >= 0 && !c.has(static_cast<size_t>(t.after))) return Blocked::After;
    if (c.tech >= 0) return Blocked::Busy;
    bool lab = false;
    for (const Building& b : buildings_) lab = lab || (b.owner == player && b.done && b.linked && typeOf(b).lab);
    if (!lab) return Blocked::NoLab;
    return affords(player, t.cost) ? Blocked::No : Blocked::Supplies;
}
void Sim::stepProgress(Colony& c, u8 player) {
    if (c.advancing && !--c.advancing) { c.age++; tell(EventType::AgeReached, player, 0, c.age); }
    for (size_t i = 0; i < buildings_.size(); i++) {
        Building& b = buildings_[i];
        if (b.owner != player || b.running != Running::Working) continue;
        const BuildingType& t = typeOf(b);
        if (t.lab && c.tech >= 0) {
            c.techDone += c.guests ? c.speed * data_.window.offers[OGuests].amount / 100 : c.speed;
            if (c.techDone >= data_.techs[static_cast<size_t>(c.tech)].ticks * 1000) {
                c.techs |= u32(1) << c.tech;
                tell(EventType::TechDone, player, static_cast<u32>(c.tech));
                c.tech = -1;
                c.techDone = 0;
                stepBeside();
                if (skill(player, PCamps)) for (Building& o : buildings_) if (o.owner == player && !o.linked && typeOf(o).dropOff) o.linked = true;
            }
        }
        if (t.harbour && b.queue) {
            b.timer += c.speed;
            if (b.timer >= data_.colony.boatTicks * 1000) {
                b.timer = 0; b.queue--;
                for (Harbour& h : harbours_) if (h.building == b.id) h.boats++;
                tell(EventType::BoatBuilt, player, b.id);
            }
        }
        if ((t.garage || t.drones) && b.queue) {
            b.timer += c.speed;
            if (b.timer >= (t.drones ? data_.colony.droneTicks : data_.colony.roverTicks) * 1000) { b.timer = 0; b.queue--; spawnUnit(b); }
        }
    }
}
void Sim::spawnUnit(const Building& g) {
    Unit u;
    u.id = units_.back().id + 1;
    u.owner = g.owner;
    if (typeOf(g).drones) {
        u.type = data_.drone();
        u.pos = g.pos;
        u.state = UnitState::Moving; // not standing yet
        u.pos = u.slot = landingSpot(u);
        u.state = UnitState::Idle;
        units_.push_back(u);
        tell(EventType::RoverBuilt, g.owner, u.id, u.type);
        return;
    }
    // The nearest free place outside
    const i32 clear = 2 * typeOf(u).radius + cm(40);
    i64 best = INT64_MAX;
    const Vec2i k = Terrain::cellOf(g.pos);
    for (i32 y = -20; y <= 20; y++) for (i32 x = -20; x <= 20; x++) {
        if (k.x + x < 0 || k.y + y < 0 || k.x + x >= kCells || k.y + y >= kCells) continue;
        const i32 cell = Terrain::cellIndex(k.x + x, k.y + y);
        if (terrain_.region(cell) != terrain_.mainRegion()) continue;
        const Vec2i p = Terrain::cellCentre(cell);
        const i64 d = dist2(p, g.pos);
        if (d >= best) continue;
        bool free = true;
        for (const Unit& o : units_) free = free && (flies(o) || dist2(o.pos, p) >= i64(clear) * clear);
        if (free) { best = d; u.pos = p; }
    }
    if (best == INT64_MAX) u.pos = Terrain::cellCentre(terrain_.nearestInRegion(g.pos, terrain_.mainRegion()));
    u.slot = u.pos;
    u.heading = normalize(i64(u.pos.x) - g.pos.x, i64(u.pos.y) - g.pos.y);
    units_.push_back(u);
    tell(EventType::RoverBuilt, g.owner, u.id);
}

void Sim::hashColony(Hasher& h) const {
    for (const Unit& u : units_) {
        const Work& w = u.work;
        h.add(u64(w.job) | u64(w.phase) << 8 | u64(w.cargoKind) << 16 | u64(w.site) << 32);
        h.add(u64(w.deposit) | u64(w.building) << 32);
        h.add(w.timer); h.add(w.cargo); h.add(w.boarding);
    }
    h.add(u64(weather_.from) | u64(weather_.to) << 32); h.add(weather_.rng);
    if (meteors()) { h.add(u64(meteor_.at)); h.add(meteor_.where.x); h.add(meteor_.where.y); h.add(meteor_.rng); }
    hashRoads(h);
    hashAirports(h);
    hashShip(h);
    hashWindow(h);
    h.add(nextBuilding_ | u64(sandbox_) << 32);
    for (const Building& b : buildings_) {
        h.add(u64(b.id) | u64(b.owner) << 32 | u64(b.type) << 40 | u64(b.turn) << 48 | u64(b.done) << 56 | u64(b.linked) << 57 | u64(b.hurt) << 58 | u64(b.kit) << 59 | u64(b.green) << 60 | u64(b.boost) << 61);
        h.add(u64(b.pipeTo) | u64(b.deposit) << 32);
        h.add(b.pos.x); h.add(b.pos.y); h.add(b.progress); h.add(b.queue); h.add(b.timer);
    }
    for (const Deposit& d : deposits_) { h.add(u64(d.id) | u64(d.kind) << 32 | u64(d.amount) << 40); h.add(u64(d.extractor)); h.add(d.pos.x); h.add(d.pos.y); }
    for (const Colony& c : colonies_) {
        for (i64 s : c.stock) h.add(static_cast<u64>(s));
        h.add(static_cast<u64>(c.oxygen));
        h.add(static_cast<u64>(c.food)); h.add(static_cast<u64>(c.energy)); h.add(static_cast<u64>(c.techs));
        for (i32 v : c.lack) h.add(v);
        for (i32 v : {c.people, c.arriving, c.capacity, i32(c.age), c.advancing, c.tech, c.techDone}) h.add(v);
    }
    hashClimate(h);
    hashWater(h);
}
} // namespace rf
