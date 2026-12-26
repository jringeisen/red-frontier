#include "sim/terrain.h"
#include <algorithm>

namespace rf {
namespace {
constexpr i64 kOne = 65536;

i32 gradDot(i64 ix, i64 iy, u64 seed, i64 fx, i64 fy) {
    static constexpr i32 kCos[16] = {256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237};
    u64 h = seed ^ (static_cast<u64>(ix) * 0x9E3779B97F4A7C15ull) ^ (static_cast<u64>(iy) * 0xC2B2AE3D27D4EB4Full);
    h = (h ^ (h >> 29)) * 0xBF58476D1CE4E5B9ull;
    const u32 g = static_cast<u32>(h >> 60);
    return static_cast<i32>((kCos[g] * fx + kCos[(g + 12) & 15] * fy) >> 8);
}
i64 fade(i64 t) { // 6t^5 - 15t^4 + 10t^3
    const i64 t2 = t * t >> 16, t3 = t2 * t >> 16;
    return (t3 * (((6 * t - 15 * kOne) * t >> 16) + 10 * kOne)) >> 16;
}
i64 smooth(i64 t) {
    t = std::clamp<i64>(t, 0, kOne);
    return ((t * t >> 16) * (3 * kOne - 2 * t)) >> 16;
}
i64 fbm(i64 x, i64 y, i32 period, int octaves, u64 seed) {
    i64 sum = 0;
    for (int o = 0; o < octaves; o++) sum += noise2(x, y, period >> o, seed + static_cast<u64>(o) * 7919) >> o;
    return sum;
}
} // namespace

i32 noise2(i64 x, i64 y, i32 period, u64 seed) {
    const i64 ix = floorDiv(x, period), iy = floorDiv(y, period);
    const i64 fx = (x - ix * period) * kOne / period, fy = (y - iy * period) * kOne / period;
    const i64 u = fade(fx), v = fade(fy);
    const i64 a = gradDot(ix, iy, seed, fx, fy), b = gradDot(ix + 1, iy, seed, fx - kOne, fy);
    const i64 c = gradDot(ix, iy + 1, seed, fx, fy - kOne), d = gradDot(ix + 1, iy + 1, seed, fx - kOne, fy - kOne);
    const i64 ab = a + ((b - a) * u >> 16), cd = c + ((d - c) * u >> 16);
    return static_cast<i32>(ab + ((cd - ab) * v >> 16));
}

Vec2i Terrain::cellOf(Vec2i p) {
    return {std::clamp(p.x / kCellSize, 0, kCells - 1), std::clamp(p.y / kCellSize, 0, kCells - 1)};
}

i32 Terrain::heightAt(Vec2i p) const {
    const i32 x = std::clamp(p.x, 0, kWorldSize - 1), y = std::clamp(p.y, 0, kWorldSize - 1);
    const i32 cx = x / kCellSize, cy = y / kCellSize;
    const i64 fx = x % kCellSize, fy = y % kCellSize;
    const i64 a = vertex(cx, cy), b = vertex(cx + 1, cy), c = vertex(cx, cy + 1), d = vertex(cx + 1, cy + 1);
    const i64 ab = a * (kCellSize - fx) + b * fx, cd = c * (kCellSize - fx) + d * fx;
    return static_cast<i32>((ab * (kCellSize - fy) + cd * fy) / (i64(kCellSize) * kCellSize));
}

Terrain Terrain::generate(u64 seed, const WorldParams& p) {
    Terrain best;
    i32 bestPct = -1;
    for (u64 attempt = 0; attempt < 8; attempt++) {
        Rng rng{seed * 0x100000001b3ull + attempt * 0x51ED27F1ull};
        const u64 s = rng.next();
        Terrain t;
        t.heights_.resize(size_t(kVerts) * kVerts);
        for (i32 vy = 0; vy < kVerts; vy++) {
            for (i32 vx = 0; vx < kVerts; vx++) {
                const i64 x = i64(vx) * kCellSize, y = i64(vy) * kCellSize;
                i64 h = fbm(x, y, 380 * kMetre, 4, s) * p.hillHeight >> 16;
                h += fbm(x, y, 34 * kMetre, 3, s + 11) * cm(120) >> 16;
                // Plateaus: a threshold on smooth noise. Narrow bands make cliffs, wide ones drivable ramps.
                const i64 shape = fbm(x, y, 330 * kMetre, 4, s + 23);
                const i64 r = std::clamp<i64>(noise2(x, y, 150 * kMetre, s + 31) + 24000, 0, 48000);
                const i64 width = 1500 + (r * r >> 16) * 3 / 4;
                h += smooth((shape - 5000) * kOne / width) * p.plateauHeight >> 16;
                h += smooth((shape - 21000) * kOne / width) * p.plateau2Height >> 16;
                // Dunes: noise stretched across the wind, only in some areas
                const i64 bend = i64(noise2(x, y, 74 * kMetre, s + 45)) * 26 * kMetre >> 16; // curved, uneven crests
                const i64 along = (x * 3 + y * 2) / 4 + bend, across = (y * 3 - x * 2) / 4 + bend / 2;
                const i64 mask = smooth(noise2(x, y, 220 * kMetre, s + 41) * 3);
                h += ((noise2(along, across / 3, 19 * kMetre, s + 43) + noise2(along, across / 2, 8 * kMetre, s + 44) / 3) * mask >> 16) * p.duneHeight >> 16;
                t.heights_[size_t(vy) * kVerts + size_t(vx)] = static_cast<i32>(h);
            }
        }
        for (i32 i = 0; i < p.craters; i++) {
            const i64 u = rng.range(0, 65535);
            const i64 u3 = (u * u >> 16) * u >> 16;
            Crater c;
            c.radius = static_cast<i32>(cm(550) + (u3 * (p.craterMaxRadius - cm(550)) >> 16));
            c.depth = static_cast<i32>(i64(c.radius) * rng.range(12, 40) / 100);
            c.pos = {rng.range(0, kWorldSize), rng.range(0, kWorldSize)};
            t.craters_.push_back(c);
            const i64 rim = c.depth / 4, outer = i64(c.radius) * 22 / 10;
            const i32 x0 = std::max<i32>(0, static_cast<i32>((c.pos.x - outer) / kCellSize)), x1 = std::min<i32>(kCells, static_cast<i32>((c.pos.x + outer) / kCellSize + 1));
            const i32 y0 = std::max<i32>(0, static_cast<i32>((c.pos.y - outer) / kCellSize)), y1 = std::min<i32>(kCells, static_cast<i32>((c.pos.y + outer) / kCellSize + 1));
            for (i32 vy = y0; vy <= y1; vy++) {
                for (i32 vx = x0; vx <= x1; vx++) {
                    const Vec2i v{vx * kCellSize, vy * kCellSize};
                    // Wobble the outline so craters are not perfect circles
                    i64 d = dist(v, c.pos);
                    d += d * noise2(v.x, v.y, std::max(c.radius, 8 * kMetre), s + 57) / (kOne * 5);
                    i64 dh = 0;
                    if (d < c.radius) dh = -c.depth + (c.depth + rim) * (d * d / c.radius) / c.radius;
                    else if (d < outer) { const i64 q = (outer - d) * kOne / (outer - c.radius); dh = rim * (q * q >> 16) >> 16; }
                    t.heights_[size_t(vy) * kVerts + size_t(vx)] += static_cast<i32>(dh);
                }
            }
        }
        // Landing site: the flattest of a few spots near the middle, then levelled.
        i64 bestRough = INT64_MAX;
        for (int i = 0; i < 60; i++) {
            const Vec2i c{rng.range(kWorldSize * 3 / 10, kWorldSize * 7 / 10), rng.range(kWorldSize * 3 / 10, kWorldSize * 7 / 10)};
            const i32 h0 = t.heightAt(c);
            i64 rough = 0;
            for (int a = -4; a <= 4; a++) for (int b = -4; b <= 4; b++)
                rough += std::abs(t.heightAt({c.x + a * 11 * kMetre, c.y + b * 11 * kMetre}) - h0);
            if (rough < bestRough) { bestRough = rough; t.start_ = c; }
        }
        const i32 h0 = t.heightAt(t.start_);
        for (i32 vy = 0; vy < kVerts; vy++) for (i32 vx = 0; vx < kVerts; vx++) {
            const i64 d = dist({vx * kCellSize, vy * kCellSize}, t.start_);
            if (d > 90 * kMetre) continue;
            const i64 keep = smooth((d - 30 * kMetre) * kOne / (60 * kMetre)) * 9 / 10 + kOne / 10;
            i32& h = t.heights_[size_t(vy) * kVerts + size_t(vx)];
            h = static_cast<i32>(h0 + ((h - h0) * keep >> 16));
        }
        for (i32 i = 0; i < p.boulders; i++) {
            Boulder b;
            const i64 u = rng.range(0, 65535);
            b.radius = static_cast<i32>(cm(110) + ((u * u >> 16) * cm(270) >> 16));
            b.variant = rng.range(0, 1 << 20);
            // Most boulders lie on crater ejecta, the rest anywhere
            if (!t.craters_.empty() && rng.range(0, 9) < 6) {
                const Crater& c = t.craters_[static_cast<size_t>(rng.range(0, static_cast<i32>(t.craters_.size()) - 1))];
                const Vec2i dir = normalize(rng.range(-1000, 1000), rng.range(-1000, 1000));
                const i64 r = i64(c.radius) * rng.range(100, 210) / 100;
                b.pos = {static_cast<i32>(c.pos.x + dir.x * r / kDirOne), static_cast<i32>(c.pos.y + dir.y * r / kDirOne)};
            } else b.pos = {rng.range(0, kWorldSize), rng.range(0, kWorldSize)};
            const i32 m = 10 * kMetre;
            if (b.pos.x < m || b.pos.y < m || b.pos.x > kWorldSize - m || b.pos.y > kWorldSize - m) continue;
            if (dist(b.pos, t.start_) < 45 * kMetre) continue;
            t.boulders_.push_back(b);
        }
        t.buildNavigation(p.maxStep);
        const i32 pct = t.passablePercent();
        if (pct > bestPct) { bestPct = pct; best = std::move(t); }
        if (bestPct >= 45) break;
    }
    return best;
}

Terrain Terrain::fromHeights(std::vector<i32> heights, const WorldParams& p, Vec2i start) {
    Terrain t;
    t.heights_ = std::move(heights);
    t.start_ = start;
    t.buildNavigation(p.maxStep);
    return t;
}

void Terrain::buildNavigation(i32 maxStep) {
    maxStep_ = maxStep;
    const size_t n = size_t(kCells) * kCells;
    std::vector<u8> wall(n, 0);
    std::vector<i32> step(n);
    for (i32 y = 0; y < kCells; y++) for (i32 x = 0; x < kCells; x++) {
        const i32 a = vertex(x, y), b = vertex(x + 1, y), c = vertex(x, y + 1), d = vertex(x + 1, y + 1);
        const i32 s = std::max({a, b, c, d}) - std::min({a, b, c, d});
        step[size_t(cellIndex(x, y))] = s;
        if (s > maxStep || x < 2 || y < 2 || x >= kCells - 2 || y >= kCells - 2) wall[size_t(cellIndex(x, y))] = 1;
    }
    for (const Boulder& b : boulders_) {
        const Vec2i lo = cellOf({b.pos.x - b.radius, b.pos.y - b.radius}), hi = cellOf({b.pos.x + b.radius, b.pos.y + b.radius});
        for (i32 y = lo.y; y <= hi.y; y++) for (i32 x = lo.x; x <= hi.x; x++)
            if (dist(cellCentre(cellIndex(x, y)), b.pos) < b.radius + kCellSize / 3) wall[size_t(cellIndex(x, y))] = 1;
    }
    for (const Block& b : blocks_)
        for (i32 y = std::max(0, b.y); y < std::min(kCells, b.y + b.size); y++) for (i32 x = std::max(0, b.x); x < std::min(kCells, b.x + b.size); x++) wall[size_t(cellIndex(x, y))] = 1;
    // Distance to the nearest wall in cells, capped at 4
    std::vector<u8> clear(n, 4);
    for (size_t i = 0; i < n; i++) if (wall[i]) clear[i] = 0;
    for (u8 r = 1; r < 4; r++)
        for (i32 y = 0; y < kCells; y++) for (i32 x = 0; x < kCells; x++) {
            u8& c = clear[size_t(cellIndex(x, y))];
            if (c != 4) continue;
            for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                if (inside(x + dx, y + dy) && clear[size_t(cellIndex(x + dx, y + dy))] == r - 1) { c = r; break; }
        }
    // Drivable ground is wherever a free 8 m square fits. Anything narrower (gaps between
    // boulders, pinched ledges) is closed, because crowds wedge there.
    constexpr i32 kLane = 4;
    std::vector<u8> open(n, 0);
    for (i32 y = 0; y + kLane <= kCells; y++) for (i32 x = 0; x + kLane <= kCells; x++) {
        bool fits = true;
        for (i32 j = 0; j < kLane && fits; j++) for (i32 i = 0; i < kLane && fits; i++) fits = clear[size_t(cellIndex(x + i, y + j))] >= 2;
        if (fits) for (i32 j = 0; j < kLane; j++) for (i32 i = 0; i < kLane; i++) open[size_t(cellIndex(x + i, y + j))] = 1;
    }
    cost_.assign(n, 0);
    for (size_t i = 0; i < n; i++) {
        if (!open[i]) continue;
        const i32 slope = 12 * std::max(0, step[i] - maxStep / 3) / std::max(1, maxStep);
        cost_[i] = static_cast<u8>(10 + slope + (clear[i] == 2 ? 14 : clear[i] == 3 ? 5 : 0));
    }
    region_.assign(n, 0);
    u16 next = 1;
    mainRegion_ = mainCells_ = 0;
    std::vector<i32> stack;
    for (i32 i = 0; i < static_cast<i32>(n); i++) {
        if (!cost_[size_t(i)] || region_[size_t(i)] || next == 65535) continue;
        region_[size_t(i)] = next;
        stack.push_back(i);
        i32 cells = 0;
        while (!stack.empty()) {
            const i32 c = stack.back();
            stack.pop_back();
            cells++;
            const i32 x = c % kCells, y = c / kCells;
            for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                if (!inside(x + dx, y + dy)) continue;
                const size_t k = size_t(cellIndex(x + dx, y + dy));
                if (cost_[k] && !region_[k]) { region_[k] = next; stack.push_back(static_cast<i32>(k)); }
            }
        }
        if (cells > mainCells_) { mainCells_ = cells; mainRegion_ = next; }
        next++;
    }
}

i32 Terrain::passablePercent() const {
    const Vec2i c = cellOf(start_);
    const u16 r = region_[size_t(cellIndex(c.x, c.y))];
    if (!r) return 0;
    return static_cast<i32>(std::count(region_.begin(), region_.end(), r) * 100 / static_cast<i64>(region_.size()));
}

i32 Terrain::nearestInRegion(Vec2i p, i32 want) const {
    const Vec2i c = cellOf(p);
    i32 best = -1;
    i64 bestD = INT64_MAX;
    for (i32 r = 0; r < kCells; r++) {
        if (best >= 0 && i64(r - 1) * kCellSize * (r - 1) * kCellSize > bestD) break;
        for (i32 y = c.y - r; y <= c.y + r; y++) {
            const i32 stepX = (y == c.y - r || y == c.y + r) ? 1 : std::max(1, 2 * r);
            for (i32 x = c.x - r; x <= c.x + r; x += stepX) {
                if (!inside(x, y)) continue;
                const i32 i = cellIndex(x, y);
                if (region(i) != want || !want) continue;
                const i64 d = dist2(cellCentre(i), p);
                if (d < bestD) { bestD = d; best = i; }
            }
        }
    }
    return best;
}

bool Terrain::lineClear(Vec2i a, Vec2i b) const {
    const i32 n = dist(a, b) / (kCellSize / 2) + 1;
    for (i32 i = 0; i <= n; i++)
        if (!passableAt({static_cast<i32>(a.x + (i64(b.x) - a.x) * i / n), static_cast<i32>(a.y + (i64(b.y) - a.y) * i / n)})) return false;
    return true;
}

u64 Terrain::hash() const {
    Hasher h;
    for (i32 v : heights_) h.add(v);
    for (u8 c : cost_) h.add(static_cast<i32>(c));
    for (const Boulder& b : boulders_) { h.add(b.pos.x); h.add(b.pos.y); h.add(b.radius); h.add(b.variant); }
    h.add(start_.x);
    h.add(start_.y);
    return h.h;
}
} // namespace rf
