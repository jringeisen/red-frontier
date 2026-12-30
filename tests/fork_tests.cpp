// The forks: two ways for each age. One closes the other, each does what it says, and old saves still open.
#include "check.h"
#include "client/story.h"
#include "sim/sim.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static size_t tech(const std::string& id) { for (size_t i = 0; i < full().techs.size(); i++) if (full().techs[i].id == id) return i; throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
static GameData parse(const std::string& t) { return GameData::parse(text("units.ini"), text("world.ini"), text("buildings.ini"), text("colony.ini"), text("ages.ini"), t, text("match.ini"), text("climate.ini"), text("windows.ini")); }
static std::string swapped(std::string s, const std::string& a, const std::string& b) { const size_t p = s.find(a); if (p == std::string::npos) throw std::runtime_error(a); return s.replace(p, a.size(), b); }
// Calm weather, plenty of everything, quick studies of any age, buildings that stand at once
static GameData easy() {
    GameData d = full();
    d.sky.firstStorm = 1 << 29; d.sky.meteorGapMax = 0; d.window.days = 0;
    d.colony.start = {4000, 4000, 4000}; d.colony.startFood = 2000; d.colony.startOxygen = 2000; d.colony.arriveTicks = 1 << 24;
    BuildingType& l = d.buildings[0]; l.store = 60000; l.foodStore = l.oxygenStore = 5000; l.powerMake = 9000;
    for (auto& b : d.buildings) b.age = 0, b.crew = 0;
    for (auto& t : d.techs) { t.age = 0; t.ticks = 10; t.cost = {}; }
    return d;
}
static SimConfig cfg() { SimConfig c; c.seed = 4; c.colony = c.sandbox = true; return c; }
static void run(Sim& s, i32 seconds) { for (i32 i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static void send(Sim& s, CommandType t, u32 object = 0, u8 building = 0, Vec2i at = {}, std::vector<UnitId> who = {}) {
    Command c; c.tick = s.tick(); c.type = t; c.object = object; c.building = building; c.target = at; c.units = std::move(who); s.queue(c); s.step();
}
static Vec2i room(const Sim& s, const char* id, Vec2i by, i32 from = 3) {
    for (i32 r = from; r < 30; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x++) if (std::max(std::abs(x), std::abs(y)) == r) { const Vec2i p{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre}; if (s.canPlace(0, type(id), p) == Placing::Ok) return p; }
    throw std::runtime_error("no room");
}
static const Building& build(Sim& s, const char* id, Vec2i at = {}) { send(s, CommandType::Place, 0, type(id), at.x ? at : room(s, id, s.buildings()[0].pos)); if (s.typeOf(s.buildings().back()).id != id) throw std::runtime_error(std::string("not built: ") + id); return s.buildings().back(); }
static bool study(Sim& s, const char* id) {
    if (std::none_of(s.buildings().begin(), s.buildings().end(), [&](const Building& b) { return s.typeOf(b).lab; })) build(s, "lab");
    send(s, CommandType::Research, u32(tech(id))); run(s, 2); return s.colony(0).has(tech(id));
}
static Vec2i farGround(const Sim& s) { // level, reachable, and out of reach of every pipe
    const Vec2i c = s.buildings()[0].pos;
    for (i32 r = 200; r < 420; r += 12) for (const Vec2i d : {Vec2i{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}}) {
        const Vec2i p{c.x + d.x * r * kMetre, c.y + d.y * r * kMetre};
        if (p.x > 30 * kMetre && p.y > 30 * kMetre && p.x < kWorldSize - 30 * kMetre && p.y < kWorldSize - 30 * kMetre && s.canPlace(0, type("storage"), p) == Placing::Ok) return p;
    }
    throw std::runtime_error("no far ground");
}

int main(int argc, char** argv) {
    using B = Sim::Blocked;
    return runTests({
        {"data: four pairs, one for each age, and mistakes are found", [] {
            const GameData& d = full();
            const std::vector<std::vector<std::string>> pairs{{"camps", "flyers"}, {"pits", "charter"}, {"wild", "overdrive"}, {"tall", "garden"}};
            for (size_t a = 0; a < 4; a++) {
                const size_t one = tech(pairs[a][0]), two = tech(pairs[a][1]);
                CHECK(d.techs[one].closes == i32(two) && d.techs[two].closes == i32(one) && d.techs[one].age == i32(a) + 1 && d.techs[two].age == i32(a) + 1);
            }
            CHECK(std::count_if(d.techs.begin(), d.techs.end(), [](const TechType& t) { return t.closes >= 0; }) == 8);
            for (const char* id : {"machines", "tippers", "highways"}) CHECK(d.techs[tech(id)].withdrawn);
            const std::string t = text("tech.ini");
            for (const char* bad : {"closes = nothing", "closes = flyers", "closes = pits"}) { bool threw = false; try { parse(swapped(t, "closes = camps", bad)); } catch (const std::runtime_error&) { threw = true; } CHECK(threw); }
            CHECK(parse(swapped(t, "effect = pits\npercent = 50", "effect = pits\npercent = 51")).digest(true) != d.digest(true));
            // Whatever is chosen, there is enough to study for every age
            for (size_t a = 1; a < d.ages.size(); a++) { int n = 0; for (const TechType& x : d.techs) n += !x.withdrawn && x.effect != POxygen && x.age < i32(a) && (x.closes < 0 || x.closes > i32(&x - d.techs.data())); CHECK(n >= d.ages[a].techs); }
        }},
        {"one side closes the other, and what was withdrawn stays away", [] {
            Sim s(easy(), cfg());
            build(s, "lab"); run(s, 1);
            CHECK(s.canResearch(0, tech("camps")) == B::No && s.canResearch(0, tech("flyers")) == B::No && s.canResearch(0, tech("tippers")) == B::Withdrawn);
            CHECK(study(s, "flyers"));
            CHECK(s.canResearch(0, tech("camps")) == B::Closed && s.canResearch(0, tech("flyers")) == B::Known && s.never(0, tech("camps")));
            CHECK(!study(s, "camps") && !study(s, "tippers") && s.colony(0).techCount() == 1);
            CHECK(study(s, "pits") && study(s, "overdrive") && study(s, "garden"));
            CHECK(!study(s, "charter") && !study(s, "wild") && !study(s, "tall") && s.colony(0).techCount() == 4);
        }},
        {"field camps: a store far away works without a pipe, and nothing leads on from it", [] {
            GameData d = easy();
            Sim s(d, cfg());
            study(s, "seals");
            Vec2i far{};
            { Sim t(d, cfg()); study(t, "camps"); far = farGround(t); }
            CHECK(s.canPlace(0, type("storage"), far) == Placing::TooFar && s.canPlace(0, type("storage"), far, true) == Placing::TooFar);
            CHECK(study(s, "camps") && s.canPlace(0, type("storage"), far) == Placing::Ok && s.canPlace(0, type("storage"), far, true) == Placing::Ok);
            CHECK(s.canPlace(0, type("solar"), far) == Placing::TooFar);
            const i32 before = s.colony(0).capacity;
            const u32 id = build(s, "storage", far).id; run(s, 1);
            const Building* b = s.findBuilding(id);
            CHECK(b->linked && b->camp() && !b->pipeTo && b->running == Running::Working && s.colony(0).capacity == before + d.buildings[type("storage")].store);
            CHECK(s.canPlace(0, type("solar"), {far.x + 24 * kMetre, far.y}) != Placing::Ok && s.canPlace(0, type("solar"), {far.x + 24 * kMetre, far.y}, true) == Placing::TooFar);
            const u32 near = build(s, "storage").id; CHECK(s.findBuilding(near)->pipeTo && !s.findBuilding(near)->camp()); // at home it has a pipe like any other
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash() && t.findBuilding(id)->camp()); run(s, 20); run(t, 20); CHECK(t.hash() == s.hash());
        }},
        {"field camps: loads go to the camp", [] {
            GameData d = easy(); Sim s(d, cfg()); study(s, "camps");
            const Deposit* far = nullptr;
            const Vec2i home = s.buildings()[0].pos;
            Vec2i at{};
            for (const Deposit& q : s.deposits()) if (!far && q.kind == Metals && dist(q.pos, home) > 250 * kMetre) for (i32 k = 12; k < 40 && !far; k += 4) for (const Vec2i e : {Vec2i{k, 0}, {-k, 0}, {0, k}, {0, -k}}) if (const Vec2i p{q.pos.x + e.x * kMetre, q.pos.y + e.y * kMetre}; !far && s.canPlace(0, type("storage"), p) == Placing::Ok) { far = &q; at = p; }
            CHECK(far); build(s, "storage", at);
            const u32 dep = far->id, id = s.units()[0].id; send(s, CommandType::Gather, dep, 0, {}, {id});
            i32 trips = 0, had = 0;
            for (i32 i = 0; i < 400 * kTicksPerSecond; i++) { s.step(); const Work& w = s.find(id)->work; if (had && !w.cargo) { trips++; CHECK(dist(s.find(id)->pos, at) < 40 * kMetre); } had = w.cargo; }
            CHECK(trips >= 3);
        }},
        {"flying crews: drones build when they have learned it", [] {
            GameData d = easy(); d.buildings[type("solar")].buildTicks = 600;
            SimConfig c = cfg(); c.sandbox = false;
            Sim s(d, c);
            std::vector<UnitId> all; for (const Unit& u : s.units()) all.push_back(u.id);
            const auto raise = [&](const char* id) { send(s, CommandType::Place, 0, type(id), room(s, id, s.buildings()[0].pos), all); const u32 b = s.buildings().back().id; for (int i = 0; i < 300 && !s.findBuilding(b)->done; i++) run(s, 1); CHECK(s.findBuilding(b)->done); return b; };
            raise("lab"); const u32 pad = raise("dronepad");
            send(s, CommandType::Train, pad); for (int i = 0; i < 200 && !s.fleet(0, true); i++) run(s, 1); run(s, 60);
            UnitId fly = 0; for (const Unit& u : s.units()) if (s.flies(u)) fly = u.id;
            CHECK(fly);
            const auto alone = [&] { send(s, CommandType::Place, 0, type("solar"), room(s, "solar", s.buildings()[0].pos), {fly}); const u32 b = s.buildings().back().id; run(s, 60); return b; };
            const u32 first = alone();
            CHECK(!s.findBuilding(first)->done && !s.findBuilding(first)->progress && s.find(fly)->work.job != Job::Build); // not without the study
            send(s, CommandType::Research, u32(tech("flyers"))); run(s, 2); CHECK(s.colony(0).has(tech("flyers")));
            send(s, CommandType::Build, first, 0, {}, {fly}); CHECK(s.find(fly)->work.job == Job::Build);
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash()); // a drone at a building site can be saved
            run(s, 60); run(t, 60);
            CHECK(s.findBuilding(first)->done && t.hash() == s.hash());
            const u32 second = alone(); CHECK(s.findBuilding(second)->done);
        }},
        {"open pits: regolith and metals from the ground, slower than ice", [] {
            GameData d = easy(); Sim s(d, cfg());
            const auto near = [&](Resource r) { const Deposit* best = nullptr; for (const Deposit& q : s.deposits()) if (q.kind == r && !q.extractor && (!best || dist2(q.pos, s.buildings()[0].pos) < dist2(best->pos, s.buildings()[0].pos))) best = &q; return best->id; };
            const u32 metal = near(Metals), soil = near(Regolith), ice = near(Ice);
            const auto at = [&](u32 id) { return s.findDeposit(id)->pos; };
            for (u32 id : {metal, soil}) CHECK(s.canPlace(0, type("extractor"), at(id)) != Placing::Ok);
            CHECK(study(s, "pits"));
            for (u32 id : {metal, soil, ice}) { if (s.canPlace(0, type("extractor"), at(id)) == Placing::TooFar) { const Vec2i h = s.buildings()[0].pos, m{(h.x + at(id).x) / 2, (h.y + at(id).y) / 2}; build(s, "storage", room(s, "storage", m, 0)); } build(s, "extractor", at(id)); }
            run(s, 1);
            const auto had = s.colony(0).stock; const i32 left = s.findDeposit(metal)->amount; run(s, 60);
            const i32 make = d.buildings[type("extractor")].make[Ice] * d.techs[tech("pits")].percent / 100;
            CHECK(s.colony(0).stock[Metals] - had[Metals] == i64(make) * kSupply && s.colony(0).stock[Regolith] - had[Regolith] == i64(make) * kSupply && s.colony(0).stock[Ice] > had[Ice]);
            CHECK(std::abs(left - s.findDeposit(metal)->amount - make) <= 1);
            const Building* pit = nullptr; for (const Building& b : s.buildings()) if (b.deposit == metal) pit = &b;
            CHECK(pit && s.makes(*pit)[Metals] == make && !s.makes(*pit)[Ice]);
        }},
        {"trade charter: one more order and one more offer", [] {
            GameData d = easy(); d.window = full().window; d.window.fromAge = 0; for (auto& f : d.window.forecasts) f.age = 99; for (auto& o : d.window.offers) o.age = 0;
            d.sky.dayTicks = 60 * kTicksPerSecond; d.sky.sunTicks = 40 * kTicksPerSecond; d.sky.startTicks = 5 * kTicksPerSecond;
            d.buildings[0].lab = true; SimConfig m = cfg(); m.sandbox = false; Sim s(d, m); s.step();
            const auto next = [&] { const u16 n = s.window().number; for (int i = 0; i < 400 * kTicksPerSecond && s.window().number == n; i++) s.step(); };
            const auto offers = [&] { return std::count_if(s.colony(0).offers.begin(), s.colony(0).offers.end(), [](u8 o) { return o != 0; }); };
            CHECK(s.shipRoom(0) == 1 && offers() == d.window.each);
            CHECK(study(s, "charter") && s.shipRoom(0) == 2); next();
            CHECK(offers() == d.window.each + 1);
            const auto list = s.colony(0).offers;
            for (size_t i = 0; i < 2; i++) send(s, CommandType::Order, 0, u8(list[i] - 1));
            CHECK(s.colony(0).ordered[0] == list[0] && s.colony(0).ordered[1] == list[1]);
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash());
            next(); CHECK(s.colony(0).report.came[0] == list[0] && s.colony(0).report.came[1] == list[1] && !s.colony(0).ordered[0]);
            d.window.roomAge = 0; Sim city(d, m); city.step(); study(city, "charter"); CHECK(city.shipRoom(0) == 3); // in the City it is the third
            { const u16 n = city.window().number; for (int i = 0; i < 400 * kTicksPerSecond && city.window().number == n; i++) city.step(); }
            const auto three = city.colony(0).offers; for (size_t i = 0; i < 3; i++) send(city, CommandType::Order, 0, u8(three[i] - 1));
            CHECK(three[2] && city.colony(0).ordered[2] == three[2]);
            Sim u = Sim::load(d, city.save()); CHECK(u.hash() == city.hash() && u.colony(0).ordered[2] == three[2]);
            send(city, CommandType::Order, 0, u8(three[2] - 1)); CHECK(!city.colony(0).ordered[2]); // and back
        }},
        {"wild planting: anywhere, and plants can make twice the air", [] {
            GameData d = easy(); d.climate.at = {}; d.climate.plants[Moss].air = 400000; Sim w(d, cfg()); run(w, 1); study(w, "wild"); d.climate.plants[Moss].growTicks = 20;
            Sim s(d, cfg()); run(s, 1);
            Vec2i far{}; for (i32 r = 200; r < 400 && !far.x; r += 10) for (const Vec2i e : {Vec2i{r, 0}, {-r, 0}, {0, r}, {0, -r}}) if (const Vec2i p{s.buildings()[0].pos.x + e.x * kMetre, s.buildings()[0].pos.y + e.y * kMetre}; !far.x && s.canPlant(0, Moss, p) == Placing::TooFarOut && w.canPlant(0, Moss, p) == Placing::Ok) far = p;
            CHECK(far.x);
            send(s, CommandType::Plant, 0, Moss, far); CHECK(!s.plantAt(Sim::squareOf(far)).kind);
            const Vec2i by = room(s, "solar", s.buildings()[0].pos); send(s, CommandType::Plant, 0, Moss, by); CHECK(s.plantAt(Sim::squareOf(by)).kind == Moss);
            run(s, 120); CHECK(s.leaves(0).air == d.climate.airMost);
            CHECK(study(s, "wild")); run(s, 20);
            CHECK(s.leaves(0).air == 2 * d.climate.airMost);
            send(s, CommandType::Plant, 0, Moss, far); CHECK(s.plantAt(Sim::squareOf(far)).kind == Moss);
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash());
        }},
        {"overdrive: a switch, twice the air for twice the power and ice", [] {
            GameData d = easy(); d.match.terraform = 100; Sim s(d, cfg());
            const u32 id = build(s, "atmosphere").id, solar = build(s, "solar").id;
            const auto minute = [&] { const Colony a = s.colony(0); const i64 air = s.air(); run(s, 60); return std::array<i64, 3>{s.air() - air, a.stock[Ice] - s.colony(0).stock[Ice], s.colony(0).powerUse}; };
            send(s, CommandType::Overdrive, id, 1); CHECK(!s.findBuilding(id)->boost); // not without the study
            study(s, "overdrive"); run(s, 1);
            const auto slow = minute();
            send(s, CommandType::Overdrive, id, 1); send(s, CommandType::Overdrive, solar, 1); run(s, 1);
            CHECK(s.findBuilding(id)->boost && !s.findBuilding(solar)->boost);
            const auto fast = minute();
            const BuildingType& t = d.buildings[type("atmosphere")];
            CHECK(slow[0] > 0 && std::abs(fast[0] - 2 * slow[0]) <= 1 && fast[2] - slow[2] == t.powerUse && fast[1] - slow[1] == i64(t.use[Ice]) * kSupply);
            Sim u = Sim::load(d, s.save()); CHECK(u.hash() == s.hash() && u.findBuilding(id)->boost); run(s, 10); run(u, 10); CHECK(u.hash() == s.hash());
            send(s, CommandType::Overdrive, id, 0); CHECK(!s.findBuilding(id)->boost);
        }},
        {"tall town: half as many again, and neighbours do not count", [] {
            GameData d = easy(); Sim s(d, cfg());
            const u32 home = build(s, "dome").id; const Vec2i at = s.findBuilding(home)->pos; build(s, "greenhouse", room(s, "greenhouse", at, 1)); run(s, 1);
            const i32 bed = d.buildings[type("dome")].housing, pct = d.buildings[type("dome")].likesPct;
            const Building* b = s.findBuilding(home); CHECK(b->fit == pct && s.homesIn(*b) == bed * (100 + pct) / 100);
            CHECK(study(s, "tall")); b = s.findBuilding(home);
            CHECK(!b->fit && s.homesIn(*b) == bed * 3 / 2 && !s.fitAt(0, b->type, b->pos, b->turn, b->id).pct && s.fitAt(0, b->type, b->pos, b->turn, b->id).links.empty());
            for (const Building& g : s.buildings()) if (s.typeOf(g).id == "refinery") CHECK(!s.fitAt(0, g.type, g.pos, 0, g.id).others);
        }},
        {"garden town: trees beside a home count once they have grown a little", [] {
            GameData d = easy(); d.climate.at = {}; Sim s(d, cfg()); run(s, 1);
            const u32 home = build(s, "dome").id; CHECK(study(s, "garden")); run(s, 2);
            const Building* b = s.findBuilding(home); CHECK(!b->green && !b->fit);
            const Block f = s.footprint(*b); bool set = false;
            for (i32 x = -3; x < f.w + 3 && !set; x++) for (i32 y : {-3, f.h + 2}) if (const Vec2i p{(f.x + x) * kCellSize, (f.y + y) * kCellSize}; !set && s.canPlant(0, Trees, p) == Placing::Ok) { send(s, CommandType::Plant, 0, Trees, p); set = true; }
            CHECK(set); run(s, 2); CHECK(!s.findBuilding(home)->green); // a sprout is no garden yet
            for (int i = 0; i < 600 && !s.findBuilding(home)->green; i++) run(s, 1);
            b = s.findBuilding(home); CHECK(b->green && b->fit == 50 && s.homesIn(*b) == d.buildings[b->type].housing * 3 / 2 && s.fitAt(0, b->type, b->pos, b->turn, b->id).green);
            const i32 pct = d.buildings[b->type].likesPct; build(s, "greenhouse", room(s, "greenhouse", b->pos, 1));
            for (i32 y = -3; y < f.h + 3; y++) for (i32 x = -3; x < f.w + 3; x++) if (const Vec2i p{(f.x + x) * kCellSize, (f.y + y) * kCellSize}; s.canPlant(0, Trees, p) == Placing::Ok) send(s, CommandType::Plant, 0, Trees, p); // the first may have had to go
            for (int i = 0; i < 600 && s.findBuilding(home)->fit < 50 + pct; i++) run(s, 1);
            CHECK(s.findBuilding(home)->fit == 50 + pct); // other neighbours come on top
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash() && t.findBuilding(home)->fit == 50 + pct); run(s, 5); run(t, 5); CHECK(t.hash() == s.hash());
            CHECK(!s.buildings()[0].green); // the lander stays as it is
        }},
        {"the story asks for a choice in every chapter", [] {
            GameData d = easy(); d.techs = full().techs; for (auto& t : d.techs) t.ticks = 10, t.cost = {};
            Sim s(d, cfg()); build(s, "lab"); run(s, 1);
            const auto asked = [&] { for (const Goal& g : goalsOf(s, 0)) if (g.text.find("Choose ") == 0) return g; return Goal{}; };
            CHECK(s.colony(0).age >= 1 && asked().text.find(" or ") != std::string::npos && !asked().done());
            const std::string was = asked().text; bool did = false;
            for (const char* id : {"camps", "pits", "wild", "tall"}) if (was.find(full().techs[tech(id)].name) != std::string::npos) did = study(s, id);
            CHECK(did && asked().done());
        }},
        {"saves from before the forks open, and today's rules know their list", [] {
            GameData old = full(); old.techs.resize(15); CHECK(full().opens(old.digest(false)) && full().opens(full().digest(false)));
            GameData none = full(); none.techs.resize(16); CHECK(!full().opens(none.digest(false)));
        }},
        {"computers take different ways and make use of them", [] {
            int ways[8] = {}, camps = 0, pits = 0, builders = 0, hot = 0;
            for (u64 seed : {1, 4, 5}) {
                SimConfig c; c.seed = seed; c.colony = c.match = c.watch = true; c.team = true; c.rivals = 1;
                Sim s(full(), c);
                for (int i = 0; i < 55 * 60; i++) {
                    run(s, 1);
                    for (const Building& b : s.buildings()) { hot += b.boost; if (i % 60 == 0) { camps += b.camp(); pits += b.deposit && !s.makes(b)[Ice]; } }
                    for (const Unit& u : s.units()) builders += s.flies(u) && u.work.job == Job::Build;
                }
                for (u8 p = 0; p < 2; p++) for (size_t k = 0; k < 8; k++) { static const char* const ids[] = {"camps", "flyers", "pits", "charter", "wild", "overdrive", "tall", "garden"}; ways[k] += s.colony(p).has(tech(ids[k])); }
            }
            std::printf("  camps %d flyers %d, pits %d charter %d, wild %d overdrive %d; in use: camps %d, pits %d, building drones %d, overdrive %d\n", ways[0], ways[1], ways[2], ways[3], ways[4], ways[5], camps, pits, builders, hot);
            CHECK(ways[0] + ways[1] == 6 && ways[2] + ways[3] == 6 && ways[4] + ways[5] >= 5);
            for (int k = 0; k < 6; k++) CHECK(ways[k] > 0);
            CHECK(camps > 0 && pits > 0 && builders > 0 && hot > 0);
        }},
    }, argc, argv);
}
