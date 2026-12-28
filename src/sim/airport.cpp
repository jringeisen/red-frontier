// Airports: planes bring people in groups and supplies of the kind that was asked for. Only the timetable is kept here;
// how a plane flies, lands and taxies is a matter of looks (client/planes.h).
#include "sim/sim.h"

namespace rf {
const Airfield* Sim::airfield(u32 building) const {
    for (const Airfield& f : airfields_) if (f.building == building) return &f;
    return nullptr;
}
const Building* Sim::airportOf(u8 player) const {
    if (airfields_.empty()) return nullptr;
    for (const Building& b : buildings_) if (b.owner == player && b.done && b.linked && typeOf(b).airport) return &b;
    return nullptr;
}
i32 Sim::waiting(u8 player) const {
    const Colony& c = colonies_[player];
    return std::min({c.arriving / (data_.colony.arriveTicks * 100), data_.colony.flightSeats, std::max(0, std::min(c.housing, c.limit) - c.people)});
}
// People gather for the next plane at the pace at which they would have come one by one
void Sim::stepAirport(Colony& c, u8 player, bool welcome) {
    const ColonyParams& p = data_.colony;
    const Building& b = *airportOf(player);
    Airfield& f = *std::find_if(airfields_.begin(), airfields_.end(), [&](const Airfield& a) { return a.building == b.id; });
    const i32 one = p.arriveTicks * 100, room = std::min(p.flightSeats, std::max(0, std::min(c.housing, c.limit) - c.people));
    if (welcome) c.arriving = std::min(c.arriving + (100 + c.arrivePct) * (100 + c.perks[PArrive]) / 100, std::max(c.arriving, room * one));
    f.since++;
    const i32 left = f.left(p.flightTicks);
    if (left == kApproach && !f.coming) {         // does one set out now?
        if (grounded() || b.running != Running::Working || c.speed < 500) return; // the clock waits
        if (f.cargoNext(p.flightTicks)) f.coming = c.stock[f.cargo] < c.capacity * kSupply ? CargoFlight : NoFlight;
        else f.coming = welcome && waiting(player) > 0 ? PeopleFlight : NoFlight;
    }
    f.clock = (f.clock + 1) % (2 * p.flightTicks);
    if (left > 1) return;
    if (f.coming == CargoFlight) {
        i64& s = c.stock[f.cargo];
        s = std::min(std::max(s, c.capacity * kSupply), s + p.flightCargo * kSupply);
        tell(EventType::PlaneCame, player, b.id);
    } else if (f.coming == PeopleFlight) {
        const i32 n = waiting(player);
        c.people += n;
        c.arriving -= n * one;
        tell(EventType::PlaneCame, player, b.id, static_cast<u8>(n));
    }
    if (f.coming) { f.was = f.coming; f.since = 0; }
    f.coming = NoFlight;
}
void Sim::hashAirports(Hasher& h) const {
    for (const Airfield& f : airfields_) { h.add(u64(f.building) | u64(f.cargo) << 32 | u64(f.coming) << 40 | u64(f.was) << 48); h.add(f.clock); h.add(f.since); }
}
} // namespace rf
