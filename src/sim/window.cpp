// The supply ship from Earth. It lands every second dawn; the time in between is a window. Each window has a forecast, the same
// for everybody, which comes true on the last day. Each settlement orders one thing for the next ship and pays at once.
#include "sim/sim.h"

namespace rf {
bool Sim::brings(Forecast f) const { return window_.struck && (window_.forecast[0] == f || window_.forecast[1] == f); }
bool Sim::foretold(Forecast f) const { return window_.number && (window_.forecast[0] == f || window_.forecast[1] == f); }
i32 Sim::heatPct() const { return brings(FCold) ? data_.window.forecasts[FCold].amount : 100; }
bool Sim::kitFor(u8 player, u8 type) const { return data_.window.on() && colonies_[player].kits[KReactor] && type == data_.window.offers[OReactor].building; }

i32 Sim::crowdRoom(u8 player) const {
    const Colony& c = colonies_[player];
    if (c.out || c.age < data_.window.crowd.age) return 0;
    const i32 ordered = c.coming(OSettlers) ? offerAmount(player, OSettlers) : 0;
    return std::clamp(std::min(c.housing, c.limit) - ordered - c.people, 0, data_.window.crowd.people);
}
i32 Sim::offerPrice(u8 player, Offer o) const {
    const OfferType& t = data_.window.offers[o];
    const i32 price = t.price * data_.window.pricePct[static_cast<size_t>(std::clamp(colonies_[player].age - 1, 0, 4))] / 100;
    return t.pay == kPayFood && foretold(FHarvest) ? price * data_.window.forecasts[FHarvest].amount / 100 : price;
}
i32 Sim::offerAmount(u8 player, Offer o) const { return data_.window.offers[o].amount + data_.window.offers[o].more * std::clamp(colonies_[player].age - 1, 0, 4); }
static i64& purse(Colony& c, u8 pay) { return pay == kPayFood ? c.food : c.stock[pay]; }
// Which place in the ship an order takes: a free one, or that of the last order
static size_t berth(const Colony& c, size_t room) { for (size_t i = 0; i < room; i++) if (!c.ordered[i]) return i; return room - 1; }
void Sim::giveBack(Colony& c, size_t i) const {
    if (c.ordered[i]) purse(c, data_.window.offers[c.ordered[i] - 1u].pay) += i64(c.paid[i]) * kSupply;
    c.ordered[i] = 0; c.paid[i] = 0;
}
bool Sim::canOrder(u8 player, Offer o) const {
    if (!window_.number || o >= kOffers) return false;
    Colony c = colonies_[player]; // with what comes back for an order it would replace
    if (c.out || c.coming(o) || std::find(c.offers.begin(), c.offers.end(), u8(o + 1)) == c.offers.end()) return false;
    giveBack(c, berth(c, shipRoom(player)));
    return purse(c, data_.window.offers[o].pay) >= i64(offerPrice(player, o)) * kSupply;
}
// The same order once more takes it back. When the ship is full, a new one takes the place of the last.
void Sim::orderOffer(u8 player, u8 offer) {
    const Offer o = static_cast<Offer>(offer);
    Colony& c = colonies_[player];
    if (!window_.number || offer >= kOffers) return;
    for (size_t i = 0; i < kShipRoom; i++) if (c.ordered[i] == offer + 1) { giveBack(c, i); return; }
    if (!canOrder(player, o)) return;
    const size_t i = berth(c, shipRoom(player));
    giveBack(c, i);
    c.ordered[i] = static_cast<u8>(offer + 1);
    c.paid[i] = offerPrice(player, o);
    purse(c, data_.window.offers[o].pay) -= i64(c.paid[i]) * kSupply;
}

// ---- what is on the ship ----------------------------------------------------------
bool Sim::useful(u8 player, Offer o) const {
    const Colony& c = colonies_[player];
    if (data_.window.offers[o].age > c.age) return false;
    if (o == OReactor) return c.kits[KReactor] < 3;
    if (o == OMetals) return c.whole(Metals) < c.capacity * 3 / 4;
    if (o == OCrews) return !breathable() && !c.crews && !c.perks[PSeals];
    if (o == OSeeds) return stage(SMoss) && c.kits[KSeeds] <= 200;
    if (o == OGuests) {
        bool lab = false, left = false;
        for (const Building& b : buildings_) lab = lab || (b.owner == player && b.done && typeOf(b).lab);
        for (size_t i = 0; i < data_.techs.size(); i++) left = left || (!c.has(i) && data_.techs[i].age <= c.age && !never(player, i));
        return lab && left;
    }
    if (o == OSurvey) {
        i32 hidden = 0;
        for (const Deposit& d : deposits_) hidden += d.amount > 0 && !explored(player, d.pos) && dist(d.pos, landerOf(player)) <= data_.window.offers[OSurvey].amount * kMetre;
        return hidden >= 3;
    }
    return true;
}
Vec2i Sim::landerOf(u8 player) const { for (const Building& b : buildings_) if (b.owner == player && b.type == 0) return b.pos; return terrain_.start(); }

void Sim::drawOffers(u8 player) {
    Colony& c = colonies_[player];
    std::vector<u8> all;
    // What has just come is not offered again at once
    for (u8 o = 0; o < kOffers; o++) if (std::find(c.report.came.begin(), c.report.came.end(), o + 1) == c.report.came.end() && useful(player, static_cast<Offer>(o))) all.push_back(static_cast<u8>(o + 1));
    Rng r{window_.rng};
    for (size_t i = all.size(); i > 1; i--) std::swap(all[i - 1], all[static_cast<size_t>(r.range(0, static_cast<i32>(i) - 1))]);
    window_.rng = r.state;
    if (data_.region && useful(player, OMetals)) { // where Earth sells metals, it always does
        std::erase(all, static_cast<u8>(OMetals + 1));
        all.insert(all.begin(), static_cast<u8>(OMetals + 1));
    }
    c.offers = {};
    const size_t n = std::min(all.size(), static_cast<size_t>(data_.window.each + sitesOf(player) + (skill(player, PCharter) ? 1 : 0)));
    for (size_t i = 0; i < n && i < c.offers.size(); i++) c.offers[i] = all[i];
}
void Sim::unload(u8 player) {
    Colony& c = colonies_[player];
    c.guests = false;
    if (c.crews && window_.struck && foretold(FDust)) c.crews = false; // their season is over
    const auto came = c.ordered;
    std::array<i32, kShipRoom> amounts{};
    for (size_t i = 0; i < kShipRoom; i++) if (came[i]) {
        const Offer o = static_cast<Offer>(came[i] - 1);
        const i32 all = offerAmount(player, o);
        i32 amount = all;
        if (o == OSettlers) { // who finds no home flies back, and so does what was paid for them
            amount = std::clamp(c.housing - c.people, 0, all);
            c.people += amount;
            purse(c, data_.window.offers[o].pay) += i64(c.paid[i]) * kSupply * (all - amount) / all;
        } else if (o == OReactor) c.kits[KReactor] = static_cast<u16>(c.kits[KReactor] + amount);
        else if (o == OSeeds) c.kits[KSeeds] = static_cast<u16>(c.kits[KSeeds] + amount);
        else if (o == OMetals) c.stock[Metals] = std::max(c.stock[Metals], std::min(c.capacity * i64(kSupply), c.stock[Metals] + i64(amount) * kSupply)); // what finds no room flies back
        else if (o == OCrews) c.crews = true;
        else if (o == OGuests) c.guests = true;
        else if (o == OSurvey && match_) {
            const Vec2i by = landerOf(player);
            for (size_t p = 0; p < sight_.size(); p++) if (team_ || p == player)
                for (i32 y = 0; y < kFog; y++) for (i32 x = 0; x < kFog; x++)
                    if (dist({x * kFogCell + kFogCell / 2, y * kFogCell + kFogCell / 2}, by) <= amount * kMetre) sight_[p][static_cast<size_t>(y * kFog + x)] |= Explored;
        }
        amounts[i] = amount;
        tell(EventType::ShipCame, player, static_cast<u32>(amount), came[i]);
    }
    if (!came[0] && !came[1] && !came[2]) tell(EventType::ShipCame, player);
    c.ordered = {}; c.paid = {};
    i32 settled = -1;
    if (crowdComes() && c.age >= data_.window.crowd.age) { // whoever finds no home, school or doctor flies back
        settled = crowdRoom(player);
        c.people += settled;
        tell(EventType::CrowdCame, player, static_cast<u32>(settled));
    }
    c.report = {came, amounts, c.people - c.before.people, c.buildings - c.before.buildings, c.before.lost, c.before.hurt, settled};
    c.before = {{}, {}, c.people, c.buildings, 0, 0};
}

// ---- the forecast -----------------------------------------------------------------
void Sim::drawForecast() {
    const WindowParams& w = data_.window;
    i32 age = 0;
    for (const Colony& c : colonies_) if (!c.out) age = std::max<i32>(age, c.age);
    const std::array<u8, 2> last = window_.forecast;
    window_.forecast = {FQuiet, FQuiet};
    if (window_.number == 1) return; // the first one is for looking round
    Rng r{window_.rng};
    std::array<i32, kForecasts> weight{};
    for (size_t f = 0; f < kForecasts; f++) if (w.forecasts[f].age <= age && (f == FQuiet || (f != last[0] && f != last[1]))) weight[f] = f == FQuiet ? 100 : 200;
    weight[FDust] = weight[FDust] * std::max(0, 1000 - air()) / 1000; // dust seasons fade as the air thickens
    if (!meteors()) weight[FMeteors] = 0;
    const auto draw = [&] {
        i32 all = 0;
        for (i32 v : weight) all += v;
        if (!all) return FQuiet;
        i32 at = r.range(0, all - 1);
        for (u8 f = 0; f < kForecasts; f++) { if (at < weight[f]) { weight[f] = 0; return static_cast<Forecast>(f); } at -= weight[f]; }
        return FQuiet;
    };
    window_.forecast[0] = draw();
    if (window_.forecast[0] != FQuiet && age >= w.twoAge && r.range(0, 99) < w.twoPct) { weight[FQuiet] = 0; window_.forecast[1] = draw(); }
    window_.rng = r.state;
}
void Sim::strike() {
    window_.struck = true;
    if (foretold(FDust)) {
        const u32 from = tick_ + static_cast<u32>(data_.sky.warning), len = static_cast<u32>(data_.window.forecasts[FDust].amount * kTicksPerSecond);
        if (tick_ + static_cast<u32>(data_.sky.warning) >= weather_.from) weather_.to = std::max(weather_.to, weather_.from + len); // one is here or announced: it lasts longer
        else { weather_.from = from; weather_.to = from + len; }
    }
    if (foretold(FMeteors)) {
        window_.shower = static_cast<u8>(std::min<size_t>(200, static_cast<size_t>(data_.window.forecasts[FMeteors].amount) * colonies_.size()));
        if (!meteorComing()) { meteor_.at = tick_ + static_cast<u32>(data_.sky.meteorWarning); }
    }
    for (u8 f : window_.forecast) if (f != FQuiet) tell(EventType::ForecastCame, kNobody, f);
}
// Where buildings stand closest together
Vec2i Sim::crowded(u8 player, i32 roll) const {
    std::vector<std::pair<i32, Vec2i>> all;
    for (const Building& b : buildings_) if (b.owner == player && b.type && b.done) {
        i32 n = 0;
        for (const Building& o : buildings_) n += o.id != b.id && o.owner == player && adjoins(footprint(b), footprint(o));
        all.emplace_back(-n, b.pos);
    }
    if (all.empty()) return {-1, -1};
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return all[static_cast<size_t>(roll) % std::min<size_t>(4, all.size())].second;
}

void Sim::stepWindow() {
    const WindowParams& w = data_.window;
    if (!w.on() || sandbox_ || !data_.sky.dayTicks) return;
    const u32 day = static_cast<u32>(data_.sky.dayTicks);
    const auto takesPart = [&](const Colony& c) { return !c.out && c.age >= w.fromAge; };
    bool any = false, first = false;
    for (const Colony& c : colonies_) any = any || takesPart(c);
    if (!any) return;
    if (!window_.number) { // the first word from Earth. The ship comes at a dawn, usually at least a day from now
        window_.rng = seed_ * 0xC2B2AE3D27D4EB4Full + 23;
        window_.from = tick_;
        window_.next = tick_ + day - static_cast<u32>(timeOfDay()) + static_cast<u32>(w.near ? 0 : w.days - 1) * day;
        first = true;
    } else if (tick_ >= window_.next) {
        for (size_t p = 0; p < colonies_.size(); p++) if (takesPart(colonies_[p])) unload(static_cast<u8>(p));
        window_.from = tick_;
        window_.next += static_cast<u32>(w.days) * day;
        first = true;
    }
    if (first) {
        window_.number++;
        window_.struck = false;
        window_.shower = 0;
        drawForecast();
        for (Colony& c : colonies_) c.offers = {};
    }
    for (size_t p = 0; p < colonies_.size(); p++) if (Colony& c = colonies_[p]; takesPart(c) && c.window != window_.number) { // also whoever comes to the age later
        if (!c.window) c.before = {{}, {}, c.people, c.buildings, 0, 0};
        c.window = window_.number;
        drawOffers(static_cast<u8>(p));
        tell(EventType::WindowBegan, static_cast<u8>(p), window_.number);
    }
    if (!window_.struck && tick_ + day >= window_.next) strike();
    // A settler ship: as soon as somebody has a city, and there is time to get ready
    if (const SettlerShip& s = w.crowd; s.people && breathable() && (!window_.crowd || window_.number >= window_.crowd + s.every) && window_.next >= tick_ + static_cast<u32>(s.notice)) {
        bool city = false;
        for (const Colony& c : colonies_) city = city || (!c.out && c.age >= s.age);
        if (city) { window_.crowd = window_.number; tell(EventType::CrowdSoon, kNobody, static_cast<u32>(s.people)); }
    }
}

void Sim::hashWindow(Hasher& h) const {
    if (!data_.window.on() || !window_.number) return;
    h.add(u64(window_.from) | u64(window_.next) << 32); h.add(window_.rng);
    h.add(u64(window_.number) | u64(window_.forecast[0]) << 16 | u64(window_.forecast[1]) << 24 | u64(window_.struck) << 32 | u64(window_.shower) << 40);
    if (window_.crowd) h.add(window_.crowd);
    for (const Colony& c : colonies_) {
        u64 o = 0;
        for (u8 v : c.offers) o = o << 8 | v;
        h.add(o); h.add(u64(c.window) | u64(c.ordered[0]) << 16 | u64(c.ordered[1]) << 20 | u64(c.crews) << 24 | u64(c.guests) << 25 | u64(c.kits[0]) << 32 | u64(c.kits[1]) << 48); h.add(c.paid[0]); h.add(c.paid[1]);
        if (c.ordered[2]) h.add(u64(c.ordered[2]) << 32 | u64(static_cast<u32>(c.paid[2])));
    }
}
} // namespace rf
