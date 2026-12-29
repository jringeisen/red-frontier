// Neighbours: what buildings gain from standing beside each other, and what noise takes away.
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
static GameData parse(const std::string& b) { return GameData::parse(text("units.ini"), text("world.ini"), b, text("colony.ini"), text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini")); }
// Level ground everywhere, power and supplies for everybody, no weather. Buildings need nobody and may stand anywhere.
static GameData easy() {
    GameData d = full();
    d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 4000000; d.sky.sunTicks = 3900000; d.sky.startTicks = 1000000;
    d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
    ColonyParams& c = d.colony;
    c.pipeRange = 500 * kMetre; c.flat = 100 * kMetre; c.start = {4000, 4000, 100}; c.startPeople = 0;
    BuildingType& l = d.buildings[0]; l.store = 90000; l.powerMake = 9000; l.sight = 2000 * kMetre;
    for (BuildingType& t : d.buildings) { t.age = 0; t.crew = 0; t.onIce = false; t.cost = {}; }
    d.match.people = 100000; for (auto& r : d.match.levels) r.thinkTicks = 1 << 30;
    return d;
}
static SimConfig cfg(bool ready = true) { SimConfig c; c.seed = 4; c.colony = true; c.sandbox = ready; if (!ready) { c.match = true; c.level = 1; } return c; }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static Vec2i clear(const Sim& s, i32 n = 5) { // the middle of free ground, 16 m times n across
    const Vec2i by = s.buildings()[0].pos;
    const u8 big = type("storage");
    for (i32 r = 12; r < 100; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre};
        bool ok = true;
        for (i32 b = -n; b <= n && ok; b++) for (i32 a = -n; a <= n && ok; a++) { const Vec2i p{q.x + a * 8 * kMetre, q.y + b * 8 * kMetre}; ok = p.x > 0 && p.y > 0 && p.x < kWorldSize && p.y < kWorldSize && s.canPlace(0, big, p, true) == Placing::Ok; }
        if (ok) return s.snap(big, q);
    }
    throw std::runtime_error("no free ground");
}
static u32 put(Sim& s, const char* id, Vec2i at) {
    Command c; c.tick = s.tick(); c.type = CommandType::Place; c.building = type(id); c.target = at;
    for (const Unit& u : s.units()) c.units.push_back(u.id);
    const size_t had = s.buildings().size();
    s.queue(c); s.step();
    CHECK(s.buildings().size() == had + 1);
    return s.buildings().back().id;
}
static void take(Sim& s, u32 id) { Command c; c.tick = s.tick(); c.type = CommandType::Demolish; c.object = id; s.queue(c); s.step(); CHECK(!s.findBuilding(id)); }
static Vec2i right(const Sim& s, u32 id, const char* next, i32 gap) { // so many metres from its edge
    const Building& b = *s.findBuilding(id);
    return {b.pos.x + (s.typeOf(b).size + full().buildings[type(next)].size) * kCellSize / 2 + gap * kMetre, b.pos.y};
}
static i32 fit(const Sim& s, u32 id) { return s.findBuilding(id)->fit; }

int main(int argc, char** argv) {
    return runTests({
        {"data: likes and noise", [] {
            const std::string b = text("buildings.ini");
            const GameData d = parse(b);
            const BuildingType& g = d.buildings[type("greenhouse")];
            CHECK(g.likes.size() == 2 && g.likesPct == 25 && d.buildings[type("refinery")].loud && d.buildings[type("dome")].quiet && !g.loud);
            CHECK(d.colony.beside == 12 * kMetre);
            const auto fails = [&](const char* from, const char* to) { std::string t = b; const size_t at = t.find(from); CHECK(at != std::string::npos); t.replace(at, std::string(from).size(), to); try { (void)parse(t); return false; } catch (const std::runtime_error&) { return true; } };
            CHECK(fails("likes = extractor pump", "likes = extractor pumpe")); CHECK(fails("likes = storage\n", "")); CHECK(fails("likes_pct = 25", "likes_pct = 101"));
            GameData other = d; other.buildings[type("greenhouse")].likes.pop_back();
            CHECK(other.digest(true) != d.digest(true) && other.digest(false) == d.digest(false)); // cannot meet, but old saved games open
        }},
        {"distance: twelve metres from edge to edge", [] {
            Sim s(easy(), cfg()); const Vec2i at = clear(s);
            const u32 g = put(s, "greenhouse", at);
            CHECK(fit(s, g) == 0);
            const u32 a = put(s, "extractor", right(s, g, "extractor", 16)); CHECK(fit(s, g) == 0); take(s, a);
            const u32 b = put(s, "extractor", right(s, g, "extractor", 12)); CHECK(fit(s, g) == 25);
            take(s, b); CHECK(fit(s, g) == 0);
        }},
        {"stacking: one of a kind is enough", [] {
            Sim s(easy(), cfg()); const u32 g = put(s, "greenhouse", clear(s));
            const Building at = *s.findBuilding(g);
            put(s, "extractor", right(s, g, "extractor", 8));
            const Vec2i r = right(s, g, "extractor", 8);
            put(s, "extractor", {2 * at.pos.x - r.x, r.y});
            CHECK(fit(s, g) == 25);
        }},
        {"makes: a quarter more food, air and metals", [] {
            Sim s(easy(), cfg()); const u32 g = put(s, "greenhouse", clear(s));
            run(s, 2); const i32 food = s.colony(0).foodMake, air = s.colony(0).oxygenMake;
            CHECK(food > 0 && air > 0);
            put(s, "extractor", right(s, g, "extractor", 8)); run(s, 2);
            CHECK(s.colony(0).foodMake == food * 125 / 100 && s.colony(0).oxygenMake == air * 125 / 100);
            const auto metals = [](bool near) {
                Sim t(easy(), cfg()); const u32 r = put(t, "refinery", clear(t));
                put(t, "storage", right(t, r, "storage", near ? 8 : 20));
                const i64 had = t.colony(0).stock[Metals]; run(t, 60);
                return t.colony(0).stock[Metals] - had;
            };
            const i64 far = metals(false), near = metals(true);
            CHECK(far > 0 && near == far * 125 / 100);
        }},
        {"homes: room for more, unless it is loud", [] {
            Sim s(easy(), cfg()); const u32 h = put(s, "dome", clear(s));
            run(s, 1); const i32 beds = s.homesIn(*s.findBuilding(h)), all = s.colony(0).housing;
            const Vec2i r = right(s, h, "greenhouse", 8);
            put(s, "greenhouse", r); run(s, 1);
            CHECK(fit(s, h) == 25 && s.homesIn(*s.findBuilding(h)) == beds * 125 / 100 && s.colony(0).housing == all + beds * 25 / 100);
            const Vec2i left{2 * s.findBuilding(h)->pos.x - right(s, h, "garage", 8).x, r.y};
            const u32 noise = put(s, "garage", left); run(s, 1);
            CHECK(fit(s, h) == 0 && s.colony(0).housing == all); // never less than without neighbours
            take(s, noise); CHECK(fit(s, h) == 25);
        }},
        {"looking ahead agrees with what comes", [] {
            const GameData d = easy(); Sim s(d, cfg()); const Vec2i at = clear(s, 7);
            const char* const ids[] = {"dome", "greenhouse", "refinery", "extractor", "storage", "garage", "dome", "greenhouse", "extractor"};
            int placed = 0, gains = 0, losses = 0;
            for (u64 seed = 1; seed <= 8; seed++) {
            Rng dice{seed}; const int most = placed + 18;
            while (s.buildings().size() > 1) take(s, s.buildings().back().id);
            for (int i = 0; i < 2000 && placed < most; i++) {
                const char* id = ids[size_t(dice.range(0, 8))];
                const Vec2i p = s.snap(type(id), {at.x + dice.range(-48, 48) * kMetre, at.y + dice.range(-48, 48) * kMetre});
                if (s.canPlace(0, type(id), p, true) != Placing::Ok) continue;
                const Fit f = s.fitAt(0, type(id), p, 0);
                i32 had = 0; for (const Building& b : s.buildings()) had += b.fit;
                const u32 made = put(s, id, p); placed++;
                i32 now = 0; for (const Building& b : s.buildings()) now += b.fit;
                CHECK(fit(s, made) == f.pct && now - had == f.score());
                CHECK(s.fitAt(0, type(id), p, 0, made).score() == f.score()); // and still does when it stands there
                gains += f.score() > 0; losses += f.score() < 0;
            }
            }
            std::printf("    %d placed, %d gained, %d lost\n", placed, gains, losses);
            CHECK(placed >= 60 && gains > 3 && losses > 0);
        }},
        {"building sites and ruins give nothing yet", [] {
            Sim s(easy(), cfg(false)); const u32 g = put(s, "greenhouse", clear(s)), e = put(s, "extractor", right(s, g, "extractor", 8));
            CHECK(fit(s, g) == 0 && !s.findBuilding(e)->done);
            const Vec2i p = s.findBuilding(g)->pos;
            CHECK(s.fitAt(0, type("greenhouse"), p, 0, g).pct == 25); // but the look ahead counts on it
            for (int i = 0; i < 900 && !s.findBuilding(e)->done; i++) run(s, 1);
            CHECK(s.findBuilding(e)->done && fit(s, g) == 25);
        }},
        {"saved and loaded, it goes on the same", [] {
            Sim s(easy(), cfg()); const u32 g = put(s, "greenhouse", clear(s)); put(s, "extractor", right(s, g, "extractor", 8)); run(s, 5);
            Sim t = Sim::load(easy(), s.save());
            CHECK(fit(t, g) == 25 && t.hash() == s.hash());
            run(s, 30); run(t, 30);
            CHECK(t.hash() == s.hash());
        }},
        {"a well placed base makes at least 15% more", [] {
            const auto base = [](bool careful) {
                Sim s(easy(), cfg()); Vec2i at = clear(s, 8); at.x -= 55 * kMetre;
                const std::vector<const char*> row = careful ? std::vector<const char*>{"extractor", "greenhouse", "dome", "storage", "refinery"} : std::vector<const char*>{"extractor", "storage", "greenhouse", "refinery", "dome"};
                u32 last = 0;
                for (const char* id : row) last = put(s, id, last ? right(s, last, id, 8) : at);
                run(s, 1); const Colony& c = s.colony(0); const i64 had = c.stock[Metals]; const i32 food = c.foodMake, homes = c.housing;
                run(s, 60);
                std::printf("    %s: food %d, homes %d, metals %lld\n", careful ? "careful" : "careless", food, homes, static_cast<long long>(c.stock[Metals] - had));
                return std::array<i64, 3>{food, homes, c.stock[Metals] - had};
            };
            const auto a = base(true), b = base(false);
            for (size_t i = 0; i < 3; i++) CHECK(b[i] > 0 && a[i] * 100 >= b[i] * 115);
        }},
        {"computers build beside what suits them", [] {
            int have = 0, of = 0;
            for (u64 seed : {2, 5}) {
                SimConfig c; c.seed = seed; c.colony = c.match = c.watch = true; c.level = 1; Sim s(full(), c);
                run(s, 100 * 60);
                for (const Building& b : s.buildings()) if (!s.typeOf(b).likes.empty()) { of++; have += b.fit > 0; }
            }
            std::printf("    %d of %d\n", have, of);
            CHECK(of > 20 && have * 10 >= of * 5);
        }},
    }, argc, argv);
}
