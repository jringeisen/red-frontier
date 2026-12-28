// Saving and loading, several people in one match, and orders that make no sense.
#include "check.h"
#include "client/savefile.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static SimConfig cfg(u64 seed, i32 rivals, bool watch = true) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.level = 2; c.watch = watch; return c; }
static bool refused(const Bytes& b) { try { (void)Sim::load(full(), b); return false; } catch (const std::runtime_error&) { return true; } }

// Saves at several moments; every copy must go on exactly like the original.
static void goesOn(Sim& s, int every, int times) {
    int queued = 0, moving = 0;
    for (int n = 0; n < times; n++) {
        for (int i = 0; i < every; i++) s.step();
        const Bytes b = s.save();
        Sim copy = Sim::load(full(), b);
        CHECK(copy.hash() == s.hash() && copy.save() == b && copy.tick() == s.tick());
        for (auto& u : s.units()) moving += u.state == UnitState::Moving;
        Command c; c.tick = s.tick() + 40; c.units = {1, 2, 3}; c.target = {kWorldSize / 2, kWorldSize / 3}; // an order that still waits
        s.queue(c); copy.queue(c);
        const Bytes w = s.save();
        Sim late = Sim::load(full(), w);
        queued += w != b;
        bool same = true;
        for (int i = 0; i < 700; i++) { s.step(); copy.step(); late.step(); if (i % 20 == 0) same = same && s.hash() == copy.hash() && s.hash() == late.hash(); }
        CHECK(same && s.save() == copy.save() && s.save() == late.save());
    }
    std::printf("  %zu bytes, %d rovers were driving when saved\n", s.save().size(), moving);
    CHECK(queued == times && moving > 0);
}

int main(int argc, char** argv) {
    return runTests({
        {"saved match: loading goes on exactly the same", [] { Sim s(full(), cfg(4, 3)); goesOn(s, 1711, 5); }},
        {"saved with a meteor coming and a building damaged: loading goes on exactly the same", [] {
            Sim s(full(), cfg(4, 3)); int hurt = 0, coming = 0;
            for (int i = 0; i < 40 * 1200 && (hurt < 2 || coming < 2); i++) {
                s.step();
                bool any = false; for (const Building& b : s.buildings()) any = any || b.hurt;
                const bool soon = s.meteorComing();
                if (!(any && hurt < 2) && !(soon && coming < 2)) continue;
                hurt += any; coming += soon;
                const Bytes b = s.save(); Sim copy = Sim::load(full(), b);
                CHECK(copy.save() == b && copy.hash() == s.hash());
                for (int k = 0; k < 500; k++) { s.step(); copy.step(); }
                CHECK(copy.hash() == s.hash());
            }
            std::printf("  saved %d times with damage, %d times during a warning\n", hurt, coming);
            CHECK(hurt >= 2 && coming >= 2);
        }},
        {"saved while grown: loading goes on exactly the same", [] { Sim s(full(), cfg(1, 2)); for (int i = 0; i < 30 * 1200; i++) s.step(); goesOn(s, 733, 4); }},
        {"the gift for a clean landing: only the first colony's supplies differ, and it is saved", [] {
            SimConfig c = cfg(6, 1); Sim plain(full(), c); c.gift[Metals] = 40; Sim s(full(), c);
            CHECK(s.colony(0).whole(Metals) == plain.colony(0).whole(Metals) + 40 && s.colony(0).whole(Ice) == plain.colony(0).whole(Ice) && s.colony(1).whole(Metals) == plain.colony(1).whole(Metals));
            CHECK(s.units().size() == plain.units().size() && s.buildings().size() == plain.buildings().size() && s.hash() != plain.hash());
            Sim copy = Sim::load(full(), s.save());
            for (int i = 0; i < 1200; i++) { s.step(); copy.step(); }
            CHECK(copy.hash() == s.hash());
        }},
        {"saved colony and saved crowd go on the same", [] {
            SimConfig c; c.seed = 3; c.colony = true;
            Sim s(full(), c);
            Command g; g.type = CommandType::Gather; g.object = 1; g.units = {1, 2, 3, 4};
            s.queue(g); goesOn(s, 333, 3);
            SimConfig many; many.seed = 5; many.rovers = 200;
            Sim r(full(), many);
            Command m; m.target = {kWorldSize / 3, kWorldSize / 2}; for (auto& u : r.units()) m.units.push_back(u.id);
            r.queue(m); goesOn(r, 97, 2);
        }},
        {"bad saves are refused: cut short, too long, changed", [] {
            Sim s(full(), cfg(2, 1));
            for (int i = 0; i < 3000; i++) s.step();
            const Bytes b = s.save();
            for (size_t n = 0; n < b.size(); n += 1 + b.size() / 60) CHECK(refused(Bytes(b.begin(), b.begin() + std::ptrdiff_t(n))));
            Bytes longer = b; longer.push_back(0); CHECK(refused(longer));
            Bytes other = b; other[0]++; CHECK(refused(other));
            // Changed anywhere: refused, or still something the game can run
            Rng r{7};
            int no = 0;
            for (int i = 0; i < 60; i++) {
                Bytes x = b;
                for (int k = 0; k < 3; k++) x[size_t(r.next() % std::min<size_t>(x.size(), 6000))] = u8(r.next());
                try { Sim t = Sim::load(full(), x); if (t.tick() < 1000000) for (int k = 0; k < 20; k++) t.step(); } catch (const std::runtime_error&) { no++; }
            }
            std::printf("  %d of 60 changed saves refused\n", no);
            CHECK(no > 20);
        }},
        {"a game saved by version 0.5.0 opens, and reaches the City age", [] {
            const SaveFile f = readSave(RF_SOURCE_DIR "/tests/saves/version-0.5.0.rfsave");
            CHECK(f.rules != full().digest(false) && full().opens(f.rules) && full().opens(full().digest(false)) && !full().opens(f.rules + 1));
            Sim s = Sim::load(full(), f.sim);
            CHECK(s.tick() == f.info.tick && s.colony(0).people == f.info.people && s.players() == 3 && full().ages[s.colony(0).age].name == f.info.age);
            for (int i = 0; i < 1200; i++) s.step();
            const Bytes now = s.save(); // written the new way
            Sim copy = Sim::load(full(), now);
            CHECK(now != f.sim && copy.save() == now);
            int aged = 0; u32 at = 0;
            for (int i = 0; i < 45 * 1200 && !aged; i++) {
                const bool before = s.breathable();
                s.step();
                if (!before && s.breathable()) {
                    at = s.tick(); s.step(); // from this step on
                    int plants = 0; for (const Building& b : s.buildings()) if (b.type && b.done && full().buildings[b.type].terraform) { plants++; CHECK(b.running == Running::Resting || b.running == Running::Cut); }
                    std::printf("  %d atmosphere plants shut down\n", plants); CHECK(plants > 0);
                }
                for (const Event& e : s.takeEvents()) aged += e.type == EventType::AgeReached && e.detail == 4;
                if (!s.breathable()) for (u8 p = 0; p < 3; p++) CHECK(s.colony(p).age < 4);
            }
            std::printf("  air ready after %u min, the first City age %u min later\n", at / 1200, (s.tick() - at) / 1200);
            CHECK(at && aged);
            const Bytes city = s.save(); copy = Sim::load(full(), city);
            for (int i = 0; i < 1200; i++) { s.step(); copy.step(); }
            CHECK(copy.hash() == s.hash());
        }},
        {"rules: the digest notices a changed number", [] {
            GameData d = full();
            CHECK(d.digest(true) == full().digest(true) && d.digest(false) == full().digest(false));
            { GameData e = full(); e.colony.droneLoadTicks++; CHECK(e.digest(true) != d.digest(true)); }
            d.buildings[2].cost[0]++;
            CHECK(d.digest(true) != full().digest(true) && d.digest(false) == full().digest(false));
            d.buildings.pop_back();
            CHECK(d.digest(false) != full().digest(false));
        }},
        {"people: the computer leaves their colonies alone until it takes over", [] {
            SimConfig c = cfg(6, 3, false); c.humans = 3;
            Sim s(full(), c);
            CHECK(s.players() == 4 && !s.computer(0) && !s.computer(1) && !s.computer(2) && s.computer(3));
            for (int i = 0; i < 1200; i++) s.step();
            const auto count = [&](u8 p) { int n = 0; for (auto& b : s.buildings()) n += b.owner == p; return n; };
            CHECK(count(1) == 1 && count(2) == 1 && count(3) > 1);
            Command h; h.tick = s.tick(); h.type = CommandType::Handover; h.player = 1; h.building = 1;
            s.queue(h); s.queue(h);
            for (int i = 0; i < 1800; i++) s.step();
            CHECK(s.computer(1) && !s.computer(2) && count(1) > 1 && count(2) == 1);
            const Sim t = Sim::load(full(), s.save());
            CHECK(t.computer(1) && t.hash() == s.hash());
        }},
        {"orders that make no sense change nothing they should not", [] {
            SimConfig c = cfg(3, 3, false); c.humans = 4;
            Sim s(full(), c), quiet(full(), c);
            Rng r{99};
            for (int i = 0; i < 4000; i++) {
                Command o;
                o.tick = u32(r.next() % 3 ? s.tick() : r.next()); o.player = u8(r.next() % 3 ? 1 : r.next()); o.type = CommandType(r.next() % 3 ? r.next() % 12 : r.next());
                if (o.type == CommandType::Handover) continue;
                if (o.player != 1 && o.player < 4) o.player = 9; // colonies 0, 2 and 3 never get an order
                o.target = r.next() % 2 ? Vec2i{i32(r.next()), i32(r.next())} : Vec2i{i32(r.next() % kWorldSize), i32(r.next() % kWorldSize)};
                o.object = u32(r.next() % 2 ? r.next() % 40 : r.next()); o.building = u8(r.next() % 2 ? r.next() % 14 : r.next()); o.turn = u8(r.next());
                for (u64 k = r.next() % 30; k; k--) o.units.push_back(u32(r.next() % 2 ? r.next() % 30 : r.next()));
                s.queue(o);
                if (i % 2) { s.step(); quiet.step(); (void)s.takeEvents(); }
            }
            for (size_t i = 0; i < quiet.units().size(); i++) { const Unit& u = quiet.units()[i]; if (u.owner == 0) CHECK(s.find(u.id) && s.find(u.id)->order == 0); }
            for (auto& b : s.buildings()) CHECK(b.owner == 1 || b.type == 0);
        }},
        {"room for four on almost every map", [] {
            int less = 0;
            for (u64 seed = 17; seed <= 56; seed++) { Sim s(full(), cfg(seed, 3)); less += s.players() < 4; }
            std::printf("  %d of 40 maps have room for fewer\n", less);
            CHECK(less <= 4);
        }},
        {"files on disk: damaged ones are refused and not listed, automatic ones take turns", [] {
            namespace fs = std::filesystem;
            const fs::path dir = fs::temp_directory_path() / ("red_frontier_test_" + std::to_string(std::random_device{}()));
            const std::string d = dir.string();
            CHECK(listSaves(d).empty());
            SaveFile f; f.info = {SaveKind::Own, 1000, 7, 1234, 2, 5, "Colony", {}}; f.rules = 99; f.sim = Bytes(500, 3); f.view = Bytes(20, 4);
            const std::string own = savePath(d, SaveKind::Own, 1000);
            writeSave(own, f);
            CHECK(savePath(d, SaveKind::Own, 1000) != own); // two in one second
            const SaveFile b = readSave(own);
            CHECK(b.sim == f.sim && b.view == f.view && b.rules == 99 && b.info.age == "Colony" && b.info.tick == 1234 && b.info.seed == 7);
            std::set<std::string> used;
            for (i64 t = 1; t <= 5; t++) { f.info.kind = SaveKind::Automatic; f.info.when = 1000 + t; const std::string p = savePath(d, SaveKind::Automatic, 0); used.insert(p); writeSave(p, f); }
            CHECK(used.size() == 3);
            const auto list = listSaves(d);
            CHECK(list.size() == 4 && list[0].when == 1005 && list[1].when == 1004 && list[2].when == 1003 && list[3].when == 1000);
            std::ifstream in(own, std::ios::binary); const std::string all{std::istreambuf_iterator<char>(in), {}}; in.close();
            int refusedFiles = 0, tried = 0;
            const auto attempt = [&](const std::string& data) { { std::ofstream o(own, std::ios::binary | std::ios::trunc); o << data; } tried++; try { (void)readSave(own); } catch (const std::runtime_error&) { refusedFiles++; } };
            for (size_t n = 0; n < all.size(); n += 7) { attempt(all.substr(0, n)); std::string x = all; x[n] = char(x[n] ^ 0x40); attempt(x); }
            CHECK(refusedFiles == tried && tried > 100);
            CHECK(listSaves(d).size() == 3);
            Settings s; s.volume = 1; s.large = s.low = true; s.beginning = 0; s.name = "Ann"; s.address = "10.0.0.2"; s.tray = false; s.map = 2;
            CHECK(s.save(d + "/settings.ini"));
            Settings k; k.load(d + "/settings.ini"); CHECK(k.volume == 1 && k.large && k.low && k.beginning == 0 && k.edgeScroll && k.name == "Ann" && k.address == "10.0.0.2" && !k.tray && k.map == 2);
            { std::ofstream o(dir / "settings.ini", std::ios::trunc); o << "volume=9\nmap=7\nname=\n=\nnonsense\nlarge=1\r\n"; }
            Settings o; o.load(d + "/settings.ini"); CHECK(o.volume == 2 && o.name == "Player" && o.large && !o.low && o.beginning == 2 && o.tray && o.map == 1); // an old file knows nothing of the newer ones
            fs::remove_all(dir);
        }},
        {"drones in the air and grounded: loading goes on exactly the same", [] {
            Sim s(full(), cfg(4, 2));
            int air = 0, down = 0, loads = 0;
            for (int i = 0; i < 70 * 1200 && s.result().how == Win::None && (air < 4 || down < 2); i++) {
                s.step();
                int up = 0, held = 0, full0 = 0;
                for (auto& u : s.units()) if (s.flies(u)) { up += u.state == UnitState::Moving && !u.grounded; held += u.grounded; full0 += u.work.cargo > 0; }
                if (i % 211 || !((up && air < 4) || (held && down < 2))) continue;
                air += up > 0; down += held > 0; loads += full0;
                const Bytes b = s.save(); Sim copy = Sim::load(full(), b);
                CHECK(copy.save() == b && copy.hash() == s.hash());
                bool same = true;
                for (int k = 0; k < 900; k++) { s.step(); copy.step(); same = same && copy.hash() == s.hash(); }
                CHECK(same && copy.save() == s.save());
            }
            std::printf("  saved %d times in flight, %d times in a storm, %d loads on board\n", air, down, loads);
            CHECK(air >= 4 && down >= 1);
        }},
        {"drones: impossible ones in a save are refused, and orders about them that make no sense do nothing", [] {
            GameData d = full(); d.colony.start = {900, 900, 900}; d.buildings[0].store = 5000; d.colony.droneTicks = 20; for (auto& b : d.buildings) b.age = 0;
            SimConfig c; c.seed = 3; c.colony = c.sandbox = true;
            Sim s(d, c);
            u8 pad = 0; for (size_t i = 0; i < d.buildings.size(); i++) if (d.buildings[i].drones) pad = u8(i);
            const Vec2i at = s.buildings()[0].pos;
            for (i32 r = 4; r < 20 && s.buildings().size() < 2; r++) for (i32 x = -r; x <= r && s.buildings().size() < 2; x++) { Command o; o.tick = s.tick(); o.type = CommandType::Place; o.building = pad; o.target = {at.x + x * 4 * kMetre, at.y + r * 4 * kMetre}; s.queue(o); s.step(); }
            CHECK(s.buildings().size() == 2);
            Command t; t.type = CommandType::Train; t.object = s.buildings()[1].id;
            for (int i = 0; i < 3; i++) { t.tick = s.tick(); s.queue(t); for (int k = 0; k < 60; k++) s.step(); }
            CHECK(s.fleet(0, true) == 3);
            Rng r{31};
            for (int i = 0; i < 3000; i++) {
                Command o; o.tick = s.tick(); o.type = CommandType(r.next() % 12); if (o.type == CommandType::Handover || o.type == CommandType::Demolish) continue;
                o.units = {7, 8, 9, u32(r.next())}; o.object = u32(r.next() % 2 ? r.next() % 60 : r.next()); o.building = u8(r.next());
                o.target = r.next() % 2 ? Vec2i{i32(r.next()), i32(r.next())} : Vec2i{i32(r.next() % kWorldSize), i32(r.next() % kWorldSize)};
                s.queue(o); s.step(); s.step();
                for (auto& u : s.units()) if (s.flies(u)) CHECK(!u.field && u.work.job != Job::Build && u.pos.x >= 0 && u.pos.y >= 0 && u.pos.x < kWorldSize && u.pos.y < kWorldSize);
            }
            // Bytes of the units changed: refused, or still something the game can run
            const Bytes b = s.save(); int no = 0;
            for (int i = 0; i < 400; i++) {
                Bytes x = b;
                for (int k = 0; k < 2; k++) x[size_t(r.next() % std::min<size_t>(x.size(), 4000))] = u8(r.next());
                try { Sim q = Sim::load(d, x); if (q.tick() < 1000000) for (int k = 0; k < 40; k++) q.step(); } catch (const std::runtime_error&) { no++; }
            }
            std::printf("  %d of 400 changed saves refused\n", no);
            CHECK(no > 100);
        }},
    }, argc, argv);
}
