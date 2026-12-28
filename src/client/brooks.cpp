#include "client/brooks.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace rf {
namespace {
constexpr int kStep = 2, kN = kCells / kStep;              // looks at the map in squares of 4 m
constexpr float kSquare = 4;
constexpr int dx8[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dz8[8] = {0, 0, 1, -1, 1, -1, 1, -1};
constexpr float kLongest = 170, kSteep = 0.62f, kLeast = 0.8f; // a brook, how much it may fall (a cliff has none), and its width where it begins

float ground(const Terrain& t, glm::vec2 m) {
    const auto c = [](float v) { return static_cast<i32>(std::clamp(v, 0.f, float(kWorldSize / kMetre) - 0.01f) * float(kMetre)); };
    return float(t.heightAt({c(m.x), c(m.y)})) / float(kMetre);
}
glm::vec2 middle(int i) { return (glm::vec2(i % kN, i / kN) + 0.5f) * kSquare; }

struct Slopes { std::vector<float> h; std::vector<int> down, flow; }; // where the water of every square goes, and how many squares drain through it
Slopes slopesOf(const Terrain& t) {
    constexpr size_t n = size_t(kN) * kN;
    Slopes s{std::vector<float>(n), std::vector<int>(n, -1), std::vector<int>(n, 1)};
    for (size_t i = 0; i < n; i++) s.h[i] = ground(t, middle(int(i)));
    std::vector<float> fill(n, 0);
    std::vector<uint8_t> seen(n, 0);
    std::vector<int> order; order.reserve(n);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    const auto enter = [&](int i, float level, int to) { seen[size_t(i)] = 1; fill[size_t(i)] = std::max(level, s.h[size_t(i)]); s.down[size_t(i)] = to; open.push({fill[size_t(i)], i}); };
    for (int i = 0; i < int(n); i++) if (const int x = i % kN, z = i / kN; !x || !z || x == kN - 1 || z == kN - 1) enter(i, -1e9f, -1);
    while (!open.empty()) {
        const int c = open.top().second; open.pop(); order.push_back(c);
        for (int k = 0; k < 8; k++) if (const int x = c % kN + dx8[k], z = c / kN + dz8[k]; x >= 0 && z >= 0 && x < kN && z < kN && !seen[size_t(z * kN + x)]) enter(z * kN + x, fill[size_t(c)], c);
    }
    for (int c : order) { // the steepest way, where the ground really falls
        if (s.down[size_t(c)] < 0) continue;
        float best = 0;
        for (int k = 0; k < 8; k++) if (const int x = c % kN + dx8[k], z = c / kN + dz8[k]; x >= 0 && z >= 0 && x < kN && z < kN)
            if (const float fall = (fill[size_t(c)] - fill[size_t(z * kN + x)]) * (k < 4 ? 1.f : 0.7071f); fall > best) { best = fall; s.down[size_t(c)] = z * kN + x; }
    }
    for (size_t k = order.size(); k-- > 0;) if (const int d = s.down[size_t(order[k])]; d >= 0) s.flow[size_t(d)] += s.flow[size_t(order[k])];
    return s;
}
std::vector<glm::vec2> rounded(std::vector<glm::vec2> v) { // both ends stay
    for (int pass = 0; pass < 2; pass++) { std::vector<glm::vec2> o = v; for (size_t i = 1; i + 1 < v.size(); i++) o[i] = (v[i - 1] + v[i] * 2.f + v[i + 1]) / 4.f; v = std::move(o); }
    std::vector<glm::vec2> o{v[0]};
    for (size_t i = 0; i + 1 < v.size(); i++) { o.push_back(glm::mix(v[i], v[i + 1], 0.25f)); o.push_back(glm::mix(v[i], v[i + 1], 0.75f)); }
    o.push_back(v.back());
    return o;
}
} // namespace

// A river is drawn this much of its width so far below its spring
static float young(float gone) { return std::min(1.f, 0.42f + gone / 110); }

std::vector<Brook> findBrooks(const Terrain& t, const WaterPlan& w) {
    std::vector<Brook> out;
    if (w.rivers().empty()) return out;
    const Slopes s = slopesOf(t);
    std::vector<uint8_t> taken(size_t(kN) * kN, 0);          // by water, or a brook found before
    for (i32 c = 0; c < kCells * kCells; c++) if (w.riverBed(c) || w.lakeAt(c) >= 0) taken[size_t(c / kCells / kStep * kN + c % kCells / kStep)] = 1;
    const auto above = [&](int c, int least) {               // the squares that drain into this one, the largest first
        std::vector<int> up;
        for (int k = 0; k < 8; k++) if (const int x = c % kN + dx8[k], z = c / kN + dz8[k]; x > 0 && z > 0 && x < kN - 1 && z < kN - 1)
            if (const int i = z * kN + x; s.down[size_t(i)] == c && !taken[size_t(i)] && s.flow[size_t(i)] >= least && s.h[size_t(i)] - s.h[size_t(c)] < kSteep * kSquare * (k < 4 ? 1.f : 1.4142f)) up.push_back(i);
        std::sort(up.begin(), up.end(), [&](int a, int b) { return s.flow[size_t(a)] != s.flow[size_t(b)] ? s.flow[size_t(a)] > s.flow[size_t(b)] : a < b; });
        return up;
    };
    // Follows the water up from square 'first' and lays a brook down to 'end' (x, height, z, width there), if it gets at least so long
    const auto lay = [&](i32 river, i32 into, i32 at, int first, glm::vec4 end, float least, int sides, const auto& self) -> void {
        std::vector<int> cells;                              // upstream
        std::vector<std::pair<int, int>> more;               // side brooks: where from, and beside which of the cells
        float walked = 0;
        for (int c = first; c >= 0 && !taken[size_t(c)];) {
            cells.push_back(c); taken[size_t(c)] = 1;
            const std::vector<int> up = walked < kLongest ? above(c, 2) : std::vector<int>{};
            for (size_t k = 1; k < up.size(); k++) if (s.flow[size_t(up[k])] >= 12) more.push_back({up[k], c});
            if (!up.empty()) walked += glm::length(middle(up[0]) - middle(c));
            c = up.empty() ? -1 : up[0];
        }
        std::vector<glm::vec2> line;                         // downstream
        for (size_t k = cells.size(); k-- > 0;) line.push_back(middle(cells[k]));
        line.push_back({end.x, end.z});
        line = rounded(std::move(line));
        float whole = 0, gone = 0, water = 1e9f;
        for (size_t k = 1; k < line.size(); k++) whole += glm::length(line[k] - line[k - 1]);
        Brook b; b.river = river; b.into = into; b.at = at;
        for (size_t k = 0; k < line.size(); k++) {           // the water never rises on its way down, and never stands above the ground
            if (k) gone += glm::length(line[k] - line[k - 1]);
            const float way = std::sqrt(gone / whole), h = ground(t, line[k]);
            water = std::max(end.y, std::min(water, h - 0.14f - 0.10f * way));
            if (water > h || h - water > 2.2f) { b.points.clear(); water = 1e9f; continue; } // it can only begin below this
            b.points.push_back({line[k].x, water, line[k].y, glm::mix(std::min(kLeast, end.w), end.w, way)});
        }
        float length = 0;
        for (size_t k = 1; k < b.points.size(); k++) length += glm::length(glm::vec2(b.points[k].x - b.points[k - 1].x, b.points[k].z - b.points[k - 1].z));
        if (length < least || b.points.back().x != line.back().x || b.points.back().z != line.back().y) { for (int c : cells) taken[size_t(c)] = 0; return; }
        const i32 id = i32(out.size());
        const std::vector<glm::vec4> points = b.points;
        out.push_back(std::move(b));
        for (const auto& [from, beside] : more) {
            if (sides-- <= 0) break;
            size_t near = 0;
            const auto far = [&](size_t k) { return glm::length(glm::vec2(points[k].x, points[k].z) - middle(beside)); };
            for (size_t k = 1; k < points.size(); k++) if (far(k) < far(near)) near = k;
            if (far(near) < 6 && near > 2) self(river, id, i32(near), from, glm::vec4(glm::vec3(points[near]), points[near].w * 0.8f), 16, 0, self);
        }
    };
    for (size_t r = 0; r < w.rivers().size(); r++) {
        const River& river = w.rivers()[r];
        if (river.points.size() < 4) continue;
        const auto at = [&](size_t i) { const RiverPoint& q = river.points[i]; return glm::vec4(float(q.pos.x), float(q.surface), float(q.pos.y), float(q.width)) / float(kMetre); };
        const auto flat = [](glm::vec4 p) { return glm::vec2(p.x, p.z); };
        if (river.from < 0) {                                // the valley above the spring: the most water that comes from behind it
            const glm::vec4 spring = at(0);
            const glm::vec2 way = glm::normalize(flat(at(3)) - flat(spring) + glm::vec2(1e-4f, 0));
            int start = -1;
            for (int z = -3; z <= 3; z++) for (int x = -3; x <= 3; x++) {
                const glm::ivec2 k = glm::ivec2(flat(spring) / kSquare) + glm::ivec2(x, z);
                if (k.x < 1 || k.y < 1 || k.x >= kN - 1 || k.y >= kN - 1) continue;
                const int i = k.y * kN + k.x;
                const glm::vec2 d = middle(i) - flat(spring);
                if (taken[size_t(i)] || glm::length(d) > 13 || glm::dot(d, way) > -1 || s.h[size_t(i)] < spring.y || s.h[size_t(i)] - spring.y > 2 + kSteep * glm::length(d)) continue;
                if (start < 0 || s.flow[size_t(i)] > s.flow[size_t(start)]) start = i;
            }
            if (start >= 0) lay(i32(r), -1, 0, start, glm::vec4(glm::vec3(spring), spring.w * young(0)), 6, 3, lay);
        }
        // Those that join it on the way, not too close together
        std::vector<glm::vec2> joined;
        for (size_t i = 8; i + 3 < river.points.size() && joined.size() < 5; i++) {
            const glm::vec4 p = at(i);
            if (w.lakeAt(Terrain::cellIndex(std::min(river.points[i].pos.x / kCellSize, kCells - 1), std::min(river.points[i].pos.y / kCellSize, kCells - 1))) >= 0) continue;
            if (std::any_of(joined.begin(), joined.end(), [&](glm::vec2 q) { return glm::length(q - flat(p)) < 45; })) continue;
            int start = -1;
            for (int z = -2; z <= 2; z++) for (int x = -2; x <= 2; x++) {
                const glm::ivec2 k = glm::ivec2(flat(p) / kSquare) + glm::ivec2(x, z);
                if (k.x < 1 || k.y < 1 || k.x >= kN - 1 || k.y >= kN - 1) continue;
                const int c = k.y * kN + k.x, d = s.down[size_t(c)];
                if (taken[size_t(c)] || d < 0 || !taken[size_t(d)] || s.flow[size_t(c)] < 36 || s.h[size_t(c)] < p.y || s.h[size_t(c)] - p.y > 2 + kSteep * glm::length(middle(c) - flat(p))) continue;
                if (start < 0 || s.flow[size_t(c)] > s.flow[size_t(start)]) start = c;
            }
            if (start < 0) continue;
            const size_t had = out.size();
            lay(i32(r), -1, i32(i), start, glm::vec4(glm::vec3(p), std::min(p.w * 0.45f, 1.9f)), 28, 1, lay);
            if (out.size() > had) joined.push_back(flat(p));
        }
    }
    return out;
}

std::vector<Stream> streamsOf(const WaterPlan& w, const WaterState& s, const std::vector<Brook>& brooks, const std::vector<glm::vec4>& built) {
    std::vector<Stream> out;
    std::vector<size_t> begin(brooks.size());                // the first point of each that still runs
    for (size_t n = 0; n < brooks.size(); n++) {
        const Brook& b = brooks[n];
        const size_t r = size_t(b.river);
        size_t a = begin[n] = b.points.size();
        if (r >= w.rivers().size() || !s.river[r]) continue;
        if (b.into >= 0 && begin[size_t(b.into)] > size_t(b.at)) continue; // what it ran into is gone
        while (a > 0 && std::none_of(built.begin(), built.end(), [&](const glm::vec4& k) { const glm::vec4& p = b.points[a - 1]; return p.x > k.x && p.z > k.y && p.x < k.z && p.z < k.w; })) a--;
        if (b.points.size() - a < 3) continue;
        begin[n] = a;
        const float share = float(w.width(s, r, size_t(b.into < 0 ? b.at : 0))) / float(std::max(1, w.rivers()[r].points[size_t(b.into < 0 ? b.at : 0)].width));
        Stream k;
        for (size_t i = a; i < b.points.size(); i++) { glm::vec4 p = b.points[i]; p.w *= std::max(share, 0.5f) * std::min(1.f, 0.12f + float(i - a) * 0.11f); k.points.push_back(p); }
        out.push_back(std::move(k));
    }
    for (size_t i = 0; i < w.rivers().size(); i++) {
        const auto [a, b] = w.shown(s, i);
        Stream k;
        float gone = 0;
        for (size_t n = a; n < b; n++) {
            const RiverPoint& p = w.rivers()[i].points[n];
            if (n > a) gone += float(dist(p.pos, w.rivers()[i].points[n - 1].pos)) / float(kMetre);
            const float wide = float(w.width(s, i, n)) / float(kMetre) * (w.rivers()[i].from < 0 ? young(gone) : 1.f);
            k.points.push_back({float(p.pos.x) / kMetre, float(p.surface) / float(kMetre), float(p.pos.y) / kMetre, wide});
        }
        out.push_back(std::move(k));
    }
    return out;
}
std::vector<float> lakesOf(const WaterPlan& w, const WaterState& s, float dry) {
    std::vector<float> top(size_t(kCells) * kCells, dry);
    for (size_t l = 0; l < w.lakes().size(); l++) {
        const float y = float(w.level(s, l)) / float(kMetre);
        for (i32 c : w.lakes()[l].cells) if (w.lakeRise(c) <= s.lake[l]) top[size_t(c)] = y;
    }
    return top;
}
} // namespace rf
