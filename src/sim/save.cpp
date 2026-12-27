// The whole state to bytes and back. Everything that lasts from one step to the next is
// written out, also what hash() leaves out; only what follows from the rest is worked out anew.
#include "sim/bytes.h"
#include "sim/sim.h"

namespace rf {
template <class A> static void list(A& a, GameData& d, bool numbers) { // what a save or a shared match depends on
    const auto rest = [&](auto&... v) { if (numbers) (a(v), ...); };
    WorldParams& w = d.world;
    for (i32* v : {&w.hillHeight, &w.plateauHeight, &w.plateau2Height, &w.duneHeight, &w.craters, &w.craterMaxRadius, &w.boulders, &w.maxStep}) a(*v);
    rest(w.startRovers);
    each(a, d.units, 99, [&](A& b, UnitType& t) { b(t.id); rest(t.radius, t.speed, t.accel, t.sight, t.turnSin, t.turnCos); });
    each(a, d.buildings, 255, [&](A& b, BuildingType& t) {
        b(t.id); b(t.size);
        rest(t.buildTicks, t.powerMake, t.powerUse, t.crew, t.housing, t.store, t.oxygenStore, t.oxygenMake, t.age, t.solar, t.heat, t.battery, t.foodMake, t.foodStore, t.arrivePct, t.sight, t.terraform, t.cost, t.make, t.use, t.dropOff, t.onIce, t.garage, t.lab);
    });
    each(a, d.ages, 99, [&](A& b, AgeType& t) { b(t.id); rest(t.cost, t.ticks, t.buildings, t.people, t.techs); });
    each(a, d.techs, 32, [&](A& b, TechType& t) { b(t.id); rest(t.age, t.ticks, t.percent, t.after, t.effect, t.cost); });
    MatchParams& m = d.match;
    each(a, m.levels, 99, [&](A& b, RivalLevel& t) { b(t.id); rest(t.thinkTicks, t.gapTicks, t.rovers, t.plants, t.siteRovers); });
    rest(m.people, m.terraform, m.relief, m.sites, m.siteAge, m.siteRadius, m.claimTicks, m.holdTicks, m.apart, m.depositsPct);
    if (numbers) each(a, m.plan, 9999, [](A& b, u8& v) { b(v); });
    ColonyParams& c = d.colony;
    rest(c.start, c.startOxygen, c.startPeople, c.load, c.loadTicks, c.unloadTicks, c.nearAmount, c.farAmount, c.farDeposits, c.pipeRange, c.flat, c.startFood, c.oxygenUse, c.saveIce, c.saveRegolith, c.waterUse, c.foodUse, c.arriveTicks, c.lossTicks, c.grace, c.roverCost, c.roverTicks, c.roverMost);
    SkyParams& s = d.sky;
    rest(s.dayTicks, s.sunTicks, s.startTicks, s.firstStorm, s.gapMin, s.gapMax, s.stormMin, s.stormMax, s.warning, s.solarPct, s.speedPct);
    rest(s.meteorFirst, s.meteorGapMin, s.meteorGapMax, s.meteorWarning, s.meteorRadius, s.meteorDamage);
}
u64 GameData::digest(bool numbers) const { Writer w; GameData copy = *this; list(w, copy, numbers); return digestOf(w.out); }

template <class A> void archive(A& a, Command& c) {
    a(c.tick); a(c.player); a(c.type); a(c.target); a(c.object); a(c.building); a(c.turn);
    each(a, c.units, 4000, [](A& b, UnitId& id) { b(id); });
}
template <class A> void archive(A& b, Building& o) {
    b(o.id); b(o.owner); b(o.type); b(o.turn); b(o.pos); b(o.progress); b(o.done); b(o.linked); b(o.pipeTo); b(o.deposit); b(o.queue); b(o.timer); b(o.running); b(o.hurt);
}
template void archive(Writer&, Building&);
template void archive(Reader&, Building&);
template void archive(Writer&, Command&);
template void archive(Reader&, Command&);

template <class A> void Sim::archiveAll(A& a) {
    u32 version = kSaveVersion;
    a(version);
    if (version != kSaveVersion) throw std::runtime_error("it was saved by another version of the game");
    a(seed_); a(tick_); a(nextOrder_); a(sandbox_); a(match_); a(nextBuilding_);
    a(weather_.from); a(weather_.to); a(weather_.rng);
    a(meteor_.at); a(meteor_.where); a(meteor_.rng);
    std::vector<i32> goals;
    each(a, units_, 20000, [&](A& b, Unit& u) {
        b(u.id); b(u.owner); b(u.type); b(u.state); b(u.pos); b(u.heading); b(u.speed); b(u.slot); b(u.bestDistance); b(u.stuckTicks);
        b(u.aiming); b(u.aim); b(u.trades); b(u.aimRest); b(u.order);
        i32 goal = u.field ? u.field->goal() : -1;
        b(goal);
        goals.push_back(goal);
        Work& w = u.work;
        b(w.job); b(w.phase); b(w.deposit); b(w.building); b(w.site); b(w.timer); b(w.cargoKind); b(w.cargo); b(w.boarding);
    });
    each(a, pending_, 20000, [](A& b, Command& c) { archive(b, c); });
    each(a, buildings_, 20000, [](A& b, Building& o) { archive(b, o); });
    each(a, deposits_, 20000, [](A& b, Deposit& d) { b(d.id); b(d.kind); b(d.pos); b(d.amount); b(d.full); b(d.extractor); });
    each(a, colonies_, 4, [](A& b, Colony& c) {
        b(c.stock); b(c.oxygen); b(c.people); b(c.food); b(c.energy); b(c.lack); b(c.arriving); b(c.age); b(c.advancing); b(c.techs); b(c.tech); b(c.techDone);
        b(c.out); b(c.reliefs); b(c.terraform); b(c.holding);
        for (i32* v : {&c.capacity, &c.oxygenCapacity, &c.housing, &c.crew, &c.powerMake, &c.powerUse, &c.speed, &c.oxygenMake, &c.oxygenUse, &c.foodCapacity, &c.foodMake, &c.foodUse, &c.buildings, &c.arrivePct}) b(*v);
        b(c.energyCapacity); b(c.perks);
    });
    each(a, sites_, 99, [](A& b, KeySite& s) { b(s.pos); b(s.owner); b(s.claimant); b(s.claim); });
    each(a, sight_, 4, [](A& b, std::vector<u8>& s) { // long runs of the same value: count, value
        if constexpr (A::reading) {
            s.clear();
            while (s.size() < size_t(kFog) * kFog) { u16 n = 0; u8 v = 0; b(n); b(v); if (!n || v > 3 || s.size() + n > size_t(kFog) * kFog) throw std::runtime_error("bad data"); s.insert(s.end(), n, v); }
        } else for (size_t i = 0; i < s.size();) { u16 n = 0; u8 v = s[i]; while (i < s.size() && s[i] == v && n < 60000) { i++; n++; } b(n); b(v); }
    });
    each(a, brains_, 4, [](A& b, Brain& k) { b(k.player); b(k.level); b(k.step); b(k.wait); b(k.scouted); b(k.sent); b(k.rng); b(k.full); });
    a(result_.how); a(result_.winner); a(result_.tick);

    if constexpr (A::reading) {
        checkLoaded(goals);
        terrain_ = Terrain::generate(seed_, data_.world);
        if (hasColony()) blockGround();
        std::vector<i32> all;
        for (i32 g : goals) if (g >= 0) all.push_back(g);
        fields_.prepare(terrain_, std::move(all));
        for (size_t i = 0; i < units_.size(); i++) if (goals[i] >= 0) units_[i].field = fields_.get(terrain_, goals[i]);
    }
}

// Nothing in the file may point outside a list or the map.
void Sim::checkLoaded(const std::vector<i32>& goals) const {
    const auto must = [](bool ok) { if (!ok) throw std::runtime_error("bad data"); };
    const auto inMap = [](Vec2i p) { return p.x >= 0 && p.y >= 0 && p.x < kWorldSize && p.y < kWorldSize; };
    const auto someone = [&](u8 p) { return p == kNobody || p < colonies_.size(); };
    const auto site = [&](u32 id) { return !(id & kDepositSite) || findDeposit(id & ~kDepositSite); };
    must(!match_ || (sight_.size() == colonies_.size() && !colonies_.empty() && data_.match.levels.size()));
    for (size_t i = 0; i < deposits_.size(); i++) must(deposits_[i].id == i + 1 && deposits_[i].kind < kResources && inMap(deposits_[i].pos) && deposits_[i].full > 0);
    must(inMap(meteor_.where));
    u32 last = 0;
    for (const Building& b : buildings_) {
        must(b.id > last && b.id < nextBuilding_ && b.owner < colonies_.size() && b.type < data_.buildings.size() && b.running <= Running::Saving && inMap(b.pos));
        const Block f = footprint(b.type, b.pos);
        must(f.x >= 0 && f.y >= 0 && f.x + f.size <= kCells && f.y + f.size <= kCells);
        last = b.id;
    }
    last = 0;
    for (size_t i = 0; i < units_.size(); i++) {
        const Unit& u = units_[i];
        const Work& w = u.work;
        must(u.id > last && u.type < data_.units.size() && (colonies_.empty() || u.owner < colonies_.size()) && u.state <= UnitState::Moving && inMap(u.pos) && inMap(u.slot) && inMap(u.aim));
        must(std::abs(i64(u.heading.x)) <= 2 * kDirOne && std::abs(i64(u.heading.y)) <= 2 * kDirOne && goals[i] >= -1 && goals[i] < kCells * kCells && (u.state != UnitState::Moving || goals[i] >= 0));
        must(w.job <= Job::Build && w.phase <= Phase::Unload && w.cargoKind < kResources && site(w.site) && (!w.deposit || findDeposit(w.deposit)));
        must(w.job != Job::Gather || w.deposit || w.phase == Phase::Home || w.phase == Phase::Unload);
        last = u.id;
    }
    for (const Colony& c : colonies_) {
        must(c.age < std::max<size_t>(1, data_.ages.size()) && c.tech >= -1 && c.tech < static_cast<i32>(data_.techs.size()) && (data_.techs.size() >= 32 || !(c.techs >> data_.techs.size())));
        // Keep the people and research bonuses within sane limits, so the economy maths cannot overflow.
        must(c.people >= 0 && c.people <= 1000000 && c.advancing >= 0);
        for (i32 perk : c.perks) must(perk >= 0 && perk <= 100000);
    }
    for (const KeySite& s : sites_) must(inMap(s.pos) && someone(s.owner) && someone(s.claimant));
    for (const Brain& b : brains_) must(b.player < colonies_.size() && b.level < data_.match.levels.size());
    must(result_.how <= Win::Last && someone(result_.winner));
}

Bytes Sim::save() const { Writer w; const_cast<Sim*>(this)->archiveAll(w); return std::move(w.out); } // writing changes nothing
Sim Sim::load(GameData data, const Bytes& from) {
    Sim s;
    s.data_ = std::move(data);
    Reader r{from};
    s.archiveAll(r);
    if (!r.in.empty()) throw std::runtime_error("bad data");
    return s;
}
} // namespace rf
