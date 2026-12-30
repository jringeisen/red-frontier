// Rivals, fog of war, key sites, winning and losing.
#include "check.h"
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <set>
#include <future>
#include <mutex>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static GameData sleepy() { GameData d = full(); for (auto& l : d.match.levels) l.thinkTicks = 1 << 30; d.sky = {}; return d; } // rivals that never decide anything
static SimConfig cfg(u64 seed, i32 rivals, i32 level = 1, bool watch = false) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.level = level; c.watch = watch; return c; }
static void send(Sim& s, u8 player, CommandType t, std::vector<UnitId> who, u32 object = 0, Vec2i p = {}, u8 b = 0) {
    Command c; c.tick = s.tick(); c.player = player; c.type = t; c.units = std::move(who); c.object = object; c.target = p; c.building = b; s.queue(c); s.step();
}
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static std::vector<UnitId> of(const Sim& s, u8 p, size_t n = 99) { std::vector<UnitId> v; for (auto& u : s.units()) if (u.owner == p && v.size() < n) v.push_back(u.id); return v; }
static Vec2i home(const Sim& s, u8 p) { for (auto& b : s.buildings()) if (b.owner == p && b.type == 0) return b.pos; throw std::runtime_error("no lander"); }
static bool until(Sim& s, int seconds, const std::function<bool()>& f) { for (int i = 0; i < seconds * kTicksPerSecond; i++) { if (f()) return true; s.step(); } return f(); }

int main(int argc, char** argv) {
    return runTests({
        {"landing: every colony gets a fair start on every map", [] {
            for (u64 seed = 1; seed <= 16; seed++) {
                Sim s(full(), cfg(seed, 3)), alone(full(), {seed, 0, true});
                CHECK(s.players() == 4 && s.sites().size() == size_t(full().match.sites));
                CHECK(s.terrain().heights() == alone.terrain().heights() && home(s, 0) == home(alone, 0)); // the player's own start does not change
                for (u8 p = 0; p < 4; p++) {
                    CHECK(of(s, p).size() == 6 && s.colony(p).people == 4);
                    for (u8 q = 0; q < p; q++) CHECK(dist(home(s, p), home(s, q)) > 150 * kMetre);
                    for (auto& u : s.units()) if (u.owner == p) CHECK(dist(u.pos, home(s, p)) < 70 * kMetre && s.terrain().passableAt(u.pos));
                    for (int r = 0; r < kResources; r++) { bool near = false; for (auto& d : s.deposits()) near = near || (d.kind == r && s.explored(p, d.pos) && dist(d.pos, home(s, p)) < 125 * kMetre); CHECK(near); }
                }
                for (auto& k : s.sites()) for (auto& b : s.buildings()) CHECK(dist(k.pos, b.pos) > 100 * kMetre);
            }
        }},
        {"jams: in a busy base nobody at work stays stuck", [] {
            i32 worst = 0;
            std::vector<std::future<void>> games; std::mutex m;
            for (u64 seed : {1, 2, 4, 7}) games.push_back(std::async(std::launch::async, [&, seed] {
                Sim s(full(), cfg(seed, 2, 2, true));
                i32 most = 0;
                for (int i = 0; i < 1500 * kTicksPerSecond; i++) { s.step(); for (auto& u : s.units()) if (u.work.job != Job::None && u.state == UnitState::Moving) most = std::max(most, u.stuckTicks); }
                const std::lock_guard lock(m);
                std::printf("  map %d: longest %d s\n", int(seed), most / kTicksPerSecond);
                worst = std::max(worst, most);
            }));
            for (auto& g : games) g.get();
            CHECK(worst < 40 * kTicksPerSecond);
        }},
        {"same match twice gives the same result, and a golden one", [] {
            u64 h[2];
            for (u64& v : h) { Sim s(full(), cfg(4, 3, 2, true)); run(s, 600); v = s.hash(); }
            std::printf("  hash %016llx\n", static_cast<unsigned long long>(h[0]));
            CHECK(h[0] == h[1]);
            CHECK(h[0] == RF_GOLDEN_MATCH);
        }},
        {"routes worked out together equal routes worked out one by one", [] {
            const Terrain t = Terrain::generate(3, full().world);
            FlowFieldCache many;
            std::vector<i32> goals;
            for (i32 i = 0; i < 24; i++) goals.push_back(t.nearestInRegion({(60 + i * 37) * kMetre, (900 - i * 31) * kMetre}, t.mainRegion()));
            many.prepare(t, goals);
            for (i32 g : goals) { const FlowField one(t, g); const auto f = many.get(t, g); bool same = f->goal() == g; for (i32 c = 0; c < kCells * kCells; c++) same = same && f->cost(c) == one.cost(c); CHECK(same); }
        }},
        {"fog: only what is near is known, and memory stays", [] {
            Sim s(sleepy(), cfg(1, 1));
            const Vec2i me = home(s, 0), other = home(s, 1);
            CHECK(s.visible(0, me) && !s.explored(0, other) && s.visible(1, other) && !s.explored(1, me));
            const Deposit* hidden = nullptr;
            for (auto& d : s.deposits()) if (!s.explored(0, d.pos)) hidden = &d;
            CHECK(hidden);
            send(s, 0, CommandType::Gather, {1}, hidden->id);
            CHECK(s.find(1)->work.job == Job::None && s.find(1)->state == UnitState::Idle);
            CHECK(s.canPlace(0, 1, hidden->pos) == Placing::Unseen); // says nothing about what is there
            send(s, 0, CommandType::Move, {1}, 0, other);
            CHECK(until(s, 200, [&] { return s.visible(0, other); }));
            send(s, 0, CommandType::Move, {1}, 0, me);
            CHECK(until(s, 200, [&] { return !s.visible(0, other); }) && s.explored(0, other));
        }},
        {"nobody can give orders to another colony", [] {
            Sim s(sleepy(), cfg(1, 1));
            const auto theirs = of(s, 1);
            u32 lander = 0; for (auto& b : s.buildings()) if (b.owner == 1) lander = b.id;
            const Vec2i was = s.find(theirs[0])->pos;
            send(s, 0, CommandType::Move, theirs, 0, home(s, 0)); run(s, 5);
            send(s, 0, CommandType::Demolish, {}, lander);
            send(s, 0, CommandType::Place, theirs, 0, home(s, 1), 1);
            CHECK(s.find(theirs[0])->pos == was && s.findBuilding(lander) && s.buildings().size() == 2);
            Command c; c.player = 9; c.type = CommandType::Advance; s.queue(c); s.step(); // no such colony
        }},
        {"key sites: most rovers claim, a tie holds, anyone can break it, holding all wins", [] {
            GameData d = sleepy();
            d.match.siteAge = 0; d.match.sites = 1; d.match.claimTicks = 100; d.match.holdTicks = 1 << 30;
            Sim s(d, cfg(1, 1));
            const Vec2i at = s.sites()[0].pos;
            CHECK(s.canPlace(0, 1, at) == Placing::Unseen);
            send(s, 0, CommandType::Move, {1}, 0, at);
            CHECK(until(s, 200, [&] { return s.sites()[0].owner == 0; }) && s.canPlace(0, 1, at) == Placing::KeySite);
            CHECK(s.colony(0).holding > 0 || (s.step(), s.colony(0).holding > 0));
            const auto r = of(s, 1);
            send(s, 1, CommandType::Move, {r[0]}, 0, at);
            CHECK(until(s, 200, [&] { return dist(s.find(r[0])->pos, at) < d.match.siteRadius; }));
            const i32 held = s.colony(0).holding;
            run(s, 10); CHECK(s.sites()[0].owner == 0 && s.colony(0).holding >= held + 200); // one each: no change
        }},
        {"key sites: a hold is broken by more rovers, and too early an age cannot claim", [] {
            GameData d = sleepy();
            d.match.siteAge = 1; d.match.sites = 1; d.match.claimTicks = 100; d.match.holdTicks = 1 << 30;
            d.ages[1].cost = {}; d.ages[1].buildings = d.ages[1].people = 0; d.ages[1].ticks = 1;
            Sim s(d, cfg(1, 1));
            const Vec2i at = s.sites()[0].pos;
            send(s, 0, CommandType::Move, {1}, 0, at);
            CHECK(until(s, 200, [&] { return s.find(1)->state == UnitState::Idle; }));
            run(s, 15); CHECK(s.sites()[0].owner == kNobody && s.sites()[0].claim == 0);
            send(s, 0, CommandType::Advance, {}); run(s, 7);
            CHECK(s.sites()[0].owner == 0);
            const auto r = of(s, 1, 2); // still in the first age
            send(s, 1, CommandType::Move, r, 0, at);
            CHECK(until(s, 260, [&] { return s.sites()[0].owner == kNobody; }) && s.colony(0).holding == 0);
            run(s, 20); CHECK(s.sites()[0].owner == kNobody);
        }},
        {"winning: people, terraforming and key sites each end the match once", [] {
            for (int how = 0; how < 3; how++) {
                GameData d = sleepy();
                if (how == 0) d.match.people = 4;
                if (how == 1) { d.match.terraform = 1; d.buildings[0].terraform = 6; }
                if (how == 2) { d.match.siteAge = 0; d.match.claimTicks = 20; d.match.holdTicks = 40; d.match.siteRadius = 60 * kMetre; }
                Sim s(d, cfg(1, 1));
                if (how == 2) for (size_t i = 0; i < s.sites().size(); i++) send(s, 0, CommandType::Move, {UnitId(i + 1)}, 0, s.sites()[i].pos);
                CHECK(until(s, 300, [&] { return s.result().how != Win::None; }));
                CHECK(s.result().winner == 0 && s.result().how == (how == 0 ? Win::People : how == 1 ? Win::Terraform : Win::Sites));
                int over = 0;
                const u32 at = s.result().tick;
                run(s, 30);
                for (auto& e : s.takeEvents()) over += e.type == EventType::GameOver;
                CHECK(over == 1 && s.result().tick == at);
            }
        }},
        {"losing: one relief crew, then the colony is lost and the last one wins", [] {
            GameData d = sleepy();
            d.colony.grace = {20, 20, 20, 20}; d.colony.lossTicks = 10; d.colony.arriveTicks = 100; d.colony.startOxygen = 1;
            d.buildings[0].oxygenStore = 1; // nobody can last
            GameData e = d;
            Sim s(d, cfg(1, 0)); // alone: lost, and nobody wins
            CHECK(until(s, 300, [&] { return s.colony(0).out; }));
            CHECK(s.colony(0).reliefs == 1 && s.result().how == Win::None);
            const Vec2i was = s.find(1)->pos;
            send(s, 0, CommandType::Move, {1}, 0, {was.x + 40 * kMetre, was.y}); run(s, 5);
            CHECK(s.find(1)->pos == was); // no orders any more
            // Two colonies short of water: the one that brings ice lives and wins
            e = sleepy();
            e.match.relief = 0; e.colony.start[Ice] = 60; e.colony.waterUse = 6; e.colony.saveIce = 0;
            e.colony.grace = {1 << 30, 40, 1 << 30, 1 << 30}; e.colony.lossTicks = 10; e.colony.startOxygen = 400;
            Sim t(e, cfg(1, 1));
            const Deposit* ice = nullptr;
            for (auto& q : t.deposits()) if (q.kind == Ice && t.explored(0, q.pos) && (!ice || dist2(q.pos, home(t, 0)) < dist2(ice->pos, home(t, 0)))) ice = &q;
            send(t, 0, CommandType::Gather, of(t, 0), ice->id);
            CHECK(until(t, 300, [&] { return t.colony(1).out; }));
            CHECK(!t.colony(0).out && t.result().how == Win::Last && t.result().winner == 0);
        }},
        {"rivals easy: whole matches", [] { for (u64 seed : {4, 7}) { Sim s(full(), cfg(seed, 2, 0, true)); run(s, 2400); for (u8 p = 0; p < 3; p++) CHECK(s.colony(p).age >= 1 && !s.colony(p).out && s.colony(p).people >= 12); } }},
        {"rivals normal: a match has a winner", [] {
            Sim s(full(), cfg(7, 2, 1, true)); int lost = 0;
            CHECK(until(s, 80 * 60, [&] { return s.result().how != Win::None; }));
            for (auto& e : s.takeEvents()) lost += e.type == EventType::Lost;
            std::printf("  won by colony %d after %d min, %d people lost\n", s.result().winner, int(s.tick() / 1200), lost);
            CHECK(lost < 10);
        }},
        {"rivals hard: ahead of easy", [] {
            int grown[2] = {};
            std::vector<std::future<void>> games; std::mutex m; // separate matches side by side
            for (int l = 0; l < 2; l++) for (u64 seed : {1, 4, 7}) games.push_back(std::async(std::launch::async, [&, l, seed] { Sim s(full(), cfg(seed, 2, l * 2, true)); run(s, 2400); const std::lock_guard lock(m); for (u8 p = 0; p < 3; p++) grown[l] += s.colony(p).people * 2 + s.colony(p).buildings + s.colony(p).age * 10; }));
            for (auto& g : games) g.get();
            std::printf("  after 40 minutes: easy %d, hard %d\n", grown[0], grown[1]);
            CHECK(grown[1] > grown[0] * 11 / 10);
        }},
        {"match data: mistakes are named", [] {
            for (const char* bad : {"[goals]\npeople = 0\n", "[goals]\npeople = 5\nterraform = 5\nrelief = 0\n", "[rivals]\napart_m = 300\nplan = solar palace\n"}) {
                bool threw = false;
                try { GameData::parse("[rover]\nradius_cm=230\nspeed_cm_s=1100\naccel_cm_s2=900\nturn_deg_s=150\n", "[world]\nhill_height_cm=1\nplateau_height_cm=1\nplateau2_height_cm=1\ndune_height_cm=1\ncraters=1\ncrater_max_radius_cm=1000\nboulders=1\nmax_step_cm=100\n[start]\nrovers=1\n", "", "", "", "", bad); } catch (const std::runtime_error& e) { threw = std::string(e.what()).find("match.ini") != std::string::npos; }
                CHECK(threw);
            }
        }},
        {"drones: never claim, hold or contest a key site", [] {
            GameData d = sleepy();
            for (auto& b : d.buildings) b.age = 0;
            d.colony.start = {900, 900, 900}; d.buildings[0].store = 100000; d.colony.droneTicks = 20; d.match.siteAge = 0;
            Sim s(d, cfg(1, 1));
            u8 pad = 0; for (size_t i = 0; i < d.buildings.size(); i++) if (d.buildings[i].drones) pad = u8(i);
            const Vec2i at = home(s, 0); u32 id = 0;
            for (i32 r = 3; r < 20 && !id; r++) for (i32 y = -r; y <= r && !id; y++) for (i32 x = -r; x <= r && !id; x++) {
                const Vec2i p{at.x + x * 4 * kMetre, at.y + y * 4 * kMetre};
                if (s.canPlace(0, pad, p) != Placing::Ok) continue;
                Command c; c.tick = s.tick(); c.type = CommandType::Place; c.building = pad; c.target = p; c.units = of(s, 0); s.queue(c); s.step(); id = s.buildings().back().id;
            }
            CHECK(until(s, 200, [&] { return s.findBuilding(id)->done; }));
            for (int i = 0; i < 4; i++) { send(s, 0, CommandType::Train, {}, id); run(s, 3); }
            std::vector<UnitId> fly; for (auto& u : s.units()) if (s.flies(u)) fly.push_back(u.id);
            CHECK(fly.size() == 4);
            const Vec2i site = s.sites()[0].pos;
            send(s, 0, CommandType::Move, fly, 0, site); run(s, 90);
            CHECK(dist(s.find(fly[0])->pos, site) < 3 * kMetre && s.sites()[0].owner == kNobody);
            // One rover of the other colony is enough, whatever hovers there
            send(s, 1, CommandType::Move, {of(s, 1)[0]}, 0, {site.x + 5 * kMetre, site.y});
            CHECK(until(s, 200, [&] { return s.sites()[0].owner == 1; }));
            run(s, 60); CHECK(s.sites()[0].owner == 1);
        }},
        {"a team: shared sight, masts lit for all, nobody wins and nobody is lost", [] {
            SimConfig c = cfg(3, 2); c.humans = 3; c.team = true;
            GameData d = sleepy(); d.match.siteAge = 0; d.match.people = 3; d.match.holdTicks = 100; d.match.relief = 0; // a contest would be over at once
            Sim s(d, c);
            CHECK(s.team() && !s.contest() && s.players() == 3 && s.peopleOf(1) == 12);
            for (u8 p = 0; p < 3; p++) for (u8 q = 0; q < 3; q++) CHECK(s.visible(p, home(s, q)));
            // A mast stays lit, also when its rover has gone and others come in greater number
            const Vec2i site = s.sites()[0].pos;
            send(s, 0, CommandType::Move, {of(s, 0)[0]}, 0, site);
            CHECK(until(s, 300, [&] { return s.sites()[0].owner == 0; }) && s.sitesOf(2) == 1);
            for (u8 p = 0; p < 3; p++) CHECK(s.visible(p, site)); // all see what one rover sees
            send(s, 0, CommandType::Move, {of(s, 0)[0]}, 0, home(s, 0));
            send(s, 1, CommandType::Move, of(s, 1), 0, site);
            run(s, 240); CHECK(s.sites()[0].owner == 0);
            CHECK(s.result().how == Win::None);
            // Without air and food people die, but help always comes again
            bool empty = false, back = false;
            for (int i = 0; i < 90 * 60 * kTicksPerSecond && s.colony(2).reliefs < 3; i++) { s.step(); if (!s.colony(2).people) empty = true; else back = back || empty; CHECK(!s.colony(2).out); }
            CHECK(empty && back && s.colony(2).reliefs == 3 && s.result().how == Win::None);
            // Saved and loaded it is still a team
            Sim t = Sim::load(d, s.save());
            CHECK(t.team() && t.hash() == s.hash());
            run(t, 30); run(s, 30); CHECK(t.hash() == s.hash());
        }},
        {"helping: a rover brings a load to a partner and goes back, and helps to build", [] {
            SimConfig c = cfg(3, 1); c.humans = 2; c.team = true;
            const GameData d = sleepy();
            Sim s(d, c);
            const auto lander = [&](u8 p) { for (const Building& b : s.buildings()) if (b.owner == p && b.type == 0) return b.id; return 0u; };
            const auto give = [&](Sim& x, u8 p, UnitId u, u32 to, u8 kind) { Command o; o.tick = x.tick(); o.player = p; o.type = CommandType::Send; o.units = {u}; o.object = to; o.building = kind; x.queue(o); };
            const auto all = [&](Resource r) { i32 n = 0; for (u8 p = 0; p < 2; p++) n += s.colony(p).whole(r); for (const Unit& u : s.units()) if (u.work.cargoKind == r) n += u.work.cargo; return n; };
            const UnitId r = of(s, 0)[0];
            const i32 mine = s.colony(0).whole(Metals), theirs = s.colony(1).whole(Metals), sum = all(Metals), load = s.loadSize(*s.find(r));
            // Nonsense does nothing: to oneself, a supply that does not exist, somebody else's rover
            give(s, 0, r, lander(0), Metals); give(s, 0, r, lander(1), 9); give(s, 1, r, lander(0), Metals); give(s, 0, r, 9999, Metals);
            run(s, 1); CHECK(s.find(r)->work.job == Job::None);
            give(s, 0, r, lander(1), Metals);
            CHECK(until(s, 60, [&] { return s.find(r)->work.cargo == load; }) && s.colony(0).whole(Metals) == mine - load && s.colony(1).whole(Metals) == theirs);
            // Saved on the way, it still arrives
            Sim t = Sim::load(d, s.save()); CHECK(t.hash() == s.hash());
            i32 told = 0; (void)s.takeEvents();
            CHECK(until(s, 400, [&] { for (const Event& e : s.takeEvents()) if (e.type == EventType::Supplied) { CHECK(e.player == 1 && e.detail == Metals); told += i32(e.object); } return s.colony(1).whole(Metals) == theirs + load; }));
            for (const Event& e : s.takeEvents()) if (e.type == EventType::Supplied) told += i32(e.object);
            CHECK(told == load && all(Metals) == sum);
            while (t.tick() < s.tick()) t.step();
            CHECK(t.hash() == s.hash());
            CHECK(until(s, 400, [&] { return s.find(r)->work.job == Job::None; }) && dist(s.find(r)->pos, home(s, 0)) < 60 * kMetre); // and home again
            // Helping to build: the partner pays, my rover does the work and drives home
            const Vec2i there = home(s, 1);
            u8 stores = 0; for (u8 k = 1; k < d.buildings.size() && !stores; k++) if (d.buildings[k].dropOff) stores = k;
            for (i32 k = 0; k < 400; k++) { const Vec2i p{there.x + (k % 20 - 10) * 4 * kMetre, there.y + (k / 20 - 10) * 4 * kMetre}; if (s.canPlace(1, stores, p, false, 0) == Placing::Ok) { send(s, 1, CommandType::Place, {}, 0, p, stores); break; } }
            run(s, 1);
            u32 site = 0; for (const Building& b : s.buildings()) if (b.owner == 1 && !b.done) site = b.id;
            CHECK(site);
            send(s, 0, CommandType::Build, {r}, site);
            CHECK(until(s, 600, [&] { const Building* b = s.findBuilding(site); return b && b->done; }) && s.findBuilding(site)->owner == 1);
            CHECK(until(s, 400, [&] { return s.find(r)->work.job == Job::None; }) && dist(s.find(r)->pos, home(s, 0)) < 60 * kMetre);
            // Taken down while a load is on its way: it goes to the partner's nearest stores instead
            const i32 before = s.colony(1).whole(Metals);
            give(s, 0, r, site, Metals);
            CHECK(until(s, 90, [&] { return s.find(r)->work.cargo == load; }));
            send(s, 1, CommandType::Demolish, {}, site);
            CHECK(s.find(r)->work.job == Job::Haul && s.find(r)->work.building == lander(1));
            const i32 after = s.colony(1).whole(Metals); CHECK(after >= before);
            CHECK(until(s, 400, [&] { return s.colony(1).whole(Metals) == after + load; }));
            // Full stores: what does not fit comes back
            GameData small = d; small.buildings[0].store = theirs + 5;
            Sim f(small, c); const i32 sum2 = f.colony(0).whole(Metals);
            give(f, 0, r, lander(1), Metals); run(f, 1);
            CHECK(until(f, 900, [&] { return f.find(r)->work.job == Job::None; }) && f.colony(1).whole(Metals) == theirs + 5 && f.colony(0).whole(Metals) == sum2 - 5);
            // In a contest nobody can do either
            c.team = false; Sim x(d, c); const UnitId q = of(x, 0)[0];
            give(x, 0, q, lander(1), Metals); run(x, 2); CHECK(x.find(q)->work.job == Job::None);
        }},
        {"a team of computers: every settlement grows, and the masts are lit once", [] {
            SimConfig c = cfg(4, 2, 2, true); c.team = true;
            Sim s(full(), c);
            for (int i = 0; i < 60 * 60 * kTicksPerSecond && !(s.breathable() && s.sitesOf(0) == 3); i++) { s.step(); if (i % 1000 == 0) (void)s.takeEvents(); }
            std::printf("  after %u min: air %d, %d masts, people %d %d %d, ages %d %d %d\n", s.tick() / 1200, s.air(), s.sitesOf(0), s.colony(0).people, s.colony(1).people, s.colony(2).people, s.colony(0).age, s.colony(1).age, s.colony(2).age);
            CHECK(s.sitesOf(0) == 3 && s.result().how == Win::None);
            for (u8 p = 0; p < 3; p++) CHECK(!s.colony(p).out && s.colony(p).age >= 3 && s.colony(p).people > 12);
        }},
        {"drones: rivals build a pad, use them, and send them to build only once they have learned it", [] {
            int used = 0, most = 0;
            for (u64 seed : {4, 9}) {
                Sim s(full(), cfg(seed, 2, 2, true));
                std::set<UnitId> busy;
                for (int i = 0; i < 60 * 1200 && s.result().how == Win::None; i++) { s.step(); if (i % 20 == 0) for (auto& u : s.units()) if (s.flies(u)) { CHECK(u.work.job != Job::Build || s.skill(u.owner, PFlyers)); if (u.work.cargo) busy.insert(u.id); } }
                for (u8 p = 0; p < 3; p++) most = std::max(most, s.fleet(p, true));
                used += int(busy.size());
            }
            std::printf("  %d drones carried loads, at most %d in one colony\n", used, most);
            CHECK(used >= 4 && most <= full().match.levels[2].drones);
        }},
    }, argc, argv);
}
