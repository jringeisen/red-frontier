// Roads: where a player may lay them, what they cost, what takes their place, and saves.
#include "check.h"
#include "sim/sim.h"
#include <algorithm>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static GameData city(bool air = true) { // nothing to look after, and the air good from the first steps on
    GameData d = full();
    d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.climate.gapMin = d.climate.gapMax = 1000000;
    d.colony.start = {900, 900, 900}; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0;
    d.buildings[0].store = 2000; d.buildings[0].sight = 200 * kMetre; d.match.people = 100000;
    if (air) d.buildings[0].terraform = d.match.terraform * 100;
    d.buildings[type("solar")].age = 0;
    return d;
}
static SimConfig cfg(i32 rivals = 0) { SimConfig c; c.seed = 3; c.colony = c.match = true; c.rivals = rivals; c.level = 1; return c; }
static void order(Sim& s, u8 p, u8 lay, Vec2i at) { Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Road; c.building = lay; c.target = at; s.queue(c); s.step(); }
static Vec2i middle(i32 i) { return {i % Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2, i / Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2}; }
static std::vector<i32> open(const Sim& s, u8 p) { std::vector<i32> v; for (i32 i = 0; i < Sim::kFog * Sim::kFog; i++) if (s.canRoad(p, true, middle(i)) == Placing::Ok) v.push_back(i); return v; }
static bool refused(const Bytes& b) { try { (void)Sim::load(city(), b); return false; } catch (const std::runtime_error&) { return true; } }

int main(int argc, char** argv) {
    return runTests({
        {"only in a city, near its buildings, and never through one", [] {
            Sim thin(city(false), cfg()); for (int i = 0; i < 40; i++) thin.step();
            CHECK(open(thin, 0).empty()); order(thin, 0, 1, thin.buildings()[0].pos); CHECK(thin.roads().empty());
            Sim s(city(), cfg(1)); for (int i = 0; i < 1200 && !s.breathable(); i++) s.step();
            CHECK(s.breathable());
            const Vec2i home = s.buildings()[0].pos;
            CHECK(s.canRoad(0, true, home) == Placing::Occupied && s.canRoad(0, true, {-1, 0}) == Placing::Outside && s.canRoad(9, true, home) == Placing::Locked);
            const auto all = open(s, 0); CHECK(all.size() > 60);
            for (i32 i : all) {
                const Vec2i p = middle(i);
                CHECK(dist(p, home) <= s.data().climate.reach);
                for (const Building& b : s.buildings()) { const i32 r = s.typeOf(b).size * kCellSize / 2 + Sim::kFogCell / 2; CHECK(std::max(std::abs(b.pos.x - p.x), std::abs(b.pos.y - p.y)) >= r); }
            }
            // Right up against the lander too: only what overlaps it is refused for it
            i32 beside = 0; const i32 lies = Sim::squareOf(home), h = s.typeOf(s.buildings()[0]).size * kCellSize / 2;
            for (i32 y = -2; y <= 2; y++) for (i32 x = -2; x <= 2; x++) { const Vec2i p = middle(lies + y * Sim::kFog + x); const i32 off = std::max(std::abs(p.x - home.x), std::abs(p.y - home.y)) - h - Sim::kFogCell / 2; if (off >= 0 && off < 2 * kCellSize) { beside++; CHECK(s.canRoad(0, true, p) == Placing::Ok); } }
            CHECK(beside >= 3);
            const i32 far = Sim::squareOf(s.buildings()[1].pos); // beside the other colony
            CHECK(s.canRoad(0, true, middle(far + 3)) != Placing::Ok);
        }},
        {"each square is paid for, taken up only by its owner, and gives way to a building", [] {
            Sim s(city(), cfg(1)); for (int i = 0; i < 1200 && !s.breathable(); i++) s.step();
            const auto all = open(s, 0); const Vec2i a = middle(all[0]);
            const i64 had = s.colony(0).stock[Regolith]; const u64 before = s.hash();
            order(s, 0, 1, a);
            CHECK(s.roadAt(all[0]) == 1 && s.hash() != before && s.colony(0).stock[Regolith] == had - i64(s.data().colony.roadCost[Regolith]) * kSupply);
            CHECK(s.canRoad(0, true, a) == Placing::HasRoad && s.canPlant(0, Moss, a) != Placing::Ok);
            order(s, 0, 1, a); CHECK(s.colony(0).stock[Regolith] == had - i64(s.data().colony.roadCost[Regolith]) * kSupply); // not twice
            order(s, 1, 0, a); CHECK(s.roadAt(all[0]) == 1);
            order(s, 0, 7, a); CHECK(s.roadAt(all[0]) == 1); // nonsense
            order(s, 0, 0, a); CHECK(!s.roadAt(all[0]));
            const u8 solar = type("solar");
            for (i32 i : open(s, 0)) if (s.canPlace(0, solar, middle(i)) == Placing::Ok) {
                order(s, 0, 1, middle(i)); CHECK(s.roadAt(i) == 1);
                Command c; c.tick = s.tick(); c.player = 0; c.type = CommandType::Place; c.building = solar; c.target = middle(i);
                for (const Unit& u : s.units()) if (u.owner == 0) c.units.push_back(u.id);
                s.queue(c); s.step(); CHECK(s.buildings().back().type == solar && !s.roadAt(i));
                return;
            }
            CHECK(!"room for a solar field");
        }},
        {"roads are saved, and damaged saves are refused", [] {
            Sim s(city(), cfg()); for (int i = 0; i < 1200 && !s.breathable(); i++) s.step();
            const auto all = open(s, 0); for (size_t i = 0; i < 40; i++) order(s, 0, 1, middle(all[i]));
            const Bytes b = s.save(); Sim t = Sim::load(city(), b);
            CHECK(t.hash() == s.hash() && t.roads() == s.roads() && std::count(t.roads().begin(), t.roads().end(), 1) == 40);
            for (int i = 0; i < 200; i++) { s.step(); t.step(); } CHECK(t.hash() == s.hash());
            Bytes bad = b; bad.back() = 9; CHECK(refused(bad));     // the owner of the last square
            bad = b; bad[bad.size() - 2] = 0xff; CHECK(refused(bad)); // outside the map
            bad = b; bad.pop_back(); CHECK(refused(bad));
        }},
    }, argc, argv);
}
