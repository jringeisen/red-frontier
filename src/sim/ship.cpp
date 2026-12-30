// The ship to a new world: it stands on the launch site and grows with what flows there from the stores. In a team there is one
// site and one ship for everybody, and each settlement gives a share of the same size; otherwise everybody builds their own.
#include "sim/sim.h"

namespace rf {
const Building* Sim::launchSite(u8 player) const {
    for (const Building& b : buildings_) if ((team_ || b.owner == player) && typeOf(b).launch) return &b;
    return nullptr;
}
i32 Sim::crewShare(u8 player) const { // four in all, whoever sends them
    const i32 all = data_.colony.ship.crew, n = team_ ? static_cast<i32>(colonies_.size()) : 1;
    return team_ ? all / n + (player < all % n) : all;
}
ShipStage Sim::ownStage(const Colony& c) const {
    const ShipParams& s = data_.colony.ship;
    const auto full = [&](size_t part) { return c.given[part] >= s.need[part] * kSupply; };
    return !full(ShipMetals) || !full(ShipRegolith) ? ShipHull : !full(ShipIce) ? ShipFuel : !full(ShipFood) ? ShipProvisions : ShipCrew;
}
ShipStage Sim::shipStage(u8 player) const { // of the whole ship: as far as the last of them has come
    ShipStage least = ShipReady;
    for (size_t p = 0; p < colonies_.size(); p++) if (team_ || p == player) {
        const ShipStage own = ownStage(colonies_[p]);
        least = std::min(least, own == ShipCrew && colonies_[p].sent >= crewShare(static_cast<u8>(p)) ? ShipReady : own);
    }
    return least;
}
i32 Sim::shipShare(u8 player, size_t part) const {
    i64 have = 0, want = 0;
    for (size_t p = 0; p < colonies_.size(); p++) if (team_ || p == player) { have += colonies_[p].given[part]; want += data_.colony.ship.need[part] * kSupply; }
    return want ? static_cast<i32>(have * 1000 / want) : 1000;
}
i32 Sim::shipCrew(u8 player) const { i32 n = 0; for (size_t p = 0; p < colonies_.size(); p++) if (team_ || p == player) n += colonies_[p].sent; return n; }

// So much regolith refineries leave: more, the more metals there are already, and enough for the hull of the ship
i32 Sim::soilKept(u8 player) const {
    const ColonyParams& p = data_.colony;
    return std::max({p.saveRegolith, colonies_[player].whole(Metals) * p.saveSoilPct / 100, hullWaits(player) ? p.ship.keep + 100 : 0});
}
bool Sim::hullWaits(u8 player) const {
    const Colony& c = colonies_[player];
    const ShipParams& s = data_.colony.ship;
    if (!s.crew || c.shipRest || c.given[ShipRegolith] >= s.need[ShipRegolith] * kSupply) return false;
    const Building* site = launchSite(player);
    return site && site->done && c.age >= typeOf(*site).age;
}

Sim::Launch Sim::canLaunch(u8 player) const {
    if (colonies_[player].gone) return Launch::Gone;
    const Building* site = launchSite(player);
    if (!data_.colony.ship.crew || !site || !site->done || shipStage(player) != ShipReady) return Launch::NotReady;
    return storm() || thunder() ? Launch::Storm : Launch::Ok;
}
void Sim::launch(u8 player) {
    if (canLaunch(player) != Launch::Ok) return;
    const u32 site = launchSite(player)->id;
    for (size_t p = 0; p < colonies_.size(); p++) if (team_ || p == player) { colonies_[p].gone = std::max<u32>(1, tick_); colonies_[p].ship = ShipAway; tell(EventType::ShipLeft, static_cast<u8>(p), site); }
}

void Sim::stepShip() {
    const ShipParams& s = data_.colony.ship;
    if (!s.crew) return;
    for (size_t i = 0; i < colonies_.size(); i++) {
        Colony& c = colonies_[i];
        const u8 player = static_cast<u8>(i);
        if (c.gone) { c.ship = ShipAway; continue; }
        c.ship = ShipNoSite;
        const Building* site = launchSite(player);
        if (!site || !site->done || c.out) continue;
        const ShipStage before = shipStage(player), own = ownStage(c);
        if (before == ShipReady) { c.ship = ShipDone; continue; }
        if (own == ShipCrew && (before < ShipCrew || c.sent >= crewShare(player))) { c.ship = ShipWaits; continue; }  // for the others
        if (c.age < typeOf(*site).age) { c.ship = ShipTooEarly; continue; }
        if (c.shipRest) { c.ship = ShipPaused; continue; }
        if (site->running != Running::Working) { c.ship = ShipIdle; continue; }
        if (own == ShipCrew) {
            c.ship = ShipFlows;
            if (c.people > 1 && ++c.boarding >= s.boardTicks) { c.boarding = 0; c.people--; c.sent++; }
        } else {
            c.ship = ShipShort;
            const i64 speed = colonies_[site->owner].speed;
            // The stores keep enough for building, for two minutes of water and for three minutes of food
            const auto flow = [&](size_t part, i64& from, i64 keep) {
                const i64 want = s.need[part] * kSupply - c.given[part];
                if (want <= 0) return;
                const i64 n = std::min({want, s.rate[part] * speed, from - keep * kSupply});
                if (n <= 0) return;
                from -= n; c.given[part] += n; c.ship = ShipFlows;
            };
            if (own == ShipHull) { flow(ShipMetals, c.stock[Metals], s.keep); flow(ShipRegolith, c.stock[Regolith], s.keep); }
            else if (own == ShipFuel) flow(ShipIce, c.stock[Ice], s.keep + i64(c.people) * data_.colony.waterUse * 2);
            else flow(ShipFood, c.food, i64(c.people) * data_.colony.foodUse * 3);
        }
        if (const ShipStage now = shipStage(player); now != before) for (size_t p = 0; p < colonies_.size(); p++) if (team_ || p == i) tell(EventType::ShipGrew, static_cast<u8>(p), site->id, now);
    }
}
void Sim::hashShip(Hasher& h) const { // nothing before there is one: older games stay what they were
    for (const Colony& c : colonies_) {
        bool any = c.sent || c.boarding || c.shipRest || c.gone;
        for (i64 g : c.given) any = any || g;
        if (!any) continue;
        for (i64 g : c.given) h.add(static_cast<u64>(g));
        h.add(u64(static_cast<u32>(c.sent)) | u64(static_cast<u32>(c.boarding)) << 32); h.add(u64(c.shipRest) | u64(c.gone) << 1);
    }
}
} // namespace rf
