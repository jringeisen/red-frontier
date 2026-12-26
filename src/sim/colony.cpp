#include "sim/sim.h"
#include <algorithm>

namespace rf {
const Building* Sim::findBuilding(u32 id) const {
    const auto it = std::lower_bound(buildings_.begin(), buildings_.end(), id, [](const Building& b, u32 v) { return b.id < v; });
    return it != buildings_.end() && it->id == id ? &*it : nullptr;
}
const Deposit* Sim::findDeposit(u32 id) const { return id && id <= deposits_.size() ? &deposits_[id - 1] : nullptr; }

// ---- start --------------------------------------------------------------------
void Sim::foundColony(u64 seed) {
    Rng rng{seed * 0x9E3779B97F4A7C15ull + 77}; // its own numbers, so maps stay the same as without a colony
    colonies_.resize(1);
    Colony& c = colonies_[0];
    for (size_t r = 0; r < kResources; r++) c.stock[r] = data_.colony.start[r] * kSupply;
    c.oxygen = data_.colony.startOxygen * kSupply;
    c.people = data_.colony.startPeople;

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
            for (i32 y = b.y; y <= b.y + b.size; y++) for (i32 x = b.x; x <= b.x + b.size; x++) { lo = std::min(lo, terrain_.vertex(x, y)); hi = std::max(hi, terrain_.vertex(x, y)); }
            if (hi - lo < bestRough) { bestRough = hi - lo; best = p; }
        }
    }
    addBuilding(0, 0, best, 0, true);

    // Deposits: one of each kind near the lander, the rest anywhere reachable
    const auto free = [&](Vec2i p, i32 apart) {
        if (p.x < 20 * kMetre || p.y < 20 * kMetre || p.x > kWorldSize - 20 * kMetre || p.y > kWorldSize - 20 * kMetre) return false;
        const Vec2i k = Terrain::cellOf(p);
        for (i32 y = -4; y <= 4; y++) for (i32 x = -4; x <= 4; x++) if (terrain_.region(Terrain::cellIndex(k.x + x, k.y + y)) != terrain_.mainRegion()) return false;
        for (const Deposit& d : deposits_) if (dist(d.pos, p) < apart) return false;
        return dist(p, st) > crowd + 12 * kMetre && dist(p, best) > 34 * kMetre;
    };
    const auto add = [&](Resource kind, Vec2i p, i32 amount) {
        const Vec2i k = Terrain::cellOf(p);
        deposits_.push_back({static_cast<u32>(deposits_.size() + 1), kind, {k.x * kCellSize, k.y * kCellSize}, amount, amount, 0});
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
    for (i32 i = 0; i < data_.colony.farDeposits; i++) for (i32 n = 0; n < 200; n++) {
        const Vec2i p{rng.range(0, kWorldSize - 1), rng.range(0, kWorldSize - 1)};
        if (!free(p, 60 * kMetre)) continue;
        add(static_cast<Resource>(i % kResources), p, data_.colony.farAmount);
        break;
    }
    stepEconomy(colonies_[0], 0);
}

// ---- placing ------------------------------------------------------------------
Vec2i Sim::snap(u8 type, Vec2i p) const {
    if (type < data_.buildings.size() && data_.buildings[type].onIce)
        for (const Deposit& d : deposits_) if (d.kind == Ice && dist(d.pos, p) < 14 * kMetre) return d.pos;
    p.x = std::clamp(p.x, 0, kWorldSize - 1);
    p.y = std::clamp(p.y, 0, kWorldSize - 1);
    return {(p.x + kCellSize / 2) / kCellSize * kCellSize, (p.y + kCellSize / 2) / kCellSize * kCellSize};
}

Placing Sim::canPlace(u8 player, u8 type, Vec2i want) const {
    const BuildingType& t = data_.buildings[type];
    const Vec2i p = snap(type, want);
    const Block b = footprint(type, p);
    if (b.x < 4 || b.y < 4 || b.x + b.size > kCells - 4 || b.y + b.size > kCells - 4) return Placing::Outside;
    if (t.onIce) {
        const Deposit* on = nullptr;
        for (const Deposit& d : deposits_) if (d.pos == p && d.kind == Ice && d.amount > 0 && !d.extractor) on = &d;
        if (!on) return Placing::NeedsIce;
    }
    for (i32 y = b.y; y < b.y + b.size; y++) for (i32 x = b.x; x < b.x + b.size; x++)
        if (terrain_.region(Terrain::cellIndex(x, y)) != terrain_.mainRegion()) return Placing::Occupied;
    i32 lo = INT32_MAX, hi = INT32_MIN;
    for (i32 y = b.y; y <= b.y + b.size; y++) for (i32 x = b.x; x <= b.x + b.size; x++) { lo = std::min(lo, terrain_.vertex(x, y)); hi = std::max(hi, terrain_.vertex(x, y)); }
    if (hi - lo > data_.colony.flat) return Placing::Uneven;
    if (!t.onIce) for (const Deposit& d : deposits_)
        if (d.amount > 0 && std::max(std::abs(d.pos.x - p.x), std::abs(d.pos.y - p.y)) < b.size * kCellSize / 2 + 9 * kMetre) return Placing::OnDeposit;
    bool first = true, near = false;
    for (const Building& o : buildings_) if (o.owner == player) { first = false; near = near || dist(o.pos, p) <= data_.colony.pipeRange; }
    if (!first && !near) return Placing::TooFar;
    if (!first && !sandbox_) for (size_t r = 0; r < kResources; r++) if (colonies_[player].stock[r] < t.cost[r] * kSupply) return static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r);
    // Must not cut a part of the map off. Only the plot and its margin may stop being drivable.
    Terrain after = terrain_;
    std::vector<Block> blocks{b};
    for (const Building& o : buildings_) blocks.push_back(footprint(o.type, o.pos));
    after.setBlocks(std::move(blocks));
    if (after.mainCells() < terrain_.mainCells() - (b.size + 9) * (b.size + 9)) return Placing::BlocksWay;
    return Placing::Ok;
}

void Sim::addBuilding(u8 player, u8 type, Vec2i p, u8 turn, bool done) {
    Building b;
    b.id = nextBuilding_++;
    b.owner = player; b.type = type; b.turn = turn & 3; b.pos = p;
    b.done = done;
    if (done) b.progress = data_.buildings[type].buildTicks;
    if (data_.buildings[type].onIce) for (Deposit& d : deposits_) if (d.pos == p) { d.extractor = b.id; b.deposit = d.id; }
    buildings_.push_back(b);
    buildingsChanged();
}

// Routes and pipes after a building appears or goes.
void Sim::buildingsChanged() {
    std::vector<Block> blocks;
    for (const Building& b : buildings_) blocks.push_back(footprint(b.type, b.pos));
    terrain_.setBlocks(std::move(blocks));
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

    // Everyone on the road gets a route over the new map
    const i32 main = terrain_.mainRegion();
    for (Unit& u : units_) {
        if (u.state != UnitState::Moving) continue;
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
    if (c.type == CommandType::Move || c.type == CommandType::Stop) {
        for (size_t i : who) { Work& w = units_[i].work; w = Work{Job::None, Phase::Go, 0, 0, 0, 0, w.cargoKind, w.cargo}; }
    } else if (c.type == CommandType::Gather) {
        const Deposit* d = findDeposit(c.object);
        if (d && d->amount > 0 && !d->extractor) for (size_t i : who) giveGather(units_[i], d->id);
    } else if (c.type == CommandType::Build) {
        const Building* b = findBuilding(c.object);
        if (b && b->owner == c.player && !b->done) for (size_t i : who) giveBuild(units_[i], b->id);
        else if (b && b->owner == c.player && typeOf(*b).dropOff) for (size_t i : who) { // finished stores: bring the load here
            Unit& u = units_[i];
            if (!u.work.cargo) continue;
            u.work.job = Job::Gather;
            u.work.phase = Phase::Home;
            u.work.deposit = u.work.building = 0;
            sendTo(u, b->id);
        }
    } else if (c.type == CommandType::Place) {
        if (c.building == 0 || c.building >= data_.buildings.size()) return;
        const Placing ok = canPlace(c.player, c.building, c.target);
        if (ok != Placing::Ok) { tell(EventType::Refused, c.player, 0, static_cast<u8>(ok)); return; }
        if (!sandbox_) for (size_t r = 0; r < kResources; r++) colonies_[c.player].stock[r] -= data_.buildings[c.building].cost[r] * kSupply;
        addBuilding(c.player, c.building, snap(c.building, c.target), c.turn, sandbox_);
        const u32 id = buildings_.back().id;
        if (!sandbox_) for (size_t i : who) giveBuild(units_[i], id);
    } else if (c.type == CommandType::Demolish) {
        const Building* b = findBuilding(c.object);
        if (!b || b->owner != c.player || b->type == 0) return;
        Colony& col = colonies_[c.player];
        // All of it back while nothing was built yet, half afterwards
        for (size_t r = 0; r < kResources; r++) col.stock[r] += typeOf(*b).cost[r] * kSupply / (b->progress ? 2 : 1);
        for (Deposit& d : deposits_) if (d.extractor == b->id) d.extractor = 0;
        const u32 id = b->id;
        buildings_.erase(buildings_.begin() + (b - buildings_.data()));
        for (Unit& u : units_) {
            if (u.work.job == Job::Build && u.work.building == id) nextBuild(u);
            else if (u.work.job == Job::Gather && u.work.site == id) bringHome(u);
        }
        buildingsChanged();
    }
}

void Sim::giveGather(Unit& u, u32 deposit) {
    u.work.job = Job::Gather;
    u.work.deposit = deposit;
    u.work.building = 0;
    // A different load on board goes home first
    if (u.work.cargo >= data_.colony.load || (u.work.cargo && u.work.cargoKind != findDeposit(deposit)->kind)) bringHome(u);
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
    const Building* best = nullptr;
    for (const Building& b : buildings_)
        if (b.done && b.owner == u.owner && typeOf(b).dropOff && (!best || dist2(b.pos, u.pos) < dist2(best->pos, u.pos))) best = &b;
    if (best) sendTo(u, best->id);
    else u.work.job = Job::None;
}
void Sim::backToDeposit(Unit& u) {
    const Deposit* d = findDeposit(u.work.deposit);
    if (d && (d->amount <= 0 || d->extractor)) { // used up: carry on at the nearest of the same kind
        const Deposit* next = nullptr;
        for (const Deposit& o : deposits_)
            if (o.kind == d->kind && o.amount > 0 && !o.extractor && dist(o.pos, d->pos) < 200 * kMetre && (!next || dist2(o.pos, d->pos) < dist2(next->pos, d->pos))) next = &o;
        d = next;
    }
    if (!d) { u.work.job = Job::None; u.work.deposit = 0; return; }
    u.work.job = Job::Gather;
    u.work.deposit = d->id;
    u.work.phase = Phase::Go;
    sendTo(u, d->id | kDepositSite);
}
void Sim::nextBuild(Unit& u) {
    const Building* best = nullptr;
    for (const Building& b : buildings_)
        if (!b.done && b.owner == u.owner && dist(b.pos, u.pos) < 90 * kMetre && (!best || dist2(b.pos, u.pos) < dist2(best->pos, u.pos))) best = &b;
    if (best) { giveBuild(u, best->id); return; }
    u.work.building = 0;
    u.work.job = Job::None;
    if (!u.work.deposit) { if (u.state == UnitState::Moving) { u.state = UnitState::Idle; u.speed = 0; u.field.reset(); } return; }
    u.work.job = Job::Gather;
    if (u.work.cargo) bringHome(u); else backToDeposit(u);
}

void Sim::stepWorker(Unit& u) {
    Work& w = u.work;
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
            w.timer = w.phase == Phase::Unload ? data_.colony.unloadTicks : data_.colony.loadTicks;
        } else if (++w.timer > 2 * kTicksPerSecond) sendTo(u, w.site);
        return;
    }
    if (w.phase == Phase::Load && w.job == Job::Build) {
        const auto it = std::lower_bound(buildings_.begin(), buildings_.end(), w.building, [](const Building& b, u32 v) { return b.id < v; });
        if (it == buildings_.end() || it->id != w.building || it->done) { nextBuild(u); return; }
        u.heading = normalize(i64(it->pos.x) - u.pos.x, i64(it->pos.y) - u.pos.y);
        if (++it->progress < typeOf(*it).buildTicks) return;
        it->done = true;
        tell(EventType::Finished, it->owner, it->id);
        nextBuild(u);
        return;
    }
    if (--w.timer > 0) return;
    if (w.phase == Phase::Load) {
        Deposit& d = deposits_[w.deposit - 1];
        if (!w.cargo) w.cargoKind = d.kind;
        const i32 take = std::min(data_.colony.load - w.cargo, d.extractor ? 0 : d.amount);
        w.cargo += take;
        d.amount -= take;
        if (take && !d.amount) tell(EventType::DepositEmpty, u.owner, d.id);
        if (w.cargo) bringHome(u); else backToDeposit(u);
    } else {
        Colony& c = colonies_[u.owner];
        const i64 room = std::max<i64>(0, c.capacity * kSupply - c.stock[w.cargoKind]) / kSupply;
        const i32 put = static_cast<i32>(std::min<i64>(room, w.cargo));
        c.stock[w.cargoKind] += put * kSupply;
        w.cargo -= put;
        if (w.cargo) { w.timer = kTicksPerSecond; return; } // full: wait here
        backToDeposit(u);
    }
}

// ---- power, oxygen, people --------------------------------------------------------
void Sim::stepEconomy(Colony& c, u8 player) {
    c.capacity = c.oxygenCapacity = c.housing = c.crew = c.powerMake = c.powerUse = c.oxygenMake = 0;
    for (const Building& b : buildings_) if (b.owner == player && b.done && b.linked) {
        const BuildingType& t = typeOf(b);
        c.capacity += t.store; c.oxygenCapacity += t.oxygenStore; c.housing += t.housing; c.powerMake += t.powerMake;
    }
    // Who can run? Crews go to the oldest buildings first.
    for (Building& b : buildings_) {
        if (b.owner != player || !b.done) continue;
        const BuildingType& t = typeOf(b);
        b.running = Running::Working;
        if (!b.linked) { b.running = Running::Cut; continue; }
        const Deposit* d = findDeposit(b.deposit);
        if (d && d->amount <= 0) { b.running = Running::Empty; continue; }
        if (c.crew + t.crew > c.people) { b.running = Running::NoCrew; continue; }
        c.crew += t.crew;
        bool input = true, room = !(t.oxygenMake && c.oxygen >= c.oxygenCapacity * kSupply);
        for (size_t r = 0; r < kResources; r++) {
            if (t.use[r] && c.stock[r] < t.use[r] * i64(1000)) input = false;
            if (t.make[r] && c.stock[r] >= c.capacity * kSupply) room = false;
        }
        if (!room) b.running = Running::Full;
        else if (!input) b.running = Running::NoInput;
        else c.powerUse += t.powerUse;
    }
    // Too little power slows everything down by the same share.
    c.speed = c.powerUse > c.powerMake ? static_cast<i32>(i64(1000) * c.powerMake / c.powerUse) : 1000;
    for (Building& b : buildings_) {
        if (b.owner != player || !b.done || b.running != Running::Working) continue;
        const BuildingType& t = typeOf(b);
        i64 speed = c.speed;
        for (size_t r = 0; r < kResources; r++) if (t.use[r]) { // several users may share the last bit
            const i64 take = std::min(c.stock[r], t.use[r] * speed);
            c.stock[r] -= take;
            if (take < t.use[r] * speed) speed = take / t.use[r];
        }
        for (size_t r = 0; r < kResources; r++) if (t.make[r]) {
            i64 made = t.make[r] * speed;
            if (b.deposit) {
                // Take whole units from the ground each time the running total passes one
                Deposit& d = deposits_[b.deposit - 1];
                b.progress += static_cast<i32>(made);
                while (b.progress >= typeOf(b).buildTicks + kSupply && d.amount > 0) { b.progress -= static_cast<i32>(kSupply); d.amount--; if (!d.amount) tell(EventType::DepositEmpty, player, d.id); }
            }
            c.stock[r] = std::min(std::max(c.stock[r], c.capacity * kSupply), c.stock[r] + made);
        }
        if (t.oxygenMake) { c.oxygen = std::min(std::max(c.oxygen, c.oxygenCapacity * kSupply), c.oxygen + t.oxygenMake * speed); c.oxygenMake += static_cast<i32>(t.oxygenMake * speed / 1000); }
    }
    c.oxygenUse = c.people * data_.colony.oxygenUse;
    c.oxygen = std::max<i64>(0, c.oxygen - i64(c.oxygenUse) * 1000);
}

void Sim::stepColony() {
    for (Unit& u : units_) if (u.work.job != Job::None) stepWorker(u);
    const ColonyParams& p = data_.colony;
    for (size_t i = 0; i < colonies_.size(); i++) {
        Colony& c = colonies_[i];
        const u8 player = static_cast<u8>(i);
        stepEconomy(c, player);
        if (c.oxygen > 0 || !c.people) c.airless = 0;
        else {
            if (!c.airless) tell(EventType::OxygenOut, player);
            c.airless++;
            if (c.airless >= p.graceTicks && (c.airless - p.graceTicks) % p.lossTicks == 0) { c.people--; tell(EventType::Lost, player); }
        }
        // Newcomers need a free bed and a safe reserve of oxygen. If everyone is lost, a relief
        // crew comes with its own oxygen, so a colony can always recover.
        const bool relief = c.people == 0;
        const bool welcome = relief || (c.people < c.housing && c.oxygen * 4 > c.oxygenCapacity * kSupply && c.speed >= 500);
        c.arriving = welcome ? c.arriving + 1 : 0;
        if (c.arriving >= p.arriveTicks) {
            c.arriving = 0;
            c.people += relief ? 2 : 1;
            if (relief) c.oxygen = std::max(c.oxygen, p.startOxygen * kSupply / 2);
            tell(EventType::Arrived, player);
        }
    }
}

void Sim::hashColony(Hasher& h) const {
    for (const Unit& u : units_) {
        const Work& w = u.work;
        h.add(u64(w.job) | u64(w.phase) << 8 | u64(w.cargoKind) << 16 | u64(w.site) << 32);
        h.add(u64(w.deposit) | u64(w.building) << 32);
        h.add(w.timer); h.add(w.cargo);
    }
    h.add(nextBuilding_ | u64(sandbox_) << 32);
    for (const Building& b : buildings_) {
        h.add(u64(b.id) | u64(b.owner) << 32 | u64(b.type) << 40 | u64(b.turn) << 48 | u64(b.done) << 56 | u64(b.linked) << 57);
        h.add(u64(b.pipeTo) | u64(b.deposit) << 32);
        h.add(b.pos.x); h.add(b.pos.y); h.add(b.progress);
    }
    for (const Deposit& d : deposits_) { h.add(u64(d.id) | u64(d.kind) << 32 | u64(d.amount) << 40); h.add(u64(d.extractor)); h.add(d.pos.x); h.add(d.pos.y); }
    for (const Colony& c : colonies_) {
        for (i64 s : c.stock) h.add(static_cast<u64>(s));
        h.add(static_cast<u64>(c.oxygen));
        h.add(c.people); h.add(c.airless); h.add(c.arriving); h.add(c.capacity);
    }
}
} // namespace rf
