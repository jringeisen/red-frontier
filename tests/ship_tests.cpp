// The ship to a new world: the launch site, what flows to it from the stores, and one ship for a whole team.
#include "check.h"
#include "client/launchsite.h"
#include "client/story.h"
#include "sim/sim.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
static GameData parse(const std::string& b, const std::string& c, const std::string& a) { return GameData::parse(text("units.ini"), text("world.ini"), b, c, a, text("tech.ini"), text("match.ini"), text("climate.ini")); }
// A rich colony that needs nothing, with the launch site on offer from the start. One minute of flow is what ten are otherwise
static GameData easy() {
    GameData d = full();
    d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.sky.dayTicks = 4000000; d.sky.sunTicks = 3900000; d.sky.startTicks = 1000000;
    d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
    ColonyParams& c = d.colony;
    c.pipeRange = 500 * kMetre; c.start = {9000, 9000, 9000}; c.startPeople = 30; c.startFood = 5000; c.oxygenUse = c.waterUse = c.foodUse = 0; c.arriveTicks = 1 << 28;
    BuildingType& l = d.buildings[0]; l.store = 9000; l.housing = 100; l.powerMake = 900; l.foodStore = 50000; l.sight = 2000 * kMetre;
    for (auto& r : c.ship.rate) r *= 10;
    c.ship.boardTicks = 40;
    d.match.people = 100000; d.match.holdTicks = 1 << 28; for (auto& r : d.match.levels) r.thinkTicks = 1 << 30;
    BuildingType& t = d.buildings[type("launchsite")]; t.age = 0; t.buildTicks = 100;
    return d;
}
static SimConfig cfg(u64 seed, i32 others = 0, bool team = true) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.level = 1; c.rivals = others; if (others) c.humans = others + 1, c.team = team; return c; }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static bool until(Sim& s, int seconds, const std::function<bool()>& f) { for (int i = 0; i < seconds * kTicksPerSecond; i++) { if (f()) return true; s.step(); } return f(); }
static void send(Sim& s, CommandType t, u32 object, u8 kind = 0, u8 player = 0) { Command c; c.tick = s.tick(); c.player = player; c.type = t; c.object = object; c.building = kind; s.queue(c); s.step(); }
static Vec2i spot(const Sim& s, const char* id, u8 player = 0) {
    const u8 kind = type(id); Vec2i h{};
    for (const Building& b : s.buildings()) if (b.owner == player && !b.type) h = b.pos;
    for (i32 r = 4; r < 110; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q = s.snap(kind, {h.x + x * 4 * kMetre, h.y + y * 4 * kMetre});
        if (q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.canPlace(player, kind, q, true) == Placing::Ok && s.canPlace(player, kind, q, false) == Placing::Ok) return q;
    }
    return {-1, -1};
}
static u32 build(Sim& s, const char* id, u8 player = 0) {
    Command c; c.tick = s.tick(); c.player = player; c.type = CommandType::Place; c.building = type(id); c.target = spot(s, id, player);
    CHECK(c.target.x >= 0);
    for (const Unit& u : s.units()) if (u.owner == player) c.units.push_back(u.id);
    s.queue(c); s.step();
    const u32 made = s.buildings().back().id;
    CHECK(s.buildings().back().type == c.building);
    CHECK(until(s, 600, [&] { return s.findBuilding(made)->done; }));
    return made;
}
static i64 given(const Sim& s, u8 p, size_t part) { return s.colony(p).given[part] / kSupply; }

int main(int argc, char** argv) {
    return runTests({
        {"data: mistakes about the ship are named", [] {
            const std::string b = text("buildings.ini"), c = text("colony.ini"), a = text("ages.ini");
            const auto message = [](const std::string& x, const std::string& y, const std::string& z) { try { (void)parse(x, y, z); return std::string(); } catch (const std::runtime_error& e) { return std::string(e.what()); } };
            const auto with = [](std::string t, const std::string& from, const std::string& to) { const size_t at = t.rfind(from); CHECK(at != std::string::npos); return t.replace(at, from.size(), to); };
            CHECK(message(b, c, a).empty());
            CHECK(!message(b, with(c, "crew = 4", "crew = 0"), a).empty()); CHECK(!message(b, with(c, "board_s = 20", "board_s = never"), a).empty());
            std::string none = c; const size_t from = none.find("[ship]"), to = none.find("[road]"); none.erase(from, to - from);
            CHECK(message(b, none, a).find("launch needs [ship]") != std::string::npos);
            const ShipParams& p = full().colony.ship;
            CHECK(p.need[ShipMetals] == 3000 && p.need[ShipRegolith] == 1200 && p.need[ShipIce] == 3500 && p.need[ShipFood] == 700 && p.crew == 4);
            CHECK(full().ages.back().name == "Space" && full().ages.back().people == 150 && full().ages.back().team == 120 && full().buildings[type("launchsite")].age == 5);
            GameData other = full(); other.colony.ship.need[ShipIce]++; CHECK(other.digest(true) != full().digest(true)); // players with other rules cannot meet
        }},
        {"stage by stage: hull, fuel, food, crew, and never more than it takes", [] {
            const GameData d = easy(); Sim s(d, cfg(4));
            CHECK(s.shipStage(0) == ShipHull && s.colony(0).ship == ShipNoSite && shipSays(s, 0).empty());
            build(s, "launchsite"); const Colony& c = s.colony(0);
            const i32 people = c.people; const Amounts had{c.whole(Ice), c.whole(Regolith), c.whole(Metals)}; const i32 food = c.wholeFood(); const i64 first[2] = {given(s, 0, ShipMetals), given(s, 0, ShipRegolith)}; // the first moment has gone by
            (void)s.takeEvents(); std::vector<u32> told; int last = 0;
            for (int i = 0; i < 600 * kTicksPerSecond && s.shipStage(0) != ShipReady; i++) {
                s.step();
                CHECK(int(s.shipStage(0)) >= last); last = s.shipStage(0);
                if (last == ShipHull) CHECK(!given(s, 0, ShipIce) && !given(s, 0, ShipFood) && !c.sent);
                if (last == ShipFuel) CHECK(!given(s, 0, ShipFood) && c.given[ShipMetals] == i64(3000) * kSupply && c.given[ShipRegolith] == i64(1200) * kSupply);
                if (last < ShipCrew) CHECK(c.people == people);
                for (const Event& e : s.takeEvents()) if (e.type == EventType::ShipGrew) told.push_back(e.detail);
            }
            CHECK((told == std::vector<u32>{ShipFuel, ShipProvisions, ShipCrew, ShipReady}));
            const auto near = [](i64 x, i64 y) { return std::abs(x - y) <= 1; };
            CHECK(near(had[Metals] - c.whole(Metals), 3000 - first[0]) && near(had[Regolith] - c.whole(Regolith), 1200 - first[1]) && had[Ice] - c.whole(Ice) == 3500 && food - c.wholeFood() == 700);
            CHECK(c.people == people - 4 && c.sent == 4 && s.shipCrew(0) == 4);
            run(s, 60); CHECK(c.ship == ShipDone && c.people == people - 4 && given(s, 0, ShipIce) == 3500 && shipSays(s, 0) == "The ship is ready"); // it stays there
        }},
        {"the stores keep enough to go on building, drinking and eating", [] {
            GameData d = easy(); d.colony.start = {9000, 9000, 1700}; d.colony.startPeople = 60; d.colony.waterUse = 1; d.colony.foodUse = 1; d.colony.startFood = 400;
            Sim s(d, cfg(4)); build(s, "launchsite"); run(s, 60);
            const Colony& c = s.colony(0);
            CHECK(c.whole(Metals) == d.colony.ship.keep && c.ship == ShipShort && s.shipStage(0) == ShipHull && shipSays(s, 0).find("no metals or regolith") != std::string::npos);
            GameData rich = easy(); rich.colony.start = {3000, 9000, 9000}; rich.colony.startPeople = 60; rich.colony.waterUse = 1;
            Sim t(rich, cfg(4)); build(t, "launchsite"); CHECK(until(t, 300, [&] { return t.shipStage(0) == ShipFuel && t.colony(0).ship == ShipShort; }));
            CHECK(t.colony(0).whole(Ice) <= rich.colony.ship.keep + 120 && t.colony(0).whole(Ice) >= rich.colony.ship.keep + 100);
        }},
        {"a pause stops the flow, and only the owner can order it", [] {
            Sim s(easy(), cfg(4)); const u32 site = build(s, "launchsite"); run(s, 5);
            send(s, CommandType::Ship, site, 1); const i64 had = given(s, 0, ShipMetals); CHECK(had > 0 && had < 3000);
            run(s, 60); CHECK(given(s, 0, ShipMetals) == had && s.colony(0).ship == ShipPaused);
            send(s, CommandType::Ship, site, 0); run(s, 5); CHECK(given(s, 0, ShipMetals) > had && s.colony(0).ship == ShipFlows);
            send(s, CommandType::Ship, 99999, 1); send(s, CommandType::Ship, s.buildings()[0].id, 1); send(s, CommandType::Ship, site, 200); run(s, 1); // nonsense changes nothing bad
            CHECK(s.colony(0).ship == ShipFlows || s.colony(0).ship == ShipPaused);
        }},
        {"one site is enough, and it needs level ground", [] {
            Sim s(easy(), cfg(6)); build(s, "launchsite");
            CHECK(s.launchSite(0)); int one = 0, else_ = 0;
            for (i32 y = 20; y < 1000; y += 20) for (i32 x = 20; x < 1000; x += 20) (s.canPlace(0, type("launchsite"), {x * kMetre, y * kMetre}, true) == Placing::OneSite ? one : else_)++;
            CHECK(one > 0);
            Sim early(full(), cfg(6)); int locked = 0; for (i32 x = 20; x < 1000; x += 20) locked += early.canPlace(0, type("launchsite"), {x * kMetre, 500 * kMetre}, true) == Placing::Locked; CHECK(locked == 49);
        }},
        {"no power or crew: the ship waits", [] {
            GameData d = easy(); d.colony.startPeople = 6; // the site needs eight
            Sim s(d, cfg(4)); build(s, "launchsite"); run(s, 30);
            CHECK(!given(s, 0, ShipMetals) && s.colony(0).ship == ShipIdle && shipSays(s, 0).find("needs power and crew") != std::string::npos);
            GameData weak = easy(); weak.buildings[0].powerMake = 30; // half of what it asks for: half as fast
            Sim a(easy(), cfg(4)), b(weak, cfg(4)); build(a, "launchsite"); build(b, "launchsite"); const i64 x = given(a, 0, ShipMetals), y = given(b, 0, ShipMetals); run(a, 10); run(b, 10);
            const i64 fast = given(a, 0, ShipMetals) - x, slow = given(b, 0, ShipMetals) - y; CHECK(fast > 900 && slow > fast * 4 / 10 && slow < fast * 6 / 10);
        }},
        {"a team builds one ship: everybody gives as much, and four go in all", [] {
            Sim s(easy(), cfg(3, 2)); const u32 site = build(s, "launchsite", 1);
            for (u8 p = 0; p < 3; p++) CHECK(s.launchSite(p) && s.launchSite(p)->id == site && s.canPlace(p, type("launchsite"), {500 * kMetre, 500 * kMetre}, true) == Placing::OneSite);
            CHECK(s.crewShare(0) + s.crewShare(1) + s.crewShare(2) == 4 && s.crewShare(0) == 2 && s.crewShare(2) == 1);
            send(s, CommandType::Ship, site, 1, 2);   // the third keeps its supplies back for now
            i32 before = s.peopleOf(0);
            CHECK(until(s, 300, [&] { return s.colony(0).ship == ShipWaits && s.colony(1).ship == ShipWaits; }));
            CHECK(s.shipStage(0) == ShipHull && s.shipCrew(0) == 0 && s.colony(2).ship == ShipPaused && s.shipShare(0, ShipIce) >= 660 && shipSays(s, 0).find("Your share is done") == 0);
            (void)s.takeEvents(); send(s, CommandType::Ship, site, 0, 2);
            CHECK(until(s, 300, [&] { return s.shipStage(0) == ShipReady; }));
            for (u8 p = 0; p < 3; p++) { CHECK(given(s, p, ShipMetals) == 3000 && given(s, p, ShipIce) == 3500 && s.colony(p).sent == s.crewShare(p)); }
            CHECK(s.peopleOf(0) == before - 4 && s.shipCrew(2) == 4);
            int told[3]{}; for (const Event& e : s.takeEvents()) if (e.type == EventType::ShipGrew && e.detail == ShipReady) told[e.player]++;
            CHECK(told[0] == 1 && told[1] == 1 && told[2] == 1);
        }},
        {"a partner still in an earlier age cannot give yet", [] {
            GameData d = easy(); d.buildings[type("launchsite")].age = 1; d.ages[1].buildings = 0; d.ages[1].cost = {}; d.ages[1].ticks = 5; d.ages[1].people = d.ages[1].techs = 0;
            Sim s(d, cfg(3, 1)); send(s, CommandType::Advance, 0); run(s, 2); CHECK(s.colony(0).age == 1 && s.colony(1).age == 0);
            build(s, "launchsite"); run(s, 60);
            CHECK(given(s, 0, ShipMetals) > 0 && !given(s, 1, ShipMetals) && s.colony(1).ship == ShipTooEarly);
            send(s, CommandType::Advance, 0, 0, 1); run(s, 20); CHECK(given(s, 1, ShipMetals) > 0);
        }},
        {"rivals build a ship each", [] {
            Sim s(easy(), cfg(3, 1, false)); const u32 a = build(s, "launchsite", 0); run(s, 3);
            CHECK(!s.launchSite(1) && s.colony(1).ship == ShipNoSite && !given(s, 1, ShipMetals));
            const u32 b = build(s, "launchsite", 1); CHECK(a != b && s.launchSite(1)->id == b);
            send(s, CommandType::Ship, a, 1, 1); run(s, 1); CHECK(!s.colony(0).shipRest && s.colony(1).shipRest); send(s, CommandType::Ship, b, 0, 1); // hands off: it holds back only its own
            CHECK(until(s, 300, [&] { return s.shipStage(0) == ShipReady && s.shipStage(1) == ShipReady; }) && s.shipCrew(0) == 4 && s.crewShare(0) == 4);
        }},
        {"taken down and built again, nothing given is lost", [] {
            Sim s(easy(), cfg(4)); const u32 site = build(s, "launchsite"); run(s, 20); const i64 had = given(s, 0, ShipMetals); CHECK(had > 1000);
            send(s, CommandType::Demolish, site); run(s, 5); CHECK(!s.launchSite(0) && s.colony(0).ship == ShipNoSite && given(s, 0, ShipMetals) >= had);
            build(s, "launchsite"); CHECK(until(s, 400, [&] { return s.shipStage(0) == ShipReady; }));
        }},
        {"saved when a ship took more: it opens, and nobody has given too much", [] {
            GameData old = easy(); old.colony.ship.need = {5000, 2000, 6000, 1000};
            Sim s(old, cfg(4)); build(s, "launchsite");
            CHECK(until(s, 600, [&] { return given(s, 0, ShipIce) > 4500; }));
            Sim t = Sim::load(easy(), s.save());
            CHECK(given(t, 0, ShipMetals) == 3000 && given(t, 0, ShipRegolith) == 1200 && given(t, 0, ShipIce) == 3500);
            CHECK(until(t, 300, [&] { return t.shipStage(0) == ShipReady; }) && t.shipCrew(0) == 4);
        }},
        {"saved while the ship grows, it goes on the same", [] {
            const GameData d = easy(); Sim s(d, cfg(3, 1)); const u32 site = build(s, "launchsite"); run(s, 25); send(s, CommandType::Ship, site, 1, 1);
            for (int round = 0; round < 3; round++) {
                const Bytes b = s.save(); Sim t = Sim::load(d, b);
                CHECK(t.hash() == s.hash() && t.save() == b && t.colony(1).shipRest == s.colony(1).shipRest && given(t, 0, ShipMetals) == given(s, 0, ShipMetals));
                for (int i = 0; i < 40 * kTicksPerSecond; i++) { s.step(); t.step(); if (i % 100 == 0) CHECK(s.hash() == t.hash()); }
                if (!round) send(s, CommandType::Ship, site, 0, 1);
            }
            const Bytes b = s.save(); int bad = 0; Rng rng(5); // a file somebody has tampered with opens cleanly or not at all
            for (int i = 0; i < 400; i++) { Bytes x = b; x[rng.next() % x.size()] ^= u8(1 + rng.next() % 255); try { Sim u = Sim::load(d, x); for (int k = 0; k < 20; k++) u.step(); CHECK(u.shipStage(0) <= ShipReady && u.shipCrew(0) <= 4); } catch (const std::runtime_error&) { bad++; } }
            CHECK(bad > 0);
        }},
        {"a game saved before the space age opens under these rules", [] {
            GameData old = full(); old.ages.resize(5); old.buildings.resize(20); old.techs.resize(15); CHECK(old.buildings.back().id == "orchard" && full().opens(old.digest(false)));
            old.ages.resize(4); CHECK(!full().opens(old.digest(false)));
        }},
        {"what is seen: the rocket grows with what is given, and never shrinks", [] {
            const GameData d = easy(); Sim s(d, cfg(4));
            CHECK(rocketLook(s, 0).whole == 0); build(s, "launchsite");
            RocketLook was = rocketLook(s, 0); float high = kRocketCut[was.whole] - was.lift; int trucks = 0, pieces = 0;
            for (int i = 0; i < 600 * 5 && was.stage != ShipReady; i++) {
                for (int k = 0; k < 4; k++) s.step();
                const RocketLook l = rocketLook(s, 0);
                CHECK(l.whole >= was.whole && l.whole <= kRocketParts && l.lift >= 0 && l.lift <= 7 && l.frost >= was.frost - 1e-4f && l.frost <= 1 && l.crew >= was.crew);
                if (l.whole == was.whole && l.whole) CHECK(l.lift <= was.lift + 1e-4f);
                pieces += l.whole - was.whole; trucks += l.trucks; CHECK(!l.trucks || l.stage == ShipProvisions); CHECK(l.vapour == (l.frost > 0.02f)); was = l;
            }
            (void)high; CHECK(pieces + rocketLook(Sim(d, cfg(4)), 0).whole >= 5 && was.whole == kRocketParts && was.lift == 0 && was.frost == 1 && trucks > 0 && was.crew == 4);
        }},
        {"the way of trucks and volunteers: no jumps, inside the fence, clear of the rocket", [] {
            SitePose was = truckPose(0); float stood = 0;
            for (float t = 0.05f; t < 200; t += 0.05f) {
                const SitePose p = truckPose(t);
                if (p.size > 0 && was.size > 0) CHECK(glm::length(p.pos - was.pos) < 0.3f);
                if (p.size > 0.5f && was.size > 0.5f) CHECK(glm::dot(p.face, was.face) > 0.95f);
                CHECK(std::abs(p.pos.z) < 16 && p.pos.x > 9.4f && (p.pos.x < 18 || std::abs(p.pos.z) < 3)); // on the asphalt, and out by the gate
                if (p.size == 1 && p.pos == was.pos) stood += 0.05f;
                was = p;
            }
            CHECK(stood > 20);
            was = volunteerPose(0); CHECK(was.pos.x > 8.8f);
            for (float t = 0.002f; t <= 1; t += 0.002f) {
                const SitePose p = volunteerPose(t); const float far = std::hypot(p.pos.x - kRocketX, p.pos.z);
                CHECK(glm::length(p.pos - was.pos) < 0.3f && far > 3.5f && p.pos.y >= kSiteFloor - 0.01f && p.pos.y < kRocketDeck); was = p;
            }
            CHECK(was.pos.x < -9 && was.walked > 30 && was.walked < 45);
        }},
        {"computers build the ship together with nobody's help", [] {
            GameData d = full(); // quickly up to the space age; from there on nothing is made easier
            for (AgeType& a : d.ages) { a.techs = a.techs / 2; a.people = a.people / 3; a.team = a.team / 3; a.buildings = a.buildings * 2 / 3; a.ticks /= 3; }
            d.buildings[0].terraform = d.match.terraform / 10; d.match.people = 100000; d.match.holdTicks = 1 << 28;
            SimConfig c = cfg(7); c.rivals = 1; c.watch = c.team = true; Sim s(d, c);
            int site = 0, minute = 0, stage = 0; for (; minute < 150 && s.shipStage(0) != ShipReady; minute++) { run(s, 60); (void)s.takeEvents(); if (!site && s.launchSite(0) && s.launchSite(0)->done) site = minute; if (int(s.shipStage(0)) != stage) { stage = s.shipStage(0); std::printf("  stage %d after %d min\n", stage, minute); } }
            std::printf("  site after %d min, ship after %d\n", site, minute);
            CHECK(site > 0 && s.shipStage(0) == ShipReady && s.shipCrew(0) == 4);
            CHECK(until(s, 600, [&] { return s.shipGone(0) && s.shipGone(1); })); // with no person to wait for they launch it, too
        }},
        {"launch: a ready ship, no storm, and only once", [] {
            GameData d = easy(); d.sky.firstStorm = 450 * kTicksPerSecond; Sim s(d, cfg(4));
            using L = Sim::Launch;
            send(s, CommandType::Ship, 0, 2); CHECK(s.canLaunch(0) == L::NotReady && !s.shipGone(0)); // there is no site
            const u32 site = build(s, "launchsite"); send(s, CommandType::Ship, site, 2); CHECK(!s.shipGone(0) && s.canLaunch(0) == L::NotReady && !s.colony(0).shipRest);
            CHECK(until(s, 400, [&] { return s.shipStage(0) == ShipReady; }) && s.canLaunch(0) == L::Ok);
            CHECK(until(s, 3000, [&] { return s.storm(); }) && s.canLaunch(0) == L::Storm && shipSays(s, 0).find("storm") != std::string::npos);
            send(s, CommandType::Ship, site, 2); CHECK(!s.shipGone(0));
            CHECK(until(s, 3000, [&] { return !s.storm() && !s.thunder(); }) && s.canLaunch(0) == L::Ok); (void)s.takeEvents();
            const auto left = [&] { int n = 0; for (const Event& e : s.takeEvents()) n += e.type == EventType::ShipLeft && e.player == 0 && e.object == site; return n; };
            const i32 people = s.colony(0).people; const Sim before = s;
            send(s, CommandType::Ship, site, 2); CHECK(s.shipGone(0) && s.colony(0).ship == ShipAway && left() == 1 && s.canLaunch(0) == L::Gone && s.hash() != before.hash());
            send(s, CommandType::Ship, site, 2); run(s, 30); CHECK(left() == 0 && s.colony(0).ship == ShipAway && s.colony(0).people >= people && s.shipCrew(0) == 4);
            const RocketLook l = rocketLook(s, 0); CHECK(l.gone && !l.whole && !l.vapour && !l.trucks && shipSays(s, 0).find("Titan") != std::string::npos);
            const Bytes b = s.save(); Sim t = Sim::load(d, b); CHECK(t.shipGone(0) && t.hash() == s.hash() && t.save() == b);
        }},
        {"launch: one word from anybody in a team, but rivals fly their own", [] {
            GameData d = easy();
            Sim s(d, cfg(3, 1)); const u32 site = build(s, "launchsite"); CHECK(until(s, 400, [&] { return s.shipStage(0) == ShipReady; })); (void)s.takeEvents();
            send(s, CommandType::Ship, site, 2, 1); int told = 0; for (const Event& e : s.takeEvents()) told += e.type == EventType::ShipLeft ? 1 << e.player : 0;
            CHECK(told == 3 && s.shipGone(0) && s.shipGone(1));
            Sim r(d, cfg(3, 1, false)); build(r, "launchsite"); build(r, "launchsite", 1);
            CHECK(until(r, 400, [&] { return r.shipStage(0) == ShipReady && r.shipStage(1) == ShipReady; }));
            send(r, CommandType::Ship, 0, 2, 1); CHECK(r.shipGone(1) && !r.shipGone(0) && r.canLaunch(0) == Sim::Launch::Ok && rocketLook(r, 0).whole == kRocketParts);
        }},
        {"launch: a computer leaves the word to the person it plays with", [] {
            GameData d = easy(); for (auto& l : d.match.levels) l.thinkTicks = 20;
            SimConfig c = cfg(3, 1); c.humans = 1; Sim s(d, c); CHECK(s.team() && s.computer(1) && !s.computer(0));
            build(s, "launchsite"); CHECK(until(s, 900, [&] { return s.shipStage(0) == ShipReady; })); run(s, 90);
            CHECK(!s.shipGone(0)); send(s, CommandType::Ship, 0, 2); CHECK(s.shipGone(0) && s.shipGone(1));
        }},
        {"launch: the last goal of the story, and nothing comes back after it", [] {
            GameData d = easy(); for (AgeType& a : d.ages) a.cost = {}, a.ticks = 1, a.buildings = a.people = a.techs = a.air = a.team = 0;
            Sim s(d, cfg(4)); for (int i = 0; i < 5; i++) { send(s, CommandType::Advance, 0); run(s, 1); }
            const u32 site = build(s, "launchsite"); CHECK(s.colony(0).age == 5 && until(s, 400, [&] { return s.shipStage(0) == ShipReady; }));
            const auto open = [&] { std::vector<std::string> v; for (const Goal& g : goalsOf(s, 0, {})) if (g.have < g.want) v.push_back(g.text); return v; };
            CHECK(open().size() == 1 && open()[0].find("Launch the ship") == 0);
            send(s, CommandType::Ship, site, 2); CHECK(s.shipGone(0) && open().empty());
            send(s, CommandType::Demolish, site); CHECK(!s.launchSite(0) && s.shipGone(0) && s.canLaunch(0) == Sim::Launch::Gone && open().empty());
            run(s, 30); CHECK(s.colony(0).ship == ShipAway && rocketLook(s, 0).gone);
        }},
    }, argc, argv);
}
