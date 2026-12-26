// Gathering, building, power, oxygen and people.
#include "check.h"
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <chrono>
#include <stdexcept>
using namespace rf;

static const GameData& data() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static double ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }
static u8 type(const char* id) { for (size_t i = 0; i < data().buildings.size(); i++) if (data().buildings[i].id == id) return static_cast<u8>(i); throw std::runtime_error(id); }
static std::vector<UnitId> ids(const Sim& s, size_t n = 9999) { std::vector<UnitId> v; for (auto& u : s.units()) if (v.size() < n) v.push_back(u.id); return v; }
static void send(Sim& s, CommandType t, std::vector<UnitId> who, u32 object = 0, Vec2i p = {}, u8 b = 0) {
    Command c; c.tick = s.tick(); c.type = t; c.units = std::move(who); c.object = object; c.target = p; c.building = b; s.queue(c); s.step();
}
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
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
        if (ok >= Placing::Ice) return {};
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
    Sim s(data(), {3, 12, true});
    Rng r{5};
    for (int t = 0; t < 3600; t++) {
        if (t % 50 == 5) {
            Command c; c.tick = s.tick();
            c.type = static_cast<CommandType>(r.range(1, 6));
            for (auto& u : s.units()) if (r.range(0, 2) == 0) c.units.push_back(u.id);
            const Vec2i b = s.buildings()[0].pos;
            c.target = {b.x + r.range(-60, 60) * kMetre, b.y + r.range(-60, 60) * kMetre};
            c.object = c.type == CommandType::Gather ? u32(r.range(0, 4)) : u32(r.range(0, i32(s.buildings().size()) + 1));
            c.building = static_cast<u8>(r.range(0, 8)); c.turn = static_cast<u8>(r.range(0, 5));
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
            CHECK(near == 3); CHECK(all >= 20);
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
            for (int i = 0; i < 4000 && !(s.find(1)->work.cargo && s.find(2)->work.cargo); i++) s.step();
            send(s, CommandType::Stop, {1, 2});
            run(s, 20);
            CHECK(s.find(1)->work.cargo == 10 && s.colony(0).whole(Metals) == had);
            send(s, CommandType::Build, {1, 2, 3}, 1);
            run(s, 40);
            CHECK(s.colony(0).whole(Metals) == had + 20 && total(s, Metals) == all);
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
            run(s, 100);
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
            int out = 0, lost = 0, came = 0; for (auto& e : s.takeEvents()) { out += e.type == EventType::OxygenOut; lost += e.type == EventType::Lost; came += e.type == EventType::Arrived; }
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
        {"a whole opening played by commands: self-sufficient within ten minutes", [] {
            int good = 0;
            for (u64 seed : {1, 4, 7}) {
                Sim s(data(), {seed, 0, true});
                send(s, CommandType::Gather, {1, 2}, nearest(s, Regolith).id); send(s, CommandType::Gather, {3, 4}, nearest(s, Metals).id); send(s, CommandType::Gather, {5, 6}, nearest(s, Ice).id);
                const char* order[] = {"solar", "greenhouse", "storage", "solar", "refinery"};
                size_t next = 0;
                for (int t = 0; t < 600; t++) {
                    run(s, 1);
                    if (next >= std::size(order)) continue;
                    const u8 b = type(order[next]);
                    bool pay = true; for (int r = 0; r < kResources; r++) pay &= s.colony(0).whole(Resource(r)) >= data().buildings[b].cost[size_t(r)];
                    if (!pay) continue;
                    const size_t n = s.buildings().size();
                    send(s, CommandType::Place, {1, 2}, 0, place(s, b, s.buildings()[0].pos), b);
                    next += s.buildings().size() > n;
                }
                const Colony& c = s.colony(0);
                std::printf("  map %d: %zu of 5 built, %d people, oxygen %d (%+d a minute), power %d of %d kW, stock %d/%d/%d\n", int(seed), next, c.people, c.wholeOxygen(), c.oxygenMake - c.oxygenUse, c.powerUse, c.powerMake, c.whole(Ice), c.whole(Regolith), c.whole(Metals));
                good += next == 5 && c.people == 4 && c.oxygenMake >= c.oxygenUse;
            }
            CHECK(good == 3);
        }},
    }, argc, argv);
}
