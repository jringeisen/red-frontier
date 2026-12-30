// Regions of Mars: what each one changes, its own rule, saves, sharing, opening them, and the computers' openings.
#include "check.h"
#include "client/savefile.h"
#include "golden.h"
#include "sim/sim.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

enum { Plains, Dust, Ices, Craters };
static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
static GameData parse(const std::string& r) { return GameData::parse(text("units.ini"), text("world.ini"), text("buildings.ini"), text("colony.ini"), text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini"), text("windows.ini"), r); }
static std::string swapped(std::string s, const std::string& a, const std::string& b) { const size_t p = s.find(a); if (p == std::string::npos) throw std::runtime_error(a); return s.replace(p, a.size(), b); }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static SimConfig cfg(int region, u64 seed = 4, i32 rivals = 0, bool watch = false) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.region = u8(region); c.watch = watch; return c; }
static void run(Sim& s, i32 seconds) { for (i32 i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static i64 buried(const Sim& s, Resource r) { i64 n = 0; for (const Deposit& d : s.deposits()) if (d.kind == r) n += d.amount; return n; }
static i32 firstLoad(int region, Resource kind) { // what one trip of one rover brings
    Sim s(full(), cfg(region));
    const Deposit* d = nullptr;
    for (const Deposit& o : s.deposits()) if (o.kind == kind && (!d || dist2(o.pos, s.buildings()[0].pos) < dist2(d->pos, s.buildings()[0].pos))) d = &o;
    const u32 id = d->id; const i32 had = d->amount;
    Command c; c.type = CommandType::Gather; c.units = {s.units()[0].id}; c.object = id; s.queue(c);
    for (int i = 0; i < 300 * kTicksPerSecond && s.units()[0].work.phase != Phase::Home; i++) s.step();
    return had - s.findDeposit(id)->amount;
}

int main(int argc, char** argv) {
    return runTests({
        {"data: four regions, the first changes nothing, and nonsense is refused", [] {
            const auto& r = full().regions;
            CHECK(r.size() == 4 && r[Dust].id == "dust" && r[Ices].id == "ice" && r[Craters].id == "craters");
            for (const RegionType& t : r) CHECK(!t.name.empty() && !t.about.empty() && !t.opening.empty());
            CHECK(full().in(0).digest(true) == full().digest(true));
            const auto refused = [](const std::string& s) { try { parse(s); } catch (const std::runtime_error&) { return true; } return false; };
            const std::string all = text("regions.ini");
            CHECK(!refused(all) && !refused(""));
            CHECK(refused(swapped(all, "early = reactor", "early = castle")) && refused(swapped(all, "sun_pct = 80", "sun_pct = 0")) && refused(swapped(all, "sun_pct = 80", "moons = 2")) && refused(swapped(all, "ground = 1", "ground = x")) && refused("[a]\nname = A\n"));
            bool threw = false; try { full().in(9); } catch (const std::runtime_error&) { threw = true; }
            CHECK(threw);
        }},
        {"going from region to region adds nothing up", [] {
            const GameData a = full().in(Ices), b = full().in(Dust).in(Craters).in(Ices);
            CHECK(a.sky.sunTicks == b.sky.sunTicks && a.sky.gapMin == b.sky.gapMin && a.window.offers[OSettlers].price == b.window.offers[OSettlers].price && a.colony.riches == b.colony.riches);
            const GameData back = b.in(0);
            CHECK(back.region == 0 && !back.usual && back.sky.sunTicks == full().sky.sunTicks && back.window.offers[OSettlers].pay == kPayFood);
        }},
        {"usual Mars is as it was, and every region is another game", [] {
            u64 h[4];
            for (int i = 0; i < 4; i++) { Sim s(full(), cfg(i)); run(s, 30); h[i] = s.hash(); }
            GameData none = full(); none.regions.clear();
            Sim s(none, cfg(0)); run(s, 30);
            CHECK(s.hash() == h[0]);
            for (int i = 0; i < 4; i++) for (int k = 0; k < i; k++) CHECK(h[i] != h[k]);
        }},
        {"dust: storms twice as often and dark, and a reactor from the Outpost age", [] {
            const GameData d = full().in(Dust);
            CHECK(d.sky.gapMax * 2 == full().sky.gapMax && d.sky.stormMin > full().sky.stormMin && d.sky.solarPct == 0);
            const u8 r = type("reactor");
            CHECK(full().buildings[r].age == 2 && d.buildings[r].age == 1 && d.buildings[r].cost[Metals] < full().buildings[r].cost[Metals]);
            CHECK(buried(Sim(full(), cfg(Dust)), Regolith) > buried(Sim(full(), cfg(0)), Regolith) * 19 / 10);
        }},
        {"loads: rovers bring more where much lies, and less where little does", [] {
            const i32 usual = firstLoad(0, Regolith);
            CHECK(usual == full().colony.load && firstLoad(Dust, Regolith) == usual * 170 / 100 && firstLoad(Ices, Ice) == usual * 2 && firstLoad(Ices, Metals) == usual * 60 / 100 && firstLoad(Craters, Metals) < usual);
        }},
        {"ice: Earth calls at once, sells metals each time, and takes ice", [] {
            Sim s(full(), cfg(Ices));
            run(s, 2);
            const Colony& c = s.colony(0);
            CHECK(s.window().number == 1 && c.age == 0 && s.shipRoom(0) == 2);
            CHECK(s.window().next < u32(s.data().sky.dayTicks)); // at the first dawn
            CHECK(std::find(c.offers.begin(), c.offers.end(), OMetals + 1) != c.offers.end());
            for (const OfferType& o : s.data().window.offers) CHECK(o.pay != kPayFood);
            const Deposit* d = nullptr;
            for (const Deposit& o : s.deposits()) if (o.kind == Ice && (!d || dist2(o.pos, s.buildings()[0].pos) < dist2(d->pos, s.buildings()[0].pos))) d = &o;
            Command g; g.type = CommandType::Gather; g.tick = s.tick(); g.object = d->id; for (const Unit& u : s.units()) g.units.push_back(u.id); s.queue(g);
            for (int i = 0; i < 240 && !s.canOrder(0, OMetals); i++) run(s, 1);
            const i32 ice = c.whole(Ice), price = s.offerPrice(0, OMetals);
            Command k; k.type = CommandType::Order; k.tick = s.tick(); k.building = OMetals; s.queue(k); s.step();
            CHECK(c.coming(OMetals) && c.whole(Ice) <= ice - price + 1);
            Command h; h.type = CommandType::Stop; h.tick = s.tick(); h.units = g.units; s.queue(h);
            const i32 metals = c.whole(Metals), room = c.capacity;
            for (int i = 0; i < 500 && s.window().number == 1; i++) run(s, 1);
            CHECK(s.window().number == 2 && c.whole(Metals) == std::min(room, metals + 300));
            Sim t(full(), cfg(Ices, 3, 0, true)); // and a computer makes use of it
            int bought = 0;
            for (int i = 0; i < 25 * 60; i++) { run(t, 1); for (const Event& e : t.takeEvents()) bought += e.type == EventType::ShipCame && e.detail == OMetals + 1; }
            CHECK(bought >= 1);
        }},
        {"elsewhere Earth never sells metals", [] {
            for (int r : {Plains, Dust, Craters}) { Sim s(full(), cfg(r, 3, 0, true)); for (int i = 0; i < 40 * 60; i++) { run(s, 1); for (u8 o : s.colony(0).offers) CHECK(o != OMetals + 1); } }
        }},
        {"craters: every meteor leaves metals that can be fetched, on free ground", [] {
            for (u64 seed : {2, 5}) {
                Sim s(full(), cfg(Craters, seed, 1, true));
                size_t had = s.deposits().size(); int fell = 0, left = 0;
                for (int i = 0; i < 25 * 60 * kTicksPerSecond; i++) {
                    s.step();
                    if (i % 20 == 0) for (const Event& e : s.takeEvents()) { fell += e.type == EventType::MeteorFell; left += e.type == EventType::PileLeft; }
                }
                CHECK(fell >= 12 && left >= fell - 1 && s.deposits().size() == had + size_t(left));
                i32 taken = 0;
                for (size_t i = had; i < s.deposits().size(); i++) {
                    const Deposit& d = s.deposits()[i];
                    CHECK(d.id == i + 1 && d.kind == Metals && d.full == 240 && s.loadPct(d) == 250);
                    taken += d.amount < d.full;
                }
                CHECK(taken > 0); // the computers fetch them
                const Bytes b = s.save(); Sim t = Sim::load(full(), b);
                CHECK(t.hash() == s.hash() && t.deposits().size() == s.deposits().size() && t.region() == Craters);
            }
        }},
        {"saved and loaded: it goes on in its region, whatever was played before", [] {
            for (int r = 0; r < 4; r++) {
                Sim s(full(), cfg(r, 6, 1, true)); run(s, 9 * 60);
                const Bytes b = s.save();
                for (int from = 0; from < 4; from++) {
                    Sim t = Sim::load(full().in(u8(from)), b);
                    CHECK(t.region() == r && t.hash() == s.hash() && t.data().sky.sunTicks == s.data().sky.sunTicks);
                    if (from == (r + 1) % 4) { Sim q = Sim::load(full(), b); run(q, 120); run(t, 120); CHECK(q.hash() == t.hash()); }
                }
            }
            Bytes wild = Sim(full(), cfg(Dust)).save(); wild[4 + 8 + 4 + 4 + 1 + 1 + 4 + 1] = 200;
            bool no = false; try { Sim::load(full(), wild); } catch (const std::runtime_error&) { no = true; }
            CHECK(no);
            GameData none = full(); none.regions.clear();
            bool threw = false; try { Sim::load(none, Sim(full(), cfg(Dust)).save()); } catch (const std::runtime_error&) { threw = true; }
            CHECK(threw);
        }},
        {"rules: the same in every region, others when a region differs", [] {
            for (u8 r = 0; r < 4; r++) CHECK(full().in(r).digest(true) == full().digest(true) && full().in(r).opens(full().digest(false)));
            const GameData other = parse(swapped(text("regions.ini"), "sun_pct = 80", "sun_pct = 81"));
            CHECK(other.digest(true) != full().digest(true) && other.digest(false) == full().digest(false));
        }},
        {"opening regions: a first city and a first launch each open one, kept in the settings", [] {
            Settings s;
            CHECK(s.open(0) && !s.open(1) && !s.open(3) && s.toOpen() == 0);
            CHECK(s.reach(0, false) && !s.reach(0, false) && s.toOpen() == 1);
            s.regions |= 1u << 1; CHECK(s.open(2) && !s.open(1) && s.toOpen() == 0);
            CHECK(s.reach(0, true) && s.reach(2, false) && s.toOpen() == 2 && !s.reach(99, true));
            s.counted = true;
            const std::string f = (std::filesystem::temp_directory_path() / "rf_region_settings.ini").string();
            CHECK(s.save(f));
            Settings t; t.load(f); CHECK(t.reached == s.reached && t.regions == s.regions && t.counted && t.open(2));
            std::filesystem::remove(f);
        }},
        {"computers: each region's own opening is faster, and nobody dies in it", [] {
            for (int r = 1; r < 4; r++) {
                GameData plain = full(); // somebody who plays as on usual Mars
                RegionType& t = plain.regions[size_t(r)]; t.plan.clear(); t.early = -1; t.earthFrom = t.metalsFrom = t.orders = -1; t.meteorMetals = 0;
                i32 own = 0, usual = 0; int lost = 0;
                const auto colony = [&](const GameData& d, u64 seed, int* dead) {
                    Sim s(d, cfg(r, seed, 0, true)); i32 n = 0;
                    for (; n < 70 * 60 && s.colony(0).age < 2; n++) { run(s, 1); for (const Event& e : s.takeEvents()) if (dead) *dead += e.type == EventType::Lost; }
                    return n;
                };
                for (u64 seed : {2, 5, 7}) { own += colony(full(), seed, &lost); usual += colony(plain, seed, nullptr); }
                std::printf("  %s: own opening %d min, the usual one %d min\n", full().regions[size_t(r)].name.c_str(), own / 180, usual / 180);
                CHECK(lost == 0 && usual * 100 >= own * 110);
            }
        }},
    }, argc, argv);
}
