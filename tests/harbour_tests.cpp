// Marinas: where they may stand, what a lake feeds, boats in storms, saves, computer colonies, and the sailing on screen.
#include "check.h"
#include "client/boats.h"
#include "client/savefile.h"
#include "sim/sim.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
// Nothing to look after, everything known and in reach, and a flood in the first minutes
static GameData flood() {
    GameData d = full();
    d.climate.at = {}; d.climate.gapMin = d.climate.gapMax = 5 * kTicksPerSecond; d.climate.rainMin = d.climate.rainMax = 60 * kTicksPerSecond; d.climate.warning = 2 * kTicksPerSecond; d.climate.thunderPct = 0;
    d.climate.water = 1; d.water.full = 2; d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 4000000; d.sky.sunTicks = 3900000; d.sky.startTicks = 1000000;
    d.colony.pipeRange = 500 * kMetre; d.colony.start = {4000, 4000, 4000}; d.colony.startPeople = 20; d.colony.startFood = 100; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0;
    d.buildings[0].store = 9000; d.buildings[0].housing = 20; d.buildings[0].powerMake = 900; d.buildings[0].foodStore = 5000; d.buildings[0].sight = 2000 * kMetre;
    d.match.people = 100000; for (auto& l : d.match.levels) l.thinkTicks = 1 << 30;
    BuildingType& m = d.buildings[type("marina")]; m.age = 0; m.buildTicks = 20;
    return d;
}
static SimConfig cfg(u64 seed, i32 rivals = 0) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.level = 1; return c; }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static void fill(Sim& s) { // until every lake is full and the rain has gone
    const auto rises = [&] { i32 n = 0; for (u8 v : s.waterNow().lake) n += v; return n; };
    for (int i = 0; i < 1500 && rises() < i32(s.waterNow().lake.size()) * s.waterPlan().steps(); i++) run(s, 1);
    CHECK(rises() == i32(s.waterNow().lake.size()) * s.waterPlan().steps());
}
static Vec2i home(const Sim& s, u8 p) { for (auto& b : s.buildings()) if (b.owner == p && b.type == 0) return b.pos; throw std::runtime_error("no lander"); }
static std::vector<Vec2i> spots(const Sim& s, u8 p, u8 kind, size_t most) { // the nearest first
    std::vector<Vec2i> v; const Vec2i h = home(s, p);
    for (i32 r = 3; r < 110 && v.size() < most; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q{h.x + x * 4 * kMetre, h.y + y * 4 * kMetre};
        if (v.size() < most && q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.canPlace(p, kind, q, true) == Placing::Ok && s.canPlace(p, kind, q) == Placing::Ok) v.push_back(s.snap(kind, q));
    }
    return v;
}
static u32 build(Sim& s, u8 p, Vec2i at) { // a finished marina
    Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Place; c.building = type("marina"); c.target = at;
    for (const Unit& u : s.units()) if (u.owner == p) c.units.push_back(u.id);
    s.queue(c); s.step();
    const u32 id = s.buildings().back().id;
    CHECK(s.buildings().back().type == c.building && s.buildings().back().owner == p && s.harbour(id));
    for (int i = 0; i < 600 && !s.findBuilding(id)->done; i++) run(s, 1);
    CHECK(s.findBuilding(id)->done);
    return id;
}
static void train(Sim& s, u8 p, u32 id) { Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Train; c.object = id; s.queue(c); s.step(); }
static void takeDown(Sim& s, u8 p, u32 id) { Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Demolish; c.object = id; s.queue(c); s.step(); }
static int count(const std::vector<Event>& e, EventType t) { int n = 0; for (auto& v : e) n += v.type == t; return n; }
static bool refused(const GameData& d, const Bytes& b) { try { (void)Sim::load(d, b); return false; } catch (const std::runtime_error&) { return true; } }

int main(int argc, char** argv) {
    return runTests({
        {"data: mistakes about marinas and boats are named", [] {
            const std::string b = text("buildings.ini"), c = text("colony.ini");
            const auto message = [](const std::string& x, const std::string& y) { try { GameData::parse(text("units.ini"), text("world.ini"), x, y, text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini")); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
            const auto with = [](std::string t, const std::string& a, const std::string& n) { const size_t at = t.rfind(a); CHECK(at != std::string::npos); return t.replace(at, a.size(), n); };
            CHECK(message(b, c).empty());
            CHECK(message(with(b, "at_water = 1", "at_water = 0"), c).find("harbour needs") != std::string::npos);
            CHECK(message(with(b, "harbour = 1", "harbour = 1\ngarage = 1"), c).find("harbour needs") != std::string::npos);
            CHECK(message(b, with(c, "[boat]", "[bat]")).find("colony.ini") != std::string::npos);
            CHECK(message(b, with(c, "water_m2 = 1500", "water_m2 = 5")).find("water_m2 must be") != std::string::npos);
            const BuildingType& m = full().buildings[type("marina")];
            CHECK(type("marina") == full().buildings.size() - 1 && m.age == 4 && m.harbour && !m.foodMake && full().colony.boatFood == 8 && full().colony.boatWater == 375);
            CHECK(full().colony.boatMost * full().colony.boatFood == 2 * full().buildings[type("greenhouse")].foodMake); // three boats are as good as two farms
            GameData o = full(); o.colony.boatFood++; CHECK(o.digest(true) != full().digest(true) && o.digest(false) == full().digest(false));
        }},
        {"placing: by a lake only, not by a river, and only in its age", [] {
            const u8 marina = type("marina"), pump = type("pump");
            GameData d = flood(); d.buildings[pump].age = 0;
            Sim s(d, cfg(6));
            CHECK(spots(s, 0, marina, 1).empty());  // nothing has rained yet
            fill(s);
            const std::vector<Vec2i> good = spots(s, 0, marina, 40);
            CHECK(good.size() == 40);
            const i32 reach = d.colony.boatShore + d.buildings[marina].size * kCellSize; // to the far corner of its plot
            for (Vec2i p : good) { bool lake = false; for (i32 y = -reach; y <= reach; y += kCellSize) for (i32 x = -reach; x <= reach; x += kCellSize) lake = lake || s.wetAt({p.x + x, p.y + y}) == Wet::Lake; CHECK(lake); }
            // Where a pump may stand by a river, a marina may not
            int river = 0;
            for (i32 y = 40; y < 984; y += 6) for (i32 x = 40; x < 984; x += 6) {
                const Vec2i p{x * kMetre, y * kMetre};
                if (s.canPlace(0, pump, p, true) != Placing::Ok) continue;
                bool lake = false; for (i32 v = -30; v <= 30; v += 2) for (i32 u = -30; u <= 30; u += 2) lake = lake || s.wetAt({p.x + u * kMetre, p.y + v * kMetre}) == Wet::Lake;
                if (lake) continue;
                river++; CHECK(s.canPlace(0, marina, p, true) != Placing::Ok);
            }
            std::printf("  %d places beside a river alone, none for a marina\n", river); CHECK(river > 0);
            GameData late = d; late.buildings[marina].age = 1;
            Sim t(late, cfg(6)); CHECK(t.canPlace(0, marina, good[0]) == Placing::Locked);
            GameData fussy = d; fussy.colony.boatWater = 1000000; // no lake is large enough
            Sim f(fussy, cfg(6)); fill(f); CHECK(f.canPlace(0, marina, good[0], true) == Placing::NeedsLake);
        }},
        {"boats: three to a marina, paid for, with a crew, and each brings its fish", [] {
            const GameData d = flood();
            Sim s(d, cfg(6)); fill(s);
            const u32 id = build(s, 0, spots(s, 0, type("marina"), 1).at(0));
            const Colony& c = s.colony(0);
            run(s, 2);
            CHECK(s.findBuilding(id)->running == Running::Resting && c.foodMake == 0 && s.lakeFeeds(s.harbour(id)->lake) >= 3);
            const Amounts had{c.whole(Ice), c.whole(Regolith), c.whole(Metals)};
            for (int i = 0; i < 5; i++) train(s, 0, id);
            CHECK(s.findBuilding(id)->queue == 3 && s.boatRoom(*s.findBuilding(id)) == 0); // two too many
            for (size_t r = 0; r < kResources; r++) CHECK(c.whole(Resource(r)) == had[r] - 3 * d.colony.boatCost[r]);
            (void)s.takeEvents();
            const i64 terraform = c.terraform;
            run(s, 3 * d.colony.boatTicks / kTicksPerSecond + 3);
            CHECK(s.harbour(id)->boats == 3 && !s.findBuilding(id)->queue && count(s.takeEvents(), EventType::BoatBuilt) == 3);
            CHECK(c.foodMake == 24 && c.crew == 1 + 3 && c.powerUse == 10 && s.findBuilding(id)->running == Running::Working);
            const i64 food = c.food; run(s, 60);
            CHECK(c.food - food == 24 * kSupply && c.terraform == terraform); // fish, but no air like a greenhouse
            // Too few people: nobody sails
            GameData few = d; few.colony.startPeople = 3; few.buildings[0].housing = 3;
            Sim t(few, cfg(6)); fill(t);
            const u32 other = build(t, 0, spots(t, 0, type("marina"), 1).at(0));
            for (int i = 0; i < 3; i++) train(t, 0, other);
            run(t, 100);
            CHECK(t.harbour(other)->boats >= 2 && t.colony(0).foodMake == (t.harbour(other)->boats == 2 ? 16 : 0));
        }},
        {"a lake feeds only so many, whoever they belong to", [] {
            GameData d = flood(); d.colony.pipeRange = 1400 * kMetre;
            for (u64 seed : {3, 6}) {
                d.colony.boatWater = 250;
                Sim s(d, cfg(seed, 1)); fill(s);
                // One lake that both can reach
                const std::vector<Vec2i> a = spots(s, 0, type("marina"), 1);
                const u32 one = build(s, 0, a.at(0));
                const i32 lake = s.harbour(one)->lake;
                GameData tight = d; tight.colony.boatWater = s.lakeFeeds(lake) * 250 / 4; // now for four boats, or five
                Sim t(tight, cfg(seed, 1)); fill(t);
                const u32 mine = build(t, 0, a[0]);
                const i32 feeds = t.lakeFeeds(t.harbour(mine)->lake);
                CHECK(feeds == 4 || feeds == 5);
                u32 theirs = 0;
                for (i32 y = -100; y <= 100 && !theirs; y += 4) for (i32 x = -100; x <= 100 && !theirs; x += 4) {
                    const Vec2i q{a[0].x + x * kMetre, a[0].y + y * kMetre};
                    if (q.x < 0 || q.y < 0 || q.x >= kWorldSize || q.y >= kWorldSize || t.canPlace(1, type("marina"), q) != Placing::Ok) continue;
                    Command c; c.tick = t.tick(); c.player = 1; c.type = CommandType::Place; c.building = type("marina"); c.target = q;
                    for (const Unit& u : t.units()) if (u.owner == 1) c.units.push_back(u.id);
                    t.queue(c); t.step();
                    const u32 id = t.buildings().back().id;
                    if (t.harbour(id)->lake == t.harbour(mine)->lake) theirs = id; else takeDown(t, 1, id);
                }
                CHECK(theirs);
                for (int i = 0; i < 1200 && !t.findBuilding(theirs)->done; i++) run(t, 1);
                for (int i = 0; i < 3; i++) train(t, 0, mine);
                for (int i = 0; i < 3; i++) train(t, 1, theirs);
                run(t, 100);
                CHECK(t.harbour(mine)->boats == 3 && t.harbour(theirs)->boats == std::min(3, feeds - 3) && t.lakeBoats(t.harbour(mine)->lake) == std::min(6, feeds));
                takeDown(t, 0, mine); // which leaves fish for the other
                CHECK(!t.harbour(mine) && t.harbours().size() == 1 && t.boatRoom(*t.findBuilding(theirs)) == 3 - t.harbour(theirs)->boats);
            }
        }},
        {"storms: the boats stay in harbour, and go out again", [] {
            GameData d = flood();
            d.climate.thunderPct = 100;
            Sim s(d, cfg(6)); fill(s);
            const u32 id = build(s, 0, spots(s, 0, type("marina"), 1).at(0));
            for (int i = 0; i < 3; i++) train(s, 0, id);
            run(s, 95);
            int in = 0, out = 0;
            for (int i = 0; i < 200 * kTicksPerSecond; i++) { const bool blows = s.thunder(); s.step(); CHECK(s.colony(0).foodMake == (blows ? 0 : 24)); (blows ? in : out)++; }
            CHECK(in > 1000 && out > 100);
            GameData dust = flood(); dust.sky.firstStorm = 60 * 20; dust.sky.gapMin = dust.sky.gapMax = 60 * 20; dust.sky.stormMin = dust.sky.stormMax = 50 * 20; dust.sky.warning = 10 * 20;
            Sim t(dust, cfg(6)); fill(t);
            const u32 other = build(t, 0, spots(t, 0, type("marina"), 1).at(0));
            for (int i = 0; i < 3; i++) train(t, 0, other);
            run(t, 200); in = out = 0;
            for (int i = 0; i < 300 * kTicksPerSecond; i++) { const bool blows = t.storm(); t.step(); CHECK(t.colony(0).speed == 1000 && t.colony(0).foodMake == (blows ? 0 : 24)); (blows ? in : out)++; }
            CHECK(in > 1000 && out > 1000);
        }},
        {"taking down: boats on order are paid back, and full stores stop the fishing", [] {
            GameData d = flood(); d.buildings[0].foodStore = 0; d.colony.startFood = 0;
            Sim s(d, cfg(6)); fill(s);
            const u32 id = build(s, 0, spots(s, 0, type("marina"), 1).at(0));
            const Colony& c = s.colony(0);
            const i32 metals = c.whole(Metals), regolith = c.whole(Regolith);
            train(s, 0, id); train(s, 0, id);
            takeDown(s, 0, id);
            CHECK(c.whole(Metals) == metals + d.buildings[type("marina")].cost[Metals] / 2 && c.whole(Regolith) == regolith + d.buildings[type("marina")].cost[Regolith] / 2 && s.harbours().empty());
            const u32 again = build(s, 0, spots(s, 0, type("marina"), 1).at(0));
            for (int i = 0; i < 3; i++) train(s, 0, again);
            run(s, 100 + 8 * 60);
            CHECK(c.foodCapacity == 150 && c.food <= 150 * kSupply && c.food > 140 * kSupply && s.findBuilding(again)->running == Running::Full);
        }},
        {"saved with boats, and damaged saves are refused", [] {
            const GameData d = flood();
            Sim s(d, cfg(6)); fill(s);
            const u32 id = build(s, 0, spots(s, 0, type("marina"), 1).at(0));
            for (int i = 0; i < 3; i++) train(s, 0, id);
            run(s, 45);                             // one is ready, the second half done
            CHECK(s.harbour(id)->boats == 1 && s.findBuilding(id)->queue == 2);
            const Bytes b = s.save();
            Sim t = Sim::load(d, b);
            CHECK(t.hash() == s.hash() && t.save() == b && t.harbour(id) && t.harbour(id)->boats == 1 && t.harbour(id)->lake == s.harbour(id)->lake);
            run(s, 120); run(t, 120);
            CHECK(t.hash() == s.hash() && t.harbour(id)->boats == 3);
            // Its entry is the last thing in the file: number of the building, lake, boats
            const auto broken = [&](size_t back, u8 v) { Bytes x = b; x[x.size() - back] = v; return refused(d, x); };
            size_t caught = 0; for (size_t k = 1; k <= 12; k++) caught += broken(k, 0x7f);
            std::printf("  %zu of 12 changed bytes refused\n", caught); CHECK(caught == 12);
        }},
        {"a game saved before there were marinas opens, and computer colonies build them", [] {
            const SaveFile f = readSave(RF_SOURCE_DIR "/tests/saves/before-marina.rfsave");
            CHECK(f.rules != full().digest(false) && full().opens(f.rules));
            Sim s = Sim::load(full(), f.sim);
            CHECK(s.tick() == f.info.tick && s.harbours().empty() && s.colony(0).age == 4);
            for (int m = 0; m < 25 && s.lakeBoats(s.harbours().empty() ? -1 : s.harbours()[0].lake) < 2; m++) run(s, 60);
            int boats = 0, caught = 0;
            for (const Harbour& h : s.harbours()) { boats += h.boats; const Building* b = s.findBuilding(h.building); CHECK(b && s.typeOf(*b).harbour); caught += s.colony(b->owner).foodMake; }
            std::printf("  after %u min: %zu marinas, %d boats\n", s.tick() / 1200, s.harbours().size(), boats);
            CHECK(boats > 0 && caught > 0);
            for (i32 l = 0; l < i32(s.waterPlan().lakes().size()); l++) CHECK(s.lakeBoats(l) <= s.lakeFeeds(l));
            Sim t = Sim::load(full(), s.save()); run(s, 60); run(t, 60); CHECK(t.hash() == s.hash());
        }},
        {"sailing: a jetty into the water, boats that never touch land, and home in a storm", [] {
            int marinas = 0, lakes = 0, berths = 0; size_t trips = 0, jumps = 0, close = 0, moments = 0; float closest = 1e9f; float longest = 0, worst = 0;
            for (u64 seed : {2, 4, 6, 9}) {
                Sim s(flood(), cfg(seed)); fill(s);
                const auto water = [&](glm::vec2 p) { const Vec2i q{i32(p.x * kMetre), i32(p.y * kMetre)}; return q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.wetAt(q) == Wet::Lake; };
                const std::vector<Vec2i> all = spots(s, 0, type("marina"), 400);
                for (size_t n = 0; n < all.size(); n += 40) {
                    marinas++;
                    const Jetty j = Jetty::find(glm::vec2(all[n].x, all[n].y) / float(kMetre), 5.6f, water);
                    CHECK(j.length >= 8 && j.shore < 20 && water(j.at(j.shore + 3)));
                    const int turn = j.turn(); const float a = float(turn) * 1.5707963f; CHECK(j.dir.x * std::cos(a) - j.dir.y * std::sin(a) > 0.7f);
                    longest = std::max(longest, j.length);
                    Bay bay; bay.found(j, {j}, 104, water);
                    CHECK(!bay.berths.empty()); berths += bay.berths.size() >= 3; if (bay.grounds.empty()) continue;
                    lakes++;
                    std::vector<Boat> fleet(3);
                    for (size_t i = 0; i < 3; i++) fleet[i].moor(bay, std::min(i, bay.berths.size() - 1), 5);
                    std::vector<Boat*> all; for (Boat& b : fleet) all.push_back(&b);
                    const auto minutes = [&](int m, bool stay) {
                        for (int i = 0; i < m * 1200; i++) for (Boat& b : fleet) {
                            const bool was = b.out(); b.step(bay, stay, all, 0.05f); trips += was && !b.out();
                            CHECK(water(b.pos)); if (glm::length(b.pos - b.before) > 0.35f) jumps++; worst = std::max(worst, glm::length(b.pos - b.before));
                            if (b.doing == Boat::Sailing || b.doing == Boat::Fishing || b.doing == Boat::Homing) CHECK(bay.open(b.pos));
                            for (const Boat& o : fleet) if (&o < &b && bay.berths.size() >= 3) { const float apart = glm::length(o.pos - b.pos); closest = std::min(closest, apart); close += apart < 2.6f; moments++; }
                        }
                    };
                    minutes(8, false); minutes(3, true);
                    for (const Boat& b : fleet) CHECK(!b.out());
                    minutes(1, true); for (const Boat& b : fleet) CHECK(!b.out() && b.speed == 0);
                }
            }
            std::printf("  %d marinas, %d with a berth for each boat, %d with fishing grounds, %zu trips, longest jetty %.0f m, fastest %.1f m/s\n", marinas, berths, lakes, trips, double(longest), double(worst) * 20);
            std::printf("  boats came as near as %.1f m; under 2.6 m in %zu of %zu moments\n", double(closest), close, moments);
            CHECK(close * 1000 < moments);
            CHECK(marinas > 20 && lakes * 10 >= marinas * 9 && trips > size_t(marinas) * 4 && !jumps);
        }},
    }, argc, argv);
}
