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
    each(a, d.units, 99, [&](A& b, UnitType& t) { b(t.id); rest(t.radius, t.speed, t.accel, t.sight, t.turnSin, t.turnCos, t.flies); });
    each(a, d.buildings, 255, [&](A& b, BuildingType& t) {
        b(t.id); b(t.size);
        rest(t.buildTicks, t.powerMake, t.powerUse, t.crew, t.housing, t.store, t.oxygenStore, t.oxygenMake, t.age, t.solar, t.heat, t.battery, t.foodMake, t.foodStore, t.arrivePct, t.sight, t.terraform, t.cost, t.make, t.use, t.dropOff, t.onIce, t.atWater, t.garage, t.lab, t.drones, t.harbour, t.length, t.flat, t.airport, t.teach, t.care, t.launch, t.likesPct, t.loud, t.quiet);
        if (numbers) each(b, t.likes, 255, [](A& q, u8& v) { q(v); });
    });
    each(a, d.ages, 99, [&](A& b, AgeType& t) { b(t.id); rest(t.cost, t.ticks, t.buildings, t.people, t.techs, t.air, t.team); });
    each(a, d.techs, 32, [&](A& b, TechType& t) { b(t.id); rest(t.age, t.ticks, t.percent, t.after, t.effect, t.cost, t.closes, t.withdrawn); });
    MatchParams& m = d.match;
    each(a, m.levels, 99, [&](A& b, RivalLevel& t) { b(t.id); rest(t.thinkTicks, t.gapTicks, t.rovers, t.plants, t.siteRovers, t.drones); });
    rest(m.people, m.terraform, m.relief, m.sites, m.siteAge, m.siteRadius, m.claimTicks, m.holdTicks, m.apart, m.depositsPct);
    if (numbers) each(a, m.plan, 9999, [](A& b, u8& v) { b(v); });
    ColonyParams& c = d.colony;
    rest(c.start, c.startOxygen, c.startPeople, c.load, c.loadTicks, c.unloadTicks, c.nearAmount, c.farAmount, c.farDeposits, c.homeAmount, c.fieldDeposits, c.fieldNear, c.fieldFar, c.fieldFarPct, c.pipeRange, c.flat, c.beside, c.startFood, c.oxygenUse, c.saveIce, c.saveRegolith, c.saveSoilPct, c.waterUse, c.foodUse, c.arriveTicks, c.lossTicks, c.grace, c.roverCost, c.roverTicks, c.roverMost, c.droneCost, c.droneTicks, c.droneMost, c.droneLoad, c.droneLoadTicks, c.dronePower, c.boatCost, c.boatTicks, c.boatMost, c.boatFood, c.boatWater, c.boatShore, c.roadCost, c.flightTicks, c.flightSeats, c.flightCargo);
    rest(c.cityAge, c.schoolFrom, c.clinicFrom, c.foodFrom, c.foodShare);
    rest(c.ship.need, c.ship.rate, c.ship.crew, c.ship.boardTicks, c.ship.keep);
    SkyParams& s = d.sky;
    rest(s.dayTicks, s.sunTicks, s.startTicks, s.firstStorm, s.gapMin, s.gapMax, s.stormMin, s.stormMax, s.warning, s.solarPct, s.speedPct);
    ClimateParams& k = d.climate;
    rest(k.at, k.greenhouse, k.airMost, k.oxygenMost, k.reach, k.nightPct, k.rainPct, k.stormHarm, k.gapMin, k.gapMax, k.rainMin, k.rainMax, k.warning, k.thunderPct, k.rainSolar, k.thunderSolar, k.thunderWork, k.water, k.calmPct, k.weakPct, k.rivalGap, k.rivalMost);
    // Where lakes and rivers lie follows from these, so a save needs them too
    WaterParams& q = d.water;
    for (i32* v : {&q.lakes, &q.steps, &q.lakeMin, &q.lakeMax, &q.minDepth, &q.apart, &q.landPct, &q.cutOffPct, &q.rivers, &q.riverMin, &q.widthMin, &q.widthMax, &q.maxCut}) a(*v);
    rest(q.full, q.fordPct, q.landerDry, q.depositDry, q.siteDry, q.pumpReach);
    for (PlantType& t : k.plants) rest(t.growTicks, t.spreadTicks, t.share, t.air, t.oxygen, t.cost);
    const WindowParams& p = d.window;
    for (i32 v : {p.days, p.fromAge, p.each, p.twoAge, p.twoPct, p.roomAge}) rest(v);
    for (i32 v : p.pricePct) rest(v);
    for (const ForecastType& t : p.forecasts) { i32 x = t.age, y = t.amount; rest(x, y); }
    { i32 x = p.crowd.age, y = p.crowd.people, z = p.crowd.every, n = p.crowd.notice; rest(x, y, z, n); }
    for (OfferType& t : d.window.offers) rest(t.age, t.amount, t.more, t.price, t.pay, t.building);
    rest(s.meteorFirst, s.meteorGapMin, s.meteorGapMax, s.meteorWarning, s.meteorRadius, s.meteorDamage);
    if (numbers) each(a, d.regions, 32, [](A& b, RegionType& t) {
        b(t.id); b(t.stormGap); b(t.stormLength); b(t.stormSolar); b(t.sun); b(t.meteorGap); b(t.meteorMetals); b(t.riches); b(t.loads); b(t.pileLoad); b(t.orders); b(t.earlyCost); b(t.early); b(t.earlyAge); b(t.earthFrom); b(t.icePrice); b(t.metalsFrom);
        each(b, t.plan, 9999, [](A& q, u8& v) { q(v); });
    });
}
u64 GameData::digest(bool numbers) const {
    if (usual) return usual->digest(numbers); // in every region the same rules
    Writer w; GameData copy = *this; list(w, copy, numbers);
    return digestOf(w.out);
}
bool GameData::opens(u64 rules) const {
    if (digest(false) == rules) return true;
    // What came later stands behind the rest in the lists. Before the marina there were fifteen buildings, the lander among them ...
    GameData old = *this;
    if (old.techs.size() > 15) old.techs.resize(15); // before the forks
    if (old.digest(false) == rules) return true;
    if (old.ages.size() > 5) old.ages.resize(5); // before the space age
    if (old.buildings.size() > 20) old.buildings.resize(20);
    if (old.digest(false) == rules) return true;
    if (old.buildings.size() > 17) old.buildings.resize(17); // before the school
    if (old.digest(false) == rules) return true;
    if (old.buildings.size() > 16) old.buildings.resize(16); // before the airport
    if (old.digest(false) == rules) return true;
    if (old.buildings.size() > 15) old.buildings.resize(15);
    if (old.digest(false) == rules) return true;
    // ... and version 0.5.0 ended with the fourth age and its ten studies
    if (old.ages.size() > 4) old.ages.resize(4);
    if (old.techs.size() > 10) old.techs.resize(10);
    return old.digest(false) == rules;
}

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
    if ((version < 4 || version > kSaveVersion)) throw std::runtime_error("it was saved by another version of the game");
    a(seed_); a(tick_); a(nextOrder_); a(sandbox_); a(match_); a(nextBuilding_);
    if (version >= 9) a(team_);
    u8 region = version >= 15 ? data_.region : u8(0);
    if (version >= 15) a(region);
    if constexpr (A::reading) { if (region && region >= data_.regions.size()) throw std::runtime_error("bad data"); data_ = data_.in(region); }
    a(weather_.from); a(weather_.to); a(weather_.rng);
    a(meteor_.at); a(meteor_.where); a(meteor_.rng);
    Climate& k = climate_;
    a(k.air); a(k.water); a(k.rng); a(k.stages); a(k.shower.from); a(k.shower.to); a(k.shower.thunder);
    for (Leaves& l : k.leaves) { a(l.air); a(l.oxygen); a(l.squares); }
    bool squares = !k.plants.empty();
    a(squares);
    if constexpr (A::reading) if (squares) k.plants.resize(size_t(kFog) * kFog);
    for (size_t i = 0; i < k.plants.size();) { // long runs of the same: count, square
        Plant p = k.plants[i]; u16 n = 0;
        if constexpr (!A::reading) while (i + n < k.plants.size() && k.plants[i + n] == p) n++;
        a(n); a(p.kind); a(p.growth); a(p.owner);
        if (!n || i + n > k.plants.size()) throw std::runtime_error("bad data");
        for (; n; n--) k.plants[i++] = p;
    }
    each(a, wetPlaces_, kMostWaterPlaces, [](A& b, WaterPlace& p) { b(p.pos); b(p.radius); });
    each(a, wetNow_.lake, size_t(kMostLakes), [](A& b, u8& v) { b(v); });
    each(a, wetNow_.river, size_t(kMostRivers), [](A& b, u8& v) { b(v); });
    std::vector<i32> goals;
    each(a, units_, 20000, [&](A& b, Unit& u) {
        b(u.id); b(u.owner); b(u.type); b(u.state); b(u.pos); b(u.heading); b(u.speed); b(u.slot); b(u.bestDistance); b(u.stuckTicks);
        b(u.aiming); b(u.aim); b(u.trades); b(u.aimRest); b(u.order);
        i32 goal = u.field ? u.field->goal() : -1;
        b(goal);
        goals.push_back(goal);
        Work& w = u.work;
        b(w.job); b(w.phase); b(w.deposit); b(w.building); b(w.site); b(w.timer); b(w.cargoKind); b(w.cargo); b(w.boarding);
        b(u.grounded); b(u.rest);
    });
    each(a, pending_, 20000, [](A& b, Command& c) { archive(b, c); });
    each(a, buildings_, 20000, [&](A& b, Building& o) { archive(b, o); if (version >= 12) b(o.kit); if (version >= 13) { b(o.green); b(o.boost); } });
    each(a, deposits_, 20000, [](A& b, Deposit& d) { b(d.id); b(d.kind); b(d.pos); b(d.amount); b(d.full); b(d.extractor); });
    each(a, colonies_, 4, [&](A& b, Colony& c) {
        b(c.stock); b(c.oxygen); b(c.people); b(c.food); b(c.energy); b(c.lack); b(c.arriving); b(c.age); b(c.advancing); b(c.techs); b(c.tech); b(c.techDone);
        b(c.out); b(c.reliefs); b(c.terraform); b(c.holding);
        for (i32* v : {&c.capacity, &c.oxygenCapacity, &c.housing, &c.crew, &c.powerMake, &c.powerUse, &c.speed, &c.oxygenMake, &c.oxygenUse, &c.foodCapacity, &c.foodMake, &c.foodUse, &c.buildings, &c.arrivePct}) b(*v);
        b(c.energyCapacity);
        for (size_t i = 0; i < (version == 4 ? 10 : version < 13 ? 12 : c.perks.size()); i++) b(c.perks[i]); // version 4: there were ten
        if (version >= 10) { b(c.given); b(c.sent); b(c.boarding); b(c.shipRest); }
        if constexpr (std::is_same_v<std::remove_cvref_t<decltype(b)>, Reader>) // the ship may have needed more when the game was saved
            for (size_t i = 0; i < kShipParts; i++) c.given[i] = std::min(c.given[i], data_.colony.ship.need[i] * i64(kSupply));
        if (version >= 11) b(c.gone);
        if (version >= 12) {
            const size_t room = version < 13 ? 2 : kShipRoom;
            const auto each3 = [&](auto& v) { for (size_t i = 0; i < room; i++) b(v[i]); };
            b(c.offers); each3(c.ordered); each3(c.paid); b(c.kits); b(c.crews); b(c.guests); b(c.window);
            for (Report* r : {&c.report, &c.before}) { each3(r->came); each3(r->amount); b(r->people); b(r->buildings); b(r->lost); b(r->hurt); if (version >= 14) b(r->settled); }
        }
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
    if (version >= 12) { Window& w = window_; a(w.number); a(w.from); a(w.next); a(w.forecast); a(w.struck); a(w.shower); a(w.rng); if (version >= 14) a(w.crowd); }
    if (version >= 6) each(a, harbours_, 20000, [](A& b, Harbour& h) { b(h.building); b(h.lake); b(h.boats); });
    if (version >= 7) {
        std::vector<std::pair<u16, u8>> laid;     // square, whose
        for (size_t i = 0; i < roads_.size(); i++) if (roads_[i]) laid.emplace_back(static_cast<u16>(i), roads_[i]);
        each(a, laid, size_t(kFog) * kFog, [](A& b, std::pair<u16, u8>& r) { b(r.first); b(r.second); });
        if constexpr (A::reading) if (!laid.empty()) {
            roads_.assign(size_t(kFog) * kFog, 0);
            for (const auto& [square, whose] : laid) { if (square >= roads_.size() || !whose || whose > colonies_.size() || roads_[square]) throw std::runtime_error("bad data"); roads_[square] = whose; }
        }
    }

    if (version >= 8) each(a, airfields_, 20000, [](A& b, Airfield& f) { b(f.building); b(f.cargo); b(f.clock); b(f.coming); b(f.was); b(f.since); });

    if constexpr (A::reading) {
        checkLoaded(goals);
        terrain_ = Terrain::generate(seed_, data_.world);
        if (!wetPlaces_.empty()) plan_ = WaterPlan::make(terrain_, wetPlaces_, data_.water);
        if (!plan_.fits(wetNow_)) throw std::runtime_error("bad data");
        for (const Harbour& h : harbours_) if (static_cast<size_t>(h.lake) >= plan_.lakes().size()) throw std::runtime_error("bad data");
        if (hasColony()) { blockGround(); stepBeside(); }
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
    must(!team_ || match_);
    must(!match_ || (sight_.size() == colonies_.size() && !colonies_.empty() && data_.match.levels.size()));
    for (size_t i = 0; i < deposits_.size(); i++) must(deposits_[i].id == i + 1 && deposits_[i].kind < kResources && inMap(deposits_[i].pos) && deposits_[i].full > 0);
    must(inMap(meteor_.where) && climateSound());
    for (const WaterPlace& p : wetPlaces_) must(inMap(p.pos) && p.radius >= 0 && p.radius <= 200 * kMetre);
    u32 last = 0;
    for (const Building& b : buildings_) {
        must(b.id > last && b.id < nextBuilding_ && b.owner < colonies_.size() && b.type < data_.buildings.size() && b.running <= Running::Saving && inMap(b.pos));
        const Block f = footprint(b);
        must(f.x >= 0 && f.y >= 0 && f.x + f.w <= kCells && f.y + f.h <= kCells);
        last = b.id;
    }
    last = 0;
    for (size_t i = 0; i < units_.size(); i++) {
        const Unit& u = units_[i];
        const Work& w = u.work;
        must(u.id > last && u.type < data_.units.size() && (colonies_.empty() || u.owner < colonies_.size()) && u.state <= UnitState::Moving && inMap(u.pos) && inMap(u.slot) && inMap(u.aim) && inMap(u.rest));
        const bool flies = data_.units[u.type].flies; // drones have no route
        must(flies ? goals[i] < 0 && w.job != Job::Haul && !u.aiming && !w.boarding : !u.grounded);
        must(std::abs(i64(u.heading.x)) <= 2 * kDirOne && std::abs(i64(u.heading.y)) <= 2 * kDirOne && goals[i] >= -1 && goals[i] < kCells * kCells && (u.state != UnitState::Moving || flies || goals[i] >= 0));
        must(w.job <= Job::Haul && (w.job != Job::Haul || (team_ && findBuilding(w.building))) && w.phase <= Phase::Unload && w.cargoKind < kResources && site(w.site) && (!w.deposit || findDeposit(w.deposit)));
        must(w.job != Job::Gather || w.deposit || w.phase == Phase::Home || w.phase == Phase::Unload);
        last = u.id;
    }
    must(window_.forecast[0] < kForecasts && window_.forecast[1] < kForecasts && window_.from <= tick_ && (!window_.number || (window_.next >= tick_ && window_.next - tick_ < 1000000)));
    must(window_.crowd <= window_.number);
    for (const Colony& c : colonies_) {
        for (u8 o : c.offers) must(o <= kOffers);
        for (size_t i = 0; i < kShipRoom; i++) must(c.ordered[i] <= kOffers && c.report.came[i] <= kOffers && c.paid[i] >= 0 && c.paid[i] <= 1000000);
        must(c.window <= window_.number);
        must(c.age < std::max<size_t>(1, data_.ages.size()) && c.tech >= -1 && c.tech < static_cast<i32>(data_.techs.size()) && (data_.techs.size() >= 32 || !(c.techs >> data_.techs.size())));
        // Keep the people and research bonuses within sane limits, so the economy maths cannot overflow.
        must(c.people >= 0 && c.people <= 1000000 && c.advancing >= 0 && c.arriving >= 0 && c.arriving <= data_.colony.arriveTicks * 100 * std::max(1, data_.colony.flightSeats + 1) + 100000);
        for (size_t i = 0; i < kShipParts; i++) must(c.given[i] >= 0 && c.given[i] <= data_.colony.ship.need[i] * kSupply);
        must(c.sent >= 0 && c.sent <= data_.colony.ship.crew && c.boarding >= 0 && c.boarding <= data_.colony.ship.boardTicks && c.gone <= tick_);
        for (i32 perk : c.perks) must(perk >= 0 && perk <= 100000);
    }
    for (const KeySite& s : sites_) must(inMap(s.pos) && someone(s.owner) && someone(s.claimant));
    for (const Brain& b : brains_) must(b.player < colonies_.size() && b.level < data_.match.levels.size());
    size_t marinas = 0;
    for (const Building& b : buildings_) marinas += typeOf(b).harbour;
    must(marinas == harbours_.size());
    u32 before = 0;
    for (const Harbour& h : harbours_) { // in the order of the buildings, which have been looked at
        const Building* b = findBuilding(h.building);
        must(b && typeOf(*b).harbour && h.building > before && h.lake >= 0 && h.boats >= 0 && h.boats <= data_.colony.boatMost);
        before = h.building;
    }
    size_t airports = 0;
    for (const Building& b : buildings_) airports += typeOf(b).airport;
    must(airports == airfields_.size());
    before = 0;
    for (const Airfield& f : airfields_) {
        const Building* b = findBuilding(f.building);
        must(b && typeOf(*b).airport && f.building > before && f.cargo < kResources && f.coming <= CargoFlight && f.was <= CargoFlight && f.clock >= 0 && f.clock < 2 * data_.colony.flightTicks && f.since >= 0);
        before = f.building;
    }
    must(result_.how <= Win::Last && someone(result_.winner));
}

bool savedByTeam(const std::vector<u8>& b) { // version, seed, tick, order, two flags and next building stand before it
    constexpr size_t at = 4 + 8 + 4 + 4 + 1 + 1 + 4;
    try { return Reader{b}.get<u32>() >= 9 && b.size() > at && b[at] == 1; } catch (const std::runtime_error&) { return false; }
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
