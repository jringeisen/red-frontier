// Gathering, building, power, oxygen and people.
#include "check.h"
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <chrono>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
// Always a calm afternoon, everything allowed and only oxygen needed: exact numbers for single rules.
static GameData calm() {
    GameData d = full();
    d.sky = {}; d.colony.waterUse = d.colony.foodUse = d.colony.saveIce = d.colony.saveRegolith = d.colony.saveSoilPct = 0;
    for (auto& b : d.buildings) b.age = 0;
    return d;
}
static const GameData& data() { static const GameData d = calm(); return d; }
static double ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }
static u8 type(const char* id) { for (size_t i = 0; i < data().buildings.size(); i++) if (data().buildings[i].id == id) return static_cast<u8>(i); throw std::runtime_error(id); }
static std::vector<UnitId> ids(const Sim& s, size_t n = 9999) { std::vector<UnitId> v; for (auto& u : s.units()) if (v.size() < n) v.push_back(u.id); return v; }
static void send(Sim& s, CommandType t, std::vector<UnitId> who, u32 object = 0, Vec2i p = {}, u8 b = 0) {
    Command c; c.tick = s.tick(); c.type = t; c.units = std::move(who); c.object = object; c.target = p; c.building = b; s.queue(c); s.step();
}
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
template <class F> static bool until(Sim& s, int seconds, F done) { for (int i = 0; i < seconds * kTicksPerSecond; i++) { if (done()) return true; s.step(); } return done(); }
static const Deposit& nearest(const Sim& s, Resource r) {
    const Deposit* best = nullptr;
    for (auto& d : s.deposits()) if (d.kind == r && d.amount > 0 && !d.extractor && (!best || dist2(d.pos, s.buildings()[0].pos) < dist2(best->pos, s.buildings()[0].pos))) best = &d;
    return *best;
}
// A legal place for a building, as near as possible to `by`.
static Vec2i place(const Sim& s, u8 t, Vec2i by) {
    if (data().buildings[t].onIce) return nearest(s, Ice).pos;
    for (i32 r = 0; r < 60; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += (std::abs(y) == r ? 1 : std::max(1, 2 * r))) {
        const Vec2i p{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre};
        // The cheap part first, so a search does not try the whole map
        const Placing ok = s.canPlace(0, t, p);
        if (ok == Placing::Ok) return s.snap(t, p);
        if (ok >= Placing::Locked) return {};
    }
    return {};
}
static u32 build(Sim& s, const char* id) { // sandbox: stands at once. Extractors get a chain of storages if ice is far
    const u8 t = type(id);
    Vec2i p = place(s, t, s.buildings()[0].pos);
    for (int i = 0; i < 6 && s.canPlace(0, t, p) == Placing::TooFar; i++) {
        const Building* from = &s.buildings()[0];
        for (auto& b : s.buildings()) if (dist2(b.pos, p) < dist2(from->pos, p)) from = &b;
        const Vec2i d = normalize(p.x - from->pos.x, p.y - from->pos.y);
        const Vec2i to{from->pos.x + d.x * 30 / 16, from->pos.y + d.y * 30 / 16};
        send(s, CommandType::Place, {}, 0, place(s, type("storage"), to), type("storage"));
    }
    send(s, CommandType::Place, {}, 0, p, t);
    return s.buildings().back().type == t ? s.buildings().back().id : 0;
}
// A sandbox with a pad and this many drones standing on it. Returns the pad
static GameData quick() { GameData d = calm(); d.colony.start = {900, 900, 900}; d.buildings[0].store = 100000; d.colony.droneTicks = 20; return d; }
static u32 drones(Sim& s, int n) {
    const u32 pad = build(s, "dronepad");
    for (int i = 0; i < n; i++) { send(s, CommandType::Train, {}, pad); run(s, 3); }
    return pad;
}
static std::vector<UnitId> flying(const Sim& s) { std::vector<UnitId> v; for (auto& u : s.units()) if (s.flies(u)) v.push_back(u.id); return v; }
static i64 total(const Sim& s, Resource r) { // everywhere it can be: ground, on rovers, in store
    i64 n = s.colony(0).whole(r);
    for (auto& d : s.deposits()) if (d.kind == r) n += d.amount;
    for (auto& u : s.units()) if (u.work.cargoKind == r) n += u.work.cargo;
    return n;
}
static bool legal(const Sim& s) {
    for (i64 v : s.colony(0).stock) if (v < 0) return false;
    if (s.colony(0).oxygen < 0 || s.colony(0).people < 0) return false;
    for (auto& d : s.deposits()) if (d.amount < 0) return false;
    return true;
}
static u64 scripted(std::vector<u64>* trace) {
    GameData d = full();
    d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000;
    d.sky = {1600, 900, 100, 700, 300, 500, 200, 400, 60, 20, 70, 500, 300, 500, 60, 12 * kMetre, 50}; // short days, a storm early on, many meteors
    for (auto& a : d.ages) { a.ticks /= 20; a.buildings = a.people = a.techs = 0; }
    for (auto& b : d.buildings) b.buildTicks /= 8;
    for (auto& t : d.techs) t.ticks /= 20;
    d.colony.roverTicks /= 10;
    Sim s(d, {3, 12, true});
    Rng r{5};
    for (int t = 0; t < 4800; t++) {
        if (t % 25 == 5) {
            Command c; c.tick = s.tick();
            c.type = static_cast<CommandType>(r.range(1, 9));
            for (auto& u : s.units()) if (r.range(0, 2) == 0) c.units.push_back(u.id);
            const Vec2i b = s.buildings()[0].pos;
            c.target = {b.x + r.range(-60, 60) * kMetre, b.y + r.range(-60, 60) * kMetre};
            c.object = c.type == CommandType::Gather ? u32(r.range(0, 4)) : c.type == CommandType::Research ? u32(r.range(0, 11)) : u32(r.range(0, i32(s.buildings().size()) + 1));
            if (c.type == CommandType::Demolish && r.range(0, 3)) c.type = CommandType::Train;
            c.building = static_cast<u8>(r.range(0, 13)); c.turn = static_cast<u8>(r.range(0, 5));
            s.queue(c);
        }
        s.step();
        if (!legal(s)) { CHECK(!"supplies went below zero"); break; }
        if (trace) trace->push_back(s.hash());
    }
    return s.hash();
}

int main(int argc, char** argv) {
    return runTests({
        {"bad building data is reported", [] {
            const auto message = [](const std::string& b, const std::string& c) { try { GameData::parse("[r]\nradius_cm=200\nspeed_cm_s=900\naccel_cm_s2=900\nturn_deg_s=90\n",
                "[world]\nhill_height_cm=1\nplateau_height_cm=1\nplateau2_height_cm=1\ndune_height_cm=1\ncraters=0\ncrater_max_radius_cm=1000\nboulders=0\nmax_step_cm=100\n[start]\nrovers=1\n", b, c); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
            const std::string l = "[lander]\nname=L\nabout=a\nsize_m=12\n";
            CHECK(message("[solar]\nname=S\nabout=a\nsize_m=8\n", "").find("must start with [lander]") != std::string::npos);
            CHECK(message(l + "powr_make_kw=3\n", "").find("unknown setting powr_make_kw") != std::string::npos);
            CHECK(message("[lander]\nname=L\nabout=a\nsize_m=10\n", "").find("multiple of 4") != std::string::npos);
            CHECK(message(l, "[start]\nice=1\n").find("regolith is missing") != std::string::npos);
        }},
        {"every map starts with a lander and reachable deposits, and the same ground and rovers", [] {
            int near = 9999, all = 9999;
            for (u64 seed = 1; seed <= 12; seed++) {
                Sim a(data(), {seed, 0}), b(data(), {seed, 0, true});
                CHECK(a.terrain().heights() == b.terrain().heights());
                for (size_t i = 0; i < a.units().size(); i++) CHECK(a.units()[i].pos == b.units()[i].pos);
                CHECK(b.buildings().size() == 1 && b.buildings()[0].linked);
                int n = 0;
                for (int r = 0; r < kResources; r++) n += dist(nearest(b, Resource(r)).pos, b.buildings()[0].pos) < 130 * kMetre;
                near = std::min(near, n); all = std::min(all, int(b.deposits().size()));
                for (auto& d : b.deposits()) { const Vec2i c = Terrain::cellOf(d.pos); CHECK(b.terrain().region(Terrain::cellIndex(c.x, c.y)) == b.terrain().mainRegion()); }
                b.step(); CHECK(b.takeEvents().empty());
            }
            std::printf("  worst map: %d of 3 kinds near the lander, %d deposits\n", near, all);
            CHECK(near == 3); CHECK(all >= 2 * kResources + 60);
        }},
        {"deposits: a big pile of each kind near everyone, and richer fields far out", [] {
            for (u64 seed = 1; seed <= 16; seed++) {
                SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = 3;
                const Sim s(GameData::load(RF_SOURCE_DIR "/data"), c);
                const ColonyParams& k = s.data().colony;
                CHECK(s.players() == 4 && s.sites().size() == size_t(s.data().match.sites));
                const auto away = [&](Vec2i p) { i32 d = INT32_MAX; for (auto& b : s.buildings()) d = std::min(d, dist(b.pos, p)); return d; };
                for (auto& b : s.buildings()) for (int r = 0; r < kResources; r++) {
                    bool big = false;
                    for (auto& d : s.deposits()) big = big || (d.kind == r && d.full >= k.homeAmount && dist(d.pos, b.pos) < 170 * kMetre);
                    CHECK(big);
                }
                std::array<int, kResources> kinds{};
                i32 poor = INT32_MAX, rich = 0;
                for (auto& d : s.deposits()) {
                    kinds[d.kind]++;
                    CHECK(d.amount == d.full && d.full > 0);
                    if (d.full == k.nearAmount || d.full == k.homeAmount) continue;
                    poor = std::min(poor, d.full); rich = std::max(rich, d.full);
                    if (away(d.pos) <= k.fieldNear) CHECK(d.full == k.farAmount * s.data().match.depositsPct / 100);
                    if (away(d.pos) >= k.fieldFar) CHECK(d.full == k.farAmount * k.fieldFarPct / 100 * s.data().match.depositsPct / 100);
                }
                CHECK(rich > poor); for (int n : kinds) CHECK(n >= 25);
                for (auto& a : s.deposits()) for (auto& b : s.deposits()) CHECK(a.id == b.id || dist(a.pos, b.pos) > 20 * kMetre);
            }
        }},
        {"rovers gather, bring it home and go back; nothing is lost", [] {
            GameData d = data(); d.buildings[0].store = 100000;             // cannot fill up
            for (int r = 0; r < kResources; r++) {
                Sim s(d, {1, 0, true});
                const Resource k = Resource(r);
                const i64 before = total(s, k); const i32 had = s.colony(0).whole(k);
                const u32 id = nearest(s, k).id;
                send(s, CommandType::Gather, ids(s, 3), id);
                run(s, 180);
                const i32 got = s.colony(0).whole(k) - had;
                std::printf("  %d gathered by 3 rovers in 3 minutes\n", got);
                CHECK(got >= 90); CHECK(total(s, k) == before);
                for (UnitId u : {1, 2, 3}) CHECK(s.find(u)->work.job == Job::Gather);
                send(s, CommandType::Move, {1}, 0, s.terrain().start());
                CHECK(s.find(1)->work.job == Job::None && s.find(2)->work.job == Job::Gather);
            }
        }},
        {"rovers gather: a stopped rover can still be told where to unload", [] {
            Sim s(data(), {1, 0, true});
            const i64 all = total(s, Metals); const i32 had = s.colony(0).whole(Metals);
            send(s, CommandType::Gather, {1, 2}, nearest(s, Metals).id);
            for (int i = 0; i < 4000 && !(s.find(1)->work.cargo == data().colony.load && s.find(2)->work.cargo == data().colony.load); i++) s.step();
            send(s, CommandType::Stop, {1, 2});
            run(s, 20);
            const i32 loaded = data().colony.load;
            CHECK(s.find(1)->work.cargo == loaded && s.colony(0).whole(Metals) == had);
            send(s, CommandType::Build, {1, 2, 3}, 1);
            run(s, 40);
            CHECK(s.colony(0).whole(Metals) == had + 2 * loaded && total(s, Metals) == all);
            for (UnitId u : {1, 2, 3}) CHECK(s.find(u)->work.job == Job::None && s.find(u)->state == UnitState::Idle);
        }},
        {"a used-up deposit: rovers move on to the next one or stop", [] {
            GameData d = data(); d.colony.nearAmount = 50; d.colony.farDeposits = 60;
            Sim s(d, {2, 0, true});
            const u32 id = nearest(s, Regolith).id;
            const i64 before = total(s, Regolith);
            send(s, CommandType::Gather, ids(s, 4), id);
            run(s, 300);
            CHECK(s.findDeposit(id)->amount == 0); CHECK(total(s, Regolith) == before);
            for (UnitId u : {1, 2, 3, 4}) { const Unit& v = *s.find(u); CHECK(v.work.job == Job::Gather ? v.work.deposit != id : v.state == UnitState::Idle); }
        }},
        {"100 rovers on one deposit keep working", [] {
            GameData d = data(); d.buildings[0].store = 100000; d.colony.nearAmount = 100000;
            Sim s(d, {1, 100, true});
            const u32 id = nearest(s, Metals).id;
            send(s, CommandType::Gather, ids(s), id);
            double worst = 0, sum = 0;
            const int n = 90 * kTicksPerSecond;
            for (int i = 0; i < n; i++) { const auto a = std::chrono::steady_clock::now(); s.step(); const double m = ms(a); worst = std::max(worst, m); sum += m; }
            int working = 0; for (auto& u : s.units()) working += u.work.job == Job::Gather;
            const i32 got = s.colony(0).whole(Metals) - data().colony.start[Metals];
            std::printf("  store %d fuller after 90 s, %d of 100 still at it, tick %.2f ms average, %.2f ms worst\n", got, working, sum / n, worst);
            CHECK(got >= 700); CHECK(working == 100);
        }},
        {"placing: every reason to refuse", [] {
            Sim s(data(), {1, 0, true});
            const u8 solar = type("solar"), ice = type("extractor"), dome = type("dome");
            const Vec2i l = s.buildings()[0].pos;
            CHECK(s.canPlace(0, solar, {0, 0}) == Placing::Outside);
            CHECK(s.canPlace(0, solar, l) == Placing::Occupied);
            CHECK(s.canPlace(0, ice, l) == Placing::NeedsIce);
            CHECK(s.canPlace(0, solar, nearest(s, Metals).pos) == Placing::OnDeposit);
            const Vec2i ok = place(s, solar, l);
            CHECK(ok.x != 0);
            bool far = false, uneven = false;
            for (i32 y = 20; y < 1000; y += 12) for (i32 x = 20; x < 1000; x += 12) { if (far && uneven) break; const Placing p = s.canPlace(0, dome, {x * kMetre, y * kMetre}); far |= p == Placing::TooFar; uneven |= p == Placing::Uneven; }
            CHECK(far); CHECK(uneven);
            // Poor: buy solar fields until something runs out
            const size_t n = s.buildings().size();
            for (int i = 0; i < 5; i++) send(s, CommandType::Place, {}, 0, place(s, solar, l), solar);
            CHECK(s.buildings().size() == n + 3);
            CHECK(s.colony(0).whole(Regolith) == 150 - 3 * 40 && s.colony(0).whole(Metals) == 120 - 3 * 30);
            CHECK(s.canPlace(0, solar, {l.x + 30 * kMetre, l.y - 40 * kMetre}) != Placing::Ok);
            // Nonsense must be ignored
            const u64 h = s.buildings().size();
            send(s, CommandType::Place, {}, 0, ok, 0); send(s, CommandType::Place, {}, 0, ok, 200); send(s, CommandType::Demolish, {}, 1); send(s, CommandType::Demolish, {}, 77);
            send(s, CommandType::Gather, ids(s), 999); send(s, CommandType::Build, ids(s), 1);
            CHECK(s.buildings().size() == h);
            Command other; other.tick = s.tick(); other.player = 3; other.type = CommandType::Place; other.building = solar; other.target = ok; s.queue(other); s.step();
            CHECK(s.buildings().size() == h);
        }},
        {"a building may not seal off part of the map", [] {
            // Two halves joined by a 16 m gap, with the lander close to it
            std::vector<i32> h(size_t(kVerts) * kVerts, 0);
            for (i32 y = 0; y < kVerts; y++) if (std::abs(y * 2 - 512) > 10) for (i32 x = 254; x <= 258; x++) h[size_t(y) * kVerts + size_t(x)] = 20 * kMetre;
            Terrain t = Terrain::fromHeights(std::move(h), data().world, {470 * kMetre, 512 * kMetre});
            GameData d = data(); d.colony.pipeRange = 200 * kMetre; d.colony.start = {500, 500, 500};
            Sim s(d, t, 2, true);
            const i32 cells = s.terrain().mainCells();
            CHECK(s.canPlace(0, type("dome"), {494 * kMetre, 512 * kMetre}) == Placing::BlocksWay);
            send(s, CommandType::Place, {}, 0, {494 * kMetre, 512 * kMetre}, type("dome"));
            CHECK(s.buildings().size() == 1 && s.terrain().mainCells() == cells);
            const auto ev = s.takeEvents(); CHECK(ev.size() == 1 && ev[0].detail == u8(Placing::BlocksWay));
            const i32 whole = t.mainCells();
            t.setBlocks({{253, 254, 4}});
            CHECK(t.mainCells() < whole * 6 / 10);
            t.setBlocks({{200, 254, 4}});
            CHECK(t.mainCells() > whole - 120 && t.mainCells() < whole - 16);
            t.setBlocks({});
            CHECK(t.mainCells() == whole);
        }},
        {"building: rovers pay, build, share the work and go back to gathering", [] {
            int took[2];
            for (int k = 0; k < 2; k++) {
                Sim s(data(), {1, 0, true});
                const size_t n = k ? 3 : 1;
                send(s, CommandType::Gather, ids(s, n), nearest(s, Regolith).id);
                run(s, 10);
                const u8 solar = type("solar");
                send(s, CommandType::Place, ids(s, n), 0, place(s, solar, s.buildings()[0].pos), solar);
                CHECK(s.buildings().size() == 2 && !s.buildings()[1].done && s.colony(0).powerMake == 20);
                int t0 = 0, t1 = 0, t = 0;
                while (!s.buildings()[1].done && t++ < 4000) { s.step(); if (!t0 && s.buildings()[1].progress) t0 = t; t1 = t; }
                took[k] = t1 - t0;
                s.step();
                CHECK(s.buildings()[1].done && s.colony(0).powerMake == 50);
                for (UnitId u : ids(s, n)) CHECK(s.find(u)->work.job == Job::Gather);
            }
            std::printf("  1 rover %.1f s, 3 rovers %.1f s\n", took[0] / 20.0, took[1] / 20.0);
            CHECK(std::abs(took[0] - 400) < 3); CHECK(took[1] < 280);
        }},
        {"a building in the path of a driving group, and on top of parked rovers", [] {
            int arrived = 0, all = 0, inside = 0; double worst = 0;
            for (u64 seed : {1, 2, 3}) {
                GameData d = data(); d.colony.pipeRange = 400 * kMetre;
                Sim s(d, {seed, 40, true, true});
                const Vec2i st = s.terrain().start();
                const u8 dome = type("dome");
                // On top of them
                const Placing on = s.canPlace(0, dome, st);
                CHECK(on == Placing::Ok);
                send(s, CommandType::Place, {}, 0, st, dome);
                const Vec2i goal = nearest(s, Metals).pos;
                send(s, CommandType::Move, ids(s), 0, goal);
                run(s, 2);
                // Ahead of them
                for (int m : {36, 52, 30}) {
                    const Vec2i w = normalize(goal.x - st.x, goal.y - st.y), p{st.x + w.x * m / 16, st.y + w.y * m / 16};
                    const auto a = std::chrono::steady_clock::now();
                    send(s, CommandType::Place, {}, 0, p, dome);
                    worst = std::max(worst, ms(a));
                    run(s, 1);
                }
                CHECK(s.buildings().size() >= 2);
                run(s, 90);
                for (auto& u : s.units()) {
                    all++; arrived += dist(u.pos, goal) < 60 * kMetre && u.state == UnitState::Idle;
                    for (auto& b : s.buildings()) { const i32 h = s.typeOf(b).size * kCellSize / 2; inside += std::abs(u.pos.x - b.pos.x) < h && std::abs(u.pos.y - b.pos.y) < h; }
                }
            }
            std::printf("  %d of %d arrived, %d inside a building, placing takes %.1f ms at worst\n", arrived, all, inside, worst);
            CHECK(arrived == all); CHECK(inside == 0);
        }},
        {"power: too little slows everything by the same share", [] {
            Sim s(data(), {1, 0, true, true});
            CHECK(build(s, "extractor"));
            s.step();
            CHECK(s.colony(0).powerUse == 15 && s.colony(0).speed == 1000);
            const i32 ice0 = s.colony(0).whole(Ice); run(s, 60);
            CHECK(std::abs(s.colony(0).whole(Ice) - ice0 - 30) <= 1);          // 30 a minute at full power
            CHECK(build(s, "greenhouse")); CHECK(build(s, "refinery")); s.step();
            CHECK(s.colony(0).powerUse == 60 && s.colony(0).speed == 333);     // 20 kW for 60
            const i32 m0 = s.colony(0).whole(Metals), r0 = s.colony(0).whole(Regolith); run(s, 60);
            CHECK(std::abs(s.colony(0).whole(Metals) - m0 - 8) <= 1); CHECK(std::abs(r0 - s.colony(0).whole(Regolith) - 20) <= 1);
            CHECK(build(s, "solar")); CHECK(build(s, "solar")); s.step();
            CHECK(s.colony(0).powerMake == 80 && s.colony(0).speed == 1000);
        }},
        {"buildings stop without crew, without input, when full, and when cut off", [] {
            Sim s(data(), {1, 0, true, true});
            build(s, "solar"); build(s, "solar");
            const u32 g1 = build(s, "greenhouse"), g2 = build(s, "greenhouse"), g3 = build(s, "greenhouse");
            s.step();
            CHECK(s.findBuilding(g1)->running == Running::Working && s.findBuilding(g2)->running == Running::Working);
            CHECK(s.findBuilding(g3)->running == Running::NoCrew);              // 4 people, 2 each
            run(s, 125);
            CHECK(s.colony(0).whole(Ice) == 0 && s.findBuilding(g1)->running == Running::NoInput);
            GameData small = data(); small.buildings[0].store = 65;
            Sim f(small, {1, 0, true, true});
            const u32 x = build(f, "extractor");
            run(f, 30);
            CHECK(f.colony(0).whole(Ice) == 65 && f.findBuilding(x)->running == Running::Full && f.colony(0).powerUse == 0);
            CHECK(build(s, "dome"));
            // A line of three storages away from the lander; without the first, the others are cut off
            GameData d = data(); d.colony.pipeRange = 32 * kMetre;
            bool tried = false;
            for (int side = 0; side < 4 && !tried; side++) {
                static const i32 dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
                Sim c(d, {1, 0, true, true});
                const Vec2i l = c.buildings()[0].pos;
                for (int i = 1; i <= 3; i++) send(c, CommandType::Place, {}, 0, {l.x + dx[side] * i * 28 * kMetre, l.y + dy[side] * i * 28 * kMetre}, type("storage"));
                if (c.buildings().size() != 4) continue;
                tried = true;
                CHECK(c.buildings()[1].pipeTo == 1 && c.buildings()[2].pipeTo == 2 && c.buildings()[3].pipeTo == 3);
                CHECK(c.colony(0).capacity == 1700);
                send(c, CommandType::Demolish, {}, 2);
                CHECK(!c.findBuilding(3)->linked && c.findBuilding(4)->running == Running::Cut && c.colony(0).capacity == 500);
                send(c, CommandType::Place, {}, 0, {l.x + dx[side] * 28 * kMetre, l.y + dy[side] * 28 * kMetre}, type("storage"));
                CHECK(c.findBuilding(4)->linked && c.colony(0).capacity == 1700);
            }
            CHECK(tried);
        }},
        {"taking down a building: refund, freed ice, pipes laid again", [] {
            Sim s(data(), {1, 0, true});
            const u8 solar = type("solar");
            send(s, CommandType::Place, {}, 0, place(s, solar, s.buildings()[0].pos), solar);
            CHECK(s.colony(0).whole(Metals) == 90);
            send(s, CommandType::Demolish, {}, 2);
            CHECK(s.colony(0).whole(Metals) == 120 && s.buildings().size() == 1);
            Sim b(data(), {1, 0, true, true});
            const u32 x = build(b, "extractor"); const Vec2i at = b.findBuilding(x)->pos;
            CHECK(b.canPlace(0, type("extractor"), at) == Placing::NeedsIce);
            const i32 before = b.colony(0).whole(Metals);
            send(b, CommandType::Demolish, {}, x);
            CHECK(b.colony(0).whole(Metals) == before + 20);
            CHECK(b.canPlace(0, type("extractor"), at) == Placing::Ok);
        }},
        {"oxygen: runs out on time, people are lost, a relief crew comes", [] {
            Sim s(data(), {1, 0, true});
            int t = 0; while (s.colony(0).oxygen > 0 && t++ < 40000) s.step();
            std::printf("  the first supply lasts %d s\n", t / 20);
            CHECK(std::abs(t / 20 - 240 * 60 / 24) <= 1);
            run(s, 28); CHECK(s.colony(0).people == 4);
            run(s, 4); CHECK(s.colony(0).people == 3);
            run(s, 60); CHECK(s.colony(0).people == 0);
            run(s, 46); CHECK(s.colony(0).people == 2 && s.colony(0).wholeOxygen() > 100);
            int out = 0, lost = 0, came = 0; for (auto& e : s.takeEvents()) { out += e.type == EventType::Lacking; lost += e.type == EventType::Lost; came += e.type == EventType::Arrived; }
            CHECK(out == 1 && lost == 4 && came == 1);
        }},
        {"oxygen: a greenhouse with ice and power keeps a growing colony alive", [] {
            Sim s(data(), {1, 0, true, true});
            CHECK(build(s, "extractor")); CHECK(build(s, "solar")); CHECK(build(s, "solar")); CHECK(build(s, "greenhouse")); CHECK(build(s, "dome"));
            run(s, 900);
            const Colony& c = s.colony(0);
            std::printf("  after 15 minutes: %d people, %d oxygen, %d ice\n", c.people, c.wholeOxygen(), c.whole(Ice));
            CHECK(c.people > 6 && c.people <= c.housing); CHECK(c.wholeOxygen() > 100);
            CHECK(c.wholeOxygen() <= c.oxygenCapacity && c.whole(Ice) <= c.capacity);
        }},
        {"colony: same commands give the same result every tick", [] {
            std::vector<u64> a, b;
            scripted(&a); scripted(&b);
            CHECK(a == b);
        }},
        {"colony golden result (must match on every platform)", [] {
            const u64 h = scripted(nullptr);
            std::printf("  hash %016llx\n", static_cast<unsigned long long>(h));
            CHECK(h == RF_GOLDEN_COLONY);
        }},
        {"crews: get out, carry twice each, and the load grows by hand", [] {
            Sim s(data(), {1, 0, true});
            const i64 all = total(s, Metals);
            send(s, CommandType::Gather, {1}, nearest(s, Metals).id);
            int guard = 0; while (s.find(1)->work.phase != Phase::Load && guard++ < 4000) s.step();
            const i32 load = data().colony.loadTicks;
            std::vector<i32> steps; i32 cargo = 0; int out = 0, carrying = 0, working = 0; i32 jump = 0; i32 last[kCrew] = {};
            while (s.find(1)->work.phase == Phase::Load) {
                const Work& w = s.find(1)->work;
                for (i32 k = 0; k < kCrew; k++) { const CrewPose c = crewPose(w, k, load); out += c.what != CrewPose::Inside; carrying += c.carrying; working += c.what == CrewPose::Working; jump = std::max(jump, std::abs(c.out - last[k])); last[k] = c.out; }
                if (w.cargo != cargo) { steps.push_back(w.cargo - cargo); cargo = w.cargo; }
                s.step();
            }
            if (s.find(1)->work.cargo != cargo) steps.push_back(s.find(1)->work.cargo - cargo);
            CHECK((steps == std::vector<i32>{4, 4, 4, 3}));
            CHECK(out > load && carrying > 100 && working > 100);
            std::printf("  largest move of a person in one step: %d of 1000\n", jump);
            CHECK(jump <= 25); CHECK(total(s, Metals) == all);
        }},
        {"crews: a rover called away keeps its part load and waits until they are in", [] {
            Sim s(data(), {1, 0, true});
            const i64 all = total(s, Metals);
            send(s, CommandType::Gather, {1}, nearest(s, Metals).id);
            int guard = 0; while (s.find(1)->work.cargo < 8 && guard++ < 6000) s.step();
            for (int i = 0; i < 120; i++) s.step();                              // both out again
            const Vec2i at = s.find(1)->pos; const i32 had = s.find(1)->work.cargo;
            send(s, CommandType::Move, {1}, 0, s.terrain().start());
            int waited = 0; while (dist(s.find(1)->pos, at) < cm(20) && waited++ < 400) s.step();
            std::printf("  drove off %.2f s after the order with %d on board\n", waited / 20.0, had);
            CHECK(waited >= 8 && waited <= 60); CHECK(had >= 8 && s.find(1)->work.cargo == had); CHECK(total(s, Metals) == all);
            run(s, 40); CHECK(dist(s.find(1)->pos, s.terrain().start()) < 20 * kMetre);
        }},
        {"sky: day, night and solar power; the same for the same map", [] {
            GameData d = full(); d.sky.firstStorm = 1000000;
            Sim s(d, {1, 0, true, true});
            build(s, "solar");
            i32 most = 0; int dark = 0, falls = 0; bool even = true; i32 before = s.colony(0).powerMake;
            for (int t = 0; t < d.sky.dayTicks; t++) {
                s.step(); const i32 p = s.colony(0).powerMake; most = std::max(most, p); dark += p == 20;
                even &= std::abs(p - before) <= 3; before = p;
                for (auto& e : s.takeEvents()) falls += e.type == EventType::Nightfall;
            }
            CHECK(most == 50 && falls == 1 && even); CHECK(dark >= d.sky.dayTicks - d.sky.sunTicks);
            u32 first = 0;
            for (u64 seed : {1, 1, 2}) { Sim w(full(), {seed, 0, true}); if (seed == 1 && first) CHECK(w.weather().to == first); first = w.weather().to; }
        }},
        {"sky: storms come with a warning, dim solar fields and slow rovers", [] {
            GameData d = full(); d.sky.startTicks = d.sky.sunTicks / 3; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
            d.sky.firstStorm = 1200;
            double time[2]; int soon = 0, began = 0, over = 0;
            for (int k = 0; k < 2; k++) {
                Sim s(d, {1, 0, true, true});
                build(s, "solar"); s.step();
                CHECK(s.colony(0).powerMake == 50);
                if (k) { while (!s.storm()) s.step(); s.step(); CHECK(s.colony(0).powerMake == 26); }
                const Vec2i st = s.find(1)->pos;
                const Vec2i g = nearest(s, Metals).pos;
                send(s, CommandType::Move, {1}, 0, g);
                int t = 0; while (dist(s.find(1)->pos, st) < 40 * kMetre && t++ < 3000) s.step();
                time[k] = t / 20.0;
                if (k) { while (s.storm()) s.step(); s.step(); CHECK(s.colony(0).powerMake == 50); for (auto& e : s.takeEvents()) { soon += e.type == EventType::StormSoon; began += e.type == EventType::StormBegan; over += e.type == EventType::StormOver; } }
            }
            std::printf("  40 m in %.1f s, in a storm %.1f s\n", time[0], time[1]);
            CHECK(time[1] > time[0] * 1.2); CHECK(soon == 1 && began == 1 && over == 1);
        }},
        {"meteors: announced, damage what they hit, never the lander, and rovers repair it", [] {
            GameData d = full(); d.sky.firstStorm = 1000000; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
            d.sky.meteorFirst = 400; d.sky.meteorGapMin = 600; d.sky.meteorGapMax = 900; d.sky.meteorWarning = 120;
            int hits = 0, struck = 0, repaired = 0;
            for (u64 seed = 1; seed <= 6; seed++) {
                Sim s(d, {seed, 0, true, true});
                build(s, "solar"); build(s, "battery");
                u32 warned = 0; Vec2i where{};
                for (int t = 0; t < 12000; t++) {
                    s.step();
                    for (const Event& e : s.takeEvents()) {
                        if (e.type == EventType::MeteorSoon) { CHECK(e.player == kNobody && s.meteorComing()); warned = s.tick(); where = s.meteor().where; }
                        if (e.type == EventType::MeteorFell) { struck++; CHECK(s.tick() - warned == 120 && s.meteor().where == where); warned = 0; }
                        if (e.type != EventType::Damaged) continue;
                        hits++;
                        const Building* b = s.findBuilding(e.object);
                        CHECK(e.player == 0 && b && b->type != 0 && b->hurt && !b->done && b->progress == s.typeOf(*b).buildTicks * 50);
                        if (s.typeOf(*b).solar) { s.step(); CHECK(s.colony(0).powerMake < 50); }
                        send(s, CommandType::Build, {1, 2, 3}, e.object);
                        for (int k = 0; k < 2400 && !s.findBuilding(e.object)->done; k++) s.step();
                        repaired += s.findBuilding(e.object)->done && !s.findBuilding(e.object)->hurt;
                        warned = 0; break;
                    }
                    CHECK(s.buildings()[0].done && !s.buildings()[0].hurt);
                    if (hits > 12) break;
                }
            }
            std::printf("  %d strikes, %d hits, %d repaired\n", struck, hits, repaired);
            CHECK(hits >= 3 && struck >= 10 && repaired == hits);
        }},
        {"meteors: loads are lost, rovers are not, and a sky without them stays quiet", [] {
            GameData d = full(); d.sky.meteorFirst = 1200; d.sky.meteorRadius = 200 * kMetre;
            int lost = 0, kept = 0;
            for (u64 seed = 1; seed <= 24; seed++) {
                Sim s(d, {seed, 0, true});
                send(s, CommandType::Gather, {1, 2, 3, 4, 5, 6}, nearest(s, Metals).id);
                while (s.tick() < 1200) s.step();
                std::vector<i32> had; for (auto& u : s.units()) had.push_back(u.work.cargo);
                s.step();
                CHECK(s.units().size() == had.size());
                for (size_t i = 0; i < had.size(); i++) if (had[i]) {
                    const i32 off = dist(s.units()[i].pos, s.meteor().where) - 200 * kMetre;
                    if (off < -kMetre) { CHECK(s.units()[i].work.cargo == 0); lost++; }
                    if (off > kMetre) { CHECK(s.units()[i].work.cargo > 0 || s.units()[i].work.phase != Phase::Load); kept++; }
                }
            }
            std::printf("  %d loads lost, %d kept\n", lost, kept);
            CHECK(lost >= 3 && kept >= 3);
            d.sky.meteorGapMax = 0; Sim quiet(d, {1, 0, true});
            for (int i = 0; i < 3000; i++) quiet.step();
            CHECK(!quiet.meteors() && !quiet.meteorComing());
            for (const Event& e : quiet.takeEvents()) CHECK(e.type != EventType::MeteorSoon && e.type != EventType::MeteorFell);
        }},
        {"meteors: a damaged lab and garage stop, supplies stay, and work goes on after the repair", [] {
            GameData d = full(); d.sky.firstStorm = 1000000; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0;
            d.sky.meteorFirst = 1200; d.sky.meteorGapMin = d.sky.meteorGapMax = 4000; d.sky.meteorWarning = 120; d.sky.meteorRadius = 200 * kMetre;
            for (auto& t : d.techs) t.ticks *= 100;
            d.colony.roverTicks *= 100; d.colony.start = {900, 900, 900}; d.buildings[0].store = 1000;
            Sim s(d, {1, 0, true, true});
            const u32 lab = build(s, "lab"), garage = build(s, "garage"), store = build(s, "storage"); build(s, "solar"); s.step();
            size_t first = 0; while (s.canResearch(0, first) != Sim::Blocked::No) first++;
            send(s, CommandType::Research, {}, u32(first)); send(s, CommandType::Train, {}, garage);
            const auto hurt = [&](u32 id) { return s.findBuilding(id)->hurt; };
            for (int i = 0; i < 40000 && !(hurt(lab) && hurt(garage) && hurt(store)); i++) s.step();
            CHECK(hurt(lab) && hurt(garage) && hurt(store));
            s.step();
            const i32 done = s.colony(0).techDone, timer = s.findBuilding(garage)->timer, ice = s.colony(0).whole(Ice);
            CHECK(done > 0 && s.colony(0).tech == i32(first) && s.findBuilding(garage)->queue == 1);
            run(s, 10);
            CHECK(s.colony(0).techDone == done && s.findBuilding(garage)->timer == timer && s.colony(0).whole(Ice) == ice);
            for (u32 id : {lab, garage}) { send(s, CommandType::Build, {1, 2, 3, 4, 5, 6}, id); for (int i = 0; i < 3000 && hurt(id); i++) s.step(); }
            CHECK(!hurt(lab) && !hurt(garage)); run(s, 5);
            CHECK(s.colony(0).techDone > done && s.findBuilding(garage)->timer != timer);
        }},
        {"batteries carry a colony through the night", [] {
            GameData d = full(); d.sky.firstStorm = 1000000; d.sky.startTicks = 0;
            for (int k = 0; k < 2; k++) {
                Sim s(d, {1, 0, true, true});
                build(s, "solar"); build(s, "solar"); build(s, "extractor"); build(s, "greenhouse"); // 35 kW, 20 without sun
                if (k) for (int i = 0; i < 2; i++) build(s, "battery");
                while (!s.night()) s.step();
                CHECK(s.colony(0).energy * 10 >= s.colony(0).energyCapacity * 9);
                run(s, 170);
                CHECK(k ? s.colony(0).speed == 1000 : s.colony(0).speed < 1000);
            }
        }},
        {"needs: each one runs out on its own and costs people later", [] {
            struct Case { Need n; i32 grace; } cases[] = {{NWater, 90}, {NFood, 150}, {NWarmth, 60}};
            for (auto& k : cases) {
                GameData d = full(); d.sky.firstStorm = 1000000; d.colony.oxygenUse = 0;
                if (k.n != NWater) d.colony.waterUse = 0;
                if (k.n != NFood) d.colony.foodUse = 0;
                d.colony.arriveTicks = 1000000;
                if (k.n == NWarmth) { d.colony.startPeople = 8; d.buildings[0].powerMake = 0; d.sky.dayTicks = 400000; d.sky.sunTicks = 40; d.sky.startTicks = 0; } // one long night
                Sim s(d, {1, 0, true, true});
                if (k.n == NWarmth) CHECK(build(s, "dome"));
                const i32 had = s.colony(0).people;
                int t = 0; while (!s.colony(0).lack[k.n] && t++ < 60000) s.step();
                CHECK(s.colony(0).lack[k.n] == 1);
                for (size_t o = 0; o < kNeeds; o++) if (o != k.n) CHECK(!s.colony(0).lack[o]);
                run(s, k.grace - 2); CHECK(s.colony(0).people == had);
                run(s, 4); CHECK(s.colony(0).people == had - 1);
                if (k.n == NWarmth) { run(s, 600); CHECK(s.colony(0).people == d.buildings[0].housing); } // the lander stays warm
            }
        }},
        {"needs: greenhouses never drink the last water", [] {
            GameData d = full(); d.sky = {}; d.colony.saveIce = 0; // only the drinking water rule
            Sim s(d, {1, 0, true, true});
            const u32 g = build(s, "greenhouse");
            while (s.findBuilding(g)->running == Running::Working || s.findBuilding(g)->running == Running::Site) s.step();
            CHECK(s.findBuilding(g)->running == Running::NoInput && s.colony(0).whole(Ice) >= 7);
            CHECK(s.colony(0).wholeFood() > d.colony.startFood);
        }},
        {"needs: refineries leave more regolith, the more metals there are", [] {
            for (const i32 metals : {0, 800}) {
                GameData d = full(); d.sky = {}; d.colony.waterUse = d.colony.foodUse = 0; d.colony.start = {900, 700, metals + d.buildings[type("refinery")].cost[Metals]}; d.colony.startPeople = 20;
                BuildingType& l = d.buildings[0]; l.store = 5000; l.housing = 40; l.powerMake = 900;
                Sim s(d, {1, 0, true, true});
                const u32 r = build(s, "refinery"); int guard = 0;
                while (s.findBuilding(r)->running != Running::Saving && guard++ < 60 * 60 * kTicksPerSecond) s.step();
                const Colony& c = s.colony(0);
                CHECK(s.findBuilding(r)->running == Running::Saving && c.whole(Metals) > metals);
                CHECK(s.soilKept(0) == std::max(d.colony.saveRegolith, c.whole(Metals) * d.colony.saveSoilPct / 100));
                CHECK(std::abs(c.whole(Regolith) - s.soilKept(0)) <= 25);
            }
        }},
        {"needs: greenhouses save ice for building once there is enough air", [] {
            GameData d = full(); d.sky = {}; d.colony.startOxygen = 300; d.colony.startFood = 150; d.colony.start[Ice] = 44; d.colony.waterUse = 0;
            Sim s(d, {1, 0, true, true});
            const u32 g = build(s, "greenhouse"); s.step();
            CHECK(s.findBuilding(g)->running == Running::Saving);
            run(s, 60 * 12); CHECK(s.colony(0).wholeOxygen() >= 90 && s.colony(0).whole(Ice) < 44); // starts again before anyone is in danger
        }},
        {"needs: a greenhouse at a limit does not start and stop all the time", [] {
            // Saving ice with just enough air left; then with tanks and food store full
            for (const bool full_ : {false, true}) {
                GameData d = full(); d.sky = {}; d.colony.waterUse = 0; d.colony.start[Ice] = full_ ? 400 : 44;
                d.colony.startOxygen = full_ ? 500 : 300; d.colony.startFood = 150; if (full_) d.colony.foodUse = 0;
                Sim s(d, {1, 0, true, true});
                const u32 g = build(s, "greenhouse");
                int turns = 0, waits = 0; Running was = s.findBuilding(g)->running;
                const int minutes = 40;
                for (int i = 0; i < minutes * 60 * kTicksPerSecond; i++) {
                    s.step();
                    const Running now = s.findBuilding(g)->running;
                    turns += now != was; waits += now == (full_ ? Running::Full : Running::Saving); was = now;
                }
                std::printf("  %s: %d changes in %d minutes\n", full_ ? "stores full" : "saving ice", turns, minutes);
                CHECK(waits > 0 && turns >= 2 && turns < minutes * 4 && s.colony(0).people > 0);
            }
        }},
        {"ages: locked buildings, every condition, and the step up", [] {
            GameData d = full(); d.sky = {}; d.buildings[0].store = 5000; d.colony.start = {3000, 3000, 3000};
            for (auto& b : d.buildings) b.buildTicks = 20;
            Sim s(d, {1, 0, true});
            const Vec2i l = s.buildings()[0].pos;
            CHECK(s.canPlace(0, type("dome"), l) == Placing::Locked);
            send(s, CommandType::Place, {}, 0, place(s, type("solar"), l), type("dome"));
            CHECK(s.buildings().size() == 1);
            CHECK(s.canAdvance(0) == Sim::Blocked::Buildings);
            send(s, CommandType::Advance, {}); CHECK(!s.colony(0).advancing);
            for (int i = 0; i < 3; i++) { send(s, CommandType::Place, ids(s), 0, place(s, type("solar"), l), type("solar")); run(s, 40); }
            CHECK(s.colony(0).buildings == 3 && s.canAdvance(0) == Sim::Blocked::No);
            const i32 had = s.colony(0).whole(Metals);
            send(s, CommandType::Advance, {});
            CHECK(s.colony(0).whole(Metals) == had - d.ages[1].cost[Metals] && s.canAdvance(0) == Sim::Blocked::Busy);
            run(s, d.ages[1].ticks / 20 + 1);
            CHECK(s.colony(0).age == 1 && s.canPlace(0, type("dome"), l) != Placing::Locked);
            CHECK(s.canPlace(0, type("pad"), l) == Placing::Locked && s.canAdvance(0) == Sim::Blocked::Buildings);
        }},
        {"city age: opens with breathable air alone, and then with all the rest", [] {
            GameData d = full(); d.sky = {}; d.colony.waterUse = d.colony.foodUse = 0; d.buildings[0].store = 5000; d.colony.start = {3000, 3000, 3000};
            d.ages[4].buildings = 2; d.ages[4].techs = 0; d.ages[4].people = d.colony.startPeople;
            CHECK(d.ages.size() == 6 && d.ages[5].air == 1000 && d.ages[5].team); d.ages.resize(5); // only as far as the city
            CHECK(d.ages[4].air == 1000 && !d.ages[3].air);
            for (auto& b : d.buildings) b.age = 0;
            d.buildings[0].terraform = d.match.terraform; // a minute
            Sim s(d, {1, 0, true, true});
            CHECK(s.colony(0).age == 3 && !s.breathable() && s.canAdvance(0) == Sim::Blocked::Air); // a sandbox starts there
            build(s, "solar"); build(s, "solar"); run(s, 1);
            CHECK(!s.breathable() && s.canAdvance(0) == Sim::Blocked::Air);
            send(s, CommandType::Advance, {}); CHECK(!s.colony(0).advancing); // an order does not get round it
            CHECK(until(s, 70, [&] { return s.breathable(); }) && s.canAdvance(0) == Sim::Blocked::No);
            const i32 had = s.colony(0).whole(Metals);
            send(s, CommandType::Advance, {});
            CHECK(s.colony(0).whole(Metals) == had - d.ages[4].cost[Metals]);
            run(s, d.ages[4].ticks / 20 + 1);
            CHECK(s.colony(0).age == 4 && s.canAdvance(0) == Sim::Blocked::Last);
        }},
        {"city age: atmosphere plants stop at 100%, and free crew, power and ice", [] {
            GameData d = data(); d.colony.start = {900, 900, 900}; d.buildings[0].store = 5000; d.buildings[0].powerMake = 500; d.colony.arriveTicks = 1 << 28;
            d.match.terraform = 2; // one plant alone: two minutes
            Sim s(d, {1, 0, true, true});
            const u32 plant = build(s, "atmosphere"); run(s, 5);
            const BuildingType& t = d.buildings[type("atmosphere")];
            CHECK(plant && s.findBuilding(plant)->running == Running::Working && s.colony(0).crew == t.crew && s.colony(0).powerUse == t.powerUse && s.air() > 0);
            CHECK(s.canPlace(0, type("atmosphere"), s.buildings()[0].pos) != Placing::AirDone);
            CHECK(until(s, 200, [&] { return s.breathable(); }));
            run(s, 1);
            const i64 ice = s.colony(0).stock[Ice];
            CHECK(s.findBuilding(plant)->running == Running::Resting && s.colony(0).crew == 0 && s.colony(0).powerUse == 0);
            run(s, 30);
            CHECK(s.colony(0).stock[Ice] == ice && s.breathable());
            const size_t n = s.buildings().size();
            CHECK(s.canPlace(0, type("atmosphere"), place(s, type("solar"), s.buildings()[0].pos)) == Placing::AirDone);
            send(s, CommandType::Place, {}, 0, place(s, type("solar"), s.buildings()[0].pos), type("atmosphere"));
            CHECK(s.buildings().size() == n);
            send(s, CommandType::Demolish, {}, plant); CHECK(s.buildings().size() == n - 1);
        }},
        {"city age: every study does what it says", [] {
            GameData d = data(); d.colony.start = {4000, 4000, 4000}; d.buildings[0].store = 90000; d.buildings[0].powerMake = 900; d.colony.arriveTicks = 1 << 20;
            for (auto& t : d.techs) t.ticks = 20;
            const auto id = [&](const char* n) { for (size_t i = 0; i < d.techs.size(); i++) if (d.techs[i].id == n) return i; throw std::runtime_error(n); };
            { Sim old(d, {1, 0, true, true}); build(old, "lab"); old.step(); CHECK(old.canResearch(0, id("tall")) == Sim::Blocked::Age && old.canResearch(0, id("crops")) == Sim::Blocked::No); }
            for (auto& t : d.techs) t.age = 0, t.withdrawn = false;
            Sim s(d, {1, 0, true, true}); build(s, "lab"); build(s, "dome"); build(s, "pad"); run(s, 1);
            const auto study = [&](const char* n) { send(s, CommandType::Research, {}, u32(id(n))); run(s, 3); return s.colony(0).has(id(n)); };
            const auto coming = [&] { const i32 a = s.colony(0).arriving; s.step(); return s.colony(0).arriving - a; };
            const BuildingType& dome = d.buildings[type("dome")];
            CHECK(s.colony(0).housing == d.buildings[0].housing + dome.housing && s.beds(0, dome) == dome.housing);
            const i32 before = coming(), load = s.loadSize(s.units()[0]);
            CHECK(before > 0);
            CHECK(study("tall") && s.beds(0, dome) == dome.housing * 3 / 2 && s.colony(0).housing == d.buildings[0].housing + dome.housing * 3 / 2);
            CHECK(study("schools") && coming() == before * 3 / 2);
            CHECK(study("tippers") && s.loadSize(s.units()[0]) == load * 3 / 2);
            CHECK(study("highways") && s.colony(0).perks[PSpeed] == 20);
            CHECK(study("machines") && s.colony(0).perks[PFood] == 50);
            CHECK(study("carts") && s.loadSize(s.units()[0]) == load * 2); // it adds to the earlier one
        }},
        {"city age: air scrubbers are no use once oxygen is free", [] {
            GameData d = data(); d.colony.start = {900, 900, 900}; d.buildings[0].store = 5000;
            for (auto& t : d.techs) { t.age = 0; t.after = -1; }
            size_t scrub = 0; while (d.techs[scrub].id != "scrubbers") scrub++;
            GameData e = d; e.buildings[0].terraform = e.match.terraform * 4;
            Sim thin(d, {1, 0, true, true}), open(e, {1, 0, true, true});
            build(thin, "lab"); build(open, "lab"); run(thin, 20); run(open, 20);
            CHECK(open.breathable() && thin.canResearch(0, scrub) == Sim::Blocked::No && open.canResearch(0, scrub) == Sim::Blocked::Needless);
            send(open, CommandType::Research, {}, u32(scrub)); CHECK(open.colony(0).tech < 0);
        }},
        {"research: needs a lab, an order and pays off", [] {
            GameData d = data();
            Sim s(d, {1, 0, true, true});
            const auto id = [&](const char* n) { for (size_t i = 0; i < d.techs.size(); i++) if (d.techs[i].id == n) return i; throw std::runtime_error(n); };
            CHECK(s.canResearch(0, id("alloys")) == Sim::Blocked::NoLab);
            const u32 lab = build(s, "lab"); build(s, "solar"); s.step();
            CHECK(s.findBuilding(lab)->running == Running::Resting && s.colony(0).powerUse == 0);
            CHECK(s.canResearch(0, id("seals")) == Sim::Blocked::After && s.canResearch(0, 99) == Sim::Blocked::Last);
            CHECK(s.canResearch(0, id("alloys")) == Sim::Blocked::No);
            send(s, CommandType::Research, {}, u32(id("alloys")));
            CHECK(s.canResearch(0, id("carts")) == Sim::Blocked::Busy);
            run(s, d.techs[id("alloys")].ticks / 20 + 1);
            CHECK(s.colony(0).has(id("alloys")) && s.colony(0).perks[PSpeed] == 20 && s.canResearch(0, id("alloys")) == Sim::Blocked::Known);
            send(s, CommandType::Move, {1}, 0, nearest(s, Metals).pos);
            i32 v = 0; for (int i = 0; i < 100; i++) { s.step(); v = std::max(v, s.find(1)->speed); }
            CHECK(v > d.units[0].speed * 115 / 100 && v <= d.units[0].speed * 120 / 100);
        }},
        {"garages build rovers up to the limit and give the money back", [] {
            GameData d = data(); d.buildings[0].store = 5000; d.colony.start = {3000, 3000, 3000}; d.colony.roverMost = 9;
            Sim s(d, {1, 0, true, true});
            build(s, "solar"); const u32 g = build(s, "garage");
            const i32 had = s.colony(0).whole(Metals);
            for (int i = 0; i < 6; i++) send(s, CommandType::Train, {}, g);
            CHECK(s.findBuilding(g)->queue == 3 && s.colony(0).whole(Metals) == had - 3 * d.colony.roverCost[Metals]);
            run(s, d.colony.roverTicks / 20 + 1);
            CHECK(s.units().size() == 7 && s.find(7) && s.terrain().passableAt(s.find(7)->pos));
            send(s, CommandType::Gather, {7}, nearest(s, Metals).id); run(s, 5); CHECK(s.find(7)->work.job == Job::Gather);
            send(s, CommandType::Demolish, {}, g);
            CHECK(s.colony(0).whole(Metals) == had - d.colony.roverCost[Metals] + d.buildings[type("garage")].cost[Metals] / 2);
        }},
        {"a whole opening played by commands: three days, storms and two ages with nobody lost", [] {
            int good = 0;
            for (u64 seed : {1, 4, 7}) {
                Sim s(full(), {seed, 0, true});
                send(s, CommandType::Gather, {1, 2}, nearest(s, Regolith).id); send(s, CommandType::Gather, {3, 4}, nearest(s, Metals).id); send(s, CommandType::Gather, {5, 6}, nearest(s, Ice).id);
                const char* order[] = {"solar", "greenhouse", "solar", "battery", "+", "garage", "rover", "rover", "solar", "battery", "dome", "extractor", "rover", "rover", "solar", "lab", "refinery", "battery", "greenhouse", "solar", "+", "battery", "pad", "solar"};
                size_t next = 0; int lost = 0, storms = 0, aged[4] = {}, why[kNeeds] = {}; i32 low = 1000;
                for (int t = 0; t < 1740; t++) {
                    run(s, 1);
                    for (auto& e : s.takeEvents()) { if (e.type == EventType::Lost) { lost++; why[e.detail]++; } storms += e.type == EventType::StormBegan; if (e.type == EventType::AgeReached) aged[e.detail] = t; }
                    low = std::min(low, s.colony(0).speed);
                    if (s.colony(0).age && s.colony(0).tech < 0 && next > 15 && (s.colony(0).techCount() < 2 || s.colony(0).age > 1)) for (size_t i = 0; i < full().techs.size(); i++) if (s.canResearch(0, i) == Sim::Blocked::No) { send(s, CommandType::Research, {}, u32(i)); break; }
                    if (t % 20 == 0) { // idle rovers, and one from what is plentiful, go to what is scarcest
                        Resource low3 = Ice, high = Ice;
                        for (Resource r : {Regolith, Metals}) { if (s.colony(0).whole(r) < s.colony(0).whole(low3)) low3 = r; if (s.colony(0).whole(r) > s.colony(0).whole(high)) high = r; }
                        for (auto& u : s.units()) if (u.work.job == Job::None || (s.colony(0).whole(high) > 200 && u.work.job == Job::Gather && u.work.deposit && s.findDeposit(u.work.deposit)->kind == high && !u.work.cargo)) { send(s, CommandType::Gather, {u.id}, nearest(s, low3).id); break; }
                    }
                    if (t % 20 == 10 && s.find(1)->work.job != Job::Build && s.find(2)->work.job != Job::Build) // what a meteor broke
                        for (auto& b : s.buildings()) if (!b.done) { send(s, CommandType::Build, {1, 2}, b.id); break; }
                    if (next >= std::size(order)) continue;
                    if (order[next][0] == '+') { if (s.canAdvance(0) == Sim::Blocked::No) { send(s, CommandType::Advance, {}); next++; } continue; }
                    if (!std::strcmp(order[next], "rover")) {
                        for (auto& b : s.buildings()) if (s.typeOf(b).garage && b.done) { const int q = b.queue; const u32 g = b.id; send(s, CommandType::Train, {}, g); if (s.findBuilding(g)->queue > q) next++; break; }
                        continue;
                    }
                    
                    const u8 b = type(order[next]);
                    if (full().buildings[b].age > s.colony(0).age) continue;
                    bool pay = true; for (int r = 0; r < kResources; r++) pay &= s.colony(0).whole(Resource(r)) >= full().buildings[b].cost[size_t(r)];
                    if (!pay) continue;
                    const size_t n = s.buildings().size();
                    const Vec2i at = place(s, b, s.buildings()[0].pos);
                    if (full().buildings[b].onIce && s.canPlace(0, b, at) == Placing::TooFar) { // a storage on the way joins it up
                        const Building* from = &s.buildings()[0];
                        for (auto& o : s.buildings()) if (dist2(o.pos, at) < dist2(from->pos, at)) from = &o;
                        if (!from->done) continue;
                        const Vec2i d = normalize(at.x - from->pos.x, at.y - from->pos.y);
                        const u8 st = type("storage");
                        send(s, CommandType::Place, {1, 2}, 0, place(s, st, {from->pos.x + d.x * 30 / 16, from->pos.y + d.y * 30 / 16}), st);
                        continue;
                    }
                    send(s, CommandType::Place, {1, 2}, 0, at, b);
                    next += s.buildings().size() > n;
                }
                const Colony& c = s.colony(0);
                std::printf("  map %d: %zu of %zu steps, Outpost at %d s, Colony at %d s, %d people (%d lost: %d air %d water %d food %d cold), %d storms, slowest power %d, %d studied, oxygen %d (%+d), food %d (%+d), stock %d/%d/%d\n", int(seed), next, std::size(order), aged[1], aged[2], c.people, lost, why[0], why[1], why[2], why[3], storms, low, c.techCount(), c.wholeOxygen(), c.oxygenMake - c.oxygenUse, c.wholeFood(), c.foodMake - c.foodUse, c.whole(Ice), c.whole(Regolith), c.whole(Metals));
                good += c.age >= 2 && !lost && storms >= 2 && c.people >= 10;
            }
            CHECK(good == 3);
        }},
        {"drones: bring loads home by themselves, go on to the next deposit, and nothing is lost", [] {
            const GameData d = quick();
            Sim s(d, {1, 0, true, true});
            drones(s, 3);
            const auto who = flying(s);
            CHECK(who.size() == 3 && s.units().size() == ids(s).size());
            Deposit first{}; const Vec2i home = s.buildings()[0].pos; // the nearest with another of its kind not far from it: they look 200 m around
            for (auto& a : s.deposits()) for (auto& b : s.deposits()) if (a.id != b.id && a.kind == b.kind && dist(a.pos, b.pos) < 190 * kMetre && (!first.id || dist2(a.pos, home) < dist2(first.pos, home))) first = a;
            CHECK(first.id);
            const Resource kind = first.kind;
            const i64 before = total(s, kind); const i32 had = s.colony(0).whole(kind);
            send(s, CommandType::Gather, who, first.id);
            CHECK(until(s, 90, [&] { return s.find(who[0])->work.cargo == d.colony.droneLoad; }));
            CHECK(until(s, 200, [&] { return s.colony(0).whole(kind) >= had + 6 * d.colony.droneLoad; }));
            bool out = false;
            const bool empty = until(s, 9000, [&] { for (UnitId i : who) out |= s.find(i)->work.boarding > 0; return s.findDeposit(first.id)->amount == 0; });
            CHECK(empty && !out && total(s, kind) == before);
            CHECK(until(s, 200, [&] { for (UnitId i : who) if (s.find(i)->work.deposit == first.id || s.find(i)->work.job != Job::Gather) return false; return true; }));
            CHECK(total(s, kind) == before);
        }},
        {"drones: fly straight over blocked ground, and rovers do not notice them", [] {
            const GameData d = quick();
            int over = 0;
            for (u64 seed : {1, 4, 9}) {
                Sim s(d, {seed, 0, true, true}), bare(d, {seed, 0, true, true});
                drones(s, 5);
                build(bare, "dronepad"); run(bare, 15); while (bare.tick() < s.tick()) bare.step();
                const auto who = flying(s);
                // The nearest place no rover can reach
                Vec2i goal{-1, -1}; const Vec2i home = s.buildings()[0].pos;
                for (i32 i = 0; i < kCells * kCells; i++) if (s.terrain().region(i) != s.terrain().mainRegion()) { const Vec2i p = Terrain::cellCentre(i); if (dist(p, home) > 90 * kMetre && (goal.x < 0 || dist2(p, home) < dist2(goal, home))) goal = p; }
                CHECK(goal.x >= 0);
                const int away = dist(s.find(who[0])->pos, goal);
                send(s, CommandType::Move, who, 0, goal); send(bare, CommandType::Move, {}, 0, goal);
                int t = 0; bool field = false;
                while (t++ < 60 * 20) { bool up = false; for (UnitId i : who) { const Unit& u = *s.find(i); up |= u.state == UnitState::Moving; field |= u.field != nullptr; over += !s.terrain().passableAt(u.pos); } if (!up) break; s.step(); }
                std::printf("  map %d: %d m in %.1f s\n", int(seed), away / kMetre, t / 20.0);
                CHECK(!field && t < 60 * 20 && t / 20.0 < away / double(d.units[d.drone()].speed * 20) * 1.5 + 4);
                CHECK(dist(s.find(who[0])->pos, goal) < 2 * kMetre);
                for (size_t a = 0; a < who.size(); a++) for (size_t b = 0; b < a; b++) CHECK(dist(s.find(who[a])->pos, s.find(who[b])->pos) > 4 * kMetre);
                // Rovers cross the hovering crowd exactly as if it were not there
                while (bare.tick() < s.tick()) bare.step();
                const Vec2i to{home.x + 60 * kMetre, home.y + 40 * kMetre};
                send(s, CommandType::Move, {1, 2, 3}, 0, to); send(bare, CommandType::Move, {1, 2, 3}, 0, to);
                send(s, CommandType::Move, who, 0, to); bare.step();
                bool same = true;
                for (int i = 0; i < 800; i++) { s.step(); bare.step(); for (UnitId k = 1; k <= 6; k++) same &= s.find(k)->pos == bare.find(k)->pos; }
                CHECK(same);
            }
            CHECK(over > 20);
        }},
        {"drones: a storm keeps them down, loses no load, and they go on by themselves", [] {
            GameData d = full(); d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000; d.sky.firstStorm = 2400; d.sky.stormMin = d.sky.stormMax = 1200; d.sky.meteorFirst = 1000000;
            d.colony.start = {900, 900, 900}; d.buildings[0].store = 100000; d.colony.droneTicks = 20; for (auto& b : d.buildings) b.age = 0;
            int early = 0;
            for (u64 seed : {1, 4, 9}) {
                Sim s(d, {seed, 0, true, true});
                drones(s, 6);
                const auto who = flying(s);
                send(s, CommandType::Gather, {who[0], who[1], who[2], who[3], who[4]}, nearest(s, Regolith).id);
                const i64 before = total(s, Regolith);
                while (!s.storm()) s.step();
                s.step();
                for (UnitId i : who) CHECK(s.find(i)->grounded);
                run(s, 25);
                std::vector<Vec2i> at; for (UnitId i : who) at.push_back(s.find(i)->pos);
                const Vec2i goal{at[5].x + 30 * kMetre, at[5].y};
                send(s, CommandType::Move, {who[5]}, 0, goal);   // carried out later
                run(s, 10); CHECK(s.storm());
                for (size_t i = 0; i < who.size(); i++) { CHECK(s.find(who[i])->pos == at[i] && s.canLand(*s.find(who[i]), at[i])); early += dist(at[i], s.buildings()[0].pos) > 30 * kMetre; }
                CHECK(total(s, Regolith) == before);
                while (s.storm()) s.step();
                const i32 had = s.colony(0).whole(Regolith);
                run(s, 90);
                CHECK(s.colony(0).whole(Regolith) >= had + 5 * d.colony.droneLoad && total(s, Regolith) == before);
                CHECK(dist(s.find(who[5])->pos, goal) < 2 * kMetre && !s.find(who[5])->grounded);
            }
            std::printf("  %d of 18 waited out in the open\n", early);
        }},
        {"drones: cannot build or repair, and keep their work when told to", [] {
            GameData d = quick();
            Sim s(d, {1, 0, true});                              // no sandbox: buildings need work
            for (auto& b : d.buildings) b.buildTicks = 40;
            Sim t(d, {1, 0, true});
            send(t, CommandType::Place, {1, 2, 3}, 0, place(t, type("solar"), t.buildings()[0].pos), type("solar")); run(t, 40);
            send(t, CommandType::Place, {1, 2, 3}, 0, place(t, type("dronepad"), t.buildings()[0].pos), type("dronepad")); run(t, 60);
            const u32 pad = t.buildings().back().id; CHECK(t.buildings().back().done);
            for (int i = 0; i < 2; i++) { send(t, CommandType::Train, {}, pad); run(t, 5); }
            const auto who = flying(t); CHECK(who.size() == 2);
            send(t, CommandType::Gather, {who[0]}, nearest(t, Ice).id);
            send(t, CommandType::Place, who, 0, place(t, type("storage"), t.buildings()[0].pos), type("storage"));
            const u32 site = t.buildings().back().id; CHECK(!t.buildings().back().done);
            send(t, CommandType::Build, who, site); run(t, 40);
            CHECK(!t.findBuilding(site)->done && t.findBuilding(site)->progress == 0);
            CHECK(t.find(who[0])->work.job == Job::Gather && t.find(who[1])->work.job == Job::None);
            // Mixed: the rover builds, the drone digs on
            send(t, CommandType::Build, {1, who[0]}, site);
            CHECK(t.find(1)->work.job == Job::Build && t.find(who[0])->work.job == Job::Gather);
            CHECK(until(t, 60, [&] { return t.findBuilding(site)->done; }));
        }},
        {"drones: earn less than a rover nearby and more far away", [] {
            GameData d = quick();
            double nearShare = 0, farShare = 0; int nears = 0, fars = 0;
            for (u64 seed = 1; seed <= 4; seed++) {
                Sim base(d, {seed, 0, true, true});
                const Vec2i home = base.buildings()[0].pos;
                const Deposit* close = nullptr; std::vector<const Deposit*> some;
                for (auto& q : base.deposits()) { const i32 m = dist(q.pos, home) / kMetre; if (q.amount < 400) continue; if (!close || dist2(q.pos, home) < dist2(close->pos, home)) close = &q; if (m > 250 && m < 450 && some.size() < 4) some.push_back(&q); }
                some.push_back(close);
                for (const Deposit* q : some) {
                    double rate[2];
                    for (int fly = 0; fly < 2; fly++) {
                        Sim s(d, {seed, 0, true, true});
                        drones(s, 1);
                        const Resource k = q->kind; const i32 had = s.colony(0).whole(k);
                        send(s, CommandType::Gather, {fly ? flying(s)[0] : 1}, q->id);
                        run(s, 600); rate[fly] = (s.colony(0).whole(k) + s.units()[fly ? s.units().size() - 1 : 0].work.cargo / 2.0 - had) / 10;
                    }
                    std::printf("  map %d: %3d m, rover %.1f a minute, drone %.1f (%.0f%%)\n", int(seed), dist(q->pos, home) / kMetre, rate[0], rate[1], 100 * rate[1] / rate[0]);
                    (q == close ? nearShare : farShare) += rate[1] / rate[0]; (q == close ? nears : fars)++;
                }
            }
            nearShare /= nears; farShare /= std::max(1, fars);
            std::printf("  near %.0f%%, far %.0f%%\n", 100 * nearShare, 100 * farShare);
            CHECK(nearShare > 0.60 && nearShare < 0.80); CHECK(fars > 2 && farShare > 1);
        }},
        {"drones: limits, a price of their own, and slower loading when power is short", [] {
            GameData d = quick(); d.colony.droneMost = 3;
            Sim s(d, {1, 0, true, true});
            const u32 pad = build(s, "dronepad");
            const i32 metals = s.colony(0).whole(Metals);
            for (int i = 0; i < 8; i++) send(s, CommandType::Train, {}, pad);
            CHECK(s.fleet(0, true) == 3 && s.fleet(0, false) == 6 && s.colony(0).whole(Metals) == metals - 3 * d.colony.droneCost[Metals]);
            send(s, CommandType::Demolish, {}, pad); run(s, 1);
            CHECK(s.fleet(0, true) < 3);
            const auto low = [&](int fields) {
                Sim t(d, {1, 0, true, true});
                for (int i = 0; i < fields; i++) build(t, "solar");
                drones(t, 1); build(t, "refinery"); build(t, "refinery"); build(t, "garage"); build(t, "lab");
                const auto who = flying(t); send(t, CommandType::Gather, who, nearest(t, Ice).id);
                CHECK(until(t, 60, [&] { return t.find(who[0])->work.phase == Phase::Load && t.find(who[0])->work.timer > 0; }));
                int n = 0; while (t.find(who[0])->work.phase == Phase::Load && n < 9000) { t.step(); n++; }
                return std::pair{t.colony(0).speed, n};
            };
            const auto rich = low(5), poor = low(0);
            std::printf("  loads in %d steps at %d, in %d at %d\n", rich.second, rich.first, poor.second, poor.first);
            CHECK(rich.first == 1000 && poor.first < 1000 && poor.second > rich.second * 11 / 10);
        }},
    }, argc, argv);
}
