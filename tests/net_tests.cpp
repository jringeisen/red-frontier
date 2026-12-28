// Shared matches: first over a pretend network that delays, then over a real one on this computer.
#include "check.h"
#include "net/session.h"
#include <algorithm>
#include <chrono>
#include <thread>
using namespace rf;
using At = Session::Phase;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }

// Packets take a random time, but stay in order
struct Air {
    struct Packet { u32 at; int to, from; NetEvent::What what; Bytes data; };
    u32 now = 0, least = 1, most = 1; // in rounds
    Rng rng{5};
    std::vector<Packet> flying;
    std::map<std::pair<int, int>, u32> last;
    void push(int from, int to, NetEvent::What w, Bytes b = {}) { u32& l = last[{from, to}]; l = std::max(l, now + u32(rng.range(i32(least), i32(most)))); flying.push_back({l, to, from, w, std::move(b)}); }
};
struct AirLink final : Link { // number 0 is the host
    Air& air; int me;
    AirLink(Air& a, int n) : air(a), me(n) { if (n) { air.push(n, 0, NetEvent::Joined); air.push(0, n, NetEvent::Joined); } }
    ~AirLink() override { if (me) air.push(me, 0, NetEvent::Left); else for (int i = 1; i < 6; i++) air.push(0, i, NetEvent::Left); }
    bool next(NetEvent& e) override {
        for (size_t i = 0; i < air.flying.size(); i++) if (Air::Packet& p = air.flying[i]; p.to == me && p.at <= air.now) {
            e = {p.what, me ? 0 : p.from, std::move(p.data)};
            air.flying.erase(air.flying.begin() + std::ptrdiff_t(i));
            return true;
        }
        return false;
    }
    void send(int peer, const Bytes& b) override { air.push(me, me ? 0 : peer, NetEvent::Data, b); }
    void drop(int peer) override { air.push(me, me ? 0 : peer, NetEvent::Left); }
};
// One computer: its session and its copy of the match, giving orders by itself
struct Computer {
    std::unique_ptr<Session> net;
    std::unique_ptr<Sim> sim;
    const GameData* data = &full();
    Rng rng{1};
    int orders = 0, stalled = 0;
    bool wild = false, calm = false;              // calm: gives no orders by itself
    std::map<u32, u64>* trace = nullptr;          // what the match was like after each turn
    void round(bool step = true, int most = 3) {
        net->poll();
        if (net->phase() == At::Loading && !sim) {
            SimConfig c; c.seed = net->setup().seed; c.colony = c.match = true; c.humans = int(net->people().size()); c.rivals = c.humans + net->setup().computers - 1; c.level = net->setup().level;
            if (net->setup().kept) { // as the game does it
                sim = std::make_unique<Sim>(Sim::load(*data, net->kept()));
                for (u8 p = 0; p < sim->players(); p++) if (const bool here = std::count(net->seats().begin(), net->seats().end(), p); here == sim->computer(p)) { Command o; o.type = CommandType::Handover; o.tick = sim->tick(); o.player = p; o.building = 1; o.object = here; sim->queue(o); }
                if (sim->tick() % kTurnTicks) sim->step();
            } else sim = std::make_unique<Sim>(*data, c);
            net->loaded();
        }
        if (!sim || !step) return;
        if (net->hosting() && !net->seal()) stalled++;
        std::vector<Command> t;
        for (int n = 0; n < most && net->take(t); n++) {
            for (Command& c : t) { c.tick = sim->tick(); sim->queue(c); }
            for (u32 i = 0; i < kTurnTicks; i++) sim->step();
            net->done(sim->tick(), sim->tick() % kCompareTicks ? 0 : sim->hash());
            if (trace) (*trace)[sim->tick()] = sim->hash();
        }
        if (!calm && net->phase() == At::Playing && rng.next() % 6 == 0) {
            Command c;
            c.player = 3; c.type = rng.next() % 3 ? CommandType::Move : CommandType::Gather; // the wrong player: must not matter
            for (const Unit& u : sim->units()) if (u.owner == net->me() && rng.next() % 2) c.units.push_back(u.id);
            c.target = {rng.range(0, kWorldSize - 1), rng.range(0, kWorldSize - 1)}; c.object = u32(rng.range(1, 30));
            net->order(c); orders++;
        }
    }
};
static std::vector<Computer> party(Air& air, int people) {
    std::vector<Computer> v(static_cast<size_t>(people));
    for (int i = 0; i < people; i++) { v[size_t(i)].net = std::make_unique<Session>(std::make_unique<AirLink>(air, i), i == 0, "Ann", full().digest(true)); v[size_t(i)].rng.state = u64(i) + 7; }
    for (int r = 0; r < 40; r++) { air.now++; for (Computer& c : v) c.round(); }
    return v;
}
static void play(Air& air, std::vector<Computer>& v, int rounds) { for (int r = 0; r < rounds; r++) { air.now++; for (Computer& c : v) if (c.net) c.round(); } }
static void settle(Air& air, std::vector<Computer>& v) { // everyone catches up, without new turns
    for (int r = 0; r < 60; r++) { air.now++; for (Computer& c : v) if (c.net) { c.net->poll(); std::vector<Command> t; while (c.net->take(t)) { for (Command& o : t) { o.tick = c.sim->tick(); c.sim->queue(o); } for (u32 i = 0; i < kTurnTicks; i++) c.sim->step(); c.net->done(c.sim->tick(), c.sim->tick() % kCompareTicks ? 0 : c.sim->hash()); } } }
}

int main(int argc, char** argv) {
    return runTests({
        {"lobby: joining, names, choices, leaving, full", [] {
            Air air;
            auto v = party(air, 5);
            CHECK(v[0].net->people() == (std::vector<std::string>{"Ann", "Ann 2", "Ann 3", "Ann 4"}));
            CHECK(v[3].net->people() == v[0].net->people() && v[3].net->me() == 3 && v[4].net->phase() == At::Over && v[4].net->why() == "That game is full");
            v[1].net.reset();
            play(air, v, 5);
            CHECK(v[0].net->people().size() == 3 && v[3].net->me() == 2 && v[2].net->me() == 1);
            v[0].net->change({77, 3, 2});
            play(air, v, 5);
            CHECK(v[2].net->setup().seed == 77 && v[2].net->setup().computers == 1 && v[2].net->setup().level == 2);
            v[0].net->begin();
            play(air, v, 30);
            CHECK(v[0].net->phase() == At::Playing && v[2].sim->players() == 4 && v[2].sim->computer(3) && !v[2].sim->computer(2));
            Session late(std::make_unique<AirLink>(air, 5), false, "Late", full().digest(true));
            for (int i = 0; i < 6; i++) { play(air, v, 1); late.poll(); }
            CHECK(late.phase() == At::Over && late.why() == "That match has already begun");
            CHECK(cleanName(" \x01""Bo\xc3\xa9 ") == "Bo" && cleanName("") == "Player" && cleanName("abcdefghijklmnopqrst").size() == 14);
        }},
        {"same match for four, however slow the network", [] {
            for (auto [lo, hi] : {std::pair{1u, 1u}, {1u, 9u}, {6u, 14u}}) {
                Air air; air.least = lo; air.most = hi;
                auto v = party(air, 4);
                v[0].net->change({9, 0, 1}); v[0].net->begin();
                play(air, v, 900);
                settle(air, v);
                int orders = 0; for (auto& c : v) orders += c.orders;
                CHECK(v[0].sim->tick() > 1200 && orders > 300);
                for (auto& c : v) CHECK(c.net->phase() == At::Playing && c.sim->tick() == v[0].sim->tick() && c.sim->hash() == v[0].sim->hash() && c.sim->save() == v[0].sim->save());
                bool drove = false; for (const Unit& u : v[0].sim->units()) if (u.owner == 2) drove = drove || u.order; CHECK(drove);
            }
        }},
        {"going on: a saved game, everybody gets back what was theirs", [] {
            SimConfig c; c.seed = 9; c.colony = c.match = true; c.humans = 3; c.rivals = 3; c.team = true;
            Sim s(full(), c);
            Command gone; gone.type = CommandType::Handover; gone.player = 2; gone.building = 1; s.queue(gone); // Cid had left before
            for (int i = 0; i < 2001; i++) s.step(); // an odd step
            CHECK(s.computer(2) && s.computer(3) && !s.computer(1) && savedByTeam(s.save()));
            const auto host = [&](Air& air, std::vector<Computer>& v) {
                v.resize(1);
                v[0].net = std::make_unique<Session>(std::make_unique<AirLink>(air, 0), true, "Bob", full().digest(true));
                v[0].net->resume({s.save(), {"Ann", "Bob", "Cid", ""}, 1, s.tick(), s.seed()});
            };
            const auto join = [&](Air& air, std::vector<Computer>& v, const char* name) {
                v.emplace_back(); v.back().rng.state = v.size() + 7;
                v.back().net = std::make_unique<Session>(std::make_unique<AirLink>(air, int(v.size()) - 1), false, name, full().digest(true));
                play(air, v, 8);
            };
            for (u32 slow : {1u, 9u}) {
                Air air; air.most = slow;
                std::vector<Computer> v; host(air, v);
                CHECK(v[0].net->me() == 1 && v[0].net->room() == 4);
                join(air, v, "Cid"); play(air, v, 30); join(air, v, "Dora"); play(air, v, 30);
                CHECK(v[1].net->me() == 2);                              // by name, although a computer had it
                CHECK(v[2].net->me() == 0);                              // somebody new: the place of who is missing
                v[2].net->choose(1); v[2].net->choose(9); play(air, v, 30);
                CHECK(v[2].net->me() == 0);                              // taken, or no such settlement
                v[2].net->choose(3); play(air, v, 30);
                CHECK(v[2].net->me() == 3 && v[1].net->seats() == (std::vector<u8>{1, 2, 3}) && v[1].net->homes()[0] == "Ann");
                v[0].net->change({5, 2, 1}); play(air, v, 30);
                CHECK(v[1].net->setup().seed == 9 && v[1].net->setup().computers == 0); // another map makes no sense
                v[0].net->begin(); play(air, v, 700); settle(air, v);
                CHECK(v[0].sim->tick() > s.tick() + 400);
                for (auto& o : v) CHECK(o.net->phase() == At::Playing && o.sim->tick() == v[0].sim->tick() && o.sim->hash() == v[0].sim->hash() && o.sim->save() == v[0].sim->save());
                CHECK(v[0].sim->computer(0) && !v[0].sim->computer(1) && !v[0].sim->computer(2) && !v[0].sim->computer(3));
                // Orders reach the settlement one sits in
                Command o; o.type = CommandType::Stop; for (const Unit& u : v[2].sim->units()) if (u.owner == 3) o.units.push_back(u.id);
                for (auto& x : v) x.calm = true;
                play(air, v, 30); o.type = CommandType::Gather; for (const Deposit& d : v[2].sim->deposits()) if (v[2].sim->explored(3, d.pos) && d.amount && !d.extractor) o.object = d.id;
                v[2].net->order(o); play(air, v, 60); settle(air, v);
                int digging = 0; for (const Unit& u : v[0].sim->units()) digging += u.owner == 3 && u.work.job == Job::Gather && u.work.deposit == o.object; CHECK(digging == int(o.units.size()));
                // Who leaves is replaced in the right settlement
                v[2].net.reset(); play(air, v, 200);
                CHECK(v[0].sim->computer(3) && !v[0].sim->computer(2) && v[1].sim->computer(3));
            }
            // A save bigger than one packet; and rubbish instead of one
            Air air; std::vector<Computer> v; host(air, v); v[0].net.reset(); air = {};
            v[0].net = std::make_unique<Session>(std::make_unique<AirLink>(air, 0), true, "Bob", full().digest(true));
            Bytes big(3'000'000); for (size_t i = 0; i < big.size(); i++) big[i] = u8(i * 7 + i / 251);
            v[0].net->resume({big, {"Bob", ""}, 0, 10, 9});
            Session guest(std::make_unique<AirLink>(air, 1), false, "Ann", full().digest(true)), third(std::make_unique<AirLink>(air, 2), false, "Cid", full().digest(true));
            const auto turn = [&] { for (int i = 0; i < 20; i++) { air.now++; v[0].net->poll(); guest.poll(); third.poll(); } };
            turn(); CHECK(guest.phase() == At::Lobby && third.phase() == At::Over && third.why() == "That game is full");
            v[0].net->begin(); turn(); CHECK(guest.phase() == At::Loading && guest.kept() == big);
        }},
        {"planting: a guest's moss grows on every computer", [] {
            GameData d = full();
            d.climate.at[SMoss] = 0; // it grows from the start
            Air air; air.most = 5;
            auto v = party(air, 3);
            for (auto& c : v) c.data = &d;
            v[0].net->begin(); play(air, v, 60);
            const Sim& mine = *v[1].sim;
            CHECK(v[1].net->me() == 1 && mine.stage(SMoss));
            Command c;
            c.type = CommandType::Plant; c.building = Moss; c.player = 2; // again the wrong player
            for (const Building& b : mine.buildings()) if (b.owner == 1) for (i32 y = -40; y <= 40 && !c.target.x; y += 8) for (i32 x = -40; x <= 40 && !c.target.x; x += 8)
                if (const Vec2i p{b.pos.x + x * kMetre, b.pos.y + y * kMetre}; mine.canPlant(1, Moss, p) == Placing::Ok) c.target = p;
            CHECK(c.target.x > 0);
            v[1].net->order(c);
            play(air, v, 60); settle(air, v);
            for (auto& o : v) { const Plant p = o.sim->plants()[size_t(Sim::squareOf(c.target))]; CHECK(p.kind == Moss && p.owner == 1 && o.sim->hash() == v[0].sim->hash()); }
        }},
        {"breathable air: linked games stay equal before, at and after 100%", [] {
            GameData d = full();
            d.buildings[0].terraform = d.match.terraform; // the landers alone make the air in a minute
            d.colony.startOxygen = 30; d.buildings[0].housing = 12; d.match.levels[1].drones = 1;
            for (auto [lo, hi] : {std::pair{1u, 3u}, {4u, 12u}}) {
                Air air; air.least = lo; air.most = hi;
                auto v = party(air, 3);
                std::map<u32, u64> seen[3];
                for (size_t i = 0; i < 3; i++) { v[i].data = &d; v[i].trace = &seen[i]; }
                v[0].net->change({9, 1, 1}); v[0].net->begin();
                const auto to = [&](auto f) { for (int r = 0; r < 9000 && !f(); r++) play(air, v, 1); return f(); };
                CHECK(to([&] { return v[0].sim && v[0].sim->air() > 800; }) && !v[0].sim->breathable() && v[0].sim->colony(1).oxygenUse > 0);
                CHECK(to([&] { return v[0].sim->breathable(); }));
                const u32 at = v[0].sim->tick();
                bool apart = false; // slow computers get there later, yet in the same step
                for (auto& c : v) apart = apart || !c.sim->breathable();
                CHECK(to([&] { return v[0].sim->tick() > at + 1500; }));
                for (int r = 0; r < 60; r++) { air.now++; v[0].round(); v[1].round(); v[2].round(false); } // one computer hangs
                CHECK(to([&] { return v[0].sim->tick() > at + 3000; }));
                settle(air, v);
                size_t same = 0, after = 0;
                for (const auto& [tick, hash] : seen[0]) for (int i = 1; i < 3; i++) if (const auto it = seen[i].find(tick); it != seen[i].end()) { CHECK(it->second == hash); same++; after += tick > at; }
                CHECK(same > 3000 && after > 1500);
                for (auto& c : v) {
                    CHECK(c.net->phase() == At::Playing && !c.net->parted() && c.sim->result().how == Win::Terraform && c.sim->save() == v[0].sim->save());
                    for (u8 p = 0; p < 4; p++) CHECK(c.sim->colony(p).oxygenUse == 0 && c.sim->colony(p).lack[NOxygen] == 0);
                }
                // Somebody leaves the city: the computer runs their colony, everywhere alike
                const u8 gone = v[1].net->me(), stays = v[2].net->me(); // on a slow network not always in the order they joined
                v[1].net.reset();
                play(air, v, 700); settle(air, v);
                CHECK(gone != stays && v[0].sim->computer(gone) && !v[0].sim->computer(stays) && v[0].net->phase() == At::Playing && v[0].sim->tick() == v[2].sim->tick() && v[0].sim->save() == v[2].sim->save());
                std::printf("  air ready at step %u%s, %zu moments compared, %zu of them later; step %u at the end\n", at, apart ? " on the host first" : "", same, after, v[0].sim->tick());
            }
        }},
        {"roads: linked games stay equal while two people lay and lift them", [] {
            GameData d = full();
            d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.colony.start = {900, 900, 900};
            BuildingType& lander = d.buildings[0]; lander.store = 2000; lander.sight = 200 * kMetre; lander.terraform = d.match.terraform * 100; d.match.people = 100000;
            Air air; air.least = 1; air.most = 6;
            auto v = party(air, 2);
            for (auto& c : v) { c.data = &d; c.calm = true; } // calm: they build nothing, which would take the place of roads
            v[0].net->change({9, 1, 1}); v[0].net->begin();
            const auto to = [&](auto f) { for (int r = 0; r < 9000 && !f(); r++) play(air, v, 1); return f(); };
            CHECK(to([&] { return v[0].sim && v[1].sim && v[0].sim->breathable() && v[1].sim->breathable(); }));
            const auto mine = [](const Sim& s, u8 p) { int n = 0; for (u8 o : s.roads()) n += o == p + 1; return n; };
            const auto ask = [&](Computer& c, u8 lay, int most) {
                for (i32 i = 0; i < Sim::kFog * Sim::kFog && most; i++) {
                    Command o; o.type = CommandType::Road; o.building = lay; o.target = {i % Sim::kFog * Sim::kFogCell + 5, i / Sim::kFog * Sim::kFogCell + 5};
                    if (c.sim->canRoad(c.net->me(), lay, o.target) == Placing::Ok) { c.net->order(o); most--; }
                }
            };
            for (Computer& c : v) ask(c, 1, 30);
            CHECK(to([&] { for (Computer& c : v) if (mine(*c.sim, 0) != 30 || mine(*c.sim, 1) != 30) return false; return true; }));
            for (Computer& c : v) ask(c, 0, 12);
            CHECK(to([&] { for (Computer& c : v) if (mine(*c.sim, 0) != 18 || mine(*c.sim, 1) != 18) return false; return true; }));
            settle(air, v);
            CHECK(!v[0].net->parted() && !v[1].net->parted() && v[0].sim->save() == v[1].sim->save());
        }},
        {"airports: linked games stay equal with planes, cargo and storms", [] {
            GameData d = full();
            u8 airport = 0; for (size_t i = 0; i < d.buildings.size(); i++) if (d.buildings[i].airport) airport = u8(i);
            CHECK(airport);
            d.sky.meteorGapMax = 0; d.sky.firstStorm = 200 * 20; d.sky.stormMin = d.sky.stormMax = 50 * 20; d.sky.gapMin = d.sky.gapMax = 100 * 20;
            d.colony.pipeRange = 500 * kMetre; d.colony.start = {2000, 2000, 2000}; d.colony.startPeople = 12; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0;
            BuildingType& lander = d.buildings[0]; lander.store = 9000; lander.housing = 60; lander.powerMake = 900; lander.foodStore = 5000; lander.sight = 2000 * kMetre;
            d.buildings[airport].age = 0; d.buildings[airport].buildTicks = 40; d.match.people = 100000;
            Air air; air.least = 1; air.most = 6;
            auto v = party(air, 2);
            for (auto& c : v) { c.data = &d; c.calm = true; }
            v[0].net->change({9, 1, 1}); v[0].net->begin();
            const auto to = [&](auto f) { for (int r = 0; r < 12000 && !f(); r++) play(air, v, 1); return f(); };
            CHECK(to([&] { return v[0].sim && v[1].sim && v[0].sim->tick() > 40 && v[1].sim->tick() > 40; }));
            for (Computer& c : v) {
                const u8 me = c.net->me(); const Sim& s = *c.sim; Vec2i home{}, at{-1, -1}; u8 turn = 0;
                for (const Building& b : s.buildings()) if (b.owner == me) home = b.pos;
                for (i32 r = 3; r < 90 && at.x < 0; r++) for (i32 y = -r; y <= r && at.x < 0; y++) for (i32 x = -r; x <= r && at.x < 0; x += std::abs(y) == r ? 1 : 2 * r) for (u8 t : {0, 1}) {
                    const Vec2i q{home.x + x * 4 * kMetre, home.y + y * 4 * kMetre};
                    if (at.x < 0 && q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.canPlace(me, airport, q, true, t) == Placing::Ok && s.canPlace(me, airport, q, false, t) == Placing::Ok) at = q, turn = t;
                }
                CHECK(at.x >= 0);
                Command o; o.type = CommandType::Place; o.building = airport; o.target = at; o.turn = turn; for (const Unit& u : s.units()) if (u.owner == me) o.units.push_back(u.id);
                c.net->order(o);
            }
            const auto port = [](const Sim& s, u8 p) { for (const Airfield& f : s.airfields()) if (const Building* b = s.findBuilding(f.building); b->owner == p) return b; return static_cast<const Building*>(nullptr); };
            CHECK(to([&] { for (Computer& c : v) for (u8 p : {0, 1}) if (const Building* b = port(*c.sim, p); !b || !b->done) return false; return true; }));
            for (Computer& c : v) { Command o; o.type = CommandType::Cargo; o.object = port(*c.sim, c.net->me())->id; o.building = c.net->me(); c.net->order(o); }
            const u32 until = v[0].sim->tick() + 8 * 60 * 20;
            CHECK(to([&] { return v[0].sim->tick() > until && v[1].sim->tick() > until; }));
            settle(air, v);
            for (Computer& c : v) for (u8 p : {0, 1}) { const Airfield* f = c.sim->airfield(port(*c.sim, p)->id); CHECK(f->cargo == p && f->was != NoFlight && c.sim->colony(p).people > 12); }
            CHECK(!v[0].net->parted() && !v[1].net->parted() && v[0].sim->save() == v[1].sim->save());
        }},
        {"marinas: linked games stay equal with boats, storms and somebody leaving", [] {
            GameData d = full();
            u8 marina = 0; for (size_t i = 0; i < d.buildings.size(); i++) if (d.buildings[i].id == "marina") marina = u8(i);
            CHECK(marina);
            d.climate.at = {}; d.climate.gapMin = 20 * 20; d.climate.gapMax = 40 * 20; d.climate.rainMin = d.climate.rainMax = 60 * 20; d.climate.warning = 40; d.climate.thunderPct = 50;
            d.climate.water = 1; d.water.full = 2; d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0;
            d.colony.pipeRange = 500 * kMetre; d.colony.start = {4000, 4000, 4000}; d.colony.startPeople = 12; d.colony.boatTicks = 100;
            BuildingType& lander = d.buildings[0]; lander.store = 9000; lander.housing = 12; lander.powerMake = 900; lander.foodStore = 5000; lander.sight = 2000 * kMetre;
            d.buildings[marina].age = 0; d.buildings[marina].buildTicks = 40; d.match.people = 100000;
            for (auto [lo, hi] : {std::pair{1u, 3u}, {4u, 12u}}) {
                Air air; air.least = lo; air.most = hi;
                auto v = party(air, 3);
                std::map<u32, u64> seen[3];
                for (size_t i = 0; i < 3; i++) { v[i].data = &d; v[i].trace = &seen[i]; }
                v[0].net->change({9, 1, 1}); v[0].net->begin();
                const auto to = [&](auto f) { for (int r = 0; r < 9000 && !f(); r++) play(air, v, 1); return f(); };
                const auto count = [](const Sim& s, u8 p, bool boats) { int n = 0; for (const Harbour& h : s.harbours()) if (const Building* b = s.findBuilding(h.building); b->owner == p) n += boats ? h.boats : b->done; return n; };
                CHECK(to([&] { if (!v[0].sim) return false; int n = 0; for (u8 l : v[0].sim->waterNow().lake) n += l; return n && n == int(v[0].sim->waterNow().lake.size()) * v[0].sim->waterPlan().steps(); }));
                const auto settleDown = [&](Computer& c) { // each player on their own copy, at the shore nearest to home
                    const Sim& s = *c.sim; const u8 me = c.net->me();
                    Vec2i home{}; for (const Building& b : s.buildings()) if (b.owner == me && !b.type) home = b.pos;
                    Command o; o.type = CommandType::Place; o.building = marina;
                    for (const Unit& u : s.units()) if (u.owner == me) o.units.push_back(u.id);
                    bool found = false;
                    for (i32 r = 3; r < 200 && !found; r++) for (i32 y = -r; y <= r && !found; y++) for (i32 x = -r; x <= r && !found; x += std::abs(y) == r ? 1 : 2 * r) {
                        o.target = {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre};
                        found = o.target.x > 0 && o.target.y > 0 && o.target.x < kWorldSize && o.target.y < kWorldSize && s.canPlace(me, marina, o.target, true) == Placing::Ok && s.canPlace(me, marina, o.target) == Placing::Ok;
                    }
                    CHECK(found); c.calm = true; c.net->order(o);
                };
                CHECK(to([&] {
                    if (air.now % 100 == 0) for (Computer& c : v) if (std::none_of(c.sim->buildings().begin(), c.sim->buildings().end(), [&](const Building& b) { return b.owner == c.net->me() && b.type == marina; })) settleDown(c); // the first time, or somebody else was quicker there
                    for (Computer& c : v) if (!count(*v[0].sim, c.net->me(), false)) return false;
                    return true;
                }));
                for (int k = 0; k < 2; k++) for (Computer& c : v) for (const Building& b : c.sim->buildings()) if (b.owner == c.net->me() && b.type == marina) { Command o; o.type = CommandType::Train; o.object = b.id; c.net->order(o); }
                for (Computer& c : v) c.calm = false;
                CHECK(to([&] { for (Computer& c : v) if (!count(*v[0].sim, c.net->me(), true)) return false; return true; }));
                bool thunder = false; int boats = 0;
                CHECK(to([&] { thunder = thunder || v[0].sim->thunder(); return thunder && !v[0].sim->thunder(); }));
                settle(air, v);
                size_t same = 0;
                for (const auto& [tick, hash] : seen[0]) for (int i = 1; i < 3; i++) if (const auto it = seen[i].find(tick); it != seen[i].end()) { CHECK(it->second == hash); same++; }
                for (auto& c : v) CHECK(!c.net->parted() && c.sim->save() == v[0].sim->save());
                for (const Harbour& h : v[0].sim->harbours()) boats += h.boats;
                v[1].net.reset(); play(air, v, 500); settle(air, v);
                CHECK(same > 1000 && boats >= 3 && v[0].net->phase() == At::Playing && v[0].sim->save() == v[2].sim->save());
                std::printf("  %zu marinas with %d boats, %zu moments compared, step %u at the end\n", v[0].sim->harbours().size(), boats, same, v[0].sim->tick());
            }
        }},
        {"breathable air: a version with the old rule is not let in", [] {
            Air other; auto host = party(other, 1);
            Air copy; Session s(std::make_unique<AirLink>(copy, 1), false, "Old", full().digest(true)); copy.now += 2; s.poll();
            Bytes hello; for (const auto& p : copy.flying) if (p.to == 0 && p.what == NetEvent::Data) hello = p.data;
            const auto greet = [&](u8 version) {
                Bytes h = hello; bool put = false;
                for (size_t i = 0; i + 4 <= h.size() && !put; i++) if (h[i] == u8(kProtocol) && !h[i + 1] && !h[i + 2] && !h[i + 3]) { h[i] = version; put = true; }
                CHECK(put);
                AirLink l(other, 2); l.send(0, h); play(other, host, 5);
                bool out = false; NetEvent e; while (l.next(e)) out = out || e.what == NetEvent::Left;
                return !out && host[0].net->people().size() == 2;
            };
            CHECK(!greet(2)); CHECK(greet(u8(kProtocol)));
        }},
        {"slow computer: the others wait, then go on", [] {
            Air air;
            auto v = party(air, 3);
            v[0].net->begin(); play(air, v, 30);
            const u32 t = v[0].sim->tick();
            for (int r = 0; r < 200; r++) { air.now++; v[0].round(); v[1].round(); v[2].round(false); }
            CHECK(v[0].sim->tick() <= t + (kMostBehind + 6) * kTurnTicks && v[0].net->slowest() == "Ann 3" && v[1].net->slowest() == "Ann 3" && v[0].stalled > 100);
            play(air, v, 60); settle(air, v);
            CHECK(v[0].net->slowest().empty() && v[0].sim->tick() > t + 100 && v[0].sim->hash() == v[2].sim->hash());
        }},
        {"leaving: the computer takes over in the same step everywhere", [] {
            Air air; air.most = 5;
            auto v = party(air, 4);
            v[0].net->begin(); play(air, v, 100);
            v[2].net.reset();
            play(air, v, 700); settle(air, v);
            CHECK(v[0].sim->computer(2) && !v[0].sim->computer(1) && v[0].sim->hash() == v[1].sim->hash() && v[0].sim->hash() == v[3].sim->hash());
            v[0].net.reset();
            play(air, v, 10);
            CHECK(v[1].net->phase() == At::Over && v[1].net->why() == "The host has left" && !v[1].net->parted());
        }},
        {"parted: games that differ are noticed", [] {
            Air air;
            auto v = party(air, 2);
            v[0].net->begin(); play(air, v, 30);
            Command c; c.tick = v[1].sim->tick(); c.player = 0; c.units = {1}; c.target = {5000, 5000};
            v[1].sim->queue(c); // something only this computer knows
            play(air, v, 120);
            CHECK(v[0].net->parted() && v[1].net->parted() && v[1].net->phase() == At::Over);
        }},
        {"strangers: other versions and nonsense do no harm", [] {
            Air air;
            auto v = party(air, 2);
            Session old(std::make_unique<AirLink>(air, 3), false, "Old", 1);
            for (int i = 0; i < 6; i++) { play(air, v, 1); old.poll(); }
            CHECK(old.phase() == At::Over && old.why() == "The host has another version of the game");
            v[0].net->begin(); play(air, v, 20);
            Rng r{3};
            AirLink noise(air, 4);
            for (int i = 0; i < 3000; i++) {
                Bytes b(size_t(r.next() % 60)); for (u8& x : b) x = u8(r.next() % 3 ? r.next() % 11 : r.next());
                noise.send(0, b);
                if (i % 20 == 0) play(air, v, 1);
            }
            // The same from someone who takes part: at worst they are sent away
            AirLink bad(air, 1);
            for (int i = 0; i < 2000; i++) { Bytes b(size_t(r.next() % 60)); for (u8& x : b) x = u8(r.next() % 3 ? r.next() % 11 : r.next()); bad.send(0, b); if (i % 20 == 0) play(air, v, 1); }
            const u32 t = v[0].sim->tick();
            play(air, v, 60);
            CHECK(v[0].net->phase() == At::Playing && v[0].sim->tick() > t + 60);
            // A guest must survive nonsense from a host as well
            for (int n = 0; n < 200; n++) {
                Air other;
                Session g(std::make_unique<AirLink>(other, 1), false, "G", 1);
                AirLink h(other, 0);
                for (int i = 0; i < 20; i++) { Bytes b(size_t(r.next() % 80)); for (u8& x : b) x = u8(r.next() % 4 ? r.next() % 11 : r.next()); h.send(1, b); other.now++; g.poll(); }
            }
        }},
        {"real network: three on this computer", [] {
            u16 port = 0;
            std::vector<Computer> v(3);
            v[0].net = std::make_unique<Session>(hostLink(0, true, &port), true, "Host", full().digest(true));
            CHECK(port != 0);
            for (size_t i = 1; i < 3; i++) v[i].net = std::make_unique<Session>(joinLink("127.0.0.1:" + std::to_string(port)), false, "Guest", full().digest(true));
            const auto until = [&](int ms, auto f) { for (int i = 0; i < ms; i++) { for (auto& c : v) if (c.net) c.round(); if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return false; };
            CHECK(until(5000, [&] { return v[0].net->people().size() == 3 && v[2].net->people().size() == 3; }));
            v[0].net->change({5, 1, 1}); v[0].net->begin();
            CHECK(until(30000, [&] { return v[0].sim && v[0].sim->tick() > 1500; }));
            for (int i = 0; i < 300; i++) { for (auto& c : v) { c.net->poll(); std::vector<Command> t; while (c.net->take(t)) { for (Command& o : t) { o.tick = c.sim->tick(); c.sim->queue(o); } for (u32 k = 0; k < kTurnTicks; k++) c.sim->step(); c.net->done(c.sim->tick(), c.sim->tick() % kCompareTicks ? 0 : c.sim->hash()); } } std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
            CHECK(v[1].sim->tick() == v[0].sim->tick() && v[1].sim->hash() == v[0].sim->hash() && v[2].sim->hash() == v[0].sim->hash() && v[0].sim->players() == 4);
            v[1].net.reset();
            CHECK(until(5000, [&] { return v[0].sim->computer(1) && v[2].sim->computer(1); }));
            v[0].net.reset();
            CHECK(until(5000, [&] { return v[2].net->phase() == At::Over; }) && v[2].net->why() == "The host has left");
            for (const char* bad : {"", "1.2.3.4:x", "1.2.3.4:99999", ":5"}) { bool said = false; try { (void)joinLink(bad); } catch (const std::runtime_error&) { said = true; } CHECK(said); }
            Session nobody(joinLink("127.0.0.1:9"), false, "N", 1);
            for (int i = 0; i < 9000 && nobody.phase() != At::Over; i++) { nobody.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
            CHECK(nobody.why() == "Nobody answers at that address");
        }},
        {"finding games on this network", [] {
            Beacon b; Finder f;
            bool found = false;
            for (int i = 0; i < 300 && !found; i++) { f.look(0.01f); b.answer("Mars", kPort, 2, true); std::this_thread::sleep_for(std::chrono::milliseconds(5)); for (auto& g : f.games()) found = found || (g.name == "Mars" && g.players == 2); }
            CHECK(found && f.games().size() == 1);
            std::printf("  found at %s; own address %s\n", f.games().empty() ? "-" : "an address", ownAddress().empty() ? "unknown" : "known");
        }},
    }, argc, argv);
}
