#include "check.h"
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <chrono>
#include <stdexcept>
using namespace rf;

static GameData data() { return GameData::load(RF_SOURCE_DIR "/data"); }
static double ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }
static std::vector<UnitId> allIds(const Sim& s) { std::vector<UnitId> v; for (auto& u : s.units()) v.push_back(u.id); return v; }
static bool allIdle(const Sim& s) { return std::all_of(s.units().begin(), s.units().end(), [](const Unit& u) { return u.state == UnitState::Idle; }); }
static i32 deepestOverlap(const Sim& s) {
    i32 worst = 0;
    for (size_t i = 0; i < s.units().size(); i++) for (size_t k = i + 1; k < s.units().size(); k++) {
        const Unit &a = s.units()[i], &b = s.units()[k];
        worst = std::max(worst, s.typeOf(a).radius + s.typeOf(b).radius - dist(a.pos, b.pos));
    }
    return worst;
}
// Flat ground, optionally split by a high wall at x = 512 m with one gap.
static Terrain flat(const GameData& d, i32 gapHalfMetres) {
    std::vector<i32> h(size_t(kVerts) * kVerts, 0);
    if (gapHalfMetres >= 0) for (i32 y = 0; y < kVerts; y++) if (std::abs(y * 2 - 512) > gapHalfMetres)
        for (i32 x = 254; x <= 258; x++) h[size_t(y) * kVerts + size_t(x)] = 20 * kMetre;
    return Terrain::fromHeights(std::move(h), d.world, {300 * kMetre, 512 * kMetre});
}
static u64 scripted(u64 seed, std::vector<u64>* trace = nullptr) {
    Sim s(data(), {seed, 40});
    Rng r{seed};
    for (int t = 0; t < 600; t++) {
        if (t % 60 == 5) {
            Command c; c.tick = s.tick(); c.target = {r.range(0, kWorldSize), r.range(0, kWorldSize)};
            for (auto& u : s.units()) if (r.range(0, 1)) c.units.push_back(u.id);
            s.queue(c);
        }
        s.step();
        if (trace) trace->push_back(s.hash());
    }
    Hasher h; h.add(s.hash()); h.add(s.terrain().hash());
    return h.h;
}

static void crossMap(u64 seed) {
    Sim s(data(), {seed, 500});
    const Vec2i st = s.terrain().start();
    const Vec2i want{st.x < kWorldSize / 2 ? kWorldSize * 4 / 5 : kWorldSize / 5, st.y < kWorldSize / 2 ? kWorldSize * 4 / 5 : kWorldSize / 5};
    Command c; c.units = allIds(s); c.target = want; s.queue(c);
    int t = 0; bool offRoad = false; double worst = 0, sum = 0;
    do {
        const auto a = std::chrono::steady_clock::now(); s.step(); const double m = ms(a); worst = std::max(worst, m); sum += m;
        for (auto& u : s.units()) offRoad |= !s.terrain().passableAt(u.pos);
    } while (!allIdle(s) && ++t < 8000);
    const Vec2i sc = Terrain::cellOf(st);
    const Vec2i goal = Terrain::cellCentre(s.terrain().nearestInRegion(want, s.terrain().region(Terrain::cellIndex(sc.x, sc.y))));
    // In a crowd of 500 a few late rovers find the way to their own place blocked by parked ones and
    // stop at the edge of the group. Allowed: at most 2%, and never more than 30 m short.
    int near = 0, shortBy = 0; for (auto& u : s.units()) { near += dist(u.pos, u.slot) < 25 * kMetre; shortBy = std::max(shortBy, dist(u.pos, u.slot)); }
    std::printf("  seed %d: %d m straight line, %.0f s of game time, %d/500 within 25 m of their place, worst %d m, tick %.2f ms average, %.2f ms worst\n",
                int(seed), dist(st, goal) / kMetre, t / 20.0, near, shortBy / kMetre, sum / (t + 1), worst);
    CHECK(allIdle(s)); CHECK(!offRoad); CHECK(near >= 490); CHECK(shortBy <= 30 * kMetre);
}

int main(int argc, char** argv) {
    return runTests({
        {"data files load and bad data is reported", [] {
            const GameData d = data();
            CHECK(d.units.at(0).id == "rover" && d.units[0].speed > 0);
            const auto message = [](const char* u, const char* w) { try { GameData::parse(u, w); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
            CHECK(message("[rover]\nradius_cm = abc\n", "").find("radius_cm is not a whole number") != std::string::npos);
            CHECK(message("[rover]\nradius_cm = 200\n", "").find("speed_cm_s is missing") != std::string::npos);
            CHECK(message("oops", "").find("units.ini:1") != std::string::npos);
        }},
        {"integer maths", [] {
            for (u64 v : {u64(0), u64(1), u64(15), u64(16), u64(17), u64(1) << 40, ~u64(0)}) { const u64 r = isqrt64(v); CHECK(r * r <= v); CHECK(r == 0xffffffffu || (r + 1) * (r + 1) > v); }
            const Vec2i n = normalize(-3000000, 4000000);
            CHECK(std::abs(n.x + kDirOne * 6 / 10) < 3 && std::abs(n.y - kDirOne * 8 / 10) < 3);
            CHECK(floorDiv(-1, 4) == -1 && floorDiv(-4, 4) == -1 && floorDiv(7, 4) == 1);
            const UnitType u = data().units[0];
            CHECK(std::abs(i64(u.turnSin) * u.turnSin + i64(u.turnCos) * u.turnCos - (i64(1) << 28)) < (i64(1) << 28) / 500);
        }},
        {"maps: same seed same map, different seeds differ, start area is usable", [] {
            const GameData d = data();
            CHECK(Terrain::generate(7, d.world).hash() == Terrain::generate(7, d.world).hash());
            CHECK(Terrain::generate(7, d.world).hash() != Terrain::generate(8, d.world).hash());
            i32 lo = 100, hi = 0;
            for (u64 s = 1; s <= 12; s++) {
                const Terrain t = Terrain::generate(s, d.world);
                const i32 p = t.passablePercent();
                lo = std::min(lo, p); hi = std::max(hi, p);
                CHECK(p >= 45 && p <= 95);
                CHECK(t.passableAt(t.start()));
            }
            std::printf("  drivable from the start: %d%% to %d%% over 12 seeds\n", lo, hi);
        }},
        {"same seed and commands give the same result every tick", [] {
            std::vector<u64> a, b;
            scripted(3, &a); scripted(3, &b);
            CHECK(a == b);
            CHECK(scripted(3) != scripted(4));
        }},
        {"golden result (must match on every platform)", [] {
            const u64 h = scripted(3);
            std::printf("  hash %016llx\n", static_cast<unsigned long long>(h));
            CHECK(h == RF_GOLDEN);
        }},
        {"commands: order, ownership, unknown units, out of map", [] {
            const GameData d = data();
            Sim a(d, flat(d, -1), 4), b(d, flat(d, -1), 4);
            Command p0; p0.tick = 3; p0.units = {1, 2}; p0.target = {400 * kMetre, 400 * kMetre};
            Command p1 = p0; p1.player = 1; p1.target = {100 * kMetre, 100 * kMetre};
            a.queue(p0); a.queue(p1); b.queue(p1); b.queue(p0);
            for (int i = 0; i < 3; i++) { a.step(); b.step(); }
            CHECK(allIdle(a));                                     // not yet due
            for (int i = 0; i < 20; i++) { a.step(); b.step(); }
            CHECK(a.hash() == b.hash());                           // arrival order does not matter
            CHECK(a.find(1)->pos.x > 300 * kMetre);                // player 1 cannot steer player 0's units
            CHECK(a.find(3)->state == UnitState::Idle);
            Command odd; odd.units = {999, 1, 1, 0}; odd.target = {INT32_MAX, INT32_MIN};
            a.queue(odd); a.step();
            CHECK(a.find(1)->state == UnitState::Moving);
            Command stop; stop.type = CommandType::Stop; stop.units = {1, 2};
            a.queue(stop); a.step();
            CHECK(allIdle(a));
        }},
        {"one rover drives to the exact spot and stops", [] {
            const GameData d = data();
            Sim s(d, flat(d, -1), 1);
            const Vec2i to{380 * kMetre + 77, 470 * kMetre + 5};
            Command c; c.units = {1}; c.target = to; s.queue(c);
            int t = 0;
            do s.step(); while (!allIdle(s) && ++t < 600);
            std::printf("  %d m in %.1f s\n", dist({300 * kMetre, 512 * kMetre}, to) / kMetre, t / 20.0);
            CHECK(dist(s.units()[0].pos, to) < kMetre);
            CHECK(t < 260);
        }},
        {"unreachable target: go as close as possible", [] {
            const GameData d = data();
            Sim s(d, flat(d, 0), 3);                               // closed wall
            Command c; c.units = allIds(s); c.target = {800 * kMetre, 512 * kMetre}; s.queue(c);
            for (int i = 0; i < 1200 && (i < 2 || !allIdle(s)); i++) s.step();
            CHECK(allIdle(s));
            for (auto& u : s.units()) CHECK(u.pos.x > 470 * kMetre && u.pos.x < 512 * kMetre);
        }},
        {"500 rovers pass a 24 m gap, all arrive, none overlap, all stop", [] {
            const GameData d = data();
            Sim s(d, flat(d, 12), 500);
            CHECK(s.units().size() == 500);
            Command c; c.units = allIds(s); c.target = {740 * kMetre, 512 * kMetre}; s.queue(c);
            int t = 0;
            bool offRoad = false;
            do { s.step(); for (auto& u : s.units()) offRoad |= !s.terrain().passableAt(u.pos); } while (!allIdle(s) && ++t < 6000);
            i32 far = 0; int through = 0;
            for (auto& u : s.units()) { far = std::max(far, dist(u.pos, c.target)); through += u.pos.x > 520 * kMetre; }
            std::printf("  %.0f s of game time, %d/500 through, furthest %d m from target, deepest overlap %d cm\n", t / 20.0, through, far / kMetre, deepestOverlap(s) * 100 / kMetre);
            CHECK(allIdle(s)); CHECK(!offRoad); CHECK(through == 500); CHECK(far < 110 * kMetre);
            CHECK(deepestOverlap(s) < cm(40));
            const u64 rest = s.units()[17].pos.x; for (int i = 0; i < 100; i++) s.step();
            CHECK(static_cast<u64>(s.units()[17].pos.x) == rest);  // no jostling after arrival
        }},
        {"two groups of 100 swap places", [] {
            const GameData d = data();
            Sim s(d, flat(d, -1), 200);
            Command a, b;
            for (auto& u : s.units()) (u.pos.x < 300 * kMetre ? a : b).units.push_back(u.id);
            a.target = {200 * kMetre, 512 * kMetre}; b.target = {420 * kMetre, 512 * kMetre};
            s.queue(a); s.queue(b);
            int t = 0; do s.step(); while (!allIdle(s) && ++t < 3000);
            a.tick = b.tick = s.tick(); std::swap(a.target, b.target);
            s.queue(a); s.queue(b);
            t = 0; do s.step(); while (!allIdle(s) && ++t < 3000);
            int ok = 0;
            for (UnitId id : a.units) ok += s.find(id)->pos.x > 330 * kMetre;
            for (UnitId id : b.units) ok += s.find(id)->pos.x < 290 * kMetre;
            std::printf("  %.0f s, %d/200 on the right side\n", t / 20.0, ok);
            CHECK(ok == 200);
        }},
        {"500 rovers cross real map 1", [] { crossMap(1); }},
        {"500 rovers cross real map 5", [] { crossMap(5); }},
        {"500 rovers cross real map 9", [] { crossMap(9); }},
        {"500 rovers cross real map 14", [] { crossMap(14); }},
    }, argc, argv);
}
