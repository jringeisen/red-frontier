#include "check.h"
#include "sim/sim.h"
#include "sim/water.h"
#include <algorithm>
#include <chrono>
#include <map>
using namespace rf;

static GameData data() { return GameData::load(RF_SOURCE_DIR "/data"); }
// The real game, but it pours from the first minute on
static GameData wetData(bool rivals = true) {
    GameData d = data();
    d.climate.at = {}; d.climate.gapMin = d.climate.gapMax = 5 * kTicksPerSecond; d.climate.rainMin = d.climate.rainMax = 60 * kTicksPerSecond; d.climate.warning = 2 * kTicksPerSecond;
    d.climate.water = 1; d.water.full = 6; d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0;
    if (!rivals) d.match.people = 1000000;
    return d;
}
static SimConfig wetMatch(u64 seed) { SimConfig c; c.seed = seed; c.colony = c.match = c.watch = true; c.rivals = 2; return c; }
static double ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }
static i32 cellAt(Vec2i p) { const Vec2i c = Terrain::cellOf(p); return Terrain::cellIndex(c.x, c.y); }

// The places of a real match with three rivals, and 'more' further deposits.
static std::vector<WaterPlace> places(const GameData& d, u64 seed, int more) {
    SimConfig cfg; cfg.seed = seed; cfg.colony = cfg.match = true; cfg.rivals = 3;
    const Sim s(d, cfg);
    const Terrain& t = s.terrain();
    std::vector<WaterPlace> v{{t.start(), 45 * kMetre}};
    for (const Building& b : s.buildings()) v.push_back({b.pos, 45 * kMetre});
    for (const Deposit& p : s.deposits()) v.push_back({p.pos, 14 * kMetre});
    for (const KeySite& k : s.sites()) v.push_back({k.pos, 24 * kMetre});
    Rng r{seed * 77 + 5};
    for (int n = 0; n < 20000 && more > 0; n++) {
        const Vec2i p{r.range(0, kWorldSize - 1), r.range(0, kWorldSize - 1)};
        if (t.region(cellAt(p)) != t.mainRegion() || !std::all_of(v.begin(), v.end(), [&](const WaterPlace& q) { return dist(q.pos, p) > 45 * kMetre; })) continue;
        v.push_back({p, 14 * kMetre});
        more--;
    }
    return v;
}

// Everything promised about the ground, with the lakes standing as in s. Uses only what the game itself uses: Terrain::setBlocks.
static void checkGround(const Terrain& bare, const WaterPlan& w, const WaterState& s, const std::vector<WaterPlace>& dry, const WaterParams& p) {
    std::vector<u8> lake(size_t(kCells) * kCells, 0);
    int wrong = 0, wet = 0, leaks = 0, lost = 0;
    for (const Block& b : w.blocks(s)) for (i32 y = 0; y < b.size; y++) for (i32 x = 0; x < b.size; x++) wrong += lake[size_t(Terrain::cellIndex(b.x + x, b.y + y))]++ != 0;
    for (i32 c = 0; c < kCells * kCells; c++) {
        const Wet g = w.wet(s, c);
        wrong += (g == Wet::Lake) != (lake[size_t(c)] != 0);
        if (g == Wet::Dry) continue;
        for (const WaterPlace& d : dry) wet += d.radius >= 0 && dist2(Terrain::cellCentre(c), d.pos) <= i64(d.radius) * d.radius;
        if (g != Wet::Lake) continue;
        const i32 x = c % kCells, y = c / kCells, level = *w.surface(s, Terrain::cellCentre(c));
        // Where the lake ends, the ground stands above the water: no edge of the surface hangs in the air
        const auto edge = [&](i32 to, i32 ax, i32 ay, i32 bx, i32 by) { leaks += w.wet(s, to) != Wet::Lake && std::min(bare.vertex(ax, ay), bare.vertex(bx, by)) < level; };
        edge(c - 1, x, y, x, y + 1); edge(c + 1, x + 1, y, x + 1, y + 1); edge(c - kCells, x, y, x + 1, y); edge(c + kCells, x, y + 1, x + 1, y + 1);
    }
    Terrain t = bare;
    t.setBlocks(w.blocks(s));
    i64 left = 0;
    for (i32 c = 0; c < kCells * kCells; c++) left += t.passable(c) && bare.region(c) == bare.mainRegion();
    const Vec2i start = Terrain::cellCentre(bare.nearestInRegion(dry.empty() ? bare.start() : dry[0].pos, bare.mainRegion()));
    std::vector<std::pair<i32, i32>> now; // old area, new area
    for (const WaterPlace& d : dry) {
        const i32 was = bare.nearestInRegion(d.pos, bare.mainRegion());
        lost += was >= 0 && dist(Terrain::cellCentre(was), d.pos) <= d.radius && t.region(was) != t.mainRegion();
        for (i32 k = 0; k < 60; k++) { // the ground inside the circle is exactly as it was
            const i64 x = d.pos.x + i64(k * 37 % 61 - 30) * d.radius / 45, y = d.pos.y + i64(k * 23 % 59 - 29) * d.radius / 45;
            const Vec2i q{static_cast<i32>(x), static_cast<i32>(y)};
            if (d.radius > 0 && x >= 0 && y >= 0 && x < kWorldSize && y < kWorldSize) lost += t.cost(cellAt(q)) == 0 && bare.passableAt(q);
        }
    }
    CHECK(wrong == 0); CHECK(wet == 0); CHECK(leaks == 0); CHECK(lost == 0);
    CHECK(dry.empty() || t.region(cellAt(start)) == t.mainRegion());
    CHECK(i64(t.mainCells()) * 100 >= i64(bare.mainCells()) * (100 - p.landPct));
    // Half-full lakes may for a while leave a dry patch behind them that a full one covers. Places are never in one (lost, above)
    const bool full = std::all_of(s.lake.begin(), s.lake.end(), [&](u8 v) { return v == w.steps(); });
    CHECK((left - t.mainCells()) * 100 <= i64(bare.mainCells()) * p.cutOffPct * (full ? 1 : 2));
}
static void checkPlan(const Terrain& t, const WaterPlan& w, const WaterParams& p) {
    int bad = 0;
    for (const Lake& l : w.lakes()) {
        bad += static_cast<i32>(l.levels.size()) != w.steps() || l.levels[0] <= l.bottom || l.levels.back() - l.bottom < p.minDepth;
        for (size_t i = 1; i < l.levels.size(); i++) bad += l.levels[i] <= l.levels[i - 1];
    }
    for (size_t n = 0; n < w.rivers().size(); n++) {
        const River& r = w.rivers()[n];
        const int before = bad;
        bad += r.points.size() < 3 || r.river >= static_cast<i32>(n) || (r.from >= 0 && r.from == r.lake);
        i32 end = 0;                               // the last point before the lake it ends in
        bool there = false;
        for (size_t i = 0; i < r.points.size(); i++) {
            const RiverPoint& q = r.points[i];
            const bool under = w.wet(w.at(kWaterFull), cellAt(q.pos)) == Wet::Lake;
            if (i) bad += q.surface > r.points[i - 1].surface || q.width < r.points[i - 1].width || dist(q.pos, r.points[i - 1].pos) > 12 * kMetre;
            bad += q.cut < 0 || q.cut > p.maxCut || q.width < p.widthMin || q.width > p.widthMax;
            if (!under) bad += q.surface > t.heightAt(q.pos);
            there = there || (r.lake >= 0 && w.lakeAt(cellAt(q.pos)) == r.lake);
            if (!there) end = q.surface;
        }
        if (r.from >= 0) bad += r.points[0].surface != w.lakes()[size_t(r.from)].levels.back();
        if (r.lake >= 0) bad += !there || end < w.lakes()[size_t(r.lake)].levels.back();
        else if (r.river >= 0) {
            bool meets = false;
            for (const RiverPoint& q : w.rivers()[size_t(r.river)].points) meets = meets || (q.pos == r.points.back().pos && q.surface <= r.points.back().surface);
            bad += !meets;
        } else { const Vec2i q = r.points.back().pos; bad += std::min({q.x, q.y, kWorldSize - 1 - q.x, kWorldSize - 1 - q.y}) > 0; }
        if (bad != before) std::printf("  river %zu of %zu points is wrong: from %d, into lake %d, river %d\n", n, r.points.size(), r.from, r.lake, r.river);
    }
    CHECK(bad == 0);
}
static void maps(u64 first, u64 last) {
    const GameData d = data();
    const WaterParams p;
    int lakes = 0, rivers = 0, into = 0, out = 0, fewest = 99;
    i64 metres = 0, cells = 0;
    double sum = 0, worst = 0, nav = 0;
    i32 land = 0, cut = 0;
    for (u64 seed = first; seed <= last; seed++) {
        const Terrain t = Terrain::generate(seed, d.world);
        const std::vector<WaterPlace> dry = places(d, seed, seed % 3 == 0 ? 80 : 0);
        auto a = std::chrono::steady_clock::now();
        const WaterPlan w = WaterPlan::make(t, dry, p);
        const double m = ms(a);
        sum += m; worst = std::max(worst, m);
        CHECK(w.hash() == WaterPlan::make(t, dry, p).hash());
        checkPlan(t, w, p);
        i32 area = 0;
        for (const Lake& l : w.lakes()) area += static_cast<i32>(l.cells.size());
        lakes += static_cast<int>(w.lakes().size()); fewest = std::min(fewest, static_cast<int>(w.lakes().size())); cells += area;
        i32 length = 0;
        for (const River& r : w.rivers()) { rivers++; into += r.lake >= 0; out += r.from >= 0; for (size_t i = 1; i < r.points.size(); i++) length += dist(r.points[i].pos, r.points[i - 1].pos); for (const RiverPoint& q : r.points) cut = std::max(cut, q.cut); }
        metres += length / kMetre;
        // Every rise of all lakes together, then lakes left behind at random
        for (i32 s = 1; s <= w.steps(); s++) { WaterState st = w.dry(); std::fill(st.lake.begin(), st.lake.end(), u8(s)); w.setRivers(st, s * kWaterFull / w.steps()); checkGround(t, w, st, dry, p); }
        Rng r{seed};
        WaterState mix = w.at(600);
        for (u8& s : mix.lake) s = static_cast<u8>(r.range(0, w.steps()));
        CHECK(w.fits(mix));
        checkGround(t, w, mix, dry, p);
        Terrain full = t;
        std::vector<Block> blocks = w.blocks(w.at(kWaterFull));
        a = std::chrono::steady_clock::now(); full.setBlocks(std::move(blocks)); nav += ms(a);
        land = std::max(land, 100 - static_cast<i32>(i64(full.mainCells()) * 100 / t.mainCells()));
        std::printf("  map %2d: %3zu places, %zu lakes %6d m2, %2zu rivers %5d m, drivable %6d -> %6d cells, %.0f ms\n", int(seed), dry.size(), w.lakes().size(), area * 4, w.rivers().size(), length / kMetre, t.mainCells(), full.mainCells(), m);
    }
    const double n = double(last - first + 1);
    std::printf("  per map: %.1f lakes (fewest %d) %.0f m2, %.1f rivers %.0f m; %d end in a lake, %d leave one; deepest bed %d cm; most land lost %d%%\n", lakes / n, fewest, cells * 4 / n, rivers / n, metres / n, into, out, cut * 100 / kMetre, land);
    std::printf("  planning %.1f ms average, %.1f ms worst; Terrain::setBlocks %.1f ms average\n", sum / n, worst, nav / n);
    CHECK(fewest >= 4); CHECK(into > 0 && out > 0);
}

// A plain at height 0 with round bowls: 45 m wide, 6 m deep
static std::vector<i32> bowls(const std::vector<Vec2i>& at) {
    std::vector<i32> h(size_t(kVerts) * kVerts, 0);
    for (i32 y = 0; y < kVerts; y++) for (i32 x = 0; x < kVerts; x++) for (Vec2i c : at) {
        const i64 d = dist({x * kCellSize, y * kCellSize}, c), r = 45 * kMetre;
        if (d < r) h[size_t(y) * kVerts + size_t(x)] = static_cast<i32>(-6 * kMetre * (r - d) / r);
    }
    return h;
}

int main(int argc, char** argv) {
    return runTests({
        {"water: maps 1 to 20", [] { maps(1, 20); }},
        {"water: maps 21 to 40", [] { maps(21, 40); }},
        {"water: maps 41 to 60", [] { maps(41, 60); }},
        {"water: same result on every computer", [] {
            const GameData d = data();
            Hasher h;
            for (u64 seed : {3, 14, 27}) h.add(WaterPlan::make(Terrain::generate(seed, d.world), {{{512 * kMetre, 512 * kMetre}, 40 * kMetre}}, {}).hash());
            std::printf("  hash %016llx\n", static_cast<unsigned long long>(h.h));
            CHECK(h.h == 0x10a580c5cc136413ull);
        }},
        {"water: rises with the water that has fallen", [] {
            const GameData d = data();
            const Terrain t = Terrain::generate(8, d.world);
            const WaterPlan w = WaterPlan::make(t, places(d, 8, 0), {});
            CHECK(w.at(0) == w.dry() && w.at(-5) == w.dry() && w.at(INT32_MIN) == w.dry());
            const WaterState full = w.at(kWaterFull);
            CHECK(full == w.at(INT32_MAX));
            for (u8 s : full.lake) CHECK(s == w.steps());
            for (u8 s : full.river) CHECK(s == w.steps());
            WaterState last = w.dry();
            int most = 0, wrong = 0;
            for (i32 v = 0; v <= kWaterFull; v++) {
                const WaterState s = w.at(v);
                int rises = 0;
                for (size_t i = 0; i < s.lake.size(); i++) { rises += s.lake[i] - last.lake[i]; wrong += s.lake[i] < last.lake[i]; }
                for (size_t i = 0; i < s.river.size(); i++) wrong += s.river[i] < last.river[i] || (s.river[i] && w.rivers()[i].from >= 0 && s.lake[size_t(w.rivers()[i].from)] < w.steps());
                most = std::max(most, rises);
                if (!(s == last)) {
                    std::vector<i32> c;
                    for (i32 k = 0; k < kCells * kCells; k++) if (w.wet(s, k) != w.wet(last, k)) c.push_back(k);
                    wrong += c != w.changed(last, s);
                }
                last = s;
            }
            CHECK(most == 1); CHECK(wrong == 0);
            for (size_t i = 0; i < w.rivers().size(); i++) {
                const auto [a, b] = w.shown(full, i);
                CHECK(a < b && b <= w.rivers()[i].points.size());
                CHECK(w.shown(w.dry(), i).second == 0);
                CHECK(w.width(full, i, a) == w.rivers()[i].points[a].width);
            }
            WaterState odd = full;
            odd.lake[0] = static_cast<u8>(w.steps() + 1); CHECK(!w.fits(odd));
            odd = full; odd.river.pop_back(); CHECK(!w.fits(odd));
            CHECK(w.wet(full, -1) == Wet::Dry && w.wet(full, kCells * kCells) == Wet::Dry);
        }},
        {"water: a bowl on a plain, buildings and rovers in the way", [] {
            const GameData d = data();
            const Vec2i at{400 * kMetre, 400 * kMetre};
            const Terrain t = Terrain::fromHeights(bowls({at}), d.world, {700 * kMetre, 700 * kMetre});
            const WaterPlan w = WaterPlan::make(t, {{{700 * kMetre, 700 * kMetre}, 40 * kMetre}}, {});
            CHECK(w.lakes().size() == 1);
            if (w.lakes().size() != 1) return;
            WaterState s = w.dry();
            const Vec2i c = Terrain::cellOf(at), side{at.x + 30 * kMetre, at.y};
            CHECK(!w.surface(s, at) && !w.surface(w.at(kWaterFull), {700 * kMetre, 700 * kMetre}));
            CHECK(w.surface(w.at(kWaterFull), at) == w.lakes()[0].levels.back());
            CHECK(w.mayRise(t, s, 0, {}, 2, {}) == Rise::Ready);
            CHECK(w.mayRise(t, s, 0, {{c.x - 2, c.y - 2, 4}}, 2, {}) == Rise::Building);
            CHECK(w.mayRise(t, s, 0, {{INT32_MIN, INT32_MAX, INT32_MAX}, {c.x + 100, c.y, 4}, {c.x, c.y, -3}}, INT32_MIN, {}) == Rise::Ready);
            CHECK(w.mayRise(t, s, 7, {}, 2, {}) == Rise::Full);
            // A building half way up the slope stops it half way
            const Block hut{Terrain::cellOf(side).x - 2, Terrain::cellOf(side).y - 2, 4};
            Terrain now = t;
            now.setBlocks({hut});
            while (w.mayRise(now, s, 0, {hut}, 3, {side}) == Rise::Ready) {
                const std::vector<Vec2i> cars{at, {at.x - 20 * kMetre, at.y + 3}, {600 * kMetre, 600 * kMetre + 7}}, go = w.wayOut(now, s, 0, cars);
                s.lake[0]++;
                std::vector<Block> b = w.blocks(s);
                b.push_back(hut);
                now.setBlocks(std::move(b));
                CHECK(go.size() == 3 && go[2] == cars[2] && go[0] != cars[0]);
                for (size_t i = 0; i < go.size(); i++) CHECK(now.region(cellAt(go[i])) == now.mainRegion() && (go[i] == cars[i] || now.region(cellAt(cars[i])) != now.mainRegion()));
            }
            std::printf("  stopped after %d of %d rises\n", s.lake[0], w.steps());
            CHECK(s.lake[0] > 0 && s.lake[0] < w.steps());
            CHECK(w.mayRise(now, s, 0, {hut}, 3, {}) == Rise::Building);
            s.lake[0] = static_cast<u8>(w.steps());
            CHECK(w.mayRise(now, s, 0, {}, 0, {}) == Rise::Full && w.wayOut(now, s, 0, {at})[0] == at);
        }},
        {"water: foretells exactly the ground the game will have", [] {
            const GameData d = data();
            for (u64 seed : {2, 5, 11}) {
                const Terrain bare = Terrain::generate(seed, d.world);
                const WaterPlan w = WaterPlan::make(bare, places(d, seed, 0), {});
                Rng r{seed};
                WaterState s = w.at(500);
                std::vector<Block> huts;
                for (int i = 0; i < 40; i++) huts.push_back({r.range(10, 490), r.range(10, 490), 6});
                const auto stand = [&](const WaterState& st) { Terrain t = bare; std::vector<Block> b = w.blocks(st); b.insert(b.end(), huts.begin(), huts.end()); t.setBlocks(std::move(b)); return t; };
                for (size_t l = 0; l < w.lakes().size(); l++) {
                    if (s.lake[l] >= w.steps()) continue;
                    const Terrain now = stand(s);
                    std::vector<Vec2i> cars;
                    for (int i = 0; i < 4000; i++) cars.push_back({w.lakes()[l].deepest.x + r.range(-90, 90) * kMetre, w.lakes()[l].deepest.y + r.range(-90, 90) * kMetre});
                    std::erase_if(cars, [](Vec2i p) { return p.x < 0 || p.y < 0 || p.x >= kWorldSize || p.y >= kWorldSize; });
                    const auto a = std::chrono::steady_clock::now();
                    const std::vector<Vec2i> go = w.wayOut(now, s, l, cars);
                    if (!l) std::printf("  map %d: way out for %zu points %.1f ms\n", int(seed), cars.size(), ms(a));
                    s.lake[l]++;
                    const Terrain then = stand(s);
                    int wrong = 0;
                    for (size_t i = 0; i < go.size(); i++) wrong += (go[i] == cars[i]) != (then.region(cellAt(cars[i])) == then.mainRegion() || go[i] == Terrain::cellCentre(cellAt(cars[i]))) || then.region(cellAt(go[i])) != then.mainRegion();
                    CHECK(wrong == 0);
                }
            }
        }},
        {"water: never cuts the only way", [] {
            // A wall across the map with one gap, and a bowl right in the gap
            const GameData d = data();
            std::vector<i32> h = bowls({{512 * kMetre, 512 * kMetre}});
            for (i32 y = 0; y < kVerts; y++) if (std::abs(y * 2 - 512) > 40) for (i32 x = 254; x <= 258; x++) h[size_t(y) * kVerts + size_t(x)] = 20 * kMetre;
            const Terrain t = Terrain::fromHeights(std::move(h), d.world, {200 * kMetre, 512 * kMetre});
            const std::vector<WaterPlace> dry{{{200 * kMetre, 512 * kMetre}, 20 * kMetre}, {{800 * kMetre, 300 * kMetre}, 14 * kMetre}};
            const WaterPlan w = WaterPlan::make(t, dry, {});
            for (i32 v = 0; v <= kWaterFull; v += 50) checkGround(t, w, w.at(v), dry, {});
            // The same with nothing to protect: it would fill, were it not for the share of land it cuts off
            WaterParams loose; loose.landPct = loose.cutOffPct = 100;
            const WaterPlan all = WaterPlan::make(t, {}, loose);
            CHECK(all.lakes().size() == 1);
            CHECK(w.lakes().empty() || w.lakes()[0].levels.back() < all.lakes()[0].levels.back());
            // Built later and not known to the plan: the way is found to be in danger while playing
            WaterState s = all.dry();
            Terrain now = t;
            Rise r;
            while ((r = all.mayRise(now, s, 0, {}, 2, {dry[0].pos, dry[1].pos})) == Rise::Ready) { s.lake[0]++; now.setBlocks(all.blocks(s)); CHECK(now.region(cellAt(dry[1].pos)) == now.region(cellAt(dry[0].pos))); }
            CHECK(r == Rise::CutsOff);
        }},
        {"water: flat, steep and wild ground, nonsense from outside", [] {
            const GameData d = data();
            const size_t n = size_t(kVerts) * kVerts;
            const Vec2i mid{512 * kMetre, 512 * kMetre};
            const auto run = [&](const char* name, std::vector<i32> h, const std::vector<WaterPlace>& dry, const WaterParams& p, bool usual = true) {
                const Terrain t = Terrain::fromHeights(std::move(h), d.world, mid);
                const auto a = std::chrono::steady_clock::now();
                const WaterPlan w = WaterPlan::make(t, dry, p);
                std::printf("  %s: %zu lakes, %zu rivers, %.0f ms\n", name, w.lakes().size(), w.rivers().size(), ms(a));
                CHECK(w.fits(w.at(500)));
                if (usual) { checkPlan(t, w, p); for (i32 v : {100, 500, 1000}) checkGround(t, w, w.at(v), dry, p); }
                return w;
            };
            CHECK(run("flat", std::vector<i32>(n, 0), {}, {}).lakes().empty());
            run("highest possible", std::vector<i32>(n, INT32_MAX), {}, {});
            run("lowest possible", std::vector<i32>(n, INT32_MIN), {}, {});
            std::vector<i32> h(n);
            const auto fill = [&](auto f) { for (i32 y = 0; y < kVerts; y++) for (i32 x = 0; x < kVerts; x++) h[size_t(y) * kVerts + size_t(x)] = f(x, y); return h; };
            CHECK(run("slope", fill([](i32 x, i32) { return x * 300; }), {}, {}).lakes().empty());
            run("pit", fill([](i32 x, i32 y) { return (std::abs(x - 256) + std::abs(y - 256)) * 300; }), {{mid, 20 * kMetre}}, {});
            run("peak", fill([](i32 x, i32 y) { return -(std::abs(x - 256) + std::abs(y - 256)) * 300; }), {{mid, 20 * kMetre}}, {});
            run("steps", fill([](i32 x, i32 y) { return ((x / 40 + y / 40) % 3) * 700; }), {{mid, 20 * kMetre}}, {});
            Rng r{9};
            run("noise", fill([&](i32, i32) { return r.range(-kMetre, kMetre); }), {}, {});
            run("wild noise", fill([&](i32, i32) { return static_cast<i32>(r.next()) / 4; }), {}, {});
            run("wild squares", fill([](i32 x, i32 y) { return (x / 30 + y / 30) % 2 ? INT32_MAX / 4 : INT32_MIN / 4; }), {}, {}); // Terrain itself cannot take larger steps
            // Wild settings and places on real ground
            const std::vector<i32> real = Terrain::generate(4, d.world).heights();
            WaterParams lo, hi;
            for (i32* v : {&lo.lakes, &lo.steps, &lo.lakeMin, &lo.lakeMax, &lo.minDepth, &lo.apart, &lo.landPct, &lo.cutOffPct, &lo.rivers, &lo.riverMin, &lo.widthMin, &lo.widthMax, &lo.maxCut, &lo.fordPct}) *v = INT32_MIN;
            for (i32* v : {&hi.lakes, &hi.steps, &hi.lakeMin, &hi.lakeMax, &hi.minDepth, &hi.apart, &hi.landPct, &hi.cutOffPct, &hi.rivers, &hi.riverMin, &hi.widthMin, &hi.widthMax, &hi.maxCut, &hi.fordPct}) *v = INT32_MAX;
            run("smallest settings", real, {}, lo, false);
            run("largest settings", real, {}, hi, false);
            WaterParams many; many.lakes = kMostLakes; many.rivers = kMostRivers; many.steps = kLakeSteps; many.apart = 0; many.lakeMin = 20; many.minDepth = kMetre / 2; many.riverMin = 20 * kMetre; many.landPct = 40; many.cutOffPct = 5;
            run("as much water as possible", real, {{mid, 40 * kMetre}}, many);
            run("wild places", real, {{{INT32_MIN, INT32_MAX}, INT32_MAX}, {{-1, 5}, -7}, {{INT32_MAX, INT32_MAX}, 14 * kMetre}, {mid, INT32_MIN}}, {});
            CHECK(run("too many places", real, std::vector<WaterPlace>(kMostWaterPlaces + 1, {mid, kMetre}), {}).lakes().empty());
            std::vector<WaterPlace> crowd;
            for (size_t i = 0; i < kMostWaterPlaces; i++) crowd.push_back({{r.range(0, kWorldSize - 1), r.range(0, kWorldSize - 1)}, 14 * kMetre});
            run("4096 places", real, crowd, {});
        }},
        {"game: the rain fills lakes, and nobody drowns or is cut off", [] {
            for (u64 seed : {1, 5, 8}) {
                Sim s(wetData(), wetMatch(seed)), other(wetData(), wetMatch(seed));
                std::map<UnitId, int> swims; int longest = 0, wetBuildings = 0; size_t news[2]{};
                i32 before = 0;
                bool falls = false;
                for (int i = 0; i < 780 * kTicksPerSecond; i++) {
                    s.step(); other.step();
                    for (auto& e : s.takeEvents()) if (e.type == EventType::WaterCame) news[e.object & 1]++;
                    for (auto& u : s.units()) { int& n = swims[u.id]; n = !s.flies(u) && s.wetAt(u.pos) == Wet::Lake ? n + 1 : 0; longest = std::max(longest, n); }
                    if (i % 200) continue;
                    i32 now = 0; for (u8 v : s.waterNow().lake) now += v;
                    falls = falls || now < before; before = now;
                    for (auto& b : s.buildings()) { const i32 h = s.typeOf(b).size * kCellSize / 2; for (i32 y = -h; y < h; y += kCellSize) for (i32 x = -h; x < h; x += kCellSize) wetBuildings += s.wetAt({b.pos.x + x, b.pos.y + y}) != Wet::Dry; }
                }
                int lost = 0, plants = 0;
                for (auto& d : s.deposits()) if (d.amount > 0) { const i32 c = s.terrain().nearestInRegion(d.pos, s.terrain().mainRegion()); lost += c < 0 || dist(Terrain::cellCentre(c), d.pos) > 9 * kMetre; }
                for (i32 c = 0; c < kCells * kCells; c++) lost += s.waterPlan().wet(s.waterNow(), c) == Wet::Lake && s.terrain().passable(c);
                for (size_t i = 0; i < s.plants().size(); i++) if (s.plants()[i].kind) { int n = 0; for (i32 k = 0; k < 16; k++) n += s.wetAt({i32(i % 128) * 8 * kMetre + (k % 4) * 2 * kMetre + kMetre, i32(i / 128) * 8 * kMetre + (k / 4) * 2 * kMetre + kMetre}) == Wet::Lake; plants += n > 8; }
                std::printf("  map %d: rises %d of %zu, longest swim %.1f s, %d mm\n", int(seed), before, s.waterNow().lake.size() * size_t(s.waterPlan().steps()), longest / 20.0, int(s.waterFallen() / kSupply));
                CHECK(before > 30 && !falls && longest < 8 * kTicksPerSecond && !wetBuildings && !lost && !plants);
                CHECK(news[0] == 1 && news[1] == 1 && s.hash() == other.hash());
            }
        }},
        {"game: saved while the lakes rise", [] {
            const GameData d = wetData();
            Sim s(d, wetMatch(3));
            const auto rises = [&] { i32 n = 0; for (u8 v : s.waterNow().lake) n += v; return n; };
            for (int i = 0; i < 600 * kTicksPerSecond && rises() < 20; i++) s.step();
            CHECK(rises() == 20);
            const Bytes b = s.save();
            Sim t = Sim::load(d, b);
            CHECK(t.hash() == s.hash() && t.waterNow() == s.waterNow() && t.waterPlan().hash() == s.waterPlan().hash());
            for (int i = 0; i < 120 * kTicksPerSecond; i++) { s.step(); t.step(); }
            CHECK(t.hash() == s.hash() && rises() > 20);
            GameData o = d; o.water.lakes--;
            CHECK(o.digest(false) != d.digest(false));
        }},
        {"game: pumps need water, fords are slow, and a building holds a lake back", [] {
            const GameData d = wetData(false);
            u8 pump = 0, solar = 0; for (size_t i = 1; i < d.buildings.size(); i++) { if (d.buildings[i].atWater && !d.buildings[i].harbour) pump = u8(i); if (d.buildings[i].id == "solar") solar = u8(i); }
            CHECK(pump);
            SimConfig c; c.seed = 6; c.colony = c.sandbox = true;
            Sim s(d, c);
            const auto put = [&](u8 type, Vec2i p) { Command k; k.tick = s.tick(); k.type = CommandType::Place; k.target = p; k.building = type; const size_t n = s.buildings().size(); s.queue(k); s.step(); return s.buildings().size() > n; };
            // Pipes towards the nearest lake, then a building in its way
            const WaterPlan& w = s.waterPlan();
            size_t lake = 0; const Vec2i home = s.buildings()[0].pos;
            for (size_t l = 1; l < w.lakes().size(); l++) if (dist(w.lakes()[l].deepest, home) < dist(w.lakes()[lake].deepest, home)) lake = l;
            const Vec2i to = w.lakes()[lake].deepest;
            const auto nearest = [&](u8 type, Vec2i by, auto good) { Vec2i best{-1, -1}; for (i32 y = -48; y <= 48; y += 2) for (i32 x = -48; x <= 48; x += 2) { const Vec2i p{by.x + x * kMetre, by.y + y * kMetre}; if (p.x < 0 || p.y < 0 || p.x >= kWorldSize || p.y >= kWorldSize) continue; if (s.canPlace(0, type, p, true) == Placing::Ok && good(p) && (best.x < 0 || dist2(p, to) < dist2(best, to)) && s.canPlace(0, type, p) == Placing::Ok) best = p; } return best; };
            Vec2i last = home;
            for (int i = 0; i < 40; i++) { const Vec2i p = nearest(solar, last, [&](Vec2i q) { return !s.holdsLake(solar, q); }); if (p.x < 0 || dist2(p, to) >= dist2(last, to)) break; CHECK(put(solar, p)); last = p; }
            CHECK(dist(last, to) < 90 * kMetre);
            CHECK(s.canPlace(0, pump, nearest(solar, last, [](Vec2i) { return true; })) == Placing::NeedsWater);
            // Now it rains until everything is full
            for (int i = 0; i < 900 * kTicksPerSecond; i++) s.step();
            for (u8 v : s.waterNow().lake) CHECK(v == w.steps());
            const Vec2i at = nearest(pump, last, [](Vec2i) { return true; });
            CHECK(at.x >= 0 && put(pump, at));
            const i32 had = s.colony(0).whole(Ice), make = d.buildings[pump].make[Ice];
            for (int i = 0; i < 120 * kTicksPerSecond; i++) s.step();
            std::printf("  the pump brought %d in two minutes at %d%% power, %d m from the water's middle\n", s.colony(0).whole(Ice) - had, s.colony(0).speed / 10, dist(at, to) / kMetre);
            CHECK(s.colony(0).whole(Ice) > had + make / 2);
            // River beds stay free
            int beds = 0, bad = 0;
            for (i32 k = 0; k < kCells * kCells; k += 7) if (w.riverBed(k)) { beds++; bad += s.canPlace(0, solar, Terrain::cellCentre(k)) == Placing::Ok; }
            CHECK(beds > 20 && !bad);
            // Through a river and back
            i32 dry = 0, ford = 0;
            for (size_t r = 0; r < w.rivers().size() && !ford; r++) {
                const auto& pts = w.rivers()[r].points; if (pts.size() < 16) continue;
                const size_t m = pts.size() / 2; const Vec2i a = pts[m].pos, f = normalize(pts[m + 2].pos.x - pts[m - 2].pos.x, pts[m + 2].pos.y - pts[m - 2].pos.y);
                for (int side : {1, -1}) { // along the bed and then out
                    Command k; k.tick = s.tick(); k.type = CommandType::Move; k.units = {1}; k.target = {a.x - f.y * side * 40 / 16, a.y + f.x * side * 40 / 16}; s.queue(k);
                    int in = 0;
                    for (int i = 0; i < 150 * kTicksPerSecond; i++) { s.step(); const Unit& u = s.units()[0]; if (s.wetAt(u.pos) == Wet::River) { if (++in > kTicksPerSecond) ford = std::max(ford, u.speed); } else { in = 0; dry = std::max(dry, u.speed); } if (u.state == UnitState::Idle && i > 5) break; }
                }
            }
            std::printf("  fastest %d on dry ground, %d in a river\n", dry, ford);
            CHECK(ford > 0 && ford <= dry * 65 / 100);
            // A field on the bed of a lake: the water stops short of it
            Sim h(d, c);
            Command k; k.type = CommandType::Place; k.building = solar;
            Vec2i spot{-1, -1};
            for (const Lake& l : h.waterPlan().lakes()) for (i32 cell : l.cells) if (const Vec2i p = h.snap(solar, Terrain::cellCentre(cell)); spot.x < 0 || dist2(p, home) < dist2(spot, home)) spot = p;
            GameData far = d; far.colony.pipeRange = 500 * kMetre;
            Sim g(far, c);
            k.target = spot; k.tick = 0; g.queue(k); g.step();
            if (g.buildings().size() < 2) for (i32 r = 1; r < 12 && g.buildings().size() < 2; r++) for (i32 x = -r; x <= r && g.buildings().size() < 2; x++) for (i32 y = -r; y <= r && g.buildings().size() < 2; y++) { const Vec2i p{spot.x + x * 2 * kMetre, spot.y + y * 2 * kMetre}; if (g.holdsLake(solar, p) && g.canPlace(0, solar, p) == Placing::Ok) { k.target = p; k.tick = g.tick(); g.queue(k); g.step(); } }
            CHECK(g.buildings().size() == 2);
            CHECK(g.holdsLake(solar, g.buildings()[1].pos));
            for (int i = 0; i < 900 * kTicksPerSecond; i++) g.step();
            int held = 0; for (u8 v : g.waterNow().lake) held += v < g.waterPlan().steps();
            bool wet = false; const Vec2i m = g.buildings()[1].pos; for (i32 y = -10; y <= 10; y += 2) for (i32 x = -10; x <= 10; x += 2) wet = wet || (std::max(std::abs(x), std::abs(y)) < 9 && g.wetAt({m.x + x * kMetre, m.y + y * kMetre}) == Wet::Lake);
            CHECK(held == 1 && !wet);
        }},
    }, argc, argv);
}
