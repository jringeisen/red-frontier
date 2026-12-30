// What a city needs before more people come: schools, clinics and a second kind of food. Nobody leaves for want of them.
#include "check.h"
#include "client/savefile.h"
#include "client/story.h"
#include "sim/sim.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
static std::string without(std::string t, const std::string& from, const std::string& to) { const size_t a = t.find(from), b = t.find(to, a); CHECK(a != std::string::npos && b != std::string::npos); return t.erase(a, b - a); }
static GameData parse(const std::string& b, const std::string& c) { return GameData::parse(text("units.ini"), text("world.ini"), b, c, text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini")); }
// Homes, power and supplies for everybody, food from the lander, people within a second, and the needs of a city from the first age on
static GameData easy() {
    GameData d = full();
    d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 4000000; d.sky.sunTicks = 3900000; d.sky.startTicks = 1000000;
    d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
    ColonyParams& c = d.colony;
    c.pipeRange = 500 * kMetre; c.start = {4000, 4000, 4000}; c.startPeople = 30; c.startFood = 30000; c.oxygenUse = c.waterUse = 0; c.arriveTicks = 10; c.cityAge = 0;
    BuildingType& l = d.buildings[0]; l.store = 9000; l.housing = 400; l.powerMake = 900; l.foodStore = 50000; l.sight = 2000 * kMetre;
    d.match.people = 100000; for (auto& r : d.match.levels) r.thinkTicks = 1 << 30;
    for (const char* id : {"school", "clinic", "orchard", "airport", "greenhouse"}) { BuildingType& t = d.buildings[type(id)]; t.age = 0; t.buildTicks = 20; }
    return d;
}
static SimConfig cfg(u64 seed) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.level = 1; return c; }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static u32 build(Sim& s, const char* id) {
    const u8 kind = type(id); const Vec2i h = s.buildings()[0].pos;
    Command c; c.tick = s.tick(); c.type = CommandType::Place; c.building = kind; c.target = {-1, -1};
    for (i32 r = 3; r < 90 && c.target.x < 0; r++) for (i32 y = -r; y <= r && c.target.x < 0; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q{h.x + x * 4 * kMetre, h.y + y * 4 * kMetre};
        if (q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.canPlace(0, kind, q, true) == Placing::Ok && s.canPlace(0, kind, q, false) == Placing::Ok) { c.target = s.snap(kind, q); break; }
    }
    CHECK(c.target.x >= 0);
    for (const Unit& u : s.units()) c.units.push_back(u.id);
    s.queue(c); s.step();
    const u32 made = s.buildings().back().id;
    CHECK(s.buildings().back().type == kind);
    for (int i = 0; i < 600 && !s.findBuilding(made)->done; i++) run(s, 1);
    CHECK(s.findBuilding(made)->done);
    return made;
}
static bool says(const Sim& s, const char* part) { return waitsFor(s, 0).find(part) != std::string::npos; }

int main(int argc, char** argv) {
    return runTests({
        {"data: the needs of a city can be left out, and mistakes are named", [] {
            const std::string b = text("buildings.ini"), c = text("colony.ini");
            CHECK(parse(b, c).colony.cityAge == 4 && parse(b, c).colony.schoolFrom == 40);
            const GameData none = parse(b, without(c, "[city]", "[ship]"));
            CHECK(none.colony.cityAge == 255);
            const auto fails = [&](std::string t, const char* a, const char* n) { const size_t at = t.find(a); CHECK(at != std::string::npos); t.replace(at, std::string(a).size(), n); try { (void)parse(b, t); return false; } catch (const std::runtime_error& e) { return std::string(e.what()).find("colony.ini") != std::string::npos; } };
            CHECK(fails(c, "food_share_pct = 25", "food_share_pct = 0")); CHECK(fails(c, "clinic_people = 60", "clinic_people = many"));
            CHECK(full().buildings[type("school")].teach == 100 && full().buildings[type("clinic")].care == 100);
            CHECK(full().buildings[type("orchard")].orchard() && !full().buildings[type("greenhouse")].orchard());
            CHECK(full().digest(true) != none.digest(true)); // players with other rules cannot meet
        }},
        {"growing: people wait for a school, a clinic, other food, and the second of both", [] {
            Sim s(easy(), cfg(4));
            const Colony& c = s.colony(0);
            run(s, 60); CHECK(c.people == 40 && c.waits == CSchool && says(s, "for a school"));
            const u32 school = build(s, "school"); run(s, 60); CHECK(c.people == 60 && c.waits == CClinic && says(s, "for a clinic"));
            build(s, "clinic"); run(s, 60); CHECK(c.people == 80 && c.waits == CFood && says(s, "second kind of food"));
            build(s, "orchard"); run(s, 60); CHECK(c.people == 80 && c.waits == CFood); // fruit alone is still only one kind
            build(s, "greenhouse"); build(s, "greenhouse"); run(s, 60);
            CHECK(c.foodOther == 14 && c.people == 80);           // enough for 56 people
            build(s, "orchard"); run(s, 60); CHECK(c.foodOther == 24 && c.people == 96 && says(s, "more of another food")); // now the farms are the smaller part
            build(s, "greenhouse"); run(s, 60); CHECK(c.people == 100 && c.waits == CSchool && says(s, "one more school"));
            build(s, "school"); run(s, 60); CHECK(c.people == 100 && c.waits == CClinic && says(s, "one more clinic"));
            build(s, "clinic"); run(s, 60); CHECK(c.people == 112 && c.waits == CFood && s.findBuilding(school)->running == Running::Working);
        }},
        {"nobody leaves a city that lacks everything", [] {
            GameData d = easy(); d.colony.startPeople = 108;
            Sim s(d, cfg(5)); run(s, 600);
            CHECK(s.colony(0).people == 108 && s.colony(0).waits == CSchool);
            for (const Event& e : s.takeEvents()) CHECK(e.type != EventType::Lost);
        }},
        {"earlier chapters need none of it", [] {
            GameData d = easy(); d.colony.cityAge = 4;
            Sim s(d, cfg(5)); run(s, 90);
            CHECK(s.colony(0).people > 150 && s.colony(0).waits == CNone && waitsFor(s, 0).empty());
        }},
        {"an orchard needs ice, feeds people, and rests when the stores are full", [] {
            GameData d = easy(); d.colony.startFood = 100; d.colony.startPeople = 10; d.colony.schoolFrom = 10; d.buildings[0].foodStore = 200;
            Sim s(d, cfg(6)); const u32 id = build(s, "orchard");
            const auto now = [&] { return s.findBuilding(id)->running; };
            const i32 ice = s.colony(0).whole(Ice), food = s.colony(0).wholeFood();
            run(s, 60); CHECK(now() == Running::Working && s.colony(0).wholeFood() - food >= 3 && s.colony(0).wholeFood() - food <= 5 && ice - s.colony(0).whole(Ice) == 10);
            int full = 0; for (int i = 0; i < 90 * 60; i++) { run(s, 1); full += now() == Running::Full; } CHECK(full > 60 && s.colony(0).wholeFood() > 200);
        }},
        {"planes bring nobody either while something is missing", [] {
            GameData d = easy(); d.colony.startPeople = 40;
            Sim s(d, cfg(7)); build(s, "airport"); (void)s.takeEvents();
            run(s, 300); CHECK(s.colony(0).people == 40 && s.waiting(0) == 0);
            build(s, "school"); run(s, 300); CHECK(s.colony(0).people == 60);
        }},
        {"saved while people wait, it goes on the same", [] {
            Sim s(easy(), cfg(8)); run(s, 40); build(s, "school"); run(s, 7);
            Sim t = Sim::load(easy(), s.save()); CHECK(t.hash() == s.hash());
            for (int i = 0; i < 4000; i++) { s.step(); t.step(); } CHECK(t.hash() == s.hash() && t.colony(0).waits == CClinic);
        }},
        {"a game saved before schools opens under these rules", [] {
            GameData old = full(); old.ages.resize(5); old.buildings.resize(17); old.techs.resize(15); CHECK(old.buildings.back().id == "airport" && full().opens(old.digest(false)));
            old.buildings.resize(18); CHECK(!full().opens(old.digest(false)));
        }},
        {"a computer builds what its city needs", [] {
            Sim s(full(), {7, 0, true, false, true, 0, 2, true});
            for (int m = 0; m < 85 && s.colony(0).people < 130; m++) { run(s, 60); (void)s.takeEvents(); }
            CHECK(s.colony(0).people >= 130 && s.colony(0).taught >= 200 && s.colony(0).cared >= 200 && s.colony(0).foodOther > 0);
        }},
    }, argc, argv);
}
