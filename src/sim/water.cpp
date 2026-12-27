#include "sim/water.h"
#include <algorithm>
#include <queue>

namespace rf {
namespace {
constexpr i32 kN = kCells * kCells, kV = kVerts * kVerts;
// A wall closes ground at most 4 cells away along each axis, 5 along both together (see Terrain::buildNavigation),
// so lakes this far outside a circle leave every cell inside it exactly as drivable as it was.
constexpr i32 kNavReach = 12 * kMetre;
constexpr i32 kFreeboard = kMetre / 5; // rivers lie this far below the lowest ground beside them
using Mask = std::vector<u8>;

i32 vert(i32 x, i32 y) { return y * kVerts + x; }
Vec2i vertPos(i32 v) { return {(v % kVerts) * kCellSize, (v / kVerts) * kCellSize}; }

// ---- drivable ground with more walls ----------------------------------------------
// Terrain calls ground drivable wherever a square of 4 x 4 cells fits that neither holds nor touches a wall. An open
// square of the old map is such a square, so the same rule can be applied again from the outside, for new walls only.
void addWall(Mask& shut, i32 cell) { // lakes keep clear of the map's border, so all neighbours exist
    for (i32 d : {0, 1, -1, kCells, -kCells}) if (cell + d >= 0 && cell + d < kN) shut[size_t(cell + d)] = 1;
}
Mask openWith(const Mask& shut) { // shut: closed before, or in or beside a new wall
    Mask a(size_t(kN), 1), b(size_t(kN), 1);
    for (i32 y = 0; y < kCells; y++) { // a = 1: some cell of the 4 to the right is shut
        const u8* s = &shut[size_t(y) * kCells];
        u8* o = &a[size_t(y) * kCells];
        for (i32 x = 0; x + 3 < kCells; x++) o[x] = s[x] | s[x + 1] | s[x + 2] | s[x + 3];
    }
    for (i32 y = 0; y + 3 < kCells; y++) for (i32 x = 0; x < kCells; x++) { // b = 1: no free square starts here
        const u8* s = &a[size_t(y) * kCells + size_t(x)];
        b[size_t(y) * kCells + size_t(x)] = s[0] | s[kCells] | s[2 * kCells] | s[3 * kCells];
    }
    // And back: a cell is open if one of the squares covering it is free
    for (i32 y = 0; y < kCells; y++) {
        const u8* s = &b[size_t(y) * kCells];
        u8* o = &a[size_t(y) * kCells];
        for (i32 x = 0; x < 3; x++) { o[x] = 1; for (i32 i = 0; i <= x; i++) o[x] &= s[x - i]; }
        for (i32 x = 3; x < kCells; x++) o[x] = s[x] & s[x - 1] & s[x - 2] & s[x - 3];
    }
    Mask open(static_cast<size_t>(kN));
    for (i32 y = 0; y < kCells; y++) for (i32 x = 0; x < kCells; x++) {
        u8 v = 1;
        for (i32 j = 0; j < 4 && j <= y; j++) v &= a[size_t(y - j) * kCells + size_t(x)];
        open[size_t(y) * kCells + size_t(x)] = !v;
    }
    return open;
}
// Connected areas, from runs of open cells in each row.
struct Areas {
    struct Run { i32 from, to, up; };              // cells [from, to), and the run it hangs on
    std::vector<Run> runs;
    std::vector<i32> rowStart, size;               // size per root
    i32 main = -1;                                 // root of the largest
    i32 root(i32 r) { while (runs[size_t(r)].up != r) r = runs[size_t(r)].up = runs[size_t(runs[size_t(r)].up)].up; return r; }
    explicit Areas(const Mask& open) {
        i32 before = 0;
        for (i32 y = 0; y < kCells; y++) {
            const i32 row = static_cast<i32>(runs.size());
            rowStart.push_back(row);
            for (i32 x = 0; x < kCells;) {
                const i32 base = y * kCells;
                if (!open[size_t(base + x)]) { x++; continue; }
                const i32 from = x;
                while (x < kCells && open[size_t(base + x)]) x++;
                const i32 me = static_cast<i32>(runs.size());
                runs.push_back({base + from, base + x, me});
                while (before < row && runs[size_t(before)].to + kCells <= base + from) before++;
                for (i32 k = before; k < row && runs[size_t(k)].from + kCells < base + x; k++) {
                    const i32 p = root(k), q = root(me);
                    if (p != q) runs[size_t(std::max(p, q))].up = std::min(p, q);
                }
            }
            before = row;
        }
        rowStart.push_back(static_cast<i32>(runs.size()));
        size.assign(runs.size(), 0);
        for (i32 r = 0; r < static_cast<i32>(runs.size()); r++) size[size_t(root(r))] += runs[size_t(r)].to - runs[size_t(r)].from;
        for (i32 r = 0; r < static_cast<i32>(runs.size()); r++) if (size[size_t(r)] > (main < 0 ? 0 : size[size_t(main)])) main = r;
    }
    i32 of(i32 cell) { // root, or -1 for closed ground
        const i32 y = cell / kCells;
        i32 lo = rowStart[size_t(y)], hi = rowStart[size_t(y + 1)];
        while (lo < hi) { const i32 m = (lo + hi) / 2; if (runs[size_t(m)].to <= cell) lo = m + 1; else hi = m; }
        return lo < rowStart[size_t(y + 1)] && runs[size_t(lo)].from <= cell ? root(lo) : -1;
    }
    i32 mainSize() const { return main < 0 ? 0 : size[size_t(main)]; }
};
// Nearest cell that f accepts, at most 'most' rings of cells out. -1: none
template <class F> i32 nearestCell(Vec2i p, i32 most, F&& f) {
    const Vec2i c = Terrain::cellOf(p);
    i32 best = -1;
    i64 bestD = INT64_MAX;
    for (i32 r = 0; r <= most; r++) {
        if (best >= 0 && i64(r - 1) * kCellSize * (r - 1) * kCellSize > bestD) break;
        for (i32 y = c.y - r; y <= c.y + r; y++) for (i32 x = c.x - r; x <= c.x + r; x += (y == c.y - r || y == c.y + r) ? 1 : std::max(1, 2 * r)) {
            if (!Terrain::inside(x, y)) continue;
            const i32 i = Terrain::cellIndex(x, y);
            const i64 d = dist2(Terrain::cellCentre(i), p);
            if (d < bestD && f(i)) { bestD = d; best = i; }
        }
    }
    return best;
}
Mask shutOf(const Terrain& t) { Mask m(static_cast<size_t>(kN)); for (i32 i = 0; i < kN; i++) m[size_t(i)] = !t.passable(i); return m; }

// ---- hollows ------------------------------------------------------------------------
struct Hollow { i32 deepest, level, count; i64 worth; };
// Lets water rise everywhere at once, lowest ground first. Pools meet and become one. A pool is finished, and noted with
// its level, when it would touch ground that must stay dry (the map's edge too, so none can run out) or gets too large.
std::vector<Hollow> findHollows(const Terrain& t, const Mask& never, const WaterParams& p) {
    const std::vector<i32>& h = t.heights();
    const auto [loIt, hiIt] = std::minmax_element(h.begin(), h.end());
    const i64 lo = *loIt, unit = std::max<i64>(64, (i64(*hiIt) - lo) / 4096 + 1);
    const auto bucket = [&](i32 v) { return static_cast<size_t>((i64(h[size_t(v)]) - lo) / unit); };
    std::vector<i32> start(bucket(static_cast<i32>(hiIt - h.begin())) + 2, 0), order(static_cast<size_t>(kV));
    for (i32 v = 0; v < kV; v++) start[bucket(v) + 1]++;
    for (size_t b = 1; b < start.size(); b++) start[b] += start[b - 1];
    for (i32 v = 0; v < kV; v++) order[size_t(start[bucket(v)]++)] = v;

    struct Pool { i32 up = -1, count = 0, deepest = 0; bool done = false; };
    std::vector<Pool> pool(static_cast<size_t>(kV));
    const auto find = [&](i32 v) { while (pool[size_t(v)].up != v) v = pool[size_t(v)].up = pool[size_t(pool[size_t(v)].up)].up; return v; };
    std::vector<Hollow> out;
    const auto finish = [&](Pool& a, i64 level) {
        if (a.done) return;
        a.done = true;
        const i64 depth = level - h[size_t(a.deepest)];
        if (a.count >= p.lakeMin && depth >= p.minDepth) out.push_back({a.deepest, static_cast<i32>(level), a.count, 0});
    };
    for (i32 v : order) {
        const i64 level = lo + static_cast<i64>(bucket(v)) * unit; // everything lower is already in its pool
        pool[size_t(v)] = {v, 1, v, never[size_t(v)] != 0};
        const i32 x = v % kVerts, y = v / kVerts;
        for (i32 j = std::max(0, y - 1); j <= std::min(kVerts - 1, y + 1); j++) for (i32 i = std::max(0, x - 1); i <= std::min(kVerts - 1, x + 1); i++) {
            if (pool[size_t(vert(i, j))].up < 0) continue;
            i32 a = find(vert(i, j)), b = find(v);
            if (a == b) continue;
            if (pool[size_t(a)].count < pool[size_t(b)].count) std::swap(a, b);
            Pool &big = pool[size_t(a)], &small = pool[size_t(b)];
            if (big.done || small.done || big.count + small.count > p.lakeMax) { finish(big, level); finish(small, level); }
            big.count += small.count;
            if (h[size_t(small.deepest)] < h[size_t(big.deepest)] || (h[size_t(small.deepest)] == h[size_t(big.deepest)] && small.deepest < big.deepest)) big.deepest = small.deepest;
            small.up = a;
        }
    }
    return out;
}

// ---- the lie of the land for rivers --------------------------------------------------
// The map in squares of 8 m. 'down' leads from every square to the edge of the map, always over the lowest sill.
constexpr i32 kCoarse = kCells / 4, kC = kCoarse * kCoarse;
Vec2i coarsePos(i32 n) { return {(n % kCoarse) * 4 * kCellSize + 2 * kCellSize, (n / kCoarse) * 4 * kCellSize + 2 * kCellSize}; }
constexpr i32 kAroundX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, kAroundY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
struct Net { std::vector<i32> fill, down, order; };
Net drain(const std::vector<i32>& h, const std::vector<i32>& seeds, const Mask& closed) {
    Net n{std::vector<i32>(size_t(kC), 0), std::vector<i32>(size_t(kC), -1), {}};
    Mask seen = closed;
    using Item = std::pair<u64, i32>;              // height, then first come first served
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    u32 turn = 0;
    const auto push = [&](i32 c, i32 height, i32 to) {
        seen[size_t(c)] = 1; n.fill[size_t(c)] = height; n.down[size_t(c)] = to;
        open.push({u64(u32(i64(height) - INT32_MIN)) << 32 | turn++, c});
    };
    for (i32 s : seeds) if (!seen[size_t(s)]) push(s, h[size_t(s)], -1);
    while (!open.empty()) {
        const i32 c = open.top().second;
        open.pop();
        n.order.push_back(c);
        for (int k = 0; k < 8; k++) {
            const i32 x = c % kCoarse + kAroundX[k], y = c / kCoarse + kAroundY[k];
            if (x < 0 || y < 0 || x >= kCoarse || y >= kCoarse || seen[size_t(y * kCoarse + x)]) continue;
            const i32 to = y * kCoarse + x;
            push(to, std::max(h[size_t(to)], n.fill[size_t(c)]), c);
        }
    }
    // Where the ground really falls, take the steepest way instead of the first found
    for (i32 c : n.order) {
        i64 best = 0;
        if (n.down[size_t(c)] < 0) continue;
        for (int k = 0; k < 8; k++) {
            const i32 x = c % kCoarse + kAroundX[k], y = c / kCoarse + kAroundY[k], to = y * kCoarse + x;
            if (x < 0 || y < 0 || x >= kCoarse || y >= kCoarse || closed[size_t(to)] || !seen[size_t(to)]) continue;
            const i64 fall = (i64(n.fill[size_t(c)]) - n.fill[size_t(to)]) * (k < 4 ? 7 : 5);
            if (fall > best) { best = fall; n.down[size_t(c)] = to; }
        }
    }
    return n;
}
std::vector<i32> flowOf(const Net& n) {              // squares that drain through each
    std::vector<i32> f(size_t(kC), 1);
    for (size_t k = n.order.size(); k-- > 0;) if (const i32 d = n.down[size_t(n.order[k])]; d >= 0) f[size_t(d)] += f[size_t(n.order[k])];
    return f;
}
std::vector<Vec2i> smoothLine(std::vector<Vec2i> v) { // rounds the corners of a walk over squares; both ends stay
    const auto mid = [](Vec2i a, Vec2i b, i64 wa, i64 wb) { return Vec2i{static_cast<i32>((a.x * wa + b.x * wb) / (wa + wb)), static_cast<i32>((a.y * wa + b.y * wb) / (wa + wb))}; };
    for (int pass = 0; pass < 2; pass++) {
        std::vector<Vec2i> o = v;
        for (size_t i = 1; i + 1 < v.size(); i++) o[i] = mid(mid(v[i - 1], v[i + 1], 1, 1), v[i], 1, 1);
        v = std::move(o);
    }
    for (int pass = 0; pass < 2 && v.size() > 2; pass++) {
        std::vector<Vec2i> o{v[0]};
        for (size_t i = 0; i + 1 < v.size(); i++) { o.push_back(mid(v[i], v[i + 1], 3, 1)); o.push_back(mid(v[i], v[i + 1], 1, 3)); }
        o.push_back(v.back());
        v = std::move(o);
    }
    std::vector<Vec2i> o{v[0]};
    for (size_t i = 1; i < v.size(); i++) if (i + 1 == v.size() || dist(o.back(), v[i]) >= 7 * kMetre / 2) o.push_back(v[i]);
    return o;
}
i32 lineLength(const std::vector<RiverPoint>& v) { i32 n = 0; for (size_t i = 1; i < v.size(); i++) n += dist(v[i - 1].pos, v[i].pos); return n; }
} // namespace

WaterPlan WaterPlan::make(const Terrain& t, std::vector<WaterPlace> dryPlaces, WaterParams p) {
    WaterPlan w;
    const auto fix = [](i32& v, i32 lo, i32 hi) { v = std::clamp(v, lo, hi); };
    fix(p.lakes, 0, kMostLakes); fix(p.steps, 1, kLakeSteps); fix(p.lakeMin, 20, kN); fix(p.lakeMax, p.lakeMin, 60000);
    fix(p.minDepth, kMetre / 4, 1000 * kMetre); fix(p.apart, 0, kWorldSize); fix(p.landPct, 0, 100); fix(p.cutOffPct, 0, 100);
    fix(p.rivers, 0, kMostRivers); fix(p.riverMin, 10 * kMetre, 10000 * kMetre); fix(p.widthMin, kMetre, 40 * kMetre); fix(p.widthMax, p.widthMin, 40 * kMetre);
    fix(p.maxCut, 0, 100 * kMetre);
    for (WaterPlace& d : dryPlaces) d.radius = std::max(d.radius, 0);
    w.steps_ = p.steps;
    w.lakeOf_.assign(size_t(kN), kNone); w.lakeFrom_.assign(size_t(kN), kNone);
    w.riverOf_.assign(size_t(kN), kNone); w.riverFrom_.assign(size_t(kN), kNone); w.riverPoint_.assign(size_t(kN), 0);
    if (t.heights().size() != size_t(kV) || dryPlaces.size() > kMostWaterPlaces) return w;
    const std::vector<i32>& h = t.heights();

    // Ground no lake may touch: the border, and round every place that must stay dry
    Mask never(size_t(kV), 0);
    for (i32 v = 0; v < kV; v++) { const i32 x = v % kVerts, y = v / kVerts; if (std::min({x, y, kCells - x, kCells - y}) < 6) never[size_t(v)] = 1; }
    for (const WaterPlace& d : dryPlaces) {
        const i64 r = i64(d.radius) + kNavReach;
        const auto lo = [&](i32 c) { return static_cast<i32>(std::clamp<i64>((c - r) / kCellSize, 0, kCells)); };
        const auto hi = [&](i32 c) { return static_cast<i32>(std::clamp<i64>((c + r) / kCellSize + 1, 0, kCells)); };
        for (i32 y = lo(d.pos.y); y <= hi(d.pos.y); y++) for (i32 x = lo(d.pos.x); x <= hi(d.pos.x); x++)
            if (dist2({x * kCellSize, y * kCellSize}, d.pos) <= r * r) never[size_t(vert(x, y))] = 1;
    }

    // ---- lakes
    Mask shut = shutOf(t);
    Areas before(openWith(shut));
    const i32 mainBefore = before.mainSize();
    // Each place stands for the open cell next to it. Those that could reach each other must still be able to.
    struct Stand { i32 cell, area; };
    std::vector<Stand> stands;
    for (const WaterPlace& d : dryPlaces) {
        if (d.pos.x < 0 || d.pos.y < 0 || d.pos.x >= kWorldSize || d.pos.y >= kWorldSize) continue;
        const i32 rings = std::min(d.radius, 100 * kMetre) / kCellSize + 20;
        i32 c = nearestCell(d.pos, rings, [&](i32 i) { return t.passable(i) && t.region(i) == t.mainRegion(); });
        if (c < 0) c = nearestCell(d.pos, rings, [&](i32 i) { return t.passable(i); });
        if (c >= 0) stands.push_back({c, before.of(c)});
    }
    const auto keepsGoing = [&](const Mask& closed) {
        const Mask open = openWith(closed);
        Areas after(open);
        std::vector<i32> now(before.runs.size(), -1);
        for (const Stand& s : stands) {
            const i32 a = after.of(s.cell);
            if (a < 0 || (s.area == before.main && a != after.main)) return false;
            if (now[size_t(s.area)] >= 0 && now[size_t(s.area)] != a) return false;
            now[size_t(s.area)] = a;
        }
        i64 left = 0;                                       // what was in the main area and is still open, joined or not
        for (const auto& r : after.runs) if (before.of(r.from) == before.main) left += r.to - r.from;
        return after.main >= 0 && before.of(after.runs[size_t(after.main)].from) == before.main
            && i64(after.mainSize()) * 100 >= i64(mainBefore) * (100 - p.landPct) && (left - after.mainSize()) * 100 <= i64(mainBefore) * p.cutOffPct;
    };
    // The land in squares of 8 m, a little uneven so that water does not run dead straight over level ground
    std::vector<i32> ch(static_cast<size_t>(kC)), edge;
    for (i32 c = 0; c < kC; c++) {
        const i32 x = c % kCoarse, y = c / kCoarse;
        i64 sum = 0;
        for (i32 j = 0; j <= 4; j++) for (i32 i = 0; i <= 4; i++) sum += h[size_t(vert(x * 4 + i, y * 4 + j))];
        ch[size_t(c)] = static_cast<i32>(std::clamp<i64>(sum / 25 + noise2(coarsePos(c).x, coarsePos(c).y, 45 * kMetre, 5) / 30, INT32_MIN, INT32_MAX));
        if (x == 0 || y == 0 || x == kCoarse - 1 || y == kCoarse - 1) edge.push_back(c);
    }
    const std::vector<i32> catchment = flowOf(drain(ch, edge, Mask(size_t(kC), 0)));
    std::vector<Hollow> hollows = p.lakes && mainBefore ? findHollows(t, never, p) : std::vector<Hollow>{};
    for (Hollow& c : hollows) { // large, deep and with much land draining into it, but more of each counts less and less
        const i64 depth = std::min<i64>(i64(c.level) - h[size_t(c.deepest)], 12 * kMetre);
        const i32 at = std::min(c.deepest / kVerts / 4, kCoarse - 1) * kCoarse + std::min(c.deepest % kVerts / 4, kCoarse - 1);
        c.worth = i64(isqrt64(u64(c.count) * 10000)) * (4 * kMetre + depth) * (10 + isqrt64(u64(std::min(catchment[size_t(at)], 900))));
    }
    std::sort(hollows.begin(), hollows.end(), [](const Hollow& a, const Hollow& b) { return a.worth != b.worth ? a.worth > b.worth : a.deepest < b.deepest; });
    std::vector<i32> lakeOfVert(size_t(kV), -1), seenBy(size_t(kV), -1);
    Mask nearLake(size_t(kN), 0);
    i32 tries = 0;
    for (const Hollow& c : hollows) {
        if (static_cast<i32>(w.lakes_.size()) >= p.lakes || tries >= 60) break;
        const Vec2i at = vertPos(c.deepest);
        bool close = false;
        for (const Lake& l : w.lakes_) close = close || dist(l.deepest, at) < p.apart;
        if (close) continue;
        const i64 bottom = h[size_t(c.deepest)];
        for (i32 part : {4, 3, 2}) { // full to the brim, or else less
            const i32 level = static_cast<i32>(bottom + (c.level - bottom) * part / 4);
            if (level - bottom < p.minDepth || tries >= 60) break;
            const i32 mark = tries++;
            std::vector<i32> verts{c.deepest};
            seenBy[size_t(c.deepest)] = mark;
            for (size_t k = 0; k < verts.size(); k++) for (int d = 0; d < 8; d++) { // stays inside: the border is never lower than the level
                const i32 v = verts[k] + kAroundX[d] + kAroundY[d] * kVerts;
                if (seenBy[size_t(v)] != mark && h[size_t(v)] < level) { seenBy[size_t(v)] = mark; verts.push_back(v); }
            }
            if (static_cast<i32>(verts.size()) < p.lakeMin) break;
            Lake l;
            l.deepest = at; l.bottom = static_cast<i32>(bottom);
            for (i32 v : verts) for (i32 d : {0, 1, kVerts, kVerts + 1}) l.cells.push_back(Terrain::cellIndex((v - d) % kVerts, (v - d) / kVerts)); // the 4 cells round it
            std::sort(l.cells.begin(), l.cells.end());
            l.cells.erase(std::unique(l.cells.begin(), l.cells.end()), l.cells.end());
            bool ok = true;
            for (i32 i : l.cells) ok = ok && !nearLake[size_t(i)];
            Mask trial = shut;
            if (ok) { for (i32 i : l.cells) addWall(trial, i); ok = keepsGoing(trial); }
            if (!ok) continue;
            shut = std::move(trial);
            const i32 id = static_cast<i32>(w.lakes_.size()), n = static_cast<i32>(verts.size());
            for (i32 i : l.cells) {
                w.lakeOf_[size_t(i)] = static_cast<u8>(id);
                for (i32 y = -5; y <= 5; y++) for (i32 x = -5; x <= 5; x++) nearLake[size_t(i + y * kCells + x)] = 1; // never two in one square of 8 m
            }
            // Rises of equal area, so every one is seen and takes about as much ground
            std::vector<i32> hs;
            for (i32 v : verts) { hs.push_back(h[size_t(v)]); lakeOfVert[size_t(v)] = id; }
            std::sort(hs.begin(), hs.end());
            for (i32 s = 1; s <= p.steps; s++) {
                const i64 least = s == 1 ? bottom + (level - bottom) / 12 : i64(l.levels.back()) + 1;
                l.levels.push_back(s == p.steps ? level : static_cast<i32>(std::min<i64>(std::max<i64>(hs[size_t(i64(n) * s / p.steps - (s == p.steps))], least), level - (p.steps - s))));
            }
            // When each corner of a cell gets wet. Tiny pools away from the water wait until they grow or are reached.
            std::vector<i32> stack, group;
            Mask wet(verts.size(), 0);
            std::vector<i32>& slot = seenBy;                 // reused: position in verts, below all marks
            for (size_t k = 0; k < verts.size(); k++) slot[size_t(verts[k])] = -2 - static_cast<i32>(k);
            for (i32 s = 1; s <= p.steps; s++) {
                Mask looked(verts.size(), 0);
                for (i32 first = 0; first < n; first++) {
                    if (wet[size_t(first)] || looked[size_t(first)] || h[size_t(verts[size_t(first)])] >= l.levels[size_t(s - 1)]) continue;
                    bool joined = first == 0;                // the deepest point is always part of it
                    group.assign(1, first); looked[size_t(first)] = 1;
                    for (size_t g = 0; g < group.size(); g++) for (int d = 0; d < 8; d++) {
                        const i32 k = -2 - slot[size_t(verts[size_t(group[g])] + kAroundX[d] + kAroundY[d] * kVerts)];
                        if (k < 0) continue;                 // no part of this lake
                        if (wet[size_t(k)]) { joined = true; continue; }
                        if (!looked[size_t(k)] && h[size_t(verts[size_t(k)])] < l.levels[size_t(s - 1)]) { looked[size_t(k)] = 1; group.push_back(k); }
                    }
                    if (!joined && s < p.steps && group.size() < 24) continue;
                    for (i32 g : group) {
                        wet[size_t(g)] = 1;
                        for (i32 d : {0, 1, kVerts, kVerts + 1}) {
                            const i32 v = verts[size_t(g)] - d;
                            u8& f = w.lakeFrom_[size_t(Terrain::cellIndex(v % kVerts, v / kVerts))];
                            f = std::min(f, static_cast<u8>(s));
                        }
                    }
                }
            }
            for (i32 v : verts) slot[size_t(v)] = -1;
            w.lakes_.push_back(std::move(l));
            break;
        }
    }

    // ---- rivers
    if (!p.rivers) return w;
    std::vector<i32> lakeAt(size_t(kC), -1);
    Mask closed(size_t(kC), 0);
    for (i32 v = 0; v < kV; v++) if (lakeOfVert[size_t(v)] >= 0) // lakes keep clear of the border; an edge belongs to two squares
        for (i32 d : {0, 1, kVerts, kVerts + 1}) lakeAt[size_t((v - d) / kVerts / 4 * kCoarse + (v - d) % kVerts / 4)] = lakeOfVert[size_t(v)];
    const i32 berth = p.widthMax / 2 + 10 * kMetre;          // rounding corners moves a river a little
    for (const WaterPlace& d : dryPlaces) {
        const i64 r = i64(d.radius) + berth;
        const auto lo = [&](i32 c) { return static_cast<i32>(std::clamp<i64>((c - r) / (4 * kCellSize), 0, kCoarse - 1)); };
        const auto hi = [&](i32 c) { return static_cast<i32>(std::clamp<i64>((c + r) / (4 * kCellSize), 0, kCoarse - 1)); };
        for (i32 y = lo(d.pos.y); y <= hi(d.pos.y); y++) for (i32 x = lo(d.pos.x); x <= hi(d.pos.x); x++)
            if (dist2(coarsePos(y * kCoarse + x), d.pos) <= r * r) closed[size_t(y * kCoarse + x)] = 1;
    }
    std::vector<i32> seeds, bed = ch;
    Mask offLake(size_t(kC), 1);
    for (const Lake& l : w.lakes_) seeds.push_back(l.deepest.y / (4 * kCellSize) * kCoarse + l.deepest.x / (4 * kCellSize));
    for (i32 c = 0; c < kC; c++) if (lakeAt[size_t(c)] >= 0) { offLake[size_t(c)] = 0; ch[size_t(c)] = w.lakes_[size_t(lakeAt[size_t(c)])].levels.back(); }
    const Net net = drain(ch, edge, closed), under = drain(bed, seeds, offLake); // over land, and down the lake beds
    const std::vector<i32> flow = flowOf(net);

    struct Join { i32 river = -1, point = 0; };
    std::vector<Join> riverAt(static_cast<size_t>(kC));
    Mask nearRiver(size_t(kC), 0);
    // The way from a square down to the first lake, river or edge. from >= 0: out of that lake
    const auto walk = [&](i32 c, i32 from) {
        std::vector<i32> way{c};
        while (net.down[size_t(c)] >= 0) {
            c = net.down[size_t(c)];
            way.push_back(c);
            if ((lakeAt[size_t(c)] >= 0 && lakeAt[size_t(c)] != from) || riverAt[size_t(c)].river >= 0) break;
        }
        return way;
    };
    const auto widthFor = [&](i32 squares) { return p.widthMin + static_cast<i32>(i64(p.widthMax - p.widthMin) * std::min<u32>(isqrt64(static_cast<u64>(squares)), 60) / 60); };
    // Turns a way over squares into a river; false if the bed would be too deep somewhere.
    const auto lay = [&](std::vector<i32> way, i32 from) {
        River r;
        r.from = from;
        const i32 last = way.back();
        r.lake = lakeAt[size_t(last)];
        const Join join = riverAt[size_t(last)];
        if (r.lake < 0) r.river = join.river;
        if (r.lake == from && from >= 0) return false;
        i32 most = 0;
        for (i32 c : way) if (lakeAt[size_t(c)] < 0) most = std::max(most, flow[size_t(c)]);
        if (r.lake >= 0) for (i32 c = last; (c = under.down[size_t(c)]) >= 0;) way.push_back(c);
        std::vector<Vec2i> line;
        if (from >= 0) { // begin in the water itself: the square may touch the lake with one corner only
            const i32 c = nearestCell(coarsePos(way[0]), 8, [&](i32 i) { return w.lakeOf_[size_t(i)] == from; });
            if (c < 0) return false;
            line.push_back(Terrain::cellCentre(c));
        }
        for (i32 c : way) line.push_back(coarsePos(c));
        i32 floor = INT32_MIN;                               // the water it runs into
        if (r.river >= 0) { const RiverPoint& q = w.rivers_[size_t(r.river)].points[size_t(join.point)]; line.back() = q.pos; floor = q.surface; }
        else if (r.lake >= 0) { line.push_back(w.lakes_[size_t(r.lake)].deepest); floor = w.lakes_[size_t(r.lake)].levels.back(); }
        else { // on to the very edge
            Vec2i q = line.back();
            const i32 e = std::min({q.x, q.y, kWorldSize - q.x, kWorldSize - q.y});
            if (q.x == e) q.x = 0; else if (q.y == e) q.y = 0; else if (kWorldSize - q.x == e) q.x = kWorldSize - 1; else q.y = kWorldSize - 1;
            line.push_back(q);
        }
        if (line.size() < 3) return false;
        line = smoothLine(std::move(line));
        const auto lakeHere = [&](Vec2i q) { const Vec2i c = Terrain::cellOf(q); return i32(w.lakeOf_[size_t(Terrain::cellIndex(c.x, c.y))]); };
        const i64 deep = kMetre / 4 + widthFor(most) / 12;
        i64 water = INT64_MAX;
        if (from >= 0) water = w.lakes_[size_t(from)].levels.back();
        i32 wide = p.widthMin, gone = 0;
        bool below = false;                                  // past the shore of the lake it ends in
        for (size_t i = 0; i < line.size(); i++) {
            const Vec2i q = line[i], a = line[i ? i - 1 : 0], b = line[std::min(i + 1, line.size() - 1)], side = normalize(i64(a.y) - b.y, i64(b.x) - a.x);
            const Vec2i cq{std::clamp(q.x / (4 * kCellSize), 0, kCoarse - 1), std::clamp(q.y / (4 * kCellSize), 0, kCoarse - 1)};
            const size_t c = size_t(cq.y * kCoarse + cq.x);
            gone += dist(a, q);
            if (lakeAt[c] < 0) wide = std::max(wide, std::min(widthFor(std::min(flow[c], most)), p.widthMin + gone / 24)); // no brook starts out wide
            const i32 in = lakeHere(q);
            below = below || (r.lake >= 0 && in == r.lake);
            i64 low = INT64_MAX;
            for (i32 k = -2; k <= 2; k++) low = std::min<i64>(low, t.heightAt({static_cast<i32>(q.x + i64(side.x) * wide / 2 * k / 2 / kDirOne), static_cast<i32>(q.y + i64(side.y) * wide / 2 * k / 2 / kDirOne)}));
            if (from >= 0 && in == from) { r.points.push_back({q, wide, static_cast<i32>(water), 0}); continue; }
            i64 next = std::min(water, low - kFreeboard);
            if (!below) next = std::max<i64>(next, floor);
            const i64 cut = std::max<i64>(0, t.heightAt(q) - next + deep);
            // Too deep a bed, water that stands above the ground, or a way uphill
            if (cut > p.maxCut || next > low || next > water) {
                if (below) break;                            // far enough down the lake bed
                if (from >= 0) return false;
                r.points.clear(); water = INT64_MAX; wide = p.widthMin; gone = 0; // the spring lies further down
                continue;
            }
            water = next;
            r.points.push_back({q, wide, static_cast<i32>(next), static_cast<i32>(cut)});
        }
        size_t dryEnd = 0;
        while (dryEnd < r.points.size() && (lakeHere(r.points[dryEnd].pos) == kNone || lakeHere(r.points[dryEnd].pos) == from)) dryEnd++;
        if (r.lake >= 0 && dryEnd == r.points.size()) return false; // a bank it cannot cut through, right at the shore
        if (lineLength({r.points.begin(), r.points.begin() + static_cast<std::ptrdiff_t>(dryEnd)}) < (from >= 0 ? std::min(p.riverMin, 30 * kMetre) : p.riverMin)) return false;
        if (r.points.size() > 60000) return false;
        if (from < 0 && i64(r.points[0].surface) - r.points[dryEnd - 1].surface < 2 * kMetre) return false; // a ditch, not a river
        // Cells within half the width of the middle, as it grows
        const u8 id = static_cast<u8>(w.rivers_.size());
        struct Cell { i32 at; u8 from; u16 point; i32 d; };
        std::vector<Cell> cells;
        for (size_t i = 0; i + 1 < r.points.size(); i++) {
            const Vec2i a = r.points[i].pos, b = r.points[i + 1].pos;
            const i32 reach = r.points[i + 1].width / 2 + kMetre;
            const Vec2i lo = Terrain::cellOf({std::min(a.x, b.x) - reach, std::min(a.y, b.y) - reach}), hi = Terrain::cellOf({std::max(a.x, b.x) + reach, std::max(a.y, b.y) + reach});
            const i64 dx = i64(b.x) - a.x, dy = i64(b.y) - a.y, len = std::max<i64>(1, dx * dx + dy * dy);
            for (i32 y = lo.y; y <= hi.y; y++) for (i32 x = lo.x; x <= hi.x; x++) {
                const Vec2i q = Terrain::cellCentre(Terrain::cellIndex(x, y));
                const i64 along = std::clamp<i64>((q.x - a.x) * dx + (q.y - a.y) * dy, 0, len);
                const i32 d = dist(q, {static_cast<i32>(a.x + dx * along / len), static_cast<i32>(a.y + dy * along / len)});
                if (d > reach) continue;
                i32 s = 1;
                while (s < p.steps && i64(r.points[i].width) * (s + 1) / (p.steps + 1) / 2 + kMetre < d) s++;
                cells.push_back({Terrain::cellIndex(x, y), static_cast<u8>(s), static_cast<u16>(along * 2 > len ? i + 1 : i), d});
            }
        }
        for (const Cell& c : cells) for (const WaterPlace& d : dryPlaces) if (dist2(Terrain::cellCentre(c.at), d.pos) <= i64(d.radius) * d.radius) return false;
        std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) { return a.at != b.at ? a.at < b.at : a.d != b.d ? a.d < b.d : a.point < b.point; });
        for (size_t i = 0; i < cells.size(); i++) {
            const Cell& c = cells[i];
            if ((i && cells[i - 1].at == c.at) || w.riverOf_[size_t(c.at)] != kNone) continue; // an earlier river keeps its cells
            w.riverOf_[size_t(c.at)] = id; w.riverFrom_[size_t(c.at)] = c.from; w.riverPoint_[size_t(c.at)] = c.point;
        }
        for (i32 c : way) if (lakeAt[size_t(c)] < 0 && riverAt[size_t(c)].river < 0) for (size_t i = 0; i < dryEnd; i++)
            if (dist(r.points[i].pos, coarsePos(c)) < 5 * kMetre) { riverAt[size_t(c)] = {id, static_cast<i32>(i)}; break; }
        for (size_t i = 0; i < dryEnd; i += 4) for (i32 y = -5; y <= 5; y++) for (i32 x = -5; x <= 5; x++) {
            const i32 cx = r.points[i].pos.x / (4 * kCellSize) + x, cy = r.points[i].pos.y / (4 * kCellSize) + y;
            if (cx >= 0 && cy >= 0 && cx < kCoarse && cy < kCoarse) nearRiver[size_t(cy * kCoarse + cx)] = 1;
        }
        w.rivers_.push_back(std::move(r));
        return true;
    };

    // Springs: where enough ground drains together for a brook to begin
    constexpr i32 kSpring = 12;
    Mask fed(size_t(kC), 0), hasRiver(w.lakes_.size(), 0);
    for (i32 c : net.order) if (flow[size_t(c)] >= kSpring && net.down[size_t(c)] >= 0) fed[size_t(net.down[size_t(c)])] = 1;
    std::vector<i32> springs;
    for (i32 c : net.order) if (flow[size_t(c)] >= kSpring && !fed[size_t(c)] && lakeAt[size_t(c)] < 0) springs.push_back(c);
    const i32 most = w.lakes_.empty() ? p.rivers : p.rivers - p.rivers / 3; // the rest is for lakes that run over
    while (static_cast<i32>(w.rivers_.size()) < most && !springs.empty()) {
        size_t best = springs.size();
        i64 bestWorth = 0;
        for (size_t k = 0; k < springs.size(); k++) {
            if (nearRiver[size_t(springs[k])]) continue;     // no two side by side
            const std::vector<i32> way = walk(springs[k], -1);
            const i32 end = lakeAt[size_t(way.back())];
            i64 alone = 0;
            for (i32 c : way) alone += !nearRiver[size_t(c)];
            const i64 fall = std::clamp<i64>(i64(ch[size_t(way[0])]) - ch[size_t(way.back())], 0, 30 * kMetre);
            const i64 worth = std::min<i64>(alone, 60) * (10 * kMetre + fall) * (end < 0 ? 2 : hasRiver[size_t(end)] ? 3 : 6);
            if (worth > bestWorth) { bestWorth = worth; best = k; }
        }
        if (best == springs.size()) break;
        const std::vector<i32> way = walk(springs[best], -1);
        if (lay(way, -1) && lakeAt[size_t(way.back())] >= 0) hasRiver[size_t(lakeAt[size_t(way.back())])] = 1;
        springs.erase(springs.begin() + static_cast<std::ptrdiff_t>(best));
    }
    // Overflow: from the square where the way to the edge leaves the lake
    Mask left(w.lakes_.size(), 0);
    for (i32 c : net.order) {
        const i32 l = lakeAt[size_t(c)], d = net.down[size_t(c)];
        if (l < 0 || d < 0 || left[size_t(l)] || lakeAt[size_t(d)] == l || static_cast<i32>(w.rivers_.size()) >= p.rivers) continue;
        left[size_t(l)] = 1;
        lay(walk(c, l), l);
    }
    return w;
}

u64 WaterPlan::hash() const {
    Hasher h;
    h.add(steps_);
    for (const Lake& l : lakes_) { h.add(l.deepest.x); h.add(l.deepest.y); h.add(l.bottom); for (i32 v : l.levels) h.add(v); for (i32 c : l.cells) { h.add(c); h.add(i32(lakeFrom_[size_t(c)])); } }
    for (const River& r : rivers_) {
        h.add(r.from); h.add(r.lake); h.add(r.river);
        for (const RiverPoint& q : r.points) { h.add(q.pos.x); h.add(q.pos.y); h.add(q.width); h.add(q.surface); h.add(q.cut); }
    }
    for (i32 c = 0; c < kN; c++) if (riverOf_[size_t(c)] != kNone) { h.add(c); h.add(i32(riverOf_[size_t(c)])); h.add(i32(riverFrom_[size_t(c)])); h.add(i32(riverPoint_[size_t(c)])); }
    return h.h;
}

// ---- state ------------------------------------------------------------------------
WaterState WaterPlan::at(i32 water) const {
    WaterState s = dry();
    const i32 n = static_cast<i32>(lakes_.size());
    // Lakes take turns, so never two of them rise at the same moment
    for (i32 i = 0; i < n; i++) for (i32 k = 0; k < steps_; k++) if (water >= 60 + 940 * (k * n + i) / (steps_ * n)) s.lake[size_t(i)] = static_cast<u8>(k + 1);
    setRivers(s, water);
    return s;
}
void WaterPlan::setRivers(WaterState& s, i32 water) const {
    for (size_t i = 0; i < rivers_.size(); i++) {
        s.river[i] = 0;
        if (rivers_[i].from >= 0 && s.lake[size_t(rivers_[i].from)] < steps_) continue; // nothing runs over yet
        for (i32 k = 0; k < steps_; k++) if (water >= 20 + 900 * k / steps_) s.river[i] = static_cast<u8>(k + 1);
    }
}
bool WaterPlan::fits(const WaterState& s) const {
    const auto low = [&](u8 v) { return v <= steps_; };
    return s.lake.size() == lakes_.size() && s.river.size() == rivers_.size() && std::all_of(s.lake.begin(), s.lake.end(), low) && std::all_of(s.river.begin(), s.river.end(), low);
}

// ---- queries ----------------------------------------------------------------------
Wet WaterPlan::wet(const WaterState& s, i32 cell) const {
    if (cell < 0 || cell >= kN) return Wet::Dry;
    const size_t c = size_t(cell);
    if (lakeOf_[c] != kNone && s.lake[lakeOf_[c]] >= lakeFrom_[c]) return Wet::Lake;
    return riverOf_[c] != kNone && s.river[riverOf_[c]] >= riverFrom_[c] ? Wet::River : Wet::Dry;
}
std::optional<i32> WaterPlan::surface(const WaterState& s, Vec2i p) const {
    const Vec2i k = Terrain::cellOf(p);
    const size_t c = size_t(Terrain::cellIndex(k.x, k.y));
    switch (wet(s, static_cast<i32>(c))) {
        case Wet::Lake: return level(s, lakeOf_[c]);
        case Wet::River: return rivers_[riverOf_[c]].points[riverPoint_[c]].surface;
        case Wet::Dry: break;
    }
    return std::nullopt;
}
i32 WaterPlan::width(const WaterState& s, size_t river, size_t point) const {
    return s.river[river] ? static_cast<i32>(i64(rivers_[river].points[point].width) * (s.river[river] + 1) / (steps_ + 1)) : 0;
}
std::pair<size_t, size_t> WaterPlan::shown(const WaterState& s, size_t river) const {
    const River& r = rivers_[river];
    if (!s.river[river]) return {0, 0};
    const auto lakeHere = [&](size_t i) { const Vec2i c = Terrain::cellOf(r.points[i].pos); const i32 n = Terrain::cellIndex(c.x, c.y); return wet(s, n) == Wet::Lake ? i32(lakeOf_[size_t(n)]) : -1; };
    size_t a = 0;
    while (r.from >= 0 && a < r.points.size() && lakeHere(a) == r.from) a++;
    size_t b = a;
    while (b < r.points.size() && lakeHere(b) < 0) b++;
    return {a ? a - 1 : 0, std::min(b + 1, r.points.size())}; // one point under water at either end, so no gap shows
}
std::vector<i32> WaterPlan::changed(const WaterState& a, const WaterState& b) const {
    std::vector<i32> out;
    for (i32 c = 0; c < kN; c++) if ((lakeOf_[size_t(c)] != kNone || riverOf_[size_t(c)] != kNone) && wet(a, c) != wet(b, c)) out.push_back(c);
    return out;
}
std::vector<Block> WaterPlan::blocks(const WaterState& s) const {
    std::vector<Block> out;
    Mask todo(size_t(kN), 0);
    for (size_t l = 0; l < lakes_.size(); l++) for (i32 c : lakes_[l].cells) todo[size_t(c)] = s.lake[l] >= lakeFrom_[size_t(c)];
    for (const Lake& l : lakes_) for (i32 c : l.cells) {
        if (!todo[size_t(c)]) continue;
        i32 n = 1;                                           // the largest square with this corner; lakes keep clear of the border
        for (bool grow = true; grow; n += grow) for (i32 k = 0; k <= n && grow; k++) grow = todo[size_t(c + n * kCells + k)] && todo[size_t(c + k * kCells + n)];
        for (i32 y = 0; y < n; y++) for (i32 x = 0; x < n; x++) todo[size_t(c + y * kCells + x)] = 0;
        out.push_back({c % kCells, c / kCells, n});
    }
    return out;
}

// ---- rising while people live there ---------------------------------------------------
Mask WaterPlan::mainAfter(const Terrain& now, const WaterState& s, size_t lake) const {
    Mask shut = shutOf(now);
    for (i32 c : lakes_[lake].cells) if (lakeFrom_[size_t(c)] <= s.lake[lake] + 1) addWall(shut, c);
    Mask open = openWith(shut);
    Areas a(open);
    for (i32 r = 0; r < static_cast<i32>(a.runs.size()); r++) if (a.root(r) != a.main) std::fill(open.begin() + a.runs[size_t(r)].from, open.begin() + a.runs[size_t(r)].to, u8(0));
    return open;
}
Rise WaterPlan::mayRise(const Terrain& now, const WaterState& s, size_t lake, const std::vector<Block>& footprints, i32 margin, const std::vector<Vec2i>& joined) const {
    if (lake >= lakes_.size() || s.lake[lake] >= steps_) return Rise::Full;
    const i32 m = std::clamp(margin, 0, kCells);
    for (const Block& b : footprints) {
        const auto edge = [](i64 v) { return static_cast<i32>(std::clamp<i64>(v, 0, kCells)); };
        for (i32 y = edge(i64(b.y) - m); y < edge(i64(b.y) + b.size + m); y++) for (i32 x = edge(i64(b.x) - m); x < edge(i64(b.x) + b.size + m); x++) {
            const size_t c = size_t(Terrain::cellIndex(x, y));
            if (lakeOf_[c] == lake && lakeFrom_[c] <= s.lake[lake] + 1) return Rise::Building;
        }
    }
    const Mask after = mainAfter(now, s, lake);
    for (Vec2i p : joined) { // the way to it may shift a little, no more
        const i32 c = now.nearestInRegion(p, now.mainRegion());
        if (c < 0) continue;
        const i32 d = nearestCell(p, kCells, [&](i32 i) { return after[size_t(i)] != 0; });
        if (d < 0 || dist(Terrain::cellCentre(d), p) > dist(Terrain::cellCentre(c), p) + 3 * kCellSize) return Rise::CutsOff;
    }
    return Rise::Ready;
}
std::vector<Vec2i> WaterPlan::wayOut(const Terrain& now, const WaterState& s, size_t lake, const std::vector<Vec2i>& vehicles) const {
    std::vector<Vec2i> out = vehicles;
    if (lake >= lakes_.size() || s.lake[lake] >= steps_) return out;
    const Mask after = mainAfter(now, s, lake);
    for (Vec2i& p : out) {
        const i32 c = nearestCell(p, kCells, [&](i32 i) { return after[size_t(i)] != 0; });
        if (c < 0) p = {-1, -1};
        else { const Vec2i k = Terrain::cellOf(p); if (c != Terrain::cellIndex(k.x, k.y)) p = Terrain::cellCentre(c); }
    }
    return out;
}
} // namespace rf
