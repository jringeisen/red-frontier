// Matches: where rivals land, key sites, fog of war, and who wins.
#include "sim/sim.h"

namespace rf {
void Sim::foundMatch(const SimConfig& cfg, size_t far) {
    if (data_.match.levels.empty()) return;
    match_ = true;
    team_ = cfg.team;
    Rng rng{cfg.seed * 0xA24BAED4963EE407ull + 991}; // its own numbers: the map and the first colony stay as they are
    const i32 half = data_.buildings[0].size * kCellSize / 2, rovers = static_cast<i32>(units_.size());
    const auto roomy = [&](Vec2i p, i32 cells) { // drivable all round
        const Vec2i k = Terrain::cellOf(p);
        for (i32 y = -cells; y <= cells; y++) for (i32 x = -cells; x <= cells; x++)
            if (!Terrain::inside(k.x + x, k.y + y) || terrain_.region(Terrain::cellIndex(k.x + x, k.y + y)) != terrain_.mainRegion()) return false;
        return true;
    };
    const size_t farEnd = deposits_.size();
    std::vector<Vec2i> homes{buildings_[0].pos};
    const auto away = [&](const std::vector<Vec2i>& from, Vec2i p) { i32 d = INT32_MAX; for (Vec2i h : from) d = std::min(d, dist(h, p)); return d; };

    for (i32 n = 0; n < std::clamp(cfg.rivals, 0, 3); n++) {
        // The place with the most level plots around it, well away from the others
        Vec2i home{-1, -1};
        i32 most = -1;
        for (i32 apart = data_.match.apart; home.x < 0 && apart > 60 * kMetre; apart -= 40 * kMetre) for (i32 t = 0; t < 500; t++) {
            const Vec2i p{rng.range(110 * kMetre, kWorldSize - 110 * kMetre), rng.range(110 * kMetre, kWorldSize - 110 * kMetre)};
            if (away(homes, p) < apart || !roomy(p, 7)) continue;
            i32 plots = 0;
            const Vec2i k = Terrain::cellOf(p);
            for (i32 y = -5; y <= 5; y++) for (i32 x = -5; x <= 5; x++) {
                const i32 cx = k.x + x * 6 - 4, cy = k.y + y * 6 - 4;
                i32 lo = INT32_MAX, hi = INT32_MIN;
                bool ok = true;
                for (i32 j = 0; j <= 8 && ok; j++) for (i32 i = 0; i <= 8; i++) {
                    if (!Terrain::inside(cx + i, cy + j) || terrain_.region(Terrain::cellIndex(cx + i, cy + j)) != terrain_.mainRegion()) { ok = false; break; }
                    lo = std::min(lo, terrain_.vertex(cx + i, cy + j)); hi = std::max(hi, terrain_.vertex(cx + i, cy + j));
                }
                plots += ok && hi - lo <= data_.colony.flat;
            }
            if (plots > most) { most = plots; home = p; }
        }
        if (home.x < 0) break; // no room for another colony on this map
        const u8 player = static_cast<u8>(colonies_.size());
        Vec2i at{-1, -1};
        for (i32 r = 0; r < 12 && at.x < 0; r++) for (i32 y = -r; y <= r && at.x < 0; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : std::max(1, 2 * r)) {
            const Vec2i p = snap(0, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
            const Block b = footprint(0, p);
            bool taken = false; // the test below knows nothing yet of a colony that does not exist
            for (const Building& o : buildings_) taken = taken || dist(o.pos, p) < 60 * kMetre;
            i32 lo = INT32_MAX, hi = INT32_MIN;
            for (i32 j = b.y; j <= b.y + b.h; j++) for (i32 i = b.x; i <= b.x + b.w; i++) { lo = std::min(lo, terrain_.vertex(i, j)); hi = std::max(hi, terrain_.vertex(i, j)); }
            for (const Deposit& d : deposits_) taken = taken || dist(d.pos, p) < half + 24 * kMetre;
            if (!taken && hi - lo <= data_.colony.flat && roomy(p, data_.buildings[0].size / 2 + 2)) { at = p; break; }
        }
        if (at.x < 0) break;
        homes.push_back(at);
        Colony c;
        for (size_t r = 0; r < kResources; r++) c.stock[r] = data_.colony.start[r] * kSupply;
        c.oxygen = data_.colony.startOxygen * kSupply; c.food = data_.colony.startFood * kSupply; c.people = data_.colony.startPeople;
        c.age = colonies_[0].age;
        colonies_.push_back(c);
        addBuilding(player, 0, at, 0, true);

        const i32 gate = terrain_.nearestInRegion({at.x, at.y + half + 14 * kMetre}, terrain_.mainRegion());
        const auto field = fields_.get(terrain_, gate);
        for (const Vec2i& p : arrivalSlots(*field, Terrain::cellCentre(gate), {kDirOne, 0}, static_cast<size_t>(rovers), 2 * data_.units[0].radius + cm(180))) {
            Unit u;
            u.id = units_.back().id + 1;
            u.owner = player;
            u.pos = u.slot = p;
            units_.push_back(u);
        }
        // One deposit of each kind close by and a bigger one further out, as for everyone
        for (i32 k = 0; k < (data_.colony.homeAmount ? 2 : 1) * kResources; k++) for (i32 t = 0; t < 4000; t++) {
            const i32 r = k % kResources, amount = rich(static_cast<Resource>(r), k < kResources ? data_.colony.nearAmount : data_.colony.homeAmount);
            const Vec2i d = normalize(rng.range(-1000, 1000), rng.range(-1000, 1000));
            const i64 m = i64((k < kResources ? rng.range(37, 60) : rng.range(80, 120)) + t / 40) * kMetre;
            const Vec2i p{static_cast<i32>(at.x + d.x * m / kDirOne), static_cast<i32>(at.y + d.y * m / kDirOne)}, cell = Terrain::cellOf(p);
            bool ok = p.x > 20 * kMetre && p.y > 20 * kMetre && p.x < kWorldSize - 20 * kMetre && p.y < kWorldSize - 20 * kMetre && roomy(p, 4);
            for (const Deposit& o : deposits_) ok = ok && dist(o.pos, p) >= 30 * kMetre;
            for (const Building& b : buildings_) ok = ok && dist(b.pos, p) > 34 * kMetre;
            if (!ok) continue;
            deposits_.push_back({static_cast<u32>(deposits_.size() + 1), static_cast<Resource>(r), {cell.x * kCellSize, cell.y * kCellSize}, amount, amount, 0});
            break;
        }
    }
    fillFields(far, farEnd, data_.match.depositsPct); // now that everyone has landed
    // Key sites: apart from each other and about equally far from everyone
    for (i32 n = 0; n < data_.match.sites; n++) {
        Vec2i best{-1, -1};
        i32 worst = INT32_MAX;
        for (i32 apart = 200 * kMetre; best.x < 0 && apart > 0; apart -= 50 * kMetre) for (i32 t = 0; t < 1500; t++) {
            const Vec2i p{rng.range(60 * kMetre, kWorldSize - 60 * kMetre), rng.range(60 * kMetre, kWorldSize - 60 * kMetre)};
            i32 lo = INT32_MAX, hi = 0;
            for (Vec2i h : homes) { lo = std::min(lo, dist(h, p)); hi = std::max(hi, dist(h, p)); }
            const i32 uneven = homes.size() > 1 ? hi - lo : std::abs(lo - 250 * kMetre);
            if (uneven >= worst || lo < 120 * kMetre) continue;
            bool ok = roomy(p, 6);
            for (const KeySite& s : sites_) ok = ok && dist(s.pos, p) > apart;
            for (const Deposit& d : deposits_) ok = ok && dist(d.pos, p) > 34 * kMetre;
            if (ok) { worst = uneven; best = p; }
        }
        if (best.x >= 0) sites_.push_back({best});
    }
    buildingsChanged(); // masts stand in the way
    for (size_t p = cfg.watch ? 0 : static_cast<size_t>(std::max(1, cfg.humans)); p < colonies_.size(); p++) {
        Brain b;
        b.player = static_cast<u8>(p);
        b.level = static_cast<u8>(std::clamp<i32>(cfg.level, 0, static_cast<i32>(data_.match.levels.size()) - 1));
        b.rng = rng.next();
        brains_.push_back(b);
    }
    sight_.assign(colonies_.size(), std::vector<u8>(size_t(kFog) * kFog, 0));
    stepSight();
    for (size_t p = 0; p < colonies_.size(); p++) stepEconomy(colonies_[p], static_cast<u8>(p));
}

void Sim::stepSight() {
    for (auto& s : sight_) for (u8& v : s) v &= Explored;
    const auto look = [&](u8 player, Vec2i p, i32 far) {
        std::vector<u8>& s = sight_[team_ ? 0 : player]; // a team sees with everybody's eyes
        const i32 x0 = std::max(0, (p.x - far) / kFogCell), x1 = std::min(kFog - 1, (p.x + far) / kFogCell), y0 = std::max(0, (p.y - far) / kFogCell), y1 = std::min(kFog - 1, (p.y + far) / kFogCell);
        for (i32 y = y0; y <= y1; y++) for (i32 x = x0; x <= x1; x++)
            if (dist2({x * kFogCell + kFogCell / 2, y * kFogCell + kFogCell / 2}, p) <= i64(far) * far) s[static_cast<size_t>(y * kFog + x)] = Explored | Visible;
    };
    for (const Unit& u : units_) if (!colonies_[u.owner].out) look(u.owner, u.pos, typeOf(u).sight);
    for (const Building& b : buildings_) if (!colonies_[b.owner].out) look(b.owner, b.pos, b.done ? typeOf(b).sight : 20 * kMetre);
    if (team_) for (size_t p = 1; p < sight_.size(); p++) sight_[p] = sight_[0];
}

void Sim::stepMatch() {
    const MatchParams& m = data_.match;
    if (tick_ % 5 == 0) stepSight();
    for (size_t p = 0; p < colonies_.size(); p++) {
        Colony& c = colonies_[p];
        if (team_ || c.out || c.people > 0 || c.reliefs < m.relief) continue; // a team never gives anybody up
        c.out = true;
        c.powerUse = c.speed = 0;
        for (Unit& u : units_) if (u.owner == p) { u.work = Work{}; u.state = UnitState::Idle; u.speed = 0; u.slot = u.pos; u.field.reset(); }
        for (Building& b : buildings_) if (b.owner == p && b.done) b.running = Running::NoCrew;
        tell(EventType::ColonyOut, static_cast<u8>(p));
    }
    // Key sites go to whoever has the most rovers there; a tie changes nothing. Anyone can
    // break a hold; claiming a site for yourself needs a later age.
    for (size_t i = 0; i < sites_.size(); i++) {
        KeySite& s = sites_[i];
        std::array<i32, 4> n{};
        if (team_) { // anybody lights a mast, and it stays lit for all
            if (s.owner != kNobody) continue;
            for (const Unit& u : units_) if (!flies(u) && colonies_[u.owner].age >= m.siteAge && dist(u.pos, s.pos) <= m.siteRadius) n[u.owner]++;
            const auto top = std::max_element(n.begin(), n.end());
            if (!*top) { if (s.claim) s.claim--; continue; }
            s.claimant = static_cast<u8>(top - n.begin());
            if (++s.claim < m.claimTicks) continue;
            s.owner = s.claimant;
            tell(EventType::SiteTaken, s.owner, static_cast<u32>(i));
            continue;
        }
        for (const Unit& u : units_) if (!flies(u) && !colonies_[u.owner].out && dist(u.pos, s.pos) <= m.siteRadius) n[u.owner]++;
        u8 top = 0;
        for (u8 p = 1; p < 4; p++) if (n[p] > n[top]) top = p;
        bool most = n[top] > 0;
        for (u8 p = 0; p < 4; p++) most = most && (p == top || n[p] < n[top]);
        if (!most) { if (!n[top] && s.owner == kNobody && s.claim) s.claim--; continue; }
        if (top == s.owner) s.claim = m.claimTicks;
        else if (s.owner != kNobody) {
            if (--s.claim > 0) continue;
            tell(EventType::SiteLost, s.owner, static_cast<u32>(i));
            s.owner = s.claimant = kNobody;
            s.claim = 0;
        } else if (colonies_[top].age >= m.siteAge) {
            if (s.claimant != top && s.claim) s.claim--;
            else { s.claimant = top; s.claim++; }
            if (s.claim < m.claimTicks) continue;
            s.owner = top;
            tell(EventType::SiteTaken, top, static_cast<u32>(i));
        }
    }
    for (size_t p = 0; p < colonies_.size(); p++) {
        bool all = !team_ && !sites_.empty() && !colonies_[p].out;
        for (const KeySite& s : sites_) all = all && s.owner == p;
        if (all && !colonies_[p].holding) tell(EventType::HoldsAll, static_cast<u8>(p));
        colonies_[p].holding = all ? colonies_[p].holding + 1 : 0;
    }
    if (result_.how == Win::None && !team_) {
        size_t left = 0, last = 0;
        for (size_t p = 0; p < colonies_.size(); p++) if (!colonies_[p].out) { left++; last = p; }
        const auto wins = [&](size_t p, Win how) { if (result_.how == Win::None) { result_ = {how, static_cast<u8>(p), tick_}; tell(EventType::GameOver, static_cast<u8>(p), 0, static_cast<u8>(how)); } };
        for (size_t p = 0; p < colonies_.size(); p++) {
            const Colony& c = colonies_[p];
            if (c.out) continue;
            if (c.terraform >= m.terraform * kSupply) wins(p, Win::Terraform);
            else if (c.people >= m.people) wins(p, Win::People);
            else if (c.holding >= m.holdTicks) wins(p, Win::Sites);
        }
        if (left == 1 && colonies_.size() > 1) wins(last, Win::Last);
    }
    for (Brain& b : brains_) {
        const u32 every = static_cast<u32>(data_.match.levels[b.level].thinkTicks);
        if (!colonies_[b.player].out && (tick_ + b.player * 7u) % every == 0) think(b);
    }
}

void Sim::hashMatch(Hasher& h) const {
    if (team_) h.add(u64(0x7EA7));
    for (const auto& s : sight_) for (size_t i = 0; i < s.size(); i += 8) { u64 v = 0; for (size_t k = 0; k < 8; k++) v |= u64(s[i + k]) << (k * 8); h.add(v); }
    for (const KeySite& s : sites_) { h.add(s.pos.x); h.add(s.pos.y); h.add(u64(s.owner) | u64(s.claimant) << 8 | u64(static_cast<u32>(s.claim)) << 32); }
    for (const Colony& c : colonies_) { h.add(u64(c.out) | u64(static_cast<u32>(c.reliefs)) << 8); h.add(static_cast<u64>(c.terraform)); h.add(c.holding); }
    for (const Brain& b : brains_) { h.add(u64(b.player) | u64(b.level) << 8 | u64(b.step) << 32); h.add(u64(b.wait) | u64(b.scouted) << 32); h.add(b.rng); h.add(u64(b.sent) | u64(b.full) << 32); }
    h.add(u64(result_.how) | u64(result_.winner) << 8 | u64(result_.tick) << 32);
}
} // namespace rf
