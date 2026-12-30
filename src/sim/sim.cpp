#include "sim/sim.h"
#include <algorithm>

namespace rf {
Sim::Sim(GameData data, SimConfig cfg) : data_(data.in(cfg.region)), seed_(cfg.seed), terrain_(Terrain::generate(cfg.seed, data_.world)) {
    spawnRovers(cfg.rovers > 0 ? cfg.rovers : data_.world.startRovers);
    sandbox_ = cfg.sandbox;
    const size_t far = cfg.colony ? foundColony(cfg.seed) : 0;
    if (cfg.colony) for (size_t r = 0; r < kResources; r++) colonies_[0].stock[r] += std::clamp(cfg.gift[r], 0, 200) * kSupply;
    if (cfg.colony && cfg.match) foundMatch(cfg, far);
    if (cfg.colony) foundWater();
}
Sim::Sim(GameData data, Terrain terrain, i32 rovers, bool colony) : data_(std::move(data)), terrain_(std::move(terrain)) {
    spawnRovers(rovers);
    if (colony) foundColony(1);
}

void Sim::spawnRovers(i32 count) {
    const Vec2i start = terrain_.start();
    const Vec2i sc = Terrain::cellOf(start);
    i32 goal = Terrain::cellIndex(sc.x, sc.y);
    if (!terrain_.passable(goal)) {
        // Fall back to the nearest passable ground of any region
        i64 best = INT64_MAX;
        for (i32 i = 0; i < kCells * kCells; i++)
            if (terrain_.passable(i) && dist2(Terrain::cellCentre(i), start) < best) { best = dist2(Terrain::cellCentre(i), start); goal = i; }
    }
    const auto field = fields_.get(terrain_, goal);
    const auto slots = arrivalSlots(*field, Terrain::cellCentre(goal), {kDirOne, 0}, static_cast<size_t>(count), 2 * data_.units[0].radius + cm(180));
    for (const Vec2i& p : slots) {
        Unit u;
        u.id = static_cast<UnitId>(units_.size() + 1);
        u.pos = u.slot = p;
        u.heading = normalize(kDirOne, (static_cast<i32>(u.id * 7919u % 9u) - 4) * kDirOne / 14);
        units_.push_back(u);
    }
}

const Unit* Sim::find(UnitId id) const {
    const auto it = std::lower_bound(units_.begin(), units_.end(), id, [](const Unit& u, UnitId v) { return u.id < v; });
    return it != units_.end() && it->id == id ? &*it : nullptr;
}

void Sim::queue(Command c) {
    // Keep a fixed order whatever order the network delivers: by tick, then player, then arrival.
    const auto it = std::upper_bound(pending_.begin(), pending_.end(), c, [](const Command& a, const Command& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.player < b.player;
    });
    pending_.insert(it, std::move(c));
}

void Sim::execute(const Command& c) {
    if (match_ && (c.player >= colonies_.size() || colonies_[c.player].out)) return;
    if (c.type == CommandType::Handover) {
        if (c.object) { std::erase_if(brains_, [&](const Brain& b) { return b.player == c.player; }); return; } // somebody is back
        if (match_ && !computer(c.player)) brains_.push_back({c.player, static_cast<u8>(std::min<size_t>(c.building, data_.match.levels.size() - 1)), 0, 0, 0, 0, (u64(tick_) << 8 | c.player) * 0x9E3779B97F4A7C15ull});
        return;
    }
    std::vector<UnitId> ids = c.units;
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<size_t> who;
    for (UnitId id : ids) {
        const Unit* u = find(id);
        if (u && u->owner == c.player) who.push_back(static_cast<size_t>(u - units_.data()));
    }
    if (hasColony() && c.player < colonies_.size()) executeColony(c, who);
    if (who.empty()) return;
    if (c.type == CommandType::Move) {
        const Vec2i to{std::clamp(c.target.x, 0, kWorldSize - 1), std::clamp(c.target.y, 0, kWorldSize - 1)};
        std::vector<size_t> drones;
        std::erase_if(who, [&](size_t i) { if (flies(units_[i])) drones.push_back(i); return flies(units_[i]); });
        if (!who.empty()) orderMove(who, to);
        orderFlight(drones, to);
    } else if (c.type == CommandType::Stop) {
        for (size_t i : who) { units_[i].state = UnitState::Idle; units_[i].slot = units_[i].pos; units_[i].stuckTicks = 0; units_[i].order = 0; units_[i].field.reset(); }
    }
}

std::vector<Vec2i> Sim::arrivalSlots(const FlowField& f, Vec2i target, Vec2i forward, size_t count, i32 spacing) const {
    struct Cand { i64 d; i32 a, b; Vec2i p; };
    std::vector<Vec2i> out;
    for (i32 k = static_cast<i32>(isqrt64(count)) / 2 + 3;; k *= 2) { // widen until enough free places exist
        std::vector<Cand> cands;
        for (i32 a = -k; a <= k; a++) for (i32 b = -k; b <= k; b++) {
            // Staggered rows facing the direction of travel
            const i64 u = i64(a) * spacing * 7 / 8, v = i64(b) * spacing + (a & 1) * spacing / 2;
            const i64 d = u * u + v * v;
            if (d > i64(k) * k * spacing * spacing) continue;
            const i64 x = target.x + (u * forward.x - v * forward.y) / kDirOne, y = target.y + (u * forward.y + v * forward.x) / kDirOne;
            if (x < 0 || y < 0 || x >= kWorldSize || y >= kWorldSize) continue;
            const Vec2i p{static_cast<i32>(x), static_cast<i32>(y)};
            const Vec2i c = Terrain::cellOf(p);
            const u32 cost = f.cost(Terrain::cellIndex(c.x, c.y));
            // Reachable, and not a long way round (e.g. on top of the cliff next to the target)
            if (cost == FlowField::kFar || i64(cost) > i64(isqrt64(static_cast<u64>(d))) * 17 / kCellSize + 70) continue;
            cands.push_back({d, a, b, p});
        }
        if (cands.size() >= count || k > 2 * kCells) {
            std::sort(cands.begin(), cands.end(), [](const Cand& l, const Cand& r) {
                return l.d != r.d ? l.d < r.d : l.a != r.a ? l.a < r.a : l.b < r.b; });
            for (const Cand& c : cands) { if (out.size() == count) break; out.push_back(c.p); }
            return out;
        }
    }
}

void Sim::orderMove(const std::vector<size_t>& all, Vec2i target) {
    const auto regionOf = [&](size_t i) { const Vec2i c = Terrain::cellOf(units_[i].pos); return hasColony() ? terrain_.mainRegion() : terrain_.region(Terrain::cellIndex(c.x, c.y)); };
    const u32 order = nextOrder_++;
    std::vector<size_t> left = all;
    while (!left.empty()) { // normally one round; one per separate area of the map otherwise
        const i32 region = regionOf(left.front());
        std::vector<size_t> who, rest;
        for (size_t i : left) (regionOf(i) == region ? who : rest).push_back(i);
        left = std::move(rest);
        const i32 goal = terrain_.nearestInRegion(target, region);
        if (goal < 0) continue;
        const Vec2i tc = Terrain::cellOf(target);
        const Vec2i point = Terrain::cellIndex(tc.x, tc.y) == goal ? target : Terrain::cellCentre(goal);
        const auto field = fields_.get(terrain_, goal);

        i64 cx = 0, cy = 0;
        i32 radius = 0;
        for (size_t i : who) { cx += units_[i].pos.x; cy += units_[i].pos.y; radius = std::max(radius, typeOf(units_[i]).radius); }
        const i64 n = static_cast<i64>(who.size());
        Vec2i fwd = normalize(point.x - cx / n, point.y - cy / n);
        if (!fwd.x && !fwd.y) fwd = {kDirOne, 0};
        auto slots = arrivalSlots(*field, point, fwd, who.size(), 2 * radius + cm(140));
        while (slots.size() < who.size()) slots.push_back(point);

        // Front units take the front places, row by row, so paths rarely cross.
        const auto ahead = [&](Vec2i p) { return i64(p.x) * fwd.x + i64(p.y) * fwd.y; };
        const auto side = [&](Vec2i p) { return i64(p.y) * fwd.x - i64(p.x) * fwd.y; };
        std::sort(who.begin(), who.end(), [&](size_t a, size_t b) {
            const i64 l = ahead(units_[a].pos), r = ahead(units_[b].pos); return l != r ? l > r : a < b; });
        std::sort(slots.begin(), slots.end(), [&](Vec2i a, Vec2i b) {
            const i64 l = ahead(a), r = ahead(b); return l != r ? l > r : side(a) < side(b); });
        const size_t row = std::max<size_t>(1, isqrt64(who.size()));
        for (size_t s = 0; s < who.size(); s += row) {
            const size_t e = std::min(who.size(), s + row);
            std::sort(who.begin() + static_cast<std::ptrdiff_t>(s), who.begin() + static_cast<std::ptrdiff_t>(e), [&](size_t a, size_t b) {
                const i64 l = side(units_[a].pos), r = side(units_[b].pos); return l != r ? l < r : a < b; });
            std::sort(slots.begin() + static_cast<std::ptrdiff_t>(s), slots.begin() + static_cast<std::ptrdiff_t>(e), [&](Vec2i a, Vec2i b) {
                const i64 l = side(a), r = side(b); return l != r ? l < r : ahead(a) > ahead(b); });
        }
        for (size_t k = 0; k < who.size(); k++) {
            Unit& u = units_[who[k]];
            u.state = UnitState::Moving;
            u.slot = slots[k];
            u.field = field;
            u.bestDistance = INT32_MAX;
            u.stuckTicks = 0;
            u.order = order;
            u.aiming = false;
            u.trades = 0;
        }
    }
}

void Sim::rebuildGrid() {
    gridStart_.assign(size_t(kGrid) * kGrid + 1, 0);
    gridItems_.resize(units_.size());
    const auto cell = [](Vec2i p) { return static_cast<size_t>((p.y / kGridCell) * kGrid + p.x / kGridCell); };
    for (const Unit& u : units_) gridStart_[cell(u.pos) + 1]++;
    for (size_t i = 1; i < gridStart_.size(); i++) gridStart_[i] += gridStart_[i - 1];
    std::vector<u32> at(gridStart_.begin(), gridStart_.end() - 1);
    for (size_t i = 0; i < units_.size(); i++) gridItems_[at[cell(units_[i].pos)]++] = static_cast<u32>(i);
}

// The field leads to the group's goal. A unit's own place can be out of sight of that goal
// (behind a boulder or crater), so walk back from the place towards the goal and head for
// the first point the unit can see. The goal itself is on that route, so it always works.
void Sim::chooseAim(Unit& u) const {
    constexpr i32 kSight = 80 * kMetre;
    u.aiming = false;
    if (dist(u.pos, u.slot) < kSight && terrain_.lineClear(u.pos, u.slot)) { u.aiming = true; u.aim = u.slot; u.aimRest = 0; return; }
    const auto costAt = [&](Vec2i p) { const Vec2i c = Terrain::cellOf(p); return u.field->cost(Terrain::cellIndex(c.x, c.y)); };
    const u32 slotCost = costAt(u.slot);
    if (slotCost == FlowField::kFar || costAt(u.pos) > slotCost + 60) return; // still on the way
    Vec2i p = u.slot;
    i32 walked = 0;
    for (i32 n = 1; n <= 400; n++) { // cell by cell, so the trace can never clip a rock
        const Vec2i q = u.field->nextCell(p);
        if (q == p) return;
        walked += dist(p, q);
        p = q;
        const bool atGoal = Terrain::cellOf(p) == Terrain::cellOf(Terrain::cellCentre(u.field->goal()));
        if ((n % 2 == 0 || atGoal) && dist(u.pos, p) < kSight && terrain_.lineClear(u.pos, p)) { u.aiming = true; u.aim = p; u.aimRest = walked; return; }
    }
}

// Lanes between buildings can be too narrow for two. Rovers at work that have blocked each other for long squeeze past.
static constexpr i32 kSqueeze = 20 * kTicksPerSecond;
bool Sim::squeeze(const Unit& a, const Unit& b) const {
    const auto held = [&](const Unit& u) { return !flies(u) && u.state == UnitState::Moving && u.work.job != Job::None && u.stuckTicks > kSqueeze; };
    return held(a) && held(b);
}

void Sim::steer(size_t i, Vec2i& velocity, Vec2i& heading, i32& speed) const {
    const Unit& u = units_[i];
    const UnitType& t = typeOf(u);
    if (t.flies) { fly(i, velocity, heading, speed); return; }
    velocity = {};
    heading = u.heading;
    speed = std::max(0, u.speed - 2 * t.accel);
    if (u.state != UnitState::Moving || u.work.boarding) { speed = 0; return; }
    const i32 top = hasColony() ? topSpeed(u) : t.speed;

    const i32 toSlot = dist(u.pos, u.slot);
    Vec2i want;
    if (u.aiming) want = normalize(i64(u.aim.x) - u.pos.x, i64(u.aim.y) - u.pos.y);
    else if (u.stuckTicks > 12) { const Vec2i n = u.field->nextCell(u.pos); want = normalize(i64(n.x) - u.pos.x, i64(n.y) - u.pos.y); } // snagged on a corner
    else want = u.field->direction(terrain_, u.pos);
    if (!want.x && !want.y) want = normalize(i64(u.slot.x) - u.pos.x, i64(u.slot.y) - u.pos.y);

    // Keep a little distance to others; steer round those ahead on a consistent side.
    i64 ax = 0, ay = 0;
    i64 limit = top;
    bool noseToNose = false;
    if (toSlot > 3 * kMetre) nearby(u.pos, [&](size_t k) {
        if (k == i) return;
        const Unit& o = units_[k];
        if (flies(o) || squeeze(u, o)) return;
        const i32 touch = t.radius + typeOf(o).radius;
        const i32 reach = touch + 2 * kMetre + kMetre / 2;
        const i64 dx = i64(u.pos.x) - o.pos.x, dy = i64(u.pos.y) - o.pos.y;
        const i64 d2 = dx * dx + dy * dy;
        if (d2 >= i64(reach) * reach || d2 == 0) return;
        const i32 d = static_cast<i32>(isqrt64(static_cast<u64>(d2)));
        const i64 w = (reach - d) * i64(4096) / (reach - touch);
        const Vec2i away = normalize(dx, dy);
        ax += away.x * w >> 12;
        ay += away.y * w >> 12;
        const i64 front = -(i64(away.x) * want.x + i64(away.y) * want.y) >> 14;
        if (front > kDirOne * 3 / 4) {
            // Only brake for something slower: a moving queue keeps its speed.
            const i64 along = std::max<i64>(0, (i64(o.heading.x) * want.x + i64(o.heading.y) * want.y) >> 14);
            if (d - touch < kMetre / 2) limit = std::min<i64>(limit, o.speed * along / kDirOne + top / 3);
            const Vec2i theirs = normalize(i64(o.slot.x) - o.pos.x, i64(o.slot.y) - o.pos.y);
            noseToNose = noseToNose || (o.state == UnitState::Moving && o.stuckTicks > 5 * kTicksPerSecond && (i64(theirs.x) * want.x + i64(theirs.y) * want.y) >> 14 < -kDirOne / 3);
            const i64 cross = i64(want.x) * -away.y - i64(want.y) * -away.x; // >0: obstacle is to the left
            const i64 s = cross > 0 ? 1 : -1;
            ax += s * want.y * w >> 13;
            ay -= s * want.x * w >> 13;
        }
    });
    // Two rovers at work that want past each other and have stood there a while: each bears to its right.
    if (noseToNose && u.work.job != Job::None && u.stuckTicks > 10 * kTicksPerSecond) { want = normalize(i64(want.x) - 2 * i64(want.y), i64(want.y) + 2 * i64(want.x)); ax = ay = 0; }
    // Avoidance may bend the route but never outweigh it.
    const i64 push = isqrt64(static_cast<u64>(ax * ax + ay * ay)), cap = kDirOne * 4 / 10;
    if (push > cap) { ax = ax * cap / push; ay = ay * cap / push; }
    const Vec2i dir = normalize(i64(want.x) * 10 + ax * 10, i64(want.y) * 10 + ay * 10);

    // Turn towards dir by at most the allowed angle.
    const i64 cross = i64(u.heading.x) * dir.y - i64(u.heading.y) * dir.x;
    const i64 dot = i64(u.heading.x) * dir.x + i64(u.heading.y) * dir.y;
    if (dir.x || dir.y) {
        if (dot > 0 && std::abs(cross) >> 14 <= t.turnSin) heading = dir;
        else {
            const i64 s = cross >= 0 ? t.turnSin : -t.turnSin;
            heading = normalize(i64(u.heading.x) * t.turnCos - u.heading.y * s, i64(u.heading.x) * s + i64(u.heading.y) * t.turnCos);
        }
    }
    // Slow down in turns, before stopping and when boxed in.
    const i64 align = std::max<i64>(0, (i64(heading.x) * dir.x + i64(heading.y) * dir.y) >> 14);
    i64 target = i64(top) * align / kDirOne * align / kDirOne;
    const i32 brake = static_cast<i32>(isqrt64(static_cast<u64>(2 * i64(t.accel) * toSlot)));
    target = std::min<i64>(target, std::max(brake, top / 8));
    target = std::min(target, limit);
    // Wedged in a crowd: take turns easing off, which breaks the jam.
    if (u.stuckTicks > 30 && toSlot > 3 * kMetre && (u.id * 7 + tick_ / 24) % 3 == 0) target = 0;
    if (target > u.speed) speed = static_cast<i32>(std::min<i64>(target, u.speed + t.accel));
    else speed = static_cast<i32>(std::max<i64>(target, u.speed - 3 * t.accel));
    speed = std::min(speed, toSlot);
    // For the last couple of metres roll straight in, instead of circling the spot.
    const Vec2i go = toSlot < 2 * kMetre + kMetre / 2 ? want : heading;
    if (toSlot < 2 * kMetre + kMetre / 2) speed = std::min(toSlot, std::max(speed, top / 6));
    velocity = {static_cast<i32>(i64(go.x) * speed / kDirOne), static_cast<i32>(i64(go.y) * speed / kDirOne)};
}

void Sim::tryMove(Unit& u, i64 dx, i64 dy) const {
    const Vec2i full{static_cast<i32>(u.pos.x + dx), static_cast<i32>(u.pos.y + dy)};
    if (flies(u)) { u.pos = {std::clamp(full.x, 0, kWorldSize - 1), std::clamp(full.y, 0, kWorldSize - 1)}; return; }
    // Same region, not just passable: a shove must not land anyone in a sealed-off pocket.
    const auto region = [&](Vec2i p) { const Vec2i c = Terrain::cellOf(p); return terrain_.region(Terrain::cellIndex(c.x, c.y)); };
    const i32 here = region(u.pos);
    if (region(full) == here) u.pos = full;
    else if (region({full.x, u.pos.y}) == here) u.pos.x = full.x; // slide along the wall
    else if (region({u.pos.x, full.y}) == here) u.pos.y = full.y;
}

void Sim::separate() {
    for (int pass = 0; pass < 3; pass++) {
        rebuildGrid();
        for (size_t i = 0; i < units_.size(); i++) {
            nearby(units_[i].pos, [&](size_t k) {
                if (k <= i) return;
                Unit &a = units_[i], &b = units_[k];
                if (flies(a) || flies(b)) { // nothing on the ground is in a drone's way; hovering ones drift apart
                    if (!flies(a) || !flies(b) || a.state != UnitState::Idle || b.state != UnitState::Idle || a.grounded || b.grounded) return;
                }
                if (squeeze(a, b)) return;
                const i32 touch = typeOf(a).radius + typeOf(b).radius;
                i64 dx = i64(b.pos.x) - a.pos.x, dy = i64(b.pos.y) - a.pos.y;
                const i64 d2 = dx * dx + dy * dy;
                if (d2 >= i64(touch) * touch) return;
                if (d2 == 0) { dx = 1; dy = static_cast<i64>(k % 3) - 1; }
                const Vec2i n = normalize(dx, dy);
                const i64 push = touch - isqrt64(static_cast<u64>(d2)) + 1;
                // Parked units give way less than moving ones
                i64 wa = 8, wb = 8;
                if (a.state != b.state && std::max(a.stuckTicks, b.stuckTicks) < kTicksPerSecond) (a.state == UnitState::Idle ? wa : wb) = 4, (a.state == UnitState::Idle ? wb : wa) = 12;
                tryMove(a, -n.x * push * wa / (16 * i64(kDirOne)), -n.y * push * wa / (16 * i64(kDirOne)));
                tryMove(b, n.x * push * wb / (16 * i64(kDirOne)), n.y * push * wb / (16 * i64(kDirOne)));
            });
        }
    }
}

// A unit held up behind a parked member of its own group takes that place and sends
// the parked one on. Late arrivals ripple through a formation instead of jamming.
void Sim::tradePlaces() {
    constexpr i32 kMaxTrades = 16;
    rebuildGrid();
    for (size_t i = 0; i < units_.size(); i++) {
        Unit& u = units_[i];
        if (u.state != UnitState::Moving || flies(u) || u.stuckTicks < 6 || u.trades >= kMaxTrades) continue;
        const i64 mine = dist2(u.pos, u.slot);
        size_t best = i;
        i64 bestD = INT64_MAX;
        nearby(u.pos, [&](size_t k) {
            const Unit& o = units_[k];
            if (o.state != UnitState::Idle || flies(o) || o.order != u.order || o.owner != u.owner || o.trades >= kMaxTrades) return;
            const i32 reach = typeOf(u).radius + typeOf(o).radius + 2 * kMetre;
            if (dist2(u.pos, o.pos) > i64(reach) * reach) return;
            // The sum of squared distances must drop, so trades always come to an end.
            const i64 d = dist2(o.pos, u.slot) + dist2(u.pos, o.slot);
            if (d >= mine + dist2(o.pos, o.slot)) return;
            if (d < bestD || (d == bestD && k < best)) { bestD = d; best = k; }
        });
        if (best == i) continue;
        Unit& o = units_[best];
        std::swap(u.slot, o.slot);
        u.trades++; o.trades++;
        o.state = UnitState::Moving;
        o.field = u.field;
        u.aiming = o.aiming = false;
        chooseAim(u);
        chooseAim(o);
        u.bestDistance = o.bestDistance = INT32_MAX;
        u.stuckTicks = o.stuckTicks = 0;
    }
}

void Sim::step() {
    size_t done = 0;
    while (done < pending_.size() && pending_[done].tick <= tick_) execute(pending_[done++]);
    pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(done));

    rebuildGrid();
    for (Unit& u : units_)
        if (u.state == UnitState::Moving && !flies(u) && ((tick_ + u.id) % 6 == 0 || (u.aiming && u.aimRest && dist(u.pos, u.aim) < 2 * kMetre))) chooseAim(u);
    struct Next { Vec2i v, h; i32 s; };
    std::vector<Next> next(units_.size());
    for (size_t i = 0; i < units_.size(); i++) steer(i, next[i].v, next[i].h, next[i].s);
    for (size_t i = 0; i < units_.size(); i++) {
        units_[i].heading = next[i].h;
        units_[i].speed = next[i].s;
        if (hasColony() && !flies(units_[i]) && offRoad(units_[i])) { // a building went up here: drive straight out
            Unit& u = units_[i];
            const i32 out = terrain_.nearestInRegion(u.pos, terrain_.mainRegion());
            if (out < 0) continue;
            const Vec2i to = Terrain::cellCentre(out), d = normalize(i64(to.x) - u.pos.x, i64(to.y) - u.pos.y);
            const i64 v = std::min<i64>(typeOf(u).speed / 2, dist(to, u.pos));
            u.heading = d;
            u.pos = {static_cast<i32>(u.pos.x + d.x * v / kDirOne), static_cast<i32>(u.pos.y + d.y * v / kDirOne)};
        } else if (next[i].v.x || next[i].v.y) tryMove(units_[i], next[i].v.x, next[i].v.y);
    }
    separate();

    for (Unit& u : units_) {
        if (u.state != UnitState::Moving || u.work.boarding || u.grounded) continue;
        const i32 d = dist(u.pos, u.slot);
        if (flies(u)) {
            if (d < u.bestDistance - kMetre / 4) { u.bestDistance = d; u.stuckTicks = 0; } else u.stuckTicks++;
            if (d < kMetre / 3 || u.stuckTicks > 5 * kTicksPerSecond) { u.state = UnitState::Idle; u.speed = 0; u.stuckTicks = 0; }
            continue;
        }
        const Vec2i c = Terrain::cellOf(u.pos);
        // Remaining trip: path cost while on the way, then the traced distance to the place
        const u32 pathCost = u.field->cost(Terrain::cellIndex(c.x, c.y));
        const i32 remaining = u.aiming ? dist(u.pos, u.aim) + u.aimRest
            : pathCost == FlowField::kFar ? INT32_MAX / 2 : static_cast<i32>(std::min<i64>(i64(pathCost) * kCellSize / 10, INT32_MAX / 4)) + 400 * kMetre;
        if (remaining < u.bestDistance - kMetre / 4) {
            u.bestDistance = remaining;
            bool passing = false; // still beside the one it squeezes past
            if (u.stuckTicks > kSqueeze) nearby(u.pos, [&](size_t k) { const Unit& o = units_[k]; passing = passing || (o.id != u.id && squeeze(u, o) && dist(u.pos, o.pos) < typeOf(u).radius + typeOf(o).radius); });
            if (!passing) u.stuckTicks = 0;
        } else u.stuckTicks++;
        const bool arrived = d < kMetre / 3;
        const bool closeEnough = u.aiming && !u.aimRest && d < 14 * kMetre && u.stuckTicks > 2 * kTicksPerSecond;
        const bool hopeless = u.aiming && u.stuckTicks > (d < 30 * kMetre ? 15 : 90) * kTicksPerSecond;
        if (arrived || closeEnough || hopeless) { u.state = UnitState::Idle; u.speed = 0; u.stuckTicks = 0; u.field.reset(); }
    }
    tradePlaces();
    if (hasColony()) stepColony();
    if (match_) stepMatch();
    tick_++;
}

u64 Sim::hash() const {
    Hasher h;
    h.add(static_cast<u64>(tick_));
    h.add(static_cast<u64>(pending_.size()) | u64(nextOrder_) << 32);
    for (const Unit& u : units_) {
        h.add(static_cast<u64>(u.id) | u64(u.owner) << 32 | u64(u.type) << 40 | u64(u.state) << 48);
        for (i32 v : {u.pos.x, u.pos.y, u.heading.x, u.heading.y, u.speed, u.slot.x, u.slot.y, u.bestDistance, u.stuckTicks}) h.add(v);
        h.add(static_cast<u64>(u.order) | u64(u.aiming) << 32);
        for (i32 v : {u.aim.x, u.aim.y, u.aimRest, u.trades}) h.add(v);
        h.add(u.field ? u.field->goal() : -1);
        if (flies(u)) { h.add(static_cast<u64>(u.grounded)); h.add(u.rest.x); h.add(u.rest.y); }
    }
    if (hasColony()) hashColony(h);
    if (match_) hashMatch(h);
    return h.h;
}
} // namespace rf
