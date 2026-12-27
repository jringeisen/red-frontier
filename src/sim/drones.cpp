// Cargo drones: they fly straight over everything, gather by themselves and touch nothing on the
// ground. No routes, no crews. A dust storm keeps them down; their orders wait until it is over.
#include "sim/sim.h"

namespace rf {
// Places round a middle, six to the first ring, twelve to the second and so on. In thousandths of the gap.
static Vec2i honeycomb(i32 k) {
    static constexpr i32 kSide[6][2] = {{1000, 0}, {500, 866}, {-500, 866}, {-1000, 0}, {-500, -866}, {500, -866}};
    if (k <= 0) return {};
    i32 ring = 1;
    while (k > 6 * ring) { k -= 6 * ring; ring++; }
    const i32 side = (k - 1) / ring, along = (k - 1) % ring, next = (side + 2) % 6;
    return {kSide[side][0] * ring + kSide[next][0] * along, kSide[side][1] * ring + kSide[next][1] * along};
}
static Vec2i beside(Vec2i p, i32 k, i32 gap) {
    const Vec2i h = honeycomb(k);
    return {static_cast<i32>(p.x + i64(h.x) * gap / 1000), static_cast<i32>(p.y + i64(h.y) * gap / 1000)};
}

i32 Sim::fleet(u8 player, bool drones) const {
    i32 n = 0;
    for (const Unit& u : units_) n += u.owner == player && flies(u) == drones;
    for (const Building& b : buildings_) if (b.owner == player && typeOf(b).drones == drones) n += b.queue;
    return n;
}

void Sim::flyTo(Unit& u, Vec2i p) {
    u.slot = {std::clamp(p.x, 0, kWorldSize - 1), std::clamp(p.y, 0, kWorldSize - 1)};
    u.state = UnitState::Moving;
    u.field.reset();
    u.bestDistance = INT32_MAX;
    u.stuckTicks = u.trades = 0;
    u.aiming = false;
    u.order = nextOrder_++;
}
void Sim::orderFlight(const std::vector<size_t>& who, Vec2i target) {
    i32 k = 0;
    for (size_t i : who) flyTo(units_[i], beside(target, k++, 2 * typeOf(units_[i]).radius + cm(150)));
}
// Hovering places over a deposit or a store: the least taken, the nearest among equals
void Sim::flyToSite(Unit& u, Vec2i site) {
    const i32 gap = 2 * typeOf(u).radius + cm(120);
    std::array<i32, 19> taken{};
    std::array<Vec2i, 19> all;
    for (size_t k = 0; k < all.size(); k++) all[k] = beside(site, static_cast<i32>(k), gap);
    for (const Unit& o : units_) if (o.id != u.id && flies(o) && o.work.job != Job::None && o.work.site == u.work.site)
        for (size_t k = 0; k < all.size(); k++) taken[k] += o.slot == all[k];
    size_t best = 0;
    for (size_t k = 1; k < all.size(); k++)
        if (taken[k] < taken[best] || (taken[k] == taken[best] && dist2(all[k], u.pos) < dist2(all[best], u.pos))) best = k;
    flyTo(u, all[best]);
}

void Sim::fly(size_t i, Vec2i& velocity, Vec2i& heading, i32& speed) const {
    const Unit& u = units_[i];
    const UnitType& t = typeOf(u);
    velocity = {};
    heading = u.heading;
    speed = 0;
    if (!u.grounded && u.state != UnitState::Moving) return;
    const Vec2i to = u.grounded ? u.rest : u.slot;
    const i32 left = dist(u.pos, to), top = hasColony() ? topSpeed(u) : t.speed;
    if (!left) return;
    const Vec2i want = normalize(i64(to.x) - u.pos.x, i64(to.y) - u.pos.y);
    // Loosely apart from each other: away from those close by, and past oncoming ones on the right
    i64 ax = 0, ay = 0;
    if (left > 8 * kMetre) nearby(u.pos, [&](size_t k) {
        const Unit& o = units_[k];
        if (k == i || !flies(o)) return;
        const i32 reach = t.radius + typeOf(o).radius + 3 * kMetre, d = dist(u.pos, o.pos);
        if (d >= reach) return;
        const Vec2i away = normalize(i64(u.pos.x) - o.pos.x, i64(u.pos.y) - o.pos.y);
        const i64 w = i64(reach - d) * 4096 / reach;
        ax += (i64(away.x) - want.y) * w >> 13;
        ay += (i64(away.y) + want.x) * w >> 13;
    });
    const i64 push = isqrt64(static_cast<u64>(ax * ax + ay * ay)), cap = kDirOne * 4 / 10;
    if (push > cap) { ax = ax * cap / push; ay = ay * cap / push; }
    const Vec2i dir = normalize(want.x + ax, want.y + ay);
    const i64 cross = i64(u.heading.x) * dir.y - i64(u.heading.y) * dir.x, dot = i64(u.heading.x) * dir.x + i64(u.heading.y) * dir.y;
    if (dot > 0 && std::abs(cross) >> 14 <= t.turnSin) heading = dir;
    else {
        const i64 s = cross >= 0 ? t.turnSin : -t.turnSin;
        heading = normalize(i64(u.heading.x) * t.turnCos - u.heading.y * s, i64(u.heading.x) * s + i64(u.heading.y) * t.turnCos);
    }
    const i64 align = std::max<i64>(0, (i64(heading.x) * dir.x + i64(heading.y) * dir.y) >> 14);
    i64 target = i64(top) * align / kDirOne * align / kDirOne;
    target = std::min<i64>(target, std::max<i64>(isqrt64(static_cast<u64>(2 * i64(t.accel) * left)), top / 8));
    const bool close = left < 3 * kMetre; // the last bit it drifts, whatever way it faces
    if (close) target = std::max<i64>(target, top / 8);
    speed = static_cast<i32>(target > u.speed ? std::min<i64>(target, u.speed + t.accel) : std::max<i64>(target, u.speed - 3 * t.accel));
    speed = std::min(speed, left);
    const Vec2i go = close ? want : heading;
    velocity = {static_cast<i32>(i64(go.x) * speed / kDirOne), static_cast<i32>(i64(go.y) * speed / kDirOne)};
}

// ---- on the ground ----------------------------------------------------------------
bool Sim::canLand(const Unit& u, Vec2i p) const {
    if (p.x < 0 || p.y < 0 || p.x >= kWorldSize || p.y >= kWorldSize) return false;
    const i32 r = typeOf(u).radius;
    const Vec2i c = Terrain::cellOf(p);
    bool ok = terrain_.region(Terrain::cellIndex(c.x, c.y)) == terrain_.mainRegion();
    if (!ok) for (const Building& b : buildings_) {
        const i32 in = typeOf(b).size * kCellSize / 2 - r;
        ok = ok || (typeOf(b).drones && b.done && b.owner == u.owner && std::abs(p.x - b.pos.x) <= in && std::abs(p.y - b.pos.y) <= in);
    }
    if (!ok) return false;
    for (const Deposit& d : deposits_) if (d.amount > 0 && dist2(d.pos, p) < i64(7 * kMetre) * (7 * kMetre)) return false;
    for (const Unit& o : units_) if (o.id != u.id) {
        const bool drone = flies(o);
        if (!o.grounded && (o.state != UnitState::Idle || (drone && o.work.job != Job::None))) continue; // it moves on, or hovers
        const i64 room = r + typeOf(o).radius;
        if (dist2(o.grounded ? o.rest : o.pos, p) < room * room) return false;
    }
    return true;
}
Vec2i Sim::landingSpot(const Unit& u) const {
    if (u.state == UnitState::Idle && u.work.job == Job::None && canLand(u, u.pos)) return u.pos; // stands already
    const Building* pad = nullptr;
    for (const Building& b : buildings_)
        if (b.owner == u.owner && b.done && typeOf(b).drones && dist(b.pos, u.pos) < 60 * kMetre && (!pad || dist2(b.pos, u.pos) < dist2(pad->pos, u.pos))) pad = &b;
    if (pad) {
        const i32 q = typeOf(*pad).size * kCellSize / 4 - cm(25);
        for (i32 k = 0; k < 4; k++) if (const Vec2i p{pad->pos.x + (k & 1 ? q : -q), pad->pos.y + (k & 2 ? q : -q)}; canLand(u, p)) return p;
    }
    if (canLand(u, u.pos)) return u.pos;
    const Vec2i c = Terrain::cellOf(u.pos);
    for (i32 r = 1; r < 60; r++) {
        Vec2i best{-1, -1};
        for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
            if (!Terrain::inside(c.x + x, c.y + y)) continue;
            const Vec2i p = Terrain::cellCentre(Terrain::cellIndex(c.x + x, c.y + y));
            if ((best.x < 0 || dist2(p, u.pos) < dist2(best, u.pos)) && canLand(u, p)) best = p;
        }
        if (best.x >= 0) return best;
    }
    return u.pos; // nowhere to go: it holds its place in the air
}
void Sim::stepDrones() {
    const bool down = storm();
    for (Unit& u : units_) if (flies(u) && u.grounded != down) {
        if (down) {
            u.rest = landingSpot(u);
            // Broken off: it comes back to the same place and starts loading or unloading again
            if (Work& w = u.work; w.job != Job::None && (w.phase == Phase::Load || w.phase == Phase::Unload)) { w.phase = w.phase == Phase::Load ? Phase::Go : Phase::Home; w.timer = 0; flyTo(u, u.pos); }
        } else if (u.state == UnitState::Idle) u.slot = u.pos;
        u.grounded = down;
        u.speed = 0;
    }
}
} // namespace rf
