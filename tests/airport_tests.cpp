// Airports: long buildings, the timetable of the planes, storms, cargo, landing pads, saves, computer colonies, and the way planes fly.
#include "check.h"
#include "client/planes.h"
#include "client/savefile.h"
#include "sim/sim.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace rf;

static const GameData& full() { static const GameData d = GameData::load(RF_SOURCE_DIR "/data"); return d; }
static u8 type(const char* id) { for (size_t i = 0; i < full().buildings.size(); i++) if (full().buildings[i].id == id) return u8(i); throw std::runtime_error(id); }
static std::string text(const char* file) { std::ifstream f(std::string(RF_SOURCE_DIR "/data/") + file); std::ostringstream o; o << f.rdbuf(); return o.str(); }
// Nothing to look after, everything known, in reach and quickly built, homes for all who come
static GameData easy() {
    GameData d = full();
    d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 4000000; d.sky.sunTicks = 3900000; d.sky.startTicks = 1000000;
    d.climate.at = {}; d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
    d.colony.pipeRange = 500 * kMetre; d.colony.start = {1500, 1500, 1500}; d.colony.startPeople = 20; d.colony.startFood = 4000; d.colony.oxygenUse = d.colony.waterUse = d.colony.foodUse = 0;
    d.buildings[0].store = 3000; d.buildings[0].housing = 60; d.buildings[0].powerMake = 900; d.buildings[0].foodStore = 5000; d.buildings[0].sight = 2000 * kMetre;
    d.match.people = 100000; for (auto& l : d.match.levels) l.thinkTicks = 1 << 30;
    for (const char* id : {"airport", "pad", "dome", "storage"}) { BuildingType& t = d.buildings[type(id)]; t.age = 0; t.buildTicks = 20; }
    return d;
}
static SimConfig cfg(u64 seed, i32 rivals = 0) { SimConfig c; c.seed = seed; c.colony = c.match = true; c.rivals = rivals; c.level = 1; return c; }
static void run(Sim& s, int seconds) { for (int i = 0; i < seconds * kTicksPerSecond; i++) s.step(); }
static Vec2i home(const Sim& s, u8 p) { for (auto& b : s.buildings()) if (b.owner == p && b.type == 0) return b.pos; throw std::runtime_error("no lander"); }
static Vec2i spot(const Sim& s, u8 p, u8 kind, u8 turn = 0) {
    const Vec2i h = home(s, p);
    for (i32 r = 3; r < 90; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q{h.x + x * 4 * kMetre, h.y + y * 4 * kMetre};
        if (q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && s.canPlace(p, kind, q, true, turn) == Placing::Ok && s.canPlace(p, kind, q, false, turn) == Placing::Ok) return s.snap(kind, q);
    }
    return {-1, -1};
}
static u32 build(Sim& s, u8 p, u8 kind, u8 turn = 0, bool finish = true) {
    Command c; c.tick = s.tick(); c.player = p; c.type = CommandType::Place; c.building = kind; c.turn = turn; c.target = spot(s, p, kind, turn);
    CHECK(c.target.x >= 0);
    for (const Unit& u : s.units()) if (u.owner == p) c.units.push_back(u.id);
    s.queue(c); s.step();
    const u32 id = s.buildings().back().id;
    CHECK(s.buildings().back().type == kind && s.buildings().back().owner == p);
    for (int i = 0; finish && i < 600 && !s.findBuilding(id)->done; i++) run(s, 1);
    CHECK(!finish || s.findBuilding(id)->done);
    return id;
}
static void send(Sim& s, u8 p, CommandType t, u32 object, u8 kind = 0) { Command c; c.tick = s.tick(); c.player = p; c.type = t; c.object = object; c.building = kind; s.queue(c); s.step(); }
static bool refused(const GameData& d, const Bytes& b) { try { (void)Sim::load(d, b); return false; } catch (const std::runtime_error&) { return true; } }

int main(int argc, char** argv) {
    return runTests({
        {"data: mistakes about airports are named", [] {
            const std::string b = text("buildings.ini"), c = text("colony.ini");
            const auto message = [](const std::string& x, const std::string& y) { try { GameData::parse(text("units.ini"), text("world.ini"), x, y, text("ages.ini"), text("tech.ini"), text("match.ini"), text("climate.ini")); return std::string(); } catch (const std::runtime_error& e) { return std::string(e.what()); } };
            const auto with = [](std::string t, const std::string& a, const std::string& n) { const size_t at = t.rfind(a); CHECK(at != std::string::npos); return t.replace(at, a.size(), n); };
            CHECK(message(b, c).empty());
            CHECK(message(with(b, "length_m = 80", "length_m = 82"), c).find("length_m must be") != std::string::npos);
            CHECK(message(with(b, "length_m = 80", "length_m = 20"), c).find("length_m must be") != std::string::npos);
            CHECK(message(with(b, "airport = 1", "airport = 1\ngarage = 1"), c).find("airport needs") != std::string::npos);
            CHECK(message(with(b, "arrive_pct = 300\nairport", "airport"), c).find("airport needs") != std::string::npos);
            CHECK(message(b, with(c, "[airport]", "[port]")).find("colony.ini") != std::string::npos);
            CHECK(message(b, with(c, "flight_s = 60", "flight_s = 6")).find("flight_s must be") != std::string::npos);
            const BuildingType& t = full().buildings[type("airport")];
            CHECK(t.age == 4 && t.size == 12 && t.length == 40 && t.flat == 4 * kMetre && t.cost[Regolith] == 600 && t.cost[Metals] == 500 && t.powerUse == 30 && t.crew == 4);
            for (const BuildingType& o : full().buildings) CHECK(o.airport || o.launch || (o.length == o.size && !o.flat));
            CHECK(100 + t.arrivePct == 2 * (100 + full().buildings[type("pad")].arrivePct)); // twice as fast as a pad
            CHECK(full().colony.flightTicks / 2 >= kApproach);
            GameData o = full(); o.colony.flightCargo++; CHECK(o.digest(true) != full().digest(true) && o.digest(false) == full().digest(false));
        }},
        {"long: both ways round, trucks drive round it, and nothing overlaps", [] {
            const GameData d = easy(); const u8 airport = type("airport");
            for (u64 seed : {1, 2, 3, 5}) for (u8 turn : {0, 1, 2, 3}) {
                Sim s(d, cfg(seed));
                const Vec2i at = spot(s, 0, airport, turn);
                if (at.x < 0) { std::printf("  map %d, turn %d: no room\n", int(seed), turn); continue; }
                const u32 id = build(s, 0, airport, turn, false);
                const Building b = *s.findBuilding(id);
                const Block f = s.footprint(b);
                CHECK(b.turn == turn && f.w == (turn & 1 ? 12 : 40) && f.h == (turn & 1 ? 40 : 12) && f.x + f.w / 2 == at.x / kCellSize && f.y + f.h / 2 == at.y / kCellSize);
                i32 lo = INT32_MAX, hi = INT32_MIN;
                for (i32 y = f.y; y <= f.y + f.h; y++) for (i32 x = f.x; x <= f.x + f.w; x++) { lo = std::min(lo, s.terrain().vertex(x, y)); hi = std::max(hi, s.terrain().vertex(x, y)); if (x < f.x + f.w && y < f.y + f.h) CHECK(!s.terrain().passable(Terrain::cellIndex(x, y))); }
                CHECK(hi - lo <= 4 * kMetre);
                for (const Building& o : s.buildings()) CHECK(o.id == id || !s.footprint(o).meets(f));
                for (const Deposit& o : s.deposits()) CHECK(std::abs(o.pos.x - at.x) >= f.w * kCellSize / 2 + 9 * kMetre || std::abs(o.pos.y - at.y) >= f.h * kCellSize / 2 + 9 * kMetre);
                const auto beside = [&](i32 dx, i32 dy) { return s.canPlace(0, type("storage"), {at.x + dx * kMetre, at.y + dy * kMetre}); };
                CHECK(beside(0, 0) == Placing::Occupied && (turn & 1 ? beside(0, 32) : beside(32, 0)) == Placing::Occupied); // its far end counts too
                CHECK(s.canPlace(0, airport, at, false, turn) == Placing::OneAirport);
                for (int i = 0; i < 120 * kTicksPerSecond && !s.findBuilding(id)->done; i++) { s.step(); for (const Unit& u : s.units()) CHECK(u.pos.x / kCellSize < f.x || u.pos.x / kCellSize >= f.x + f.w || u.pos.y / kCellSize < f.y || u.pos.y / kCellSize >= f.y + f.h || i < 200); }
                CHECK(s.findBuilding(id)->done);
                const size_t n = s.buildings().size();
                send(s, 0, CommandType::Demolish, id);
                CHECK(s.buildings().size() == n - 1 && s.airfields().empty() && s.canPlace(0, airport, at, false, turn) == Placing::Ok);
            }
        }},
        {"people come in groups, twice as fast as with a pad, and only into free homes", [] {
            const GameData d = easy();
            Sim pad(d, cfg(1)), air(d, cfg(1));
            build(pad, 0, type("pad")); const u32 id = build(air, 0, type("airport"));
            const i32 p0 = pad.colony(0).people, a0 = air.colony(0).people;
            std::vector<i32> groups;
            (void)air.takeEvents();
            i32 before = a0;
            for (int i = 0; i < 360 * kTicksPerSecond; i++) {
                pad.step(); air.step();
                if (const i32 n = air.colony(0).people; n != before) { groups.push_back(n - before); before = n; CHECK(air.airfield(id)->since == 0 && air.airfield(id)->was == PeopleFlight); }
            }
            const i32 byPad = pad.colony(0).people - p0, byAir = air.colony(0).people - a0;
            std::printf("  in 6 minutes: %d with a pad, %d by plane in %zu groups\n", byPad, byAir, groups.size());
            CHECK(byPad >= 14 && std::abs(byAir - 2 * byPad) <= 6 && groups.size() >= 5 && groups.size() <= 6);
            for (i32 g : groups) CHECK(g >= 1 && g <= d.colony.flightSeats);
            i32 told = 0; for (const Event& e : air.takeEvents()) if (e.type == EventType::PlaneCame) told += e.detail;
            CHECK(told == byAir);
            run(air, 500);
            CHECK(air.colony(0).people == air.colony(0).housing); // full to the last bed, never over
            const i32 full = air.colony(0).people;
            for (int i = 0; i < 200 * kTicksPerSecond; i++) { air.step(); CHECK(air.colony(0).people == full && air.airfield(id)->coming != PeopleFlight && !air.waiting(0)); }
        }},
        {"cargo: the chosen kind every two minutes, and never more than fits", [] {
            GameData d = easy(); d.buildings[0].housing = 20;  // nobody else comes
            Sim s(d, cfg(2)); const u32 id = build(s, 0, type("airport"));
            CHECK(s.airfield(id)->cargo == Metals);
            const auto next = [&] { while (s.airfield(id)->coming != CargoFlight) s.step(); while (s.airfield(id)->coming) s.step(); return s.tick(); };
            const auto whole = [&](Resource r) { return s.colony(0).whole(r); };
            next(); std::array<i32, 3> had{whole(Ice), whole(Regolith), whole(Metals)};
            const u32 first = s.tick(), then = next();
            std::printf("  %u ticks, metals %d to %d, ice %d to %d, regolith %d to %d\n", then - first, had[2], whole(Metals), had[0], whole(Ice), had[1], whole(Regolith));
            CHECK(then - first == 120 * kTicksPerSecond && whole(Metals) == had[2] + 80 && whole(Ice) == had[0] && whole(Regolith) == had[1]);
            send(s, 0, CommandType::Cargo, id, Ice); CHECK(s.airfield(id)->cargo == Ice);
            next(); CHECK(whole(Ice) == had[0] + 80 && whole(Metals) == had[2] + 80);
            send(s, 0, CommandType::Cargo, id, 9); send(s, 0, CommandType::Cargo, 12345, Metals); send(s, 1, CommandType::Cargo, id, Metals); CHECK(s.airfield(id)->cargo == Ice);
            Sim m(d, cfg(2, 1)); const u32 mine = build(m, 0, type("airport")); send(m, 1, CommandType::Cargo, mine, Ice); CHECK(m.airfield(mine)->cargo == Metals); // not a rival's
            i32 last = 0;
            for (int k = 0; k < 40 && last != whole(Ice); k++) { last = whole(Ice); run(s, 120); CHECK(whole(Ice) <= s.colony(0).capacity); }
            CHECK(whole(Ice) == s.colony(0).capacity);
            for (int i = 0; i < 240 * kTicksPerSecond; i++) { s.step(); CHECK(s.airfield(id)->coming == NoFlight); } // full: none sets out
        }},
        {"storms: planes wait, one on its way still lands, and they come afterwards", [] {
            GameData d = easy(); d.sky.firstStorm = 400 * kTicksPerSecond; d.sky.stormMin = d.sky.stormMax = 100 * kTicksPerSecond;
            Sim s(d, cfg(1)); const u32 id = build(s, 0, type("airport"));
            const auto field = [&] { return *s.airfield(id); };
            while (!s.storm()) s.step();
            const bool flying = field().coming; const i32 people = s.colony(0).people; const u32 began = s.tick();
            u32 last = 0; i32 landed = 0; Airfield was = field();
            while (s.storm()) { s.step(); const Airfield f = field(); if (was.coming && !f.coming) { landed++; last = s.tick(); } CHECK(was.coming || !f.coming); was = f; }
            CHECK(landed == int(flying) && (!landed || last - began <= u32(kApproach)) && (flying || s.colony(0).people == people));
            CHECK(s.colony(0).arriving > 0);
            const u32 clear = s.tick();
            while (!field().coming && s.tick() - clear < 60 * kTicksPerSecond) s.step();
            CHECK(field().coming && s.tick() - clear < 40 * kTicksPerSecond);
            while (field().coming != PeopleFlight) s.step();
            const i32 n = s.colony(0).people; while (field().coming) s.step();
            CHECK(s.colony(0).people >= n + 6); // all those who waited, together
        }},
        {"no crew or no power: no plane sets out, and people come on foot as before", [] {
            GameData d = easy();
            Sim s(d, cfg(1)); const u32 id = build(s, 0, type("airport"));
            GameData dark = d; dark.buildings[0].powerMake = 5;
            Sim t(dark, cfg(1)); const u32 other = build(t, 0, type("airport"));
            run(t, 200); CHECK(t.colony(0).speed < 500 && t.airfield(other)->was == NoFlight && !t.airfield(other)->coming);
            run(s, 200); CHECK(s.airfield(id)->was != NoFlight);
        }},
        {"landing pads rest once it is open, and work again without it", [] {
            GameData d = easy();
            Sim s(d, cfg(1)); const u32 pad = build(s, 0, type("pad")); run(s, 2);
            CHECK(s.findBuilding(pad)->running == Running::Working && s.colony(0).arrivePct == 100);
            const i32 use = s.colony(0).powerUse;
            const u32 id = build(s, 0, type("airport"), 0, false);
            run(s, 1); CHECK(!s.airportOf(0) && s.findBuilding(pad)->running == Running::Working && s.canPlace(0, type("pad"), home(s, 0)) != Placing::PadOver);
            while (!s.findBuilding(id)->done) s.step();
            run(s, 2);
            CHECK(s.airportOf(0) && s.findBuilding(pad)->running == Running::Resting && s.colony(0).arrivePct == 300 && s.colony(0).powerUse == use - full().buildings[type("pad")].powerUse + 30);
            CHECK(s.canPlace(0, type("pad"), home(s, 0)) == Placing::PadOver);
            send(s, 0, CommandType::Demolish, id); run(s, 2);
            CHECK(!s.airportOf(0) && s.findBuilding(pad)->running == Running::Working && s.colony(0).arrivePct == 100);
        }},
        {"saved in the middle of a flight, it goes on the same", [] {
            GameData d = easy();
            Sim s(d, cfg(3, 1)); const u32 id = build(s, 0, type("airport"), 1);
            build(s, 1, type("airport")); send(s, 0, CommandType::Cargo, id, Regolith);
            while (s.airfield(id)->coming != PeopleFlight) s.step();
            run(s, 5);
            const Bytes b = s.save();
            Sim t = Sim::load(d, b);
            CHECK(t.hash() == s.hash() && t.airfields().size() == 2 && t.airfield(id)->cargo == Regolith && t.airfield(id)->coming == PeopleFlight && t.save() == b);
            for (int i = 0; i < 300 * kTicksPerSecond; i++) { s.step(); t.step(); if (i % 100 == 0) CHECK(s.hash() == t.hash()); }
            CHECK(s.hash() == t.hash());
            // A file somebody has tampered with opens cleanly or not at all
            int bad = 0; Rng rng(5);
            for (int i = 0; i < 400; i++) { Bytes x = b; x[x.size() - 1 - rng.next() % 400] ^= u8(1 + rng.next() % 255); if (refused(d, x)) bad++; else { Sim u = Sim::load(d, x); run(u, 2); } }
            CHECK(bad > 0);
        }},
        {"a game saved before airports opens under today's rules", [] {
            GameData old = full(); old.ages.resize(5); old.buildings.resize(16); old.techs.resize(15);   // the list of the marina's days
            CHECK(full().opens(old.digest(false)) && full().opens(full().digest(false)));
            GameData released = old; released.buildings.pop_back(); released.ages.pop_back();
            for (size_t i = released.techs.size(); i-- > 0;) if (released.techs[i].age >= int(released.ages.size())) released.techs.erase(released.techs.begin() + i64(i));
            CHECK(full().opens(released.digest(false)));       // that of version 0.5.0
            GameData none = old; none.buildings.pop_back(); none.buildings.pop_back(); CHECK(!full().opens(none.digest(false)));
        }},
        {"computer colonies build one too, and choose what they lack", [] {
            GameData d = full();
            d.climate.at = {}; d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.match.people = 100000; d.match.holdTicks = 1 << 28;
            d.buildings[0].terraform = d.match.terraform * 100; d.colony.start = {1500, 1500, 1500}; d.colony.startPeople = 24; d.buildings[0].housing = 24; d.buildings[0].store = 2500; d.buildings[0].powerMake = 200;
            d.buildings[0].foodMake = 60; d.buildings[0].foodStore = 2000; d.colony.startFood = 1000;
            d.buildings[type("airport")].age = 1;              // as soon as the first is over: this is about airports, not about ages
            int built = 0, chosen = 0;
            for (u64 seed : {1, 2, 9}) {
                Sim s(d, cfg(seed, 2));
                for (int i = 0; i < 30 * 60; i++) run(s, 1);
                for (const Building& b : s.buildings()) if (s.typeOf(b).airport) { CHECK(b.owner); built += b.done; chosen += s.airfield(b.id)->cargo != Metals || s.airfield(b.id)->was != NoFlight; }
            }
            std::printf("  %d airports in 6 colonies, %d in use\n", built, chosen);
            CHECK(built >= 3 && chosen >= built - 1);
        }},
        {"flights: smooth, on the runway where they should be, and over everything in the way", [] {
            const GameData d = easy();
            int ways = 0, tight = 0, jumps = 0; float nearest = 1e9f, steepest = 0;
            for (u64 seed : {1, 2, 3, 5, 9, 14}) {
                Sim s(d, cfg(seed)); const u8 airport = type("airport");
                const auto ground = [&](glm::vec2 p) { // corners of the cells are 2 m apart
                    const glm::vec2 q = glm::clamp(p / 2.f, glm::vec2(0), glm::vec2(kCells - 0.01f)), f = glm::fract(q); const i32 x = i32(q.x), y = i32(q.y);
                    const auto v = [&](i32 i, i32 j) { return float(s.terrain().vertex(i, j)) / float(kMetre); };
                    return glm::mix(glm::mix(v(x, y), v(x + 1, y), f.x), glm::mix(v(x, y + 1), v(x + 1, y + 1), f.x), f.y);
                };
                const Vec2i h = home(s, 0); int found = 0;
                for (i32 r = 6; r < 70 && found < 24; r += 3) for (i32 y = -r; y <= r; y += r) for (i32 x = -r; x <= r; x += r) for (i32 turn = 0; turn < 4; turn++) {
                    const Vec2i q = s.snap(airport, {h.x + x * 4 * kMetre, h.y + y * 4 * kMetre});
                    if (q.x < 0 || q.y < 0 || q.x >= kWorldSize || q.y >= kWorldSize || s.canPlace(0, airport, q, true, turn) != Placing::Ok) continue;
                    found++;
                    const Block f = s.footprint(airport, q, turn);
                    i32 top = INT32_MIN; for (i32 j = f.y; j <= f.y + f.h; j++) for (i32 i = f.x; i <= f.x + f.w; i++) top = std::max(top, s.terrain().vertex(i, j));
                    const float deck = float(top) / float(kMetre) + kPlaneDeck;
                    const glm::vec2 c = glm::vec2(q.x, q.y) / float(kMetre);
                    Flightway way; way.lay(c, turn, deck, ground);
                    ways++;
                    CHECK(!way.at(-kInSight - 0.1f).there && !way.at(kGone + 0.1f).there);
                    PlanePose was = way.at(-kInSight);
                    for (float t = -kInSight; t <= kGone; t += 0.05f) {
                        const PlanePose p = way.at(t);
                        CHECK(p.there && std::isfinite(p.pos.x + p.pos.y + p.pos.z + p.yaw + p.pitch + p.prop));
                        const float step = glm::length(p.pos - was.pos), turned = std::abs(std::remainder(p.yaw - was.yaw, 6.2831853f));
                        if (!(turned < 0.12f && std::abs(p.pitch - was.pitch) < 0.09f && step <= (std::max(p.speed, was.speed) + 1) * 0.05f * 1.6f + 0.02f) && jumps++ < 8) std::printf("  map %d t %.2f: step %.2f turned %.3f pitch %.3f to %.3f speed %.1f\n", int(seed), double(t), double(step), double(turned), double(was.pitch), double(p.pitch), double(p.speed));
                        CHECK(step < 5.f);
                        steepest = std::max(steepest, std::abs(p.pitch));
                        const glm::vec2 m(p.pos.x, p.pos.z), off = glm::abs(m - c);
                        if (p.ground) CHECK(std::abs(p.pos.y - deck) < 0.01f && off.x < float(f.w) - 5 && off.y < float(f.h) - 5); // all of it on the site
                        else if (std::max(off.x - float(f.w), off.y - float(f.h)) > 1) {
                            const float over = p.pos.y - ground(m), out = std::max(off.x - float(f.w), off.y - float(f.h));
                            if (out > 30) nearest = std::min(nearest, over);
                            tight += over < std::min(3.f, 0.4f + 0.09f * out);
                        }
                        was = p;
                    }
                    // Where people get out: before the terminal, and it stands still
                    const PlanePose stand = way.at(1);
                    CHECK(stand.speed == 0 && glm::length(glm::vec2(stand.pos.x, stand.pos.z) - way.world({0, kStandZ})) < 0.01f && glm::length(way.at(-0.02f).pos - stand.pos) < 0.05f);
                    // The next one lands only after this one has left the ground
                    CHECK(!way.at(30 - 9 - 1.f).ground);
                }
            }
            std::printf("  %d ways, never nearer than %.1f m to the ground, steepest %.2f\n", ways, double(nearest), double(steepest));
            CHECK(ways > 60 && !tight && !jumps && steepest < 0.6f);
        }},
    }, argc, argv);
}
