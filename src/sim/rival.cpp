// The computer player. It looks only at what its own colony can see and acts only through
// commands, like a person. Levels differ in how fast it decides and how much it takes on.
#include "sim/sim.h"

namespace rf {
// A free plot near a point, with room to drive round it: the nearest, or a little further out where neighbours suit it better.
Vec2i Sim::findSpot(u8 player, u8 type, Vec2i by, i32 turn, i32 reach) const {
    const BuildingType& t = data_.buildings[type];
    const Vec2i n = t.cells(turn);
    bool picky = !t.likes.empty() || t.loud; // does it matter who stands beside it?
    for (const BuildingType& o : data_.buildings) picky = picky || likes(o, type);
    const bool only = reach < 45;                                     // looking beside one building: only for a gain
    struct Plot { i32 worth; Vec2i at; };
    std::vector<Plot> plots;
    for (i32 r = 0; r < reach; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : std::max(1, 2 * r)) {
        const Vec2i want{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre};
        if (want.x < 0 || want.y < 0 || want.x >= kWorldSize || want.y >= kWorldSize) continue;
        const Placing ok = canPlace(player, type, want, true, turn);
        if (ok == Placing::Locked || (ok >= Placing::Ice && ok <= Placing::Metals)) return {-1, -1};
        if (ok != Placing::Ok) continue;
        const Vec2i p = snap(type, want);
        bool lane = true;
        for (const Building& b : buildings_) { const Vec2i o = typeOf(b).cells(b.turn); lane = lane && (std::abs(b.pos.x - p.x) >= (n.x / 2 + o.x / 2 + 5) * kCellSize || std::abs(b.pos.y - p.y) >= (n.y / 2 + o.y / 2 + 5) * kCellSize); }
        if (!lane) continue;
        if (onLakeBed(footprint(type, p, turn)) && !t.atWater) continue; // it would hold the lake back
        const i32 worth = picky ? fitAt(player, type, p, turn).score() : 0;
        if (only && worth <= 0) continue;
        if (plots.empty() && picky) reach = std::min(reach, r + (only ? 3 : 6)); // look a little further
        plots.push_back({worth, p});
        if (picky) continue;
        if (canPlace(player, type, p, false, turn) == Placing::Ok) return p;
        if (plots.size() >= 4) return {-1, -1};
    }
    if (!picky) return {-1, -1};
    std::stable_sort(plots.begin(), plots.end(), [](const Plot& a, const Plot& b) { return a.worth > b.worth; });
    for (size_t i = 0; i < plots.size() && i < (only ? 1 : 4); i++) if (canPlace(player, type, plots[i].at, false, turn) == Placing::Ok) return plots[i].at;
    return {-1, -1};
}

void Sim::think(Brain& b) {
    const u8 me = b.player;
    const Colony& c = colonies_[me];
    const RivalLevel& level = data_.match.levels[b.level];
    const auto order = [&](CommandType type, std::vector<UnitId> who, u32 object = 0, Vec2i at = {}, u8 building = 0, u8 turn = 0) {
        Command k;
        k.tick = tick_ + 1; k.player = me; k.type = type; k.units = std::move(who); k.object = object; k.target = at; k.building = building;
        k.turn = type == CommandType::Place ? turn : static_cast<u8>(object & 3);
        queue(std::move(k));
    };
    // What it has, finished or on the way
    Vec2i home{};
    std::vector<i32> have(data_.buildings.size(), 0), ready(data_.buildings.size(), 0);
    i32 use = 0, heat = 0, steady = 0, store = 0, iceUse = c.people * data_.colony.waterUse, iceMake = 0, housing = 0, crew = 0, sites = 0;
    const Building *garage = nullptr, *dronePad = nullptr, *port = nullptr;
    i32 fish = 0; // food a minute from its boats
    i32 teach = 0, care = 0, diggers = 0; // diggers: pits for regolith and metals
    std::vector<Vec2i> drops, piped; // where loads go; and those that a pipe can lead on from
    const bool open = breathable(), camps = skill(me, PCamps), flyers = skill(me, PFlyers), pits = skill(me, PPits), hot = skill(me, POverdrive);
    // The next age, once the air allows it
    const AgeType* const ahead = c.age + 1u < data_.ages.size() && air() >= data_.ages[c.age + 1u].air ? &data_.ages[c.age + 1u] : nullptr;
    for (const Building& o : buildings_) if (o.owner == me && o.running == Running::Empty) order(CommandType::Demolish, {}, o.id);
    for (const Building& o : buildings_) if (o.owner == me) {
        const BuildingType& t = typeOf(o);
        if (o.type == 0) home = o.pos;
        have[o.type]++; ready[o.type] += o.done; sites += !o.done;
        if (o.type) steady += t.powerMake;
        store += t.store; housing += homesIn(o);
        if (open && t.terraform && o.type) continue; // shut down for good
        use += t.powerUse * (t.terraform && hot ? 2 : 1); heat += t.heat * (foretold(FCold) ? data_.window.forecasts[FCold].amount : 100) / 100; crew += t.crew;
        iceUse += t.use[Ice] * (t.terraform && hot ? 2 : 1); iceMake += makes(o)[Ice];
        diggers += o.deposit && !makes(o)[Ice];
        teach += t.teach; care += t.care;
        if (t.dropOff) { drops.push_back(o.pos); if (!o.camp()) piped.push_back(o.pos); }
        if (o.done && t.garage) garage = &o;
        if (o.done && t.drones) dronePad = &o;
        if (const Harbour* h = t.harbour ? harbour(o.id) : nullptr) { fish += h->boats * data_.colony.boatFood; crew += h->boats; if (o.done && !port) port = &o; }
    }
    const auto count = [&](auto pick) { i32 n = 0; for (size_t i = 0; i < have.size(); i++) if (pick(data_.buildings[i])) n += have[i]; return n; };
    const auto kind = [&](auto pick) { for (size_t i = 1; i < data_.buildings.size(); i++) if (pick(data_.buildings[i])) return static_cast<i32>(i); return -1; };
    const auto toDrop = [&](Vec2i p) { i32 w = INT32_MAX; for (Vec2i q : drops) w = std::min(w, dist(p, q)); return w; };
    const auto toPipe = [&](Vec2i p) { i32 w = INT32_MAX; for (Vec2i q : piped) w = std::min(w, dist(p, q)); return w; };
    const auto near = [&](Resource r) { // the closest known deposit rovers can use
        const Deposit* best = nullptr;
        i32 least = 700 * kMetre;
        for (const Deposit& d : deposits_) if (d.kind == r && d.amount > 0 && !d.extractor && explored(me, d.pos)) if (const i32 w = toDrop(d.pos); w < least) { least = w; best = &d; }
        return best;
    };
    const i32 drones = fleet(me, true);
    use += std::max(drones, dronePad ? level.drones : 0) * data_.colony.dronePower;
    iceMake = iceMake * (100 + c.perks[PMining]) / 100;

    // Air running low, or no ice in store to make it from: nothing new that needs either
    const bool thin = c.age && ((!open && c.oxygen < c.oxygenCapacity * kSupply * 2 / 5) || c.whole(Ice) < (open ? 50 + c.people * data_.colony.waterUse * 2 : 30)); // farms leave a city two minutes of water

    // ---- what to build next --------------------------------------------------------
    i32 want = -1;
    const auto allowed = [&](i32 t) { return t >= 0 && (data_.buildings[static_cast<size_t>(t)].age <= c.age || kitFor(me, static_cast<u8>(t))); };
    const auto payable = [&](i32 t) { return kitFor(me, static_cast<u8>(t)) || affords(me, data_.buildings[static_cast<size_t>(t)].cost); };
    const i32 solar = kind([](const BuildingType& t) { return t.solar > 0; }), battery = kind([](const BuildingType& t) { return t.battery > 0; });
    const i32 green = kind([](const BuildingType& t) { return t.foodMake > 0; }), dome = kind([](const BuildingType& t) { return t.housing > 0; });
    const i32 orchard = kind([](const BuildingType& t) { return t.orchard(); }), school = kind([](const BuildingType& t) { return t.teach > 0; }), clinic = kind([](const BuildingType& t) { return t.care > 0; });
    const i32 stores = kind([](const BuildingType& t) { return t.dropOff; }), digger = kind([](const BuildingType& t) { return t.onIce; });
    const i32 plant = kind([](const BuildingType& t) { return t.terraform > 0; }), pad = kind([](const BuildingType& t) { return t.arrivePct > 0 && !t.airport; }), airport = kind([](const BuildingType& t) { return t.airport; });
    const i32 yard = kind([](const BuildingType& t) { return t.launch; });
    const i32 roost = kind([](const BuildingType& t) { return t.drones; });
    const i32 pump = kind([](const BuildingType& t) { return t.atWater && !t.harbour; }), marina = kind([](const BuildingType& t) { return t.harbour; });
    const i32 smelter = kind([](const BuildingType& t) { return t.make[Metals] > 0; });
    const i32 reactor = kind([](const BuildingType& t) { return t.powerMake > 0; });
    const SkyParams& sky = data_.sky;
    const auto at = [&](i32 t) -> const BuildingType& { return data_.buildings[static_cast<size_t>(t)]; };
    const auto amount = [&](i32 t) { return t < 0 ? 0 : have[static_cast<size_t>(t)]; };
    const i32 base = data_.buildings[0].powerMake + steady;
    // The ship: a launch site of its own, but in a team with people that is for them to build. Then it gathers for it, and grows more food
    bool mine = allowed(yard) && !launchSite(me);
    if (team_) for (size_t p = 0; p < colonies_.size(); p++) mine = mine && computer(static_cast<u8>(p));
    const bool giving = c.ship == ShipFlows || c.ship == ShipShort;
    const ShipStage part = ownStage(c);
    const i32 packed = giving && (part == ShipFuel || part == ShipProvisions) ? 60 : 0; // food a minute
    // What a city will soon need: before more homes, or they would stay empty
    const i32 fruit = orchard < 0 ? 0 : amount(orchard) * at(orchard).foodMake, crowd = crowdComes() && ahead && c.people < ahead->people ? std::min(data_.window.crowd.people, ahead->people + 10 - c.people) : 0, soon = c.people + std::max(10, crowd); // a settler ship: homes and all the rest for its people
    i32 lacks = -1;
    if (const ColonyParams& p = data_.colony; c.age >= p.cityAge && c.people >= crew) {
        if (allowed(school) && soon > std::max(p.schoolFrom, teach)) lacks = school;
        else if (allowed(clinic) && soon > std::max(p.clinicFrom, care)) lacks = clinic;
        else if (allowed(orchard) && soon > p.foodFrom && (fruit * (100 + c.perks[PFood]) / 100 + fish) * 100 < soon * p.foodUse * p.foodShare) lacks = orchard;
    }
    const bool started = b.step >= 4; // the first few buildings follow the plan strictly
    if (started) {
        // Enough sun for a whole day and night, and batteries for the night and a storm
        const i32 day = std::max(1, sky.dayTicks), up = std::max(1, sky.sunTicks);
        const i64 perDay = i64(use + (heat * (day - up)) / day - base) * day / up * 5 / 4;
        const i64 night = i64(use + heat - base) * (day - up) / (60 * kTicksPerSecond);
        // Greenhouses for the oxygen people need; once they can breathe outside, for the food alone
        if (green >= 0 && i64(c.people + 3) * (open ? data_.colony.foodUse : data_.colony.oxygenUse) + packed > i64(amount(green)) * (open ? at(green).foodMake : at(green).oxygenMake) + (open ? fish + fruit : 0)) want = lacks == orchard ? orchard : green;
        else if (solar >= 0 && sky.dayTicks && perDay > i64(amount(solar)) * at(solar).solar * (100 + c.perks[PSolar]) / 100) want = solar;
        else if (battery >= 0 && sky.dayTicks && night > i64(amount(battery)) * at(battery).battery * (100 + c.perks[PBattery]) / 100) want = battery;
    }
    if (want >= 0 && (want == solar || want == battery) && allowed(reactor) && payable(reactor)) want = reactor; // day and night
    if (want < 0 && started && reactor >= 0 && kitFor(me, static_cast<u8>(reactor)) && tick_ / (60 * kTicksPerSecond) % 3 == 0) want = reactor; // from Earth; now and then only, in case there is no room
    const bool urgent = want >= 0;
    // Close to the next age with only supplies missing: save up
    const Blocked next = canAdvance(me);
    const bool saving = next == Blocked::Supplies && !(open && thin);
    if (next == Blocked::No) order(CommandType::Advance, {});
    Amounts goal{};
    if (saving) goal = ahead->cost;
    // For the airport too, half of the time: nothing else is as dear
    const bool grand = !urgent && allowed(airport) && !amount(airport) && open && !thin && c.people >= crew + 6 && tick_ / (60 * kTicksPerSecond) % 10 >= 5;
    const auto needsRoom = [&](const Amounts& cost) { for (i32 v : cost) if (v > store * 9 / 10) return true; return false; };
    if (want < 0 && ahead && needsRoom(ahead->cost)) want = stores;
    if (want < 0 && grand && !saving) want = needsRoom(at(airport).cost) ? stores : airport;
    if (want < 0 && mine && !thin && c.people >= crew && tick_ / (60 * kTicksPerSecond) % 10 < 9) want = needsRoom(at(yard).cost) ? stores : yard;
    if (want < 0 && b.step < data_.match.plan.size()) {
        const i32 t = data_.match.plan[b.step];
        if (const Deposit* d = near(Ice); t == digger && (!d || toPipe(d->pos) > 130 * kMetre)) b.step++;
        else if (!saving) want = t;
    }
    // An open pit where a pipe reaches: of what there is less of
    const Deposit* pit = nullptr;
    if (want < 0 && pits && !saving && !thin && !giving && c.powerMake >= c.powerUse && diggers < 2 * c.age && b.step >= data_.match.plan.size()) for (const Resource r : {c.whole(Regolith) < c.whole(Metals) ? Regolith : Metals, c.whole(Regolith) < c.whole(Metals) ? Metals : Regolith})
        if (const Deposit* d = near(r); !pit && d && d->amount > 400 && toPipe(d->pos) < 130 * kMetre && canPlace(me, static_cast<u8>(digger), d->pos) == Placing::Ok) { pit = d; want = digger; }
    // A drop-off point close to supplies that have become far to fetch
    Vec2i reach{-1, -1}, shore{-1, -1};
    if (want < 0 && started && c.age && !saving) for (i32 r = 0; r < kResources; r++) if (const Deposit* d = near(static_cast<Resource>(r)); d && d->amount > 300 && toDrop(d->pos) > (camps ? 80 : 110) * kMetre && toDrop(d->pos) < (camps ? 700 : 210) * kMetre && amount(stores) < 3 + 2 * c.age) { want = stores; reach = d->pos; break; }
    if (want < 0 && !saving) {
        const i32 bare = ahead ? ahead->buildings : 0;
        if (iceUse > iceMake + 20 && allowed(pump) && tick_ / (60 * kTicksPerSecond) % 2 == 0) shore = shoreFor(me); // every other minute, in case there is no room
        const bool fishing = shore.x < 0 && allowed(marina) && !amount(marina) && !thin && c.people >= crew + 4 && green >= 0 && i64(c.people + 15) * data_.colony.foodUse > i64(amount(green)) * at(green).foodMake + fish && tick_ / (60 * kTicksPerSecond) % 4 == 1;
        if (fishing) shore = shoreFor(me, true);
        if (shore.x >= 0) want = fishing ? marina : pump;
        else if (const Deposit* d = near(Ice); d && digger >= 0 && iceUse > iceMake + 20 && toPipe(d->pos) < (thin || c.ship != ShipNoSite ? 330 : 130) * kMetre) want = digger;
        else if (thin) want = -1;
        else if (level.drones && garage && allowed(roost) && !amount(roost) && b.step >= data_.match.plan.size() && affords(me, at(roost).cost)) want = roost; // never saves up for it
        else if (lacks >= 0) want = lacks;
        else if (allowed(dome) && housing < c.people + std::max(3, crowd) && !(allowed(yard) && c.people >= data_.ages[c.age].people + 40)) want = dome; // enough for the ship
        else if (allowed(plant) && !open && amount(plant) < level.plants && c.people >= crew && iceUse <= iceMake + 40) want = plant;
        else if (allowed(pad) && !amount(pad) && !amount(airport)) want = pad;
        else if (allowed(smelter) && amount(smelter) * 10 < c.people && c.people >= crew + 2 && c.whole(Metals) < 3000) want = smelter;
        else if (count([](const BuildingType&) { return true; }) - 1 < bare) want = battery;
        else if (store < 400 * (c.age + 1)) want = stores;
    }
    if (giving && part == ShipHull && !urgent && want != lacks) want = -1; // the ship comes before more homes
    if (want >= 0 && !allowed(want)) want = -1;
    // Metals in plenty and nothing left to build with: one refinery less
    if (smelter >= 0 && amount(smelter) > 2 && c.whole(Metals) > 3000 && c.whole(Regolith) < 300 && tick_ / kTicksPerSecond % 30 == 0)
        for (const Building& o : buildings_) if (o.owner == me && o.type == smelter && o.done) { order(CommandType::Demolish, {}, o.id); break; }
    // The fleet grows with the colony, before anything that can wait
    const i32 rovers = fleet(me, false);
    const i32 enough = std::min(level.rovers + (c.ship != ShipNoSite ? 12 : 0), data_.colony.roverMost); // a ship takes far more hauling than a town
    const bool moreRovers = garage && !urgent && !saving && !grand && rovers < std::min(enough, c.people + 1);
    if (moreRovers) want = -1;

    // Someone holds every key site: break the hold at the nearest one before the time is up
    size_t threat = sites_.size();
    for (const Colony& o : colonies_) if (&o != &c && o.holding > data_.match.holdTicks / (c.age < data_.match.siteAge ? 3 : 10))
        for (size_t i = 0; i < sites_.size(); i++) if (threat == sites_.size() || dist2(sites_[i].pos, home) < dist2(sites_[threat].pos, home)) threat = i;

    // ---- rovers ---------------------------------------------------------------------
    struct Hand { const Unit* u; bool idle; };
    std::vector<Hand> hands;
    std::array<i32, kResources> digging{};
    i32 fleet = 0, away = 0; // rovers
    std::vector<i32> posted(sites_.size(), 0);
    for (const Unit& u : units_) if (u.owner == me) {
        const bool idle = u.work.job == Job::None && u.state == UnitState::Idle;
        if (flies(u)) { // drones only ever gather
            if (const Deposit* d = u.work.job == Job::Gather ? findDeposit(u.work.deposit) : nullptr) digging[d->kind]++;
            if (idle || u.work.job == Job::Gather || flyers) hands.push_back({&u, idle});
            continue;
        }
        fleet++;
        size_t post = sites_.size();
        for (size_t i = 0; i < sites_.size(); i++) if (u.work.job == Job::None && dist(u.slot, sites_[i].pos) <= data_.match.siteRadius) post = i;
        if (post < sites_.size() && (!idle || post == threat || ((team_ ? sites_[post].owner == kNobody : sites_[post].owner != me) && c.age >= data_.match.siteAge))) { posted[post]++; away++; continue; } // on duty at a key site
        if (u.work.job == Job::None && !idle) { away++; continue; }                                     // scouting
        if (u.work.job == Job::Gather) if (const Deposit* d = findDeposit(u.work.deposit)) digging[d->kind]++;
        hands.push_back({&u, idle});
    }
    if (garage) fleet = rovers;
    const auto take = [&](Vec2i to, i32 n, bool builders) { // the nearest free rovers, idle ones first
        std::vector<std::pair<i64, UnitId>> pick;
        for (const Hand& h : hands) if (h.u && (flyers || !flies(*h.u)) && (builders || h.u->work.job != Job::Build))
            pick.emplace_back(i64(dist(h.u->pos, to)) + (h.idle ? 0 : h.u->work.job == Job::Build ? 500 : h.u->work.cargo ? 120 : 60) * i64(kMetre), h.u->id);
        std::sort(pick.begin(), pick.end());
        std::vector<UnitId> out;
        for (const auto& p : pick) { if (static_cast<i32>(out.size()) >= n) break; out.push_back(p.second); }
        for (Hand& h : hands) if (h.u && std::find(out.begin(), out.end(), h.u->id) != out.end()) h.u = nullptr;
        return out;
    };
    // Where people play together, a person gives the word; computers among themselves do it at once
    if (c.ship == ShipDone && canLaunch(b.player) == Launch::Ok) {
        bool alone = true;
        for (size_t p = 0; team_ && p < colonies_.size(); p++) alone = alone && computer(static_cast<u8>(p));
        if (alone) order(CommandType::Ship, {}, launchSite(b.player)->id, {}, 2);
    }
    // Its share of the ship is done: supplies for a partner who is not as far
    if (c.ship == ShipWaits && tick_ / kTicksPerSecond % 20 == 0) for (size_t p = 0; p < colonies_.size(); p++) {
        const Colony& o = colonies_[p];
        const ShipStage theirs = ownStage(o);
        if (p == me || o.ship != ShipShort || theirs > ShipFuel) continue;
        const Resource r = theirs == ShipFuel ? Ice : o.given[ShipRegolith] < data_.colony.ship.need[ShipRegolith] * kSupply && o.whole(Regolith) <= o.whole(Metals) ? Regolith : Metals;
        if (c.whole(r) < 1000) continue;
        const Building* to = nullptr;
        for (const Building& q : buildings_) if (q.owner == p && q.done && typeOf(q).dropOff && (!to || dist2(q.pos, home) < dist2(to->pos, home))) to = &q;
        if (to) { order(CommandType::Send, take(home, 3, false), to->id, {}, r); break; }
    }
    // Building sites nobody works on
    for (const Building& o : buildings_) if (o.owner == me && !o.done) {
        bool manned = false;
        for (const Unit& u : units_) manned = manned || (u.owner == me && u.work.job == Job::Build && u.work.building == o.id);
        if (!manned) order(CommandType::Build, take(o.pos, 2, true), o.id);
    }
    if (want >= 0 && sites < (c.age ? 2 : 1) && (urgent || tick_ >= b.wait) && tick_ >= b.full) {
        const BuildingType& t = at(want);
        if (payable(want)) {
            const Deposit* const ice = near(Ice), * const dig = pit ? pit : ice;
            // The town grows towards its ice, so that pipes reach it
            Vec2i by = home;
            if (ice && dist(ice->pos, home) < 160 * kMetre) { const Vec2i d = normalize(i64(ice->pos.x) - home.x, i64(ice->pos.y) - home.y); by = {home.x + d.x * 25 / 16, home.y + d.y * 25 / 16}; }
            const auto closer = [&](Vec2i to) { // as far as a pipe reaches from the nearest building
                const Building* from = nullptr;
                for (const Building& o : buildings_) if (o.owner == me && !o.camp() && (!from || dist2(o.pos, to) < dist2(from->pos, to))) from = &o;
                const Vec2i d = normalize(i64(to.x) - from->pos.x, i64(to.y) - from->pos.y);
                const i64 m = std::min<i64>(data_.colony.pipeRange - 8 * kMetre, dist(from->pos, to));
                return Vec2i{static_cast<i32>(from->pos.x + d.x * m / kDirOne), static_cast<i32>(from->pos.y + d.y * m / kDirOne)};
            };
            Vec2i spot{-1, -1};
            i32 type = want, turn = 0;
            if (t.onIce) {
                if (canPlace(me, static_cast<u8>(want), dig->pos) == Placing::Ok) spot = dig->pos;
                else { // too far for a pipe: a store on the way there
                    type = stores;
                    spot = findSpot(me, static_cast<u8>(type), closer(ice->pos));
                    if (spot.x < 0 && b.step < data_.match.plan.size() && data_.match.plan[b.step] == want) b.step++; // give up on it for now
                }
            } else if (reach.x >= 0) spot = findSpot(me, static_cast<u8>(want), camps ? reach : closer(reach));
            else {
                // First beside something that suits it, another one each time
                if (!t.likes.empty() && !t.atWater) {
                    std::vector<const Building*> good;
                    for (const Building& o : buildings_) if (o.owner == me && likes(t, o.type)) good.push_back(&o);
                    for (size_t i = 0; i < std::min<size_t>(2, good.size()) && spot.x < 0; i++) {
                        spot = findSpot(me, static_cast<u8>(want), good[(tick_ / kTicksPerSecond + i) % good.size()]->pos, 0, 8);
                    }
                }
                if (spot.x < 0) spot = findSpot(me, static_cast<u8>(want), at(want).atWater ? shore : by);
            }
            if (spot.x < 0 && t.airport) spot = findSpot(me, static_cast<u8>(want), by, turn = 1);
            if (spot.x < 0 && type == want && !t.onIce && !t.atWater && !t.airport && started) { // no room in the middle: beside another of its buildings, a different one each time
                std::vector<Vec2i> own;
                for (const Building& o : buildings_) if (o.owner == me && !o.camp()) own.push_back(o.pos);
                spot = findSpot(me, static_cast<u8>(want), own[tick_ / (static_cast<u32>(t.launch ? 5 : 30) * kTicksPerSecond) % own.size()]);
            }
            if (spot.x < 0 && t.launch) { // no level ground within reach of a pipe: lead one to the nearest that is known
                Vec2i level{-1, -1};
                i32 least = INT32_MAX;
                for (i32 y = 24; y < kWorldSize / kMetre; y += 12) for (i32 x = 24; x < kWorldSize / kMetre; x += 12) {
                    const Vec2i q{x * kMetre, y * kMetre};
                    if (!explored(me, q)) continue;
                    if (const i32 w = toPipe(q); w < least && canPlace(me, static_cast<u8>(want), q) == Placing::TooFar) { least = w; level = q; }
                }
                if (level.x >= 0) { type = stores; spot = findSpot(me, static_cast<u8>(type), closer(level)); }
            }
            if (spot.x >= 0) {
                order(CommandType::Place, take(spot, 2 + (c.age > 1), false), 0, spot, static_cast<u8>(type), static_cast<u8>(turn));
                if (!urgent && type == want && b.step < data_.match.plan.size() && data_.match.plan[b.step] == want) b.step++;
                b.wait = tick_ + static_cast<u32>(level.gapTicks);
            } else { // the search is long: not again every second
                b.full = tick_ + static_cast<u32>(t.launch ? 5 : 30) * kTicksPerSecond; // the ship needs a lot of level ground: look beside every building
                if (!urgent && type == want && b.step < data_.match.plan.size() && data_.match.plan[b.step] == want) b.step++;
            }
        }
    }
    if (want >= 0 && !saving) goal = at(want).cost;
    else if (moreRovers) goal = data_.colony.roverCost;
    if (giving) {
        const auto rest = [&](size_t p) { return std::min(1500, data_.colony.ship.need[p] - static_cast<i32>(c.given[p] / kSupply)); };
        if (part == ShipHull) { goal[Metals] += rest(ShipMetals); goal[Regolith] += rest(ShipRegolith); }
        else if (part == ShipFuel) goal[Ice] += rest(ShipIce);
    }
    // More rovers, and research, from what is left over
    const auto spare = [&](const Amounts& cost, i32 keep) { for (size_t r = 0; r < kResources; r++) if (c.whole(static_cast<Resource>(r)) < cost[r] + (cost[r] ? goal[r] * keep / 100 : 0)) return false; return true; };
    if (garage && !garage->queue && fleet < enough && spare(data_.colony.roverCost, moreRovers ? 0 : 100)) order(CommandType::Train, {}, garage->id);
    if (dronePad && !dronePad->queue && !thin && !saving && drones < std::min(level.drones, data_.colony.droneMost) && spare(data_.colony.droneCost, 100)) order(CommandType::Train, {}, dronePad->id);
    if (const Building* field = airportOf(me); field && tick_ / kTicksPerSecond % 30 == 0) { // planes bring what there is least of
        const auto least = static_cast<u8>(std::min_element(c.stock.begin(), c.stock.end()) - c.stock.begin());
        if (airfield(field->id)->cargo != least) order(CommandType::Cargo, {}, field->id, {}, least);
    }
    if (port && !port->queue && !saving && c.people >= crew + 2 && boatRoom(*port) > 0 && spare(data_.colony.boatCost, 100)) order(CommandType::Train, {}, port->id);
    if (c.tech < 0) {
        const bool owed = ahead && c.techCount() < ahead->techs;
        const auto study = [&](size_t i, i32 keep) { if (canResearch(me, i) != Blocked::No || !spare(data_.techs[i].cost, keep)) return false; order(CommandType::Research, {}, static_cast<u32>(i)); return true; };
        // The forks first. Which side it takes is settled by the map, so that partners and rivals differ
        bool chosen = false;
        for (size_t i = 0; i < data_.techs.size() && !chosen; i++) if (const TechType& way = data_.techs[i]; way.closes >= 0) {
            const size_t first = std::min(i, static_cast<size_t>(way.closes)), second = std::max(i, static_cast<size_t>(way.closes));
            const bool other = Rng{seed_ * 0x9E3779B97F4A7C15ull + first * 4 + me}.range(0, 99) < 50;
            const bool can = level.drones || data_.techs[second].effect != PFlyers; // who has no drones needs no crews for them
            const size_t side = data_.techs[first].withdrawn || (other && can && !data_.techs[second].withdrawn) ? second : first;
            chosen = i == side && study(i, 0);
        }
        for (size_t i = 0; i < data_.techs.size() && !chosen; i++) if (data_.techs[i].closes < 0) chosen = study(i, owed ? 0 : 100);
    }

    // The next ship from Earth: what helps most, if enough is left to live on
    if (window_.number && !c.ordered[shipRoom(me) - 1] && c.window == window_.number && !(giving && part == ShipProvisions)) {
        const bool late = tick_ > window_.from + (window_.next - window_.from) / 2;
        i32 best = 0, top = 0;
        for (u8 k : c.offers) if (k && !c.coming(static_cast<u8>(k - 1))) {
            const Offer o = static_cast<Offer>(k - 1);
            const OfferType& t = data_.window.offers[o];
            const i32 beds = std::max(0, housing - c.people), short_ = c.powerMake < c.powerUse * 3 / 2 || foretold(FCold) || foretold(FDust);
            const i32 worth = o == OSettlers ? std::min(offerAmount(me, o), beds) * 80 / offerAmount(me, o) : o == OReactor ? (short_ ? 70 : 35) : o == OSurvey ? 45 : o == OCrews ? 40 : o == OMetals ? (c.whole(Metals) < 200 ? 80 : 30) : o == OSeeds ? 50 : c.tech >= 0 ? 60 : 30;
            const i64 price = i64(offerPrice(me, o)) * kSupply;
            const bool can = t.pay == kPayFood ? c.food >= price + i64(c.people) * data_.colony.foodUse * 3 * kSupply : c.stock[t.pay] >= price + goal[t.pay] * kSupply / 2;
            if ((can || !late) && worth > top) { top = worth; best = can ? k : 0; }
        }
        if (best) order(CommandType::Order, {}, 0, {}, static_cast<u8>(best - 1));
    }
    // Overdrive whenever there is enough for it
    if (hot && !open) for (const Building& o : buildings_) if (o.owner == me && o.done && typeOf(o).terraform && o.type) {
        const bool rich = c.speed >= 1000 && !thin && c.whole(Ice) > 200, poor = c.speed < 1000 || thin || c.whole(Ice) < 100;
        if (o.boost ? poor : rich && c.powerMake >= c.powerUse + typeOf(o).powerUse) { order(CommandType::Overdrive, {}, o.id, {}, !o.boost); break; }
    }
    tendGarden(b, goal);

    // ---- key sites --------------------------------------------------------------------
    if (level.siteRovers) for (size_t i = 0; i < sites_.size(); i++) {
        const KeySite& s = sites_[i];
        i32 others = 0; // only those it can see
        for (const Unit& u : units_) others += !team_ && u.owner != me && !flies(u) && dist(u.pos, s.pos) <= data_.match.siteRadius && visible(me, u.pos);
        const bool alarm = i == threat;
        if (c.age < data_.match.siteAge && !alarm) continue;
        const i32 need = (team_ ? s.owner != kNobody : s.owner == me) && !others ? 0 : std::min(level.siteRovers + 2 * alarm, others + 1 + alarm);
        if (posted[i] >= need || (!alarm && tick_ < b.sent) || away >= (alarm ? fleet / 2 : fleet / 3)) continue;
        const auto who = take(s.pos, need - posted[i], false);
        if (who.empty()) continue;
        away += static_cast<i32>(who.size());
        b.sent = tick_ + 40 * kTicksPerSecond;
        order(CommandType::Move, who, 0, s.pos);
    }

    // ---- scouting ----------------------------------------------------------------------
    bool lacking = false;
    for (i32 r = 0; r < kResources; r++) lacking = lacking || !near(static_cast<Resource>(r));
    if (tick_ >= b.scouted && started && (lacking || c.age)) {
        Rng rng{b.rng};
        Vec2i best{-1, -1};
        for (i32 n = 0; n < 40; n++) {
            const Vec2i p{rng.range(kWorldSize / 40, kWorldSize * 39 / 40), rng.range(kWorldSize / 40, kWorldSize * 39 / 40)}, k = Terrain::cellOf(p);
            if (explored(me, p) || terrain_.region(Terrain::cellIndex(k.x, k.y)) != terrain_.mainRegion()) continue;
            if (best.x < 0 || dist2(p, home) < dist2(best, home)) best = p;
        }
        b.rng = rng.state;
        b.scouted = tick_ + (lacking ? 30 : 120) * kTicksPerSecond;
        if (best.x >= 0) order(CommandType::Move, take(best, 1, false), 0, best);
    }

    // ---- gathering -----------------------------------------------------------------------
    const auto shortOf = [&](Resource r) { // how badly it is needed, less what is already being fetched
        const i32 sold = r == Ice && data_.window.on() && window_.number && data_.window.offers[OMetals].pay == Ice && !c.ordered[shipRoom(me) - 1] ? 200 : 0; // for the next ship
        const i32 usual = r == Ice ? 80 + iceUse * 2 + sold : 150 + 50 * c.age;
        const i32 thirst = r == Ice && (thin || c.whole(Ice) < 50) ? 250 : 0;
        return thirst + std::max(usual, goal[r] + (r == Ice ? 60 : 40)) - c.whole(r) - digging[r] * 25;
    };
    const auto scarcest = [&] {
        i32 best = -1;
        for (i32 r = 0; r < kResources; r++) if (near(static_cast<Resource>(r)) && c.whole(static_cast<Resource>(r)) < c.capacity * 95 / 100 && (best < 0 || shortOf(static_cast<Resource>(r)) > shortOf(static_cast<Resource>(best)))) best = r;
        return best;
    };
    for (Hand& h : hands) if (h.u && h.idle) {
        const i32 r = scarcest();
        if (r < 0) break;
        order(CommandType::Gather, {h.u->id}, near(static_cast<Resource>(r))->id);
        digging[static_cast<size_t>(r)]++;
        h.u = nullptr;
    }
    // One rover changes over when something else is much scarcer
    if (const i32 r = scarcest(); r >= 0) for (const Hand& h : hands) {
        if (!h.u || h.u->work.job != Job::Gather) continue;
        const bool stuck = h.u->work.phase == Phase::Unload && h.u->work.cargo && h.u->work.cargoKind != r && c.whole(h.u->work.cargoKind) >= c.capacity - 1;
        if (stuck) { order(CommandType::Gather, {h.u->id}, near(static_cast<Resource>(r))->id); break; }
        if (h.u->work.cargo || h.u->work.phase != Phase::Go) continue;
        const Deposit* d = findDeposit(h.u->work.deposit);
        if (!d || d->kind == r || shortOf(static_cast<Resource>(r)) - shortOf(d->kind) < 90) continue;
        order(CommandType::Gather, {h.u->id}, near(static_cast<Resource>(r))->id);
        break;
    }
}
} // namespace rf
