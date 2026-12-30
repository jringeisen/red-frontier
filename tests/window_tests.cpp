// The supply ship from Earth: windows, forecasts, offers, kits, and old saves.
#include "check.h"
#include "client/savefile.h"
#include "sim/sim.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
static GameData parse(const std::string& w) { return GameData::parse(text("units.ini"), text("world.ini"), text("buildings.ini"), text("colony.ini"), text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini"), w); }
static std::string swapped(std::string s, const std::string& a, const std::string& b) { const size_t p = s.find(a); if (p == std::string::npos) throw std::runtime_error(a); return s.replace(p, a.size(), b); }
constexpr i32 kDay = 60; // seconds: a short one
// Short days, plenty of everything, and only the weather that the forecast brings. Everybody begins in the second age.
static GameData quick() {
    GameData d = full();
    d.sky.dayTicks = kDay * kTicksPerSecond; d.sky.sunTicks = 40 * kTicksPerSecond; d.sky.startTicks = 5 * kTicksPerSecond;
    d.sky.firstStorm = 1 << 29; d.sky.meteorFirst = 1 << 29; d.sky.warning = 4 * kTicksPerSecond; d.sky.meteorWarning = 3 * kTicksPerSecond;
    d.climate.gapMin = d.climate.gapMax = 1 << 28;
    ColonyParams& c = d.colony;
    c.start = {900, 900, 900}; c.startFood = 900; c.startOxygen = 900; c.arriveTicks = 1 << 24;
    BuildingType& l = d.buildings[0]; l.store = 1000; l.foodStore = 1000; l.oxygenStore = 1000; l.powerMake = 9000; l.housing = 40;
    d.window.fromAge = 0;
    for (auto& f : d.window.forecasts) f.age = 99;
    for (auto& o : d.window.offers) o.age = 0;
    d.window.each = 6;
    for (auto& r : d.match.levels) r.thinkTicks = 1 << 30;
    return d;
}
static GameData only(Forecast f) { GameData d = quick(); d.window.forecasts[f].age = 0; d.window.forecasts[FQuiet].age = 99; return d; }
// Good air within seconds, and a settler ship of twenty for everybody, whatever their age
static GameData crowds() {
    GameData d = quick();
    d.buildings[0].terraform = d.match.terraform * 4; d.buildings[0].housing = 200;
    d.window.crowd.age = 0; d.window.crowd.people = 20; d.window.crowd.notice = 30 * kTicksPerSecond;
    return d;
}
static int heard(Sim& s, EventType t, i32 object = -1) { int n = 0; for (const Event& e : s.takeEvents()) n += e.type == t && (object < 0 || i32(e.object) == object); return n; }
static SimConfig cfg(i32 rivals = 0, bool team = false) { SimConfig c; c.seed = 4; c.colony = c.match = true; c.rivals = rivals; c.humans = rivals + 1; c.team = team; return c; }
static void run(Sim& s, i32 seconds) { for (i32 i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static void toShip(Sim& s) { if (!s.window().number) s.step(); const u16 n = s.window().number; while (s.window().number == n) s.step(); }
static void order(Sim& s, u8 what, u8 player = 0) { Command c; c.tick = s.tick(); c.player = player; c.type = CommandType::Order; c.building = what; s.queue(c); s.step(); }
static bool offered(const Sim& s, Offer o, u8 p = 0) { const auto& l = s.colony(p).offers; return std::find(l.begin(), l.end(), u8(o + 1)) != l.end(); }
static Vec2i placeFor(const Sim& s, const char* id) {
    const Vec2i by = s.buildings()[0].pos;
    for (i32 r = 4; r < 20; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x++) { const Vec2i p{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre}; if (s.canPlace(0, type(id), p) == Placing::Ok) return p; }
    throw std::runtime_error("no room");
}
static void place(Sim& s, const char* id, Vec2i at) { Command c; c.tick = s.tick(); c.type = CommandType::Place; c.building = type(id); c.target = at; for (const Unit& u : s.units()) c.units.push_back(u.id); s.queue(c); s.step(); }

int main(int argc, char** argv) {
    return runTests({
        {"data: the file and its mistakes", [] {
            const GameData& d = full();
            CHECK(d.window.days == 2 && d.window.fromAge == 1 && d.window.each == 2);
            CHECK(d.window.offers[OReactor].building == type("reactor"));
            CHECK(!parse("").window.on());
            const std::string w = text("windows.ini");
            for (const auto& [a, b] : std::vector<std::pair<std::string, std::string>>{{"pay = food", "pay = gold"}, {"days = 2", "days = 0"}, {"[offer.survey]", "[offer.sauna]"}, {"[settler_ship]", "[settler_train]"}, {"people = 60", "people = 0"}, {"building = reactor", "building = castle"}, {"[forecast.cold]", "[forecast.warm]"}}) {
                bool threw = false;
                try { parse(swapped(w, a, b)); } catch (const std::runtime_error&) { threw = true; }
                CHECK(threw);
            }
            CHECK(d.window.crowd.age == 4 && d.window.crowd.people == 60 && d.window.crowd.every == 2);
            CHECK(parse(swapped(w, "people = 60", "people = 61")).digest(true) != d.digest(true));
            CHECK(parse(swapped(w, "price = 110", "price = 111")).digest(true) != d.digest(true)); // players of a shared game need the same rules
            CHECK(parse(swapped(w, "price = 110", "price = 111")).digest(false) == d.digest(false)); // saves do not
        }},
        {"when: every second dawn, from the second age on", [] {
            GameData d = quick();
            d.window.fromAge = 1;
            Sim before(d, cfg()); run(before, 3 * kDay);
            CHECK(before.window().number == 0 && !before.colony(0).offers[0]);
            Sim s(quick(), cfg());
            s.step();
            CHECK(s.window().number == 1 && s.window().next - s.tick() >= u32(kDay * kTicksPerSecond) && s.colony(0).offers[0]);
            u32 last = 0;
            for (int i = 0; i < 3; i++) {
                toShip(s);
                CHECK(s.timeOfDay() <= 1 && s.window().number == i + 2);
                if (last) CHECK(s.tick() - last == u32(2 * kDay * kTicksPerSecond));
                last = s.tick();
            }
            SimConfig play = cfg(); play.match = false; play.sandbox = true; // building for practice
            Sim p(quick(), play); run(p, 3 * kDay);
            CHECK(!p.window().number);
        }},
        {"orders: paid at once, changed and taken back", [] {
            Sim s(quick(), cfg()); s.step();
            const i64 food = s.colony(0).food, metals = s.colony(0).stock[Metals];
            order(s, OSettlers);
            CHECK(s.colony(0).ordered[0] == OSettlers + 1 && s.colony(0).paid[0] == 110 && food - s.colony(0).food >= 110 * kSupply);
            order(s, OCrews); // instead
            CHECK(s.colony(0).ordered[0] == OCrews + 1 && !s.colony(0).ordered[1] && metals - s.colony(0).stock[Metals] == 70 * kSupply && food - s.colony(0).food < 10 * kSupply);
            order(s, OCrews);
            CHECK(!s.colony(0).ordered[0] && !s.colony(0).paid[0] && s.colony(0).stock[Metals] == metals);
            order(s, OSeeds); order(s, 77); // nothing grows yet; nonsense
            CHECK(!offered(s, OSeeds) && !s.colony(0).ordered[0]);
            GameData two = quick(); two.window.roomAge = 0; // a city's ship has room for two
            Sim w(two, cfg()); w.step(); order(w, OSettlers); order(w, OCrews);
            CHECK(w.colony(0).ordered[0] == OSettlers + 1 && w.colony(0).ordered[1] == OCrews + 1);
            order(w, OReactor); // the last one makes way
            CHECK(w.colony(0).ordered[0] == OSettlers + 1 && w.colony(0).ordered[1] == OReactor + 1);
            order(w, OSettlers); CHECK(!w.colony(0).ordered[0]); order(w, OSettlers);
            const i32 people = w.colony(0).people;
            toShip(w); CHECK(w.colony(0).people == people + 8 && w.colony(0).kits[KReactor] == 1);
            GameData poor = quick(); poor.colony.startFood = 50; for (auto& o : poor.window.offers) o.pay = kPayFood;
            Sim p(poor, cfg()); p.step(); order(p, OSettlers);
            CHECK(!p.colony(0).ordered[0] && !p.canOrder(0, OSettlers));
        }},
        {"settlers: come if there are homes", [] {
            Sim s(quick(), cfg()); s.step(); order(s, OSettlers);
            const i32 had = s.colony(0).people;
            toShip(s);
            CHECK(s.colony(0).people == had + 8 && s.colony(0).report.came[0] == OSettlers + 1 && s.colony(0).report.amount[0] == 8 && s.colony(0).report.people == 8);
            CHECK(!offered(s, OSettlers)); // not twice in a row
            GameData d = quick(); d.buildings[0].housing = d.colony.startPeople + 2;
            Sim t(d, cfg()); t.step(); order(t, OSettlers);
            while (t.tick() + 1 < t.window().next) t.step();
            const i64 food = t.colony(0).food;
            toShip(t);
            CHECK(t.colony(0).people == d.colony.startPeople + 2 && t.colony(0).food - food > 80 * kSupply); // the rest flew back
        }},
        {"settler ship: told ahead, and every second ship", [] {
            Sim s(crowds(), cfg());
            CHECK(!s.crowdComes());
            while (!s.crowdComes() && s.tick() < u32(4 * kDay * kTicksPerSecond)) s.step();
            CHECK(s.breathable() && s.crowdComes() && s.window().next - s.tick() >= u32(30 * kTicksPerSecond) && s.crowdRoom(0) == 20);
            CHECK(heard(s, EventType::CrowdSoon, 20) == 1);
            bool with = true;
            for (int i = 0; i < 5; i++) {
                const i32 had = s.colony(0).people;
                toShip(s);
                CHECK(s.colony(0).people == had + (with ? 20 : 0) && s.colony(0).report.settled == (with ? 20 : -1));
                CHECK(heard(s, EventType::CrowdCame) == (with ? 1 : 0));
                with = !with; s.step();
                CHECK(s.crowdComes() == with);
            }
        }},
        {"settler ship: not in thin air, not before the age, not in the last moment", [] {
            GameData thin = crowds(); thin.buildings[0].terraform = 0;
            GameData young = crowds(); young.window.crowd.age = 1;
            GameData none = crowds(); none.window.crowd = {};
            GameData late = crowds(); late.window.crowd.notice = 10 * kDay * kTicksPerSecond;
            for (const GameData* d : {&thin, &young, &none, &late}) { Sim s(*d, cfg()); run(s, 5 * kDay); CHECK(!s.crowdComes() && !s.window().crowd && !heard(s, EventType::CrowdSoon) && s.colony(0).report.settled < 0); }
            CHECK(Sim(young, cfg()).crowdRoom(0) == 0);
        }},
        {"settler ship: as many as homes, school, clinic and food allow", [] {
            const auto settled = [](const GameData& d, bool ordered = false) {
                Sim s(d, cfg()); while (!s.crowdComes()) s.step();
                if (ordered) { while (!offered(s, OSettlers)) s.step(); order(s, OSettlers); }
                run(s, 1); const i32 expected = s.crowdRoom(0);
                toShip(s);
                CHECK(s.colony(0).report.settled == expected);
                return expected;
            };
            GameData d = crowds(); const i32 had = d.colony.startPeople;
            d.buildings[0].housing = had + 7; CHECK(settled(d) == 7);
            d.buildings[0].housing = had; CHECK(settled(d) == 0);
            d.buildings[0].housing = had + 12; CHECK(settled(d, true) == 4); // eight beds are for those that were ordered
            d.buildings[0].housing = 200; d.colony.cityAge = 0; d.colony.schoolFrom = had + 5; d.colony.clinicFrom = d.colony.foodFrom = 1000; CHECK(settled(d) == 5);
            CHECK(settled(d, true) == 0);
            d.colony.schoolFrom = 1000; d.colony.clinicFrom = had + 6; CHECK(settled(d) == 6);
            d.colony.clinicFrom = 1000; d.colony.foodFrom = had + 9; CHECK(settled(d) == 9);
        }},
        {"settler ship: a team hears it together, each city takes its own", [] {
            GameData d = crowds(); d.window.crowd.age = 1; d.buildings[0].housing = d.colony.startPeople + 15;
            AgeType& a = d.ages[1]; a.ticks = 5; a.buildings = a.people = a.techs = a.air = 0; a.cost = {};
            Sim s(d, cfg(1, true)); run(s, 20); CHECK(!s.crowdComes());
            Command c; c.tick = s.tick(); c.player = 1; c.type = CommandType::Advance; s.queue(c);
            while (!s.crowdComes() && s.tick() < u32(6 * kDay * kTicksPerSecond)) s.step();
            CHECK(s.colony(1).age == 1 && s.crowdComes() && s.crowdRoom(0) == 0 && s.crowdRoom(1) == 15);
            toShip(s);
            CHECK(s.colony(0).report.settled == -1 && s.colony(1).report.settled == 15);
        }},
        {"settler ship: saved and loaded", [] {
            const GameData d = crowds(); Sim s(d, cfg()); while (!s.crowdComes()) s.step();
            Sim t = Sim::load(d, s.save()); CHECK(t.crowdComes() && t.hash() == s.hash());
            for (int i = 0; i < 3; i++) { toShip(s); toShip(t); CHECK(t.hash() == s.hash() && t.save() == s.save() && t.colony(0).report.settled == s.colony(0).report.settled); }
        }},
        {"reactor kit: placed without cost, before its age", [] {
            Sim s(quick(), cfg()); s.step(); order(s, OReactor);
            const Vec2i by = s.buildings()[0].pos;
            CHECK(s.canPlace(0, type("reactor"), {by.x + 30 * kMetre, by.y}) == Placing::Locked);
            toShip(s);
            CHECK(s.colony(0).kits[KReactor] == 1);
            const auto stock = s.colony(0).stock;
            place(s, "reactor", placeFor(s, "reactor"));
            CHECK(s.buildings().back().kit && !s.colony(0).kits[KReactor] && s.colony(0).stock[Metals] == stock[Metals] && s.colony(0).stock[Regolith] == stock[Regolith]);
            CHECK(!s.kitFor(0, type("reactor")));
            Command c; c.tick = s.tick(); c.type = CommandType::Demolish; c.object = s.buildings().back().id; s.queue(c); s.step(); // nothing was built yet
            CHECK(s.colony(0).kits[KReactor] == 1 && s.colony(0).stock[Metals] == stock[Metals]);
            place(s, "reactor", placeFor(s, "reactor")); run(s, 40);
            CHECK(s.buildings().back().progress > 0);
            c.tick = s.tick(); c.object = s.buildings().back().id;
            const i64 metals = s.colony(0).stock[Metals];
            s.queue(c); s.step();
            CHECK(!s.colony(0).kits[KReactor] && s.colony(0).stock[Metals] == metals); // no profit in taking it down
        }},
        {"survey: shows the land", [] {
            Sim s(quick(), cfg()); s.step();
            const Vec2i by = s.buildings()[0].pos, far{by.x + (by.x < kWorldSize / 2 ? 250 : -250) * kMetre, by.y};
            CHECK(offered(s, OSurvey) && !s.explored(0, far));
            order(s, OSurvey); toShip(s);
            CHECK(s.explored(0, far) && !s.visible(0, far) && !offered(s, OSurvey));
        }},
        {"storm crews: stay for one dust season", [] {
            Sim s(only(FDust), cfg()); s.step(); order(s, OCrews);
            toShip(s);
            CHECK(s.colony(0).crews && s.foretold(FDust) && !s.storm() && !offered(s, OCrews));
            while (!s.storm()) s.step();
            CHECK(s.brings(FDust) && s.colony(0).perks[PSeals]);
            toShip(s);
            CHECK(!s.colony(0).crews);
        }},
        {"scientists: the laboratory is twice as fast", [] {
            GameData d = quick(); for (auto& b : d.buildings) { b.age = 0; b.crew = 0; if (b.lab) b.buildTicks = 20; } for (auto& t : d.techs) { t.cost = {}; t.age = 0; t.ticks = 1000 * kTicksPerSecond; t.after = -1; }
            Sim s(d, cfg()); s.step(); place(s, "lab", placeFor(s, "lab")); run(s, 30);
            CHECK(s.buildings().back().done);
            toShip(s);
            CHECK(offered(s, OGuests)); order(s, OGuests);
            Command c; c.tick = s.tick(); c.type = CommandType::Research; c.object = 0; s.queue(c); s.step(); run(s, 2);
            i32 at = s.colony(0).techDone; run(s, 5); const i32 slow = s.colony(0).techDone - at;
            toShip(s); run(s, 2);
            at = s.colony(0).techDone; run(s, 5); const i32 fast = s.colony(0).techDone - at;
            CHECK(slow > 0 && fast == 2 * slow && s.colony(0).guests);
            toShip(s); CHECK(!s.colony(0).guests);
        }},
        {"forecast: quiet at first, and never the same twice", [] {
            GameData d = quick(); for (auto& f : d.window.forecasts) f.age = 0;
            Sim s(d, cfg()); s.step();
            CHECK(s.window().forecast[0] == FQuiet && s.window().forecast[1] == FQuiet);
            std::array<int, kForecasts> seen{};
            std::array<u8, 2> last{};
            for (int i = 0; i < 24; i++) {
                toShip(s);
                const auto f = s.window().forecast;
                seen[f[0]]++;
                CHECK(f[0] == FQuiet || (f[0] != last[0] && f[0] != last[1] && f[0] != f[1]));
                last = f;
            }
            for (int n : seen) CHECK(n > 0);
        }},
        {"dust: a long storm on the last day", [] {
            Sim s(only(FDust), cfg()); toShip(s);
            CHECK(s.foretold(FDust) && !s.brings(FDust));
            run(s, kDay - 2); CHECK(!s.storm());
            run(s, 10); CHECK(s.brings(FDust) && s.storm() && s.weather().to - s.weather().from == u32(170 * kTicksPerSecond));
        }},
        {"meteors: a shower where buildings stand closest", [] {
            GameData d = only(FMeteors); for (auto& b : d.buildings) b.buildTicks = 1;
            Sim s(d, cfg()); s.step(); place(s, "solar", placeFor(s, "solar")); run(s, 20); toShip(s);
            int fell = 0; s.takeEvents();
            for (int i = 0; i < (2 * kDay - 1) * kTicksPerSecond; i++) { s.step(); for (const Event& e : s.takeEvents()) fell += e.type == EventType::MeteorFell; }
            CHECK(fell >= 3 && !s.window().shower);
            CHECK(s.colony(0).before.hurt >= 1); // there was only one building to hit
        }},
        {"cold and harvest: heat, farms and prices", [] {
            Sim s(only(FCold), cfg()); toShip(s);
            CHECK(s.heatPct() == 100); run(s, kDay + 1); CHECK(s.heatPct() == 250);
            Sim h(only(FHarvest), cfg()); h.step();
            CHECK(h.offerPrice(0, OSettlers) == 110); toShip(h);
            CHECK(h.foretold(FHarvest) && h.offerPrice(0, OSettlers) == 55 && h.offerPrice(0, OCrews) == 70); // only what is paid in food
        }},
        {"together: one forecast, orders of their own", [] {
            GameData d = quick(); for (auto& f : d.window.forecasts) f.age = 0;
            Sim s(d, cfg(1, true)); s.step();
            order(s, OSettlers, 1);
            CHECK(!s.colony(0).ordered[0] && s.colony(1).ordered[0] == OSettlers + 1);
            const i32 a = s.colony(0).people, b = s.colony(1).people;
            toShip(s);
            CHECK(s.colony(0).people == a && s.colony(1).people == b + 8);
            GameData two = quick(); two.window.each = 1; // a mast brings one offer more
            Sim m(two, cfg(1, true)); m.step();
            CHECK(m.colony(0).offers[0] && !m.colony(0).offers[1]);
        }},
        {"saved and loaded: goes on the same", [] {
            GameData d = quick(); for (auto& f : d.window.forecasts) f.age = 0;
            Sim s(d, cfg()); s.step(); order(s, OReactor); toShip(s); order(s, OSettlers); run(s, kDay + 3);
            Sim t = Sim::load(d, s.save());
            CHECK(t.hash() == s.hash() && t.colony(0).kits[KReactor] == 1 && t.colony(0).report.came[0] == OReactor + 1);
            for (int i = 0; i < 3; i++) { toShip(s); toShip(t); }
            CHECK(t.hash() == s.hash() && t.save() == s.save());
        }},
        {"a game saved before: the ships begin to come", [] {
            const SaveFile f = readSave(RF_SOURCE_DIR "/tests/saves/before-marina.rfsave");
            Sim s = Sim::load(full(), f.sim);
            CHECK(!s.window().number);
            if (s.colony(0).age < 1) return;
            s.step();
            CHECK(s.window().number == 1 && s.window().forecast[0] == FQuiet && s.colony(0).offers[0]);
            toShip(s);
            CHECK(s.window().number == 2 && s.colony(0).window == 2 && s.timeOfDay() <= 1);
        }},
        {"computers: order, and place what comes", [] {
            GameData d = full();
            SimConfig c = cfg(); c.watch = true; c.humans = 1;
            Sim s(d, c);
            int came = 0;
            for (int i = 0; i < 100 * 60 * kTicksPerSecond; i++) { s.step(); if (i % 20 == 0) for (const Event& e : s.takeEvents()) came += e.type == EventType::ShipCame && e.detail; }
            CHECK(came >= 3 && s.colony(0).people > 0);
            CHECK(s.colony(0).kits[KReactor] == 0);
        }},
    }, argc, argv);
}
