// The shared air, planting, plants that spread, rain, and playing on after a win.
#include "check.h"
#include "client/city.h"
#include "client/field.h"
#include "client/grass.h"
#include "sim/sim.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static GameData sleepy() { GameData d = full(); for (auto& l : d.match.levels) l.thinkTicks = 1 << 30; d.sky.meteorGapMax = 0; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0; return d; } // rivals that never decide anything, and nobody in need
static GameData calm() { GameData d = sleepy(); d.sky = {}; return d; } // no night and no weather
static GameData airy(GameData d, Stage most) { for (int i = 0; i < kStages; i++) d.climate.at[size_t(i)] = d.climate.at[size_t(i)] <= full().climate.at[most] ? 0 : 1000; return d; } // everything up to this stage from the start
static SimConfig cfg(u64 seed, i32 rivals, i32 level = 1, bool watch = false) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.level = level; c.watch = watch; return c; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static Vec2i home(const Sim& s, u8 p) { for (auto& b : s.buildings()) if (b.owner == p && b.type == 0) return b.pos; throw std::runtime_error("no lander"); }
static Vec2i middle(i32 i) { return {i % Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2, i / Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2}; }
static std::vector<Vec2i> free(const Sim& s, u8 p, u8 kind, size_t most) { std::vector<Vec2i> v; for (i32 i = 0; i < Sim::kFog * Sim::kFog && v.size() < most; i++) if (s.canPlant(p, kind, middle(i)) == Placing::Ok) v.push_back(middle(i)); return v; }
static void plant(Sim& s, u8 p, u8 kind, Vec2i at) { Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Plant; c.target = at; c.building = kind; s.queue(c); }
static int squares(const Sim& s, u8 kind = 0) { int n = 0; for (auto& p : s.plants()) n += p.kind && (!kind || p.kind == kind); return n; }
static int count(const std::vector<Event>& e, EventType t) { int n = 0; for (auto& v : e) n += v.type == t; return n; }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }

int main(int argc, char** argv) {
    return runTests({
        {"climate data: mistakes are named, and the digest notices changes", [] {
            const std::string good = text("climate.ini");
            const auto message = [](const std::string& c) { try { GameData::parse(text("units.ini"), text("world.ini"), text("buildings.ini"), text("colony.ini"), text("ages.ini"), text("tech.ini"), text("match.ini"), c); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
            const auto with = [&](const std::string& a, const std::string& b) { std::string t = good; const size_t at = t.find(a); CHECK(at != std::string::npos); return t.replace(at, a.size(), b); };
            CHECK(message(good).empty());
            CHECK(message(with("greenhouse = ", "greenhouse = x")).find("not a whole number") != std::string::npos);
            CHECK(message(with("[trees]", "[palms]")).find("climate.ini needs") != std::string::npos);
            CHECK(message(with("night_pct = ", "night_pct = 9")).find("night_pct must be") != std::string::npos);
            CHECK(message(with("clouds_air = ", "clouds_air = 9")).find("do not fit") != std::string::npos);
            CHECK(message(with("grow_s = ", "grow_s = 0\nx = ")).find("grow_s must be") != std::string::npos);
            CHECK(message(with("full_air = 300", "full_air = 50")).find("[grass] numbers do not fit") != std::string::npos);
            GameData d = full(); d.climate.plants[Trees].cost[0]++; CHECK(d.digest(true) != full().digest(true) && d.digest(false) == full().digest(false));
            d = full(); d.climate.at[SRain]++; CHECK(d.digest(true) != full().digest(true));
        }},
        {"air: everybody feeds the same, each is credited with its own", [] {
            GameData d = calm(); d.buildings[0].terraform = 6;
            Sim s(d, cfg(1, 1));
            run(s, 60); // two landers for a minute: 6 points each
            CHECK(s.colony(0).terraform / kSupply == 6 && s.colony(1).terraform == s.colony(0).terraform);
            CHECK(s.air() == 12 * 1000 / (2 * d.match.terraform));
            GameData e = calm(); e.buildings[0].foodMake = 1; // counts as a greenhouse
            Sim g(e, cfg(1, 0));
            run(g, 600);
            CHECK(std::abs(g.colony(0).terraform - i64(e.climate.greenhouse) * 10 * kSupply / 1000) <= kSupply / 100);
            CHECK(g.air() == 10 * e.climate.greenhouse / e.match.terraform);
        }},
        {"stages: each is told once, in order, and nothing grows before its time", [] {
            GameData d = calm(); d.buildings[0].terraform = 60; d.match.people = 1000;
            Sim s(d, cfg(1, 0));
            CHECK(s.canPlant(0, Moss, {home(s, 0).x + 20 * kMetre, home(s, 0).y}) == Placing::ThinAir && s.cloudiness() == 0);
            std::vector<u32> told; i32 last = 0; bool rising = true;
            for (int i = 0; i < 90 * kTicksPerSecond; i++) {
                s.step();
                rising = rising && s.air() >= last; last = s.air();
                for (auto& e : s.takeEvents()) if (e.type == EventType::StageReached) { told.push_back(e.object); CHECK(e.player == kNobody && s.air() >= d.climate.at[e.object]); }
            }
            CHECK(told.size() == kStages && rising && s.air() == 1000 && s.cloudiness() > 0 && s.rain() == 0); // no weather in this sky
            for (size_t i = 1; i < told.size(); i++) CHECK(d.climate.at[told[i]] >= d.climate.at[told[i - 1]]);
            CHECK(!free(s, 0, Trees, 1).empty());
        }},
        {"planting: paid for, refused with a reason, and nonsense does nothing", [] {
            GameData d = airy(calm(), SBushes); d.colony.start = {40, 40, 40}; d.climate.reach = 80 * kMetre;
            Sim s(d, cfg(1, 1)); s.step(); s.step();
            const auto spots = free(s, 0, Moss, 9);
            CHECK(spots.size() == 9);
            plant(s, 0, Moss, spots[0]); s.step();
            CHECK(squares(s) == 1 && s.plantAt(Sim::squareOf(spots[0])).kind == Moss && s.plantAt(Sim::squareOf(spots[0])).owner == 0);
            CHECK(s.colony(0).whole(Ice) == 40 - d.climate.plants[Moss].cost[Ice] && s.colony(0).whole(Regolith) == 40 - d.climate.plants[Moss].cost[Regolith]);
            CHECK(s.canPlant(0, Moss, spots[0]) == Placing::Planted && s.canPlant(0, Bushes, spots[0]) == Placing::Ok); // bushes may follow moss
            CHECK(s.canPlant(0, Trees, spots[1]) == Placing::ThinAir);
            CHECK(s.canPlant(0, Moss, home(s, 0)) == Placing::Occupied);
            CHECK(s.canPlant(0, Moss, home(s, 1)) == Placing::Unseen);
            CHECK(s.canPlant(0, Moss, {-5, 0}) == Placing::Outside && s.canPlant(0, Moss, {INT32_MAX, INT32_MIN}) == Placing::Outside);
            bool far = false, dep = false;
            for (i32 i = 0; i < Sim::kFog * Sim::kFog; i++) { const Placing p = s.canPlant(0, Moss, middle(i)); far = far || p == Placing::TooFarOut; dep = dep || p == Placing::OnDeposit; if (p == Placing::Ok) CHECK(dist(middle(i), home(s, 0)) <= d.climate.reach); }
            CHECK(far && dep);
            (void)s.takeEvents();
            const u64 calmBefore = s.colony(0).stock[Ice];
            for (const u8 kind : {0, 4, 9, 255}) plant(s, 0, kind, spots[2]);
            plant(s, 7, Moss, spots[2]); plant(s, 0, Moss, {INT32_MIN, INT32_MAX}); plant(s, 0, Moss, {kWorldSize, 0});
            s.step();
            CHECK(squares(s) == 1 && u64(s.colony(0).stock[Ice]) == calmBefore && count(s.takeEvents(), EventType::Refused) == 2);
            for (const Vec2i& p : spots) plant(s, 0, Moss, p); // more than can be paid for
            for (int i = 0; i < 5; i++) s.step();
            CHECK(squares(s) == 8 && s.colony(0).whole(Ice) == 0 && s.canPlant(0, Moss, spots[8]) == Placing::Ice);
            plant(s, 1, Moss, spots[0]); s.step(); CHECK(s.plantAt(Sim::squareOf(spots[0])).owner == 0); // not on somebody else's
        }},
        {"growth: takes its time, spreads only where it can, and buildings clear it", [] {
            GameData d = airy(calm(), SMoss); d.colony.start = {400, 400, 400};
            Sim s(d, cfg(1, 0)); s.step(); s.step();
            for (const Vec2i& p : free(s, 0, Moss, 3)) plant(s, 0, Moss, p);
            s.step();
            int t = 0; const auto grown = [&] { int n = 0; for (auto& p : s.plants()) n += p.growth == 255; return n; };
            while (!grown() && t < 100000) { s.step(); t++; }
            CHECK(std::abs(t - d.climate.plants[Moss].growTicks) < d.climate.plants[Moss].growTicks / 4);
            int last = squares(s);
            for (int m = 0; m < 4; m++) { run(s, 300); CHECK(squares(s) > last); last = squares(s); }
            std::printf("  3 squares are %d after 22 minutes, giving %d thousandths of a point a minute\n", last, s.leaves(0).air);
            CHECK(last > 20 && last < 3000);
            for (i32 i = 0; i < Sim::kFog * Sim::kFog; i++) if (s.plantAt(i).kind) { const Vec2i c = Terrain::cellOf(middle(i)); int open = 0; for (int y = -2; y < 2; y++) for (int x = -2; x < 2; x++) open += s.terrain().region(Terrain::cellIndex(c.x + x, c.y + y)) == s.terrain().mainRegion(); CHECK(open >= 10); }
            // A building on top of plants
            i32 on = -1; const u8 solar = type("solar");
            for (i32 i = 0; i < Sim::kFog * Sim::kFog && on < 0; i++) if (s.plantAt(i).kind && s.canPlace(0, solar, middle(i)) == Placing::Ok) on = i;
            CHECK(on >= 0);
            const i32 passable = s.terrain().mainCells();
            Command c; c.tick = s.tick(); c.type = CommandType::Place; c.building = solar; c.target = middle(on); s.queue(c); s.step();
            CHECK(!s.plantAt(on).kind && s.canPlant(0, Moss, middle(on)) == Placing::Occupied && s.terrain().mainCells() < passable);
        }},
        {"growth: plants give air and oxygen, but never more than the limit", [] {
            GameData d = airy(calm(), STrees); d.colony.start = {4000, 4000, 400}; d.climate.reach = 1000 * kMetre; d.climate.plants[Trees].spreadTicks = 20; d.climate.plants[Trees].share = 100; d.climate.plants[Trees].growTicks = 200;
            Sim s(d, cfg(1, 0)); s.step(); s.step();
            for (const Vec2i& p : free(s, 0, Trees, 100)) plant(s, 0, Trees, p);
            const i64 before = s.colony(0).terraform;
            run(s, 1200);
            std::printf("  %d squares of trees\n", squares(s));
            CHECK(squares(s) > 3000 && s.leaves(0).air == d.climate.airMost && s.leaves(0).oxygen == d.climate.oxygenMost * 1000);
            CHECK(s.colony(0).terraform - before <= i64(d.climate.airMost) * 1200 * kTicksPerSecond && s.colony(0).oxygenMake == d.climate.oxygenMost);
            CHECK(s.colony(0).oxygen <= s.colony(0).oxygenCapacity * kSupply);
        }},
        {"dust storms: set young plants back, kill none, and weaken with the air", [] {
            GameData d = airy(sleepy(), SMoss); d.colony.start = {900, 900, 900}; d.sky.firstStorm = 1600; d.sky.warning = 200; d.climate.at[SMoss] = 0; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
            Sim s(d, cfg(1, 0)); s.step(); s.step();
            const auto sum = [&] { i64 n = 0; for (auto& p : s.plants()) n += p.growth; return n; };
            for (const Vec2i& p : free(s, 0, Moss, 30)) plant(s, 0, Moss, p);
            while (!s.storm()) s.step();
            const i64 before = sum();
            while (s.storm()) s.step();
            CHECK(sum() < before && sum() > 0 && squares(s) == 30);
            const i32 thin = s.dustForce(); CHECK(thin == 100);
            GameData e = sleepy(); e.buildings[0].terraform = 1000; e.sky.firstStorm = 3000; e.climate.at[SRain] = e.climate.at[SThunder] = 1000; e.climate.gapMin = e.climate.gapMax = 1000000; e.sky.dayTicks = e.sky.sunTicks = 400000; e.sky.startTicks = 200000;
            Sim w(e, cfg(1, 0));
            while (!w.storm()) w.step();
            CHECK(w.air() == 1000 && w.dustForce() == 100 - e.climate.weakPct);
        }},
        {"rain: announced, never together with dust, waters plants and is measured", [] {
            GameData d = sleepy(); d.buildings[0].terraform = 100; d.match.people = 1000;
            d.sky.firstStorm = 1300; d.sky.gapMin = 900; d.sky.gapMax = 1500; d.climate.calmPct = 0; // dust and rain compete
            d.climate.gapMin = 700; d.climate.gapMax = 1400;
            int thunders = 0, waited = 0;
            for (u64 seed = 1; seed <= 3; seed++) {
                Sim s(d, cfg(seed, 0));
                int soon = 0, began = 0, over = 0, first = 0, dust = 0; u32 announced = 0; i64 water = 0; bool smooth = true; i32 before = 0;
                for (int i = 0; i < 40 * 1200; i++) {
                    const Shower n = s.shower(); const u32 at = s.tick();
                    const bool wet = n.to && at >= n.from && at < n.to, dry = at >= s.weather().from && at < s.weather().to;
                    if (wet && dry) CHECK(!"rain and dust at once");
                    s.step();
                    for (auto& e : s.takeEvents()) {
                        if (e.type == EventType::RainSoon) { soon++; announced = at; }
                        if (e.type == EventType::RainBegan) { began++; first += e.object == 1; thunders += e.detail; CHECK(at - announced == u32(d.climate.warning)); }
                        over += e.type == EventType::RainOver; dust += e.type == EventType::StormBegan;
                    }
                    smooth = smooth && std::abs(s.rain() - before) <= 10; before = s.rain();
                    CHECK(s.waterFallen() >= water && s.rain() >= 0 && s.rain() <= 1000 && s.cloudiness() <= 1000 && (!s.rain() || s.cloudiness() > 0)); water = s.waterFallen();
                }
                std::printf("  map %d: %d showers, %d dust storms, %d mm\n", int(seed), began, dust, int(water / kSupply));
                CHECK(soon >= began && began - over <= 1 && first == 1 && began > 6 && dust > 4 && smooth && water > 0);
                waited += dust;
            }
            CHECK(thunders > 0 && waited > 0);
        }},
        {"rain: dims solar fields, thunderstorms more, and slows work outside a bit", [] {
            GameData d = sleepy(); d.buildings[0].terraform = 100; d.buildings[0].solar = 100; d.buildings[0].powerMake = 0; d.match.people = 1000; d.sky.firstStorm = 1000000; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
            d.climate.gapMin = 200; d.climate.gapMax = 300;
            for (int bolt = 0; bolt < 2; bolt++) {
                d.climate.thunderPct = bolt * 100;
                Sim s(d, cfg(1, 0)); run(s, 30); // all air is there
                CHECK(s.colony(0).powerMake == 100 && s.air() == 1000);
                while (!s.raining() || s.thunder() != bool(bolt)) s.step();
                s.step(); CHECK(s.colony(0).powerMake == (bolt ? d.climate.thunderSolar : d.climate.rainSolar));
                for (auto& b : s.buildings()) CHECK(!b.hurt);
            }
        }},
        {"rain: plants grow faster in it", [] {
            GameData d = airy(sleepy(), SMoss); d.colony.start = {900, 900, 900}; d.sky.firstStorm = 1000000; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
            int t[2];
            for (int wet = 0; wet < 2; wet++) {
                GameData e = d; if (wet) { e.climate.at[SRain] = 0; e.climate.warning = 20; e.climate.rainMin = e.climate.rainMax = 40000; }
                Sim s(e, cfg(1, 0)); for (int i = 0; i < 60; i++) s.step();
                CHECK(s.raining() == bool(wet));
                for (const Vec2i& p : free(s, 0, Moss, 20)) plant(s, 0, Moss, p);
                const auto grown = [&] { for (auto& p : s.plants()) if (p.growth == 255) return true; return false; };
                for (t[wet] = 0; !grown() && t[wet] < 20000; t[wet]++) s.step();
            }
            std::printf("  grown in %d s, in rain in %d s\n", t[0] / 20, t[1] / 20);
            CHECK(t[1] * 3 < t[0] * 2);
        }},
        {"after a win: the match goes on, the result stands, and Mars goes on changing", [] {
            GameData d = full(); d.match.people = 12;
            Sim s(d, cfg(7, 2, 2, true));
            while (s.result().how == Win::None && s.tick() < 60 * 1200) s.step();
            const Result r = s.result(); (void)s.takeEvents();
            CHECK(r.how == Win::People);
            const i32 air = s.air(); const i64 credit = s.colony(0).terraform;
            const auto began = std::chrono::steady_clock::now(); const u32 from = s.tick();
            run(s, 90 * 60);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / double(s.tick() - from);
            std::printf("  won after %u min with %d per mille of air; 90 min later %d, %d squares of moss, %d of bushes, %d of trees, %d mm of rain; step %.3f ms\n", r.tick / 1200, air, s.air(), squares(s, Moss), squares(s, Bushes), squares(s, Trees), int(s.waterFallen() / kSupply), ms);
            CHECK(count(s.takeEvents(), EventType::GameOver) == 0 && s.result().how == r.how && s.result().winner == r.winner && s.result().tick == r.tick);
            CHECK(s.air() > air + 100 && s.colony(0).terraform > credit && squares(s, Trees) > 0 && s.waterFallen() > 0);
        }},
        {"breathable air: nobody needs the tanks any more, and only then", [] {
            GameData d = calm(); d.colony.oxygenUse = full().colony.oxygenUse; d.colony.startOxygen = 30; d.colony.arriveTicks = 1 << 28; // two minutes for four people at the most
            const auto full100 = [](GameData e) { e.buildings[0].terraform = e.match.terraform * 4; return e; }; // 100% in a quarter of a minute
            Sim thin(d, cfg(1, 0)), open(full100(d), cfg(1, 0));
            for (int i = 0; i < 40 * kTicksPerSecond; i++) {
                const i64 had = open.colony(0).oxygen; const bool before = open.breathable();
                thin.step(); open.step();
                CHECK(open.breathable() == (open.air() >= 1000) && (open.breathable() || !before)); // and it stays so
                if (before) CHECK(open.colony(0).oxygenUse == 0 && open.colony(0).oxygen >= had);
                else if (open.air() < 1000) CHECK(open.colony(0).oxygenUse > 0 && open.colony(0).oxygen < had);
            }
            CHECK(open.breathable() && !thin.breathable());
            // Empty tanks: people die of it in thin air alone
            GameData e = d; e.colony.startOxygen = 0;
            Sim a(e, cfg(1, 0)), b(full100(e), cfg(1, 0));
            run(a, 300); run(b, 300);
            const auto lost = [](Sim& s) { return count(s.takeEvents(), EventType::Lost); };
            CHECK(lost(a) > 0 && lost(b) == 0 && b.colony(0).people == e.colony.startPeople && b.colony(0).lack[NOxygen] == 0);
            // Food is still needed
            GameData f = full100(e); f.colony.foodUse = 60; f.colony.startFood = 0;
            Sim hungry(f, cfg(1, 0)); run(hungry, 300);
            CHECK(hungry.breathable() && lost(hungry) > 0);
        }},
        {"breathable air: new people come although the tanks are empty", [] {
            GameData d = calm(); d.colony.oxygenUse = full().colony.oxygenUse; d.colony.startOxygen = 0; d.buildings[0].housing = 12;
            GameData e = d; e.buildings[0].terraform = e.match.terraform * 4;
            Sim thin(d, cfg(1, 0)), open(e, cfg(1, 0));
            run(thin, 25); run(open, 25); // before anybody dies in the thin air
            CHECK(thin.colony(0).arriving == 0 && open.breathable() && open.colony(0).arriving > 0);
            run(open, 300); CHECK(open.colony(0).people > e.colony.startPeople && open.colony(0).wholeOxygen() == 0);
            // A game saved then goes on in step
            Sim again = Sim::load(e, open.save()); run(open, 60); run(again, 60);
            CHECK(again.hash() == open.hash() && again.breathable());
        }},
        {"breathable air: computer colonies go on growing", [] {
            GameData d = full(); d.match.people = 1000; d.match.sites = 0; d.sky.meteorGapMax = 0; d.buildings[0].terraform = d.match.terraform / 5;
            Sim s(d, cfg(3, 1, 2, true)); run(s, 6 * 60);
            CHECK(s.breathable());
            const i32 people = s.colony(0).people + s.colony(1).people; (void)s.takeEvents(); run(s, 14 * 60);
            const auto e = s.takeEvents(); int hungry = 0; for (const Event& v : e) { CHECK(!(v.type == EventType::Lacking && v.detail == NOxygen)); hungry += v.type == EventType::Lost && v.detail == NFood; }
            std::printf("  %d people when the air was ready, %d fourteen minutes later; %d died of hunger\n", people, s.colony(0).people + s.colony(1).people, hungry);
            CHECK(s.colony(0).people + s.colony(1).people > people && hungry == 0);
        }},
        {"breathable air: computer colonies shut their plants and go on to the City age", [] {
            GameData d = full(); d.match.people = 1000; d.match.sites = 0; d.sky.meteorGapMax = 0; d.buildings[0].terraform = 1;
            Sim s(d, cfg(4, 2, 2, true));
            const size_t plant = [&] { for (size_t i = 1; i < d.buildings.size(); i++) if (d.buildings[i].terraform) return i; return size_t(0); }();
            const auto plants = [&] { int n = 0; for (const Building& b : s.buildings()) n += b.type == plant; return n; };
            for (int i = 0; i < 60 && !s.breathable(); i++) run(s, 60);
            CHECK(s.breathable());
            run(s, 5);
            const int had = plants(), people = s.colony(0).people + s.colony(1).people + s.colony(2).people;
            for (const Building& b : s.buildings()) if (b.type == plant && b.done) CHECK(b.running == Running::Resting || b.running == Running::Cut);
            const u32 at = s.tick(); (void)s.takeEvents();
            run(s, 25 * 60);
            int aged = 0, studies = 0, hungry = 0;
            for (const Event& e : s.takeEvents()) { aged += e.type == EventType::AgeReached && e.detail == 4; studies += e.type == EventType::TechDone && d.techs[e.object].age == 4; hungry += e.type == EventType::Lost && e.detail == NFood; }
            std::printf("  air ready after %u min; 25 min later %d of 3 are cities, %d city studies, %d people before and %d now, %d plants standing, %d died of hunger\n", at / 1200, aged, studies, people, s.colony(0).people + s.colony(1).people + s.colony(2).people, had, hungry);
            CHECK(plants() <= had && aged >= 2 && studies >= 3 && hungry == 0 && s.colony(0).people + s.colony(1).people + s.colony(2).people > people);
        }},
        {"terraforming: won by one's own share, never by the air of others", [] {
            GameData d = calm(); d.match.people = 1000;
            Sim s(d, cfg(1, 1));
            GameData e = d; e.buildings[0].terraform = 60; e.match.sites = 0;
            Sim both(e, cfg(1, 1)); // the same speed: the first in the list wins, with exactly its own share
            for (int i = 0; i < 450; i++) both.step(); // together they have made more than one full share, but nobody alone
            CHECK(both.colony(0).terraform + both.colony(1).terraform > e.match.terraform * kSupply && both.air() > 700 && both.result().how == Win::None);
            while (both.result().how == Win::None && both.tick() < 4000) both.step();
            CHECK(both.result().how == Win::Terraform && both.colony(0).terraform >= e.match.terraform * kSupply && both.tick() > 590);
            run(s, 60); CHECK(s.colony(0).terraform == 0 && s.result().how == Win::None);
        }},
        {"grass: comes with the air, thickens, and leaves some ground bare", [] {
            const GrassParams p = full().climate.grass;
            for (u64 seed : {1, 4, 9}) {
                const Sim s(full(), cfg(seed, 2)); Grass g, again; g.found(s.terrain(), seed, p); again.found(s.terrain(), seed, p);
                const auto share = [&](const std::vector<u8>& v, u8 least) { int n = 0; for (u8 a : v) n += a >= least; return n * 100 / int(v.size()); };
                CHECK(share(g.grown(0, {}), 1) == 0 && share(g.grown(p.from - 1, {}), 1) == 0);
                std::vector<u8> last(size_t(Sim::kFog) * Sim::kFog, 0);
                for (i32 air = p.from; air <= 1000; air += 5) {
                    const auto v = g.grown(air, {});
                    for (size_t i = 0; i < v.size(); i++) CHECK(v[i] >= last[i]); // never less in thicker air
                    CHECK(v == again.grown(air, {}));
                    last = v;
                }
                const auto half = g.grown((p.from + p.full) / 2, {});
                std::printf("  map %d: grass on %d%% of the ground half way, on %d%% in the end\n", int(seed), share(half, 1), share(last, 1));
                CHECK(share(half, 1) > 20 && share(half, 1) < p.share && std::abs(share(last, 255) - p.share) <= 1 && share(g.grown(p.full, {}), 255) == share(last, 255));
            }
        }},
        {"grass: water brings it sooner, and only near the water", [] {
            const GrassParams p = full().climate.grass; const Sim s(full(), cfg(4, 2)); Grass g; g.found(s.terrain(), 4, p);
            std::vector<u8> wet(size_t(Sim::kFog) * Sim::kFog, 0); const i32 x0 = 0, y0 = 60; // at the edge of the map
            for (i32 y = 0; y < 5; y++) wet[size_t((y0 + y) * Sim::kFog + x0)] = 1;
            int more = 0;
            for (i32 air = p.from; air <= p.full; air += 25) {
                const auto dry = g.grown(air, {}), damp = g.grown(air, wet);
                for (i32 i = 0; i < i32(dry.size()); i++) { const i32 x = i % Sim::kFog, y = i / Sim::kFog; CHECK(damp[size_t(i)] >= dry[size_t(i)]); if (x > x0 + 2 || y < y0 - 2 || y > y0 + 6) CHECK(damp[size_t(i)] == dry[size_t(i)]); more += damp[size_t(i)] > dry[size_t(i)]; }
            }
            CHECK(more > 0);
        }},
        {"rivals plant, and the same match twice is the same", [] {
            u64 h[2]; int n = 0, own[3] = {};
            for (u64& v : h) { Sim s(full(), cfg(4, 2, 2, true)); run(s, 45 * 60); v = s.hash(); n = squares(s); for (u8 p = 0; p < 3; p++) own[p] = s.leaves(p).squares; }
            std::printf("  %d squares after 45 minutes: %d, %d, %d\n", n, own[0], own[1], own[2]);
            CHECK(h[0] == h[1] && n > 60 && own[0] && own[1] && own[2]);
        }},
        {"saved with plants, in rain and in dust: loading goes on exactly the same", [] {
            GameData d = full(); d.match.terraform = 6; d.match.people = 1000; // everything early
            Sim s(d, cfg(4, 2, 2, true));
            int wet = 0, dust = 0, dry = 0;
            for (int i = 0; i < 70 * 1200 && (wet < 2 || dust < 2 || dry < 2); i++) {
                s.step();
                if (squares(s) < 40 || s.tick() % 97) continue;
                int& which = s.raining() ? wet : s.storm() ? dust : dry;
                if (which >= 2) continue;
                which++;
                const Bytes b = s.save(); Sim copy = Sim::load(d, b);
                CHECK(copy.save() == b && copy.hash() == s.hash() && copy.plants() == s.plants() && copy.waterFallen() == s.waterFallen());
                bool same = true;
                for (int k = 0; k < 900; k++) { s.step(); copy.step(); if (k % 30 == 0) same = same && s.hash() == copy.hash(); }
                CHECK(same && s.save() == copy.save());
            }
            std::printf("  %d in rain, %d in dust, %d in between; %zu bytes with %d squares\n", wet, dust, dry, s.save().size(), squares(s));
            CHECK(wet == 2 && dust == 2 && dry == 2);
        }},
        {"hostile saves: a wild climate is refused, or can at least be played", [] {
            GameData d = airy(calm(), STrees); d.colony.start = {900, 900, 900};
            Sim s(d, cfg(1, 1)); s.step(); s.step();
            for (const Vec2i& p : free(s, 0, Trees, 12)) plant(s, 0, Trees, p);
            run(s, 30);
            const Bytes b = s.save();
            const auto refused = [&](const Bytes& x) { try { (void)Sim::load(d, x); return false; } catch (const std::runtime_error&) { return true; } };
            // The climate stands after version, seed, tick, order, two flags, next building, the team flag, the region, weather and meteor
            const size_t at = 4 + 8 + 4 + 4 + 1 + 1 + 4 + 1 + 1 + 16 + 4 + 8 + 8, leaves = at + 8 + 8 + 8 + 1 + 4 + 4 + 1, runs = leaves + 4 * 12 + 1;
            CHECK(!refused(b) && b[runs - 1] == 1);
            const auto put = [&](size_t where, std::initializer_list<int> v) { Bytes x = b; for (int n : v) x[where++] = u8(n); return x; };
            CHECK(refused(put(at, {255, 255, 255, 255, 255, 255, 255, 127})));      // more air than there can be
            CHECK(refused(put(at, {0, 0, 0, 0, 0, 0, 0, 128})));                    // less than none
            CHECK(refused(put(at + 8, {255, 255, 255, 255, 255, 255, 255, 127})));  // water that would overflow
            CHECK(refused(put(at + 24, {255})));                                    // a stage that does not exist
            CHECK(refused(put(at + 25, {255, 255, 255, 255, 1, 0, 0, 0})));         // a shower that ends before it begins
            CHECK(refused(put(leaves, {255, 255, 255, 127})) && refused(put(leaves + 4, {255, 255, 255, 255})));
            CHECK(refused(put(runs - 1, {0})));                                     // no squares at all
            CHECK(refused(put(runs, {0, 0})) && refused(put(runs, {255, 255})));    // runs of nothing, and past the end
            CHECK(refused(put(runs + 2, {9, 5, 0})) && refused(put(runs + 2, {1, 5, 3})) && refused(put(runs + 2, {1, 0, 0})) && refused(put(runs + 2, {0, 5, 0}))); // kind, owner, growth
            Rng r{11}; int no = 0;
            for (int i = 0; i < 300; i++) {
                Bytes x = b;
                for (int k = 0; k < 2; k++) x[at + size_t(r.next() % 200)] = u8(r.next());
                try { Sim t = Sim::load(d, x); for (int k = 0; k < 140; k++) t.step(); } catch (const std::runtime_error&) { no++; }
            }
            std::printf("  %d of 300 changed saves refused\n", no);
            CHECK(no > 100);
        }},
        {"field: a rectangle is planted from its first corner on, whichever way it is dragged", [] {
            GameData d = airy(calm(), SMoss); d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000;
            Sim s(d, cfg(1, 0)); run(s, 1);
            const Vec2i h = home(s, 0), a{h.x - 40 * kMetre, h.y - 40 * kMetre}, b{h.x + 40 * kMetre, h.y + 40 * kMetre};
            const Field f = Field::plan(s, 0, Moss, a, b, 0), back = Field::plan(s, 0, Moss, b, a, 0);
            CHECK(f.squares >= 100 && f.squares <= 144 && f.open.size() > 20 && i32(f.open.size()) < f.squares && f.pays == f.open.size()); // not under the lander
            CHECK(back.squares == f.squares && back.open.size() == f.open.size() && back.open.front() != f.open.front());
            for (i32 q : f.open) CHECK(s.canPlant(0, Moss, middle(q)) == Placing::Ok);
            // The same drag across a turned view: a box as seen on the screen, never a thin strip, and a click is one square
            for (float yaw = -7; yaw < 7; yaw += 0.37f) {
                const auto on = [&](i32 right, i32 down) { return Vec2i{h.x + i32((float(right) * std::cos(yaw) - float(down) * std::sin(yaw)) * kMetre), h.y + i32((float(right) * std::sin(yaw) + float(down) * std::cos(yaw)) * kMetre)}; };
                const i32 n = Field::plan(s, 0, Moss, on(-32, -16), on(32, 16), yaw).squares; // 64 by 32 m, and half a square around it: 45
                CHECK(n >= 36 && n <= 54);
                CHECK(Field::plan(s, 0, Moss, on(-32, 0), on(32, 0), yaw).squares >= 8);
                CHECK(Field::plan(s, 0, Moss, a, a, yaw).squares == 1);
            }
            i64 last = 0; const i32 sa = Sim::squareOf(a);
            for (i32 q : f.open) { const i64 x = q % Sim::kFog - sa % Sim::kFog, y = q / Sim::kFog - sa / Sim::kFog; CHECK(x * x + y * y >= last); last = x * x + y * y; }
            for (i32 q : f.open) plant(s, 0, Moss, middle(q));
            s.step();
            CHECK(squares(s) == int(f.open.size()) && !count(s.takeEvents(), EventType::Refused));
            CHECK(Field::plan(s, 0, Moss, a, b, 0).open.empty() && !Field::plan(s, 0, Moss, a, b, 0).pays);
        }},
        {"field: what is lacking, what is waiting, and corners outside the map", [] {
            GameData d = airy(calm(), SMoss); d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000;
            const i32 ice = d.climate.plants[Moss].cost[Ice];
            Sim s(d, cfg(1, 0)); run(s, 1);
            const Vec2i h = home(s, 0), a{h.x - 40 * kMetre, h.y - 40 * kMetre}, b{h.x + 40 * kMetre, h.y + 40 * kMetre};
            const Field all = Field::plan(s, 0, Moss, a, b, 0);
            Amounts owed{}; owed[Ice] = s.colony(0).whole(Ice) - 3 * ice - 1; // enough for three
            const Field few = Field::plan(s, 0, Moss, a, b, 0, {all.open[0]}, owed);
            CHECK(few.pays == 3 && few.why == Placing::Ice && few.open.size() == all.open.size() - 1 && few.open[0] == all.open[1]);
            owed[Ice] = INT32_MAX; CHECK(!Field::plan(s, 0, Moss, a, b, 0, {}, owed).pays);
            const Field map = Field::plan(s, 0, Moss, {-500 * kMetre, INT32_MIN}, {INT32_MAX, INT32_MAX}, 0); // the whole of it
            CHECK(map.squares == Sim::kFog * Sim::kFog && map.open.size() >= all.open.size());
            CHECK(Field::plan(s, 0, Trees, a, b, 0).why == Placing::ThinAir && !Field::plan(s, 0, NoPlant, a, b, 0).pays && !Field::plan(s, 0, 200, a, b, 0).pays);
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 20; i++) (void)Field::plan(s, 0, Moss, {0, 0}, {kWorldSize - 1, kWorldSize - 1}, 0.55f);
            std::printf("  the whole map: %.2f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20);
        }},
        {"city: domes make way for homes once, one after the other, when the air can be breathed", [] {
            City c; const auto at = [&](u32 id, double seconds) { return c.stand(id, 1000 + seconds * kTicksPerSecond); };
            CHECK(!c.look(0, 1) && !c.look(999, 999) && !c.open() && at(7, 500).dome == 1 && at(7, 500).homes == 0);
            CHECK(c.look(1000, 1000) && c.open() && !c.look(1000, 1001));
            int begun = 0; bool apart = false; double first = -1;
            for (u32 id = 1; id <= 40; id++) {
                CHECK(at(id, 0).homes == 0 && at(id, 0).dome > 0);
                City::Stand last = at(id, 0); double start = -1;
                for (double t = 0; t <= City::kSpread + City::kDown + City::kUp; t += 0.05) {
                    const City::Stand s = at(id, t);
                    CHECK((s.dome == 0 || s.homes == 0) && s.dome <= last.dome && s.homes >= last.homes); // comes down, then goes up, and never both
                    if (start < 0 && s.dome < 1) start = t;
                    last = s;
                }
                CHECK(last.homes == 1 && last.dome == 0);
                begun += start < 10; if (first < 0) first = start; else apart |= std::abs(start - first) > 5;
            }
            CHECK(apart && begun < 25);
            CHECK(c.buried(1000) == 0 && c.buried(1000 + 5 * kTicksPerSecond) > 0.3f && c.buried(1000 + City::kUp * kTicksPerSecond) == 1 && City{}.buried(9999) == 0);
            City old; CHECK(!old.look(1000, 50) && old.open() && old.stand(3, 50).homes == 1); // a saved game from then: all of it stands
            old.forget(); CHECK(!old.open() && old.stand(3, 50).dome == 1);
            int n[City::kStyles]{};
            for (i32 y = 0; y < 60; y++) for (i32 x = 0; x < 60; x++) { const int s = City::style({x * 4 * kMetre, y * 4 * kMetre}); CHECK(s >= 0 && s < City::kStyles); n[s]++; }
            for (int k : n) CHECK(k > 1000 && k < 1400);
        }},
    }, argc, argv);
}
