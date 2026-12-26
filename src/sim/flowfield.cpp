#include "sim/flowfield.h"
#include <algorithm>
#include <array>
#include <future>
#include <thread>

namespace rf {
static constexpr i32 kDx[8] = {1, 0, -1, 0, 1, -1, -1, 1};
static constexpr i32 kDy[8] = {0, 1, 0, -1, 1, 1, -1, -1};

FlowField::FlowField(const Terrain& t, i32 goalCell) : goal_(goalCell), cost_(size_t(kCells) * kCells, kFar) {
    // Dijkstra with circular buckets (all edge costs are below 64).
    std::array<std::vector<i32>, 64> buckets;
    if (!t.passable(goalCell)) return;
    cost_[size_t(goalCell)] = 0;
    buckets[0].push_back(goalCell);
    size_t pending = 1;
    for (u32 d = 0; pending; d++) {
        auto& b = buckets[d & 63];
        for (size_t k = 0; k < b.size(); k++) {
            const i32 c = b[k];
            pending--;
            if (cost_[size_t(c)] != d) continue; // superseded
            // The map border is never passable, so neighbours are always inside.
            for (int i = 0; i < 8; i++) {
                const i32 n = c + kDy[i] * kCells + kDx[i];
                const i32 step = t.cost(n);
                if (!step) continue;
                if (i >= 4 && (!t.passable(c + kDx[i]) || !t.passable(c + kDy[i] * kCells))) continue;
                const u32 nd = d + static_cast<u32>(i < 4 ? step : step * 14 / 10);
                if (nd < cost_[size_t(n)]) {
                    cost_[size_t(n)] = nd;
                    buckets[nd & 63].push_back(n);
                    pending++;
                }
            }
        }
        b.clear();
    }
}

Vec2i FlowField::cellDirection(i32 cx, i32 cy) const {
    const i32 c = Terrain::cellIndex(cx, cy);
    const u32 here = cost_[size_t(c)];
    if (here == kFar || c == goal_) return {};
    // Best neighbour, plus its two neighbours in angle weighted by how much they also help.
    i64 sx = 0, sy = 0;
    for (int i = 0; i < 8; i++) {
        const u32 n = cost_[size_t(c + kDy[i] * kCells + kDx[i])];
        if (n == kFar || n >= here) continue;
        if (i >= 4 && (cost_[size_t(c + kDx[i])] == kFar || cost_[size_t(c + kDy[i] * kCells)] == kFar)) continue;
        i64 gain = i64(here - n) * (i < 4 ? 14 : 10);
        gain = gain * gain;
        sx += kDx[i] * gain * (i < 4 ? 14 : 10);
        sy += kDy[i] * gain * (i < 4 ? 14 : 10);
    }
    return normalize(sx, sy);
}

Vec2i FlowField::nextCell(Vec2i p) const {
    const Vec2i k = Terrain::cellOf(p);
    const i32 c = Terrain::cellIndex(k.x, k.y);
    i32 best = c;
    if (cost_[size_t(c)] == kFar) return Terrain::cellCentre(c);
    for (int i = 0; i < 8; i++) {
        const i32 n = c + kDy[i] * kCells + kDx[i];
        if (i >= 4 && (cost_[size_t(c + kDx[i])] == kFar || cost_[size_t(c + kDy[i] * kCells)] == kFar)) continue;
        if (cost_[size_t(n)] < cost_[size_t(best)]) best = n;
    }
    return Terrain::cellCentre(best);
}

Vec2i FlowField::direction(const Terrain& t, Vec2i p) const {
    const i32 gx = p.x - kCellSize / 2, gy = p.y - kCellSize / 2;
    const i32 x0 = static_cast<i32>(floorDiv(gx, kCellSize)), y0 = static_cast<i32>(floorDiv(gy, kCellSize));
    const i64 fx = gx - i64(x0) * kCellSize, fy = gy - i64(y0) * kCellSize;
    i64 sx = 0, sy = 0;
    for (i32 j = 0; j < 2; j++) for (i32 i = 0; i < 2; i++) {
        if (!Terrain::inside(x0 + i, y0 + j) || !t.passable(Terrain::cellIndex(x0 + i, y0 + j))) continue;
        const i64 w = (i ? fx : kCellSize - fx) * (j ? fy : kCellSize - fy) >> 11;
        const Vec2i d = cellDirection(x0 + i, y0 + j);
        sx += d.x * w;
        sy += d.y * w;
    }
    const Vec2i d = normalize(sx, sy);
    if (d.x || d.y) return d;
    const Vec2i c = Terrain::cellOf(p);
    return t.passable(Terrain::cellIndex(c.x, c.y)) ? cellDirection(c.x, c.y) : Vec2i{};
}

// Each field depends only on the terrain and its goal, so the order they finish in does not matter.
void FlowFieldCache::prepare(const Terrain& t, std::vector<i32> goals) {
    std::sort(goals.begin(), goals.end());
    goals.erase(std::unique(goals.begin(), goals.end()), goals.end());
    std::erase_if(goals, [&](i32 g) { return g < 0 || std::any_of(recent_.begin(), recent_.end(), [&](const auto& f) { return f->goal() == g; }); });
    if (goals.size() > 40) goals.resize(40);
    const size_t cores = std::clamp<size_t>(std::thread::hardware_concurrency(), 2, 9) - 1;
    std::vector<std::shared_ptr<const FlowField>> out(goals.size());
    std::vector<std::future<void>> jobs;
    for (size_t c = 1; c < std::min(cores, goals.size()); c++) jobs.push_back(std::async(std::launch::async, [&, c] { for (size_t i = c; i < goals.size(); i += cores) out[i] = std::make_shared<const FlowField>(t, goals[i]); }));
    for (size_t i = 0; i < goals.size(); i += cores) out[i] = std::make_shared<const FlowField>(t, goals[i]);
    for (auto& j : jobs) j.get();
    recent_.insert(recent_.begin(), out.begin(), out.end());
    if (recent_.size() > 40) recent_.resize(40);
}

std::shared_ptr<const FlowField> FlowFieldCache::get(const Terrain& t, i32 goalCell) {
    for (size_t i = 0; i < recent_.size(); i++)
        if (recent_[i]->goal() == goalCell) {
            std::rotate(recent_.begin(), recent_.begin() + static_cast<std::ptrdiff_t>(i), recent_.begin() + static_cast<std::ptrdiff_t>(i) + 1);
            return recent_.front();
        }
    recent_.insert(recent_.begin(), std::make_shared<const FlowField>(t, goalCell));
    if (recent_.size() > 40) recent_.pop_back();
    return recent_.front();
}
} // namespace rf
