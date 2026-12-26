#pragma once
#include "sim/terrain.h"
#include <memory>

namespace rf {
// Travel cost from every cell to one goal cell. Any number of units can share it.
class FlowField {
public:
    static constexpr u32 kFar = 0xffffffffu;
    FlowField(const Terrain& t, i32 goalCell);
    i32 goal() const { return goal_; }
    u32 cost(i32 cell) const { return cost_[size_t(cell)]; }
    Vec2i direction(const Terrain& t, Vec2i p) const; // unit vector downhill in cost, blended between cells
    Vec2i nextCell(Vec2i p) const; // centre of the best neighbouring cell: no blending, never into a wall
private:
    Vec2i cellDirection(i32 cx, i32 cy) const;
    i32 goal_;
    std::vector<u32> cost_;
};

// Fields are pure functions of (terrain, goal), so caching cannot change results.
class FlowFieldCache {
public:
    std::shared_ptr<const FlowField> get(const Terrain& t, i32 goalCell);
    void prepare(const Terrain& t, std::vector<i32> goals); // works several out at once, on several cores
    void clear() { recent_.clear(); } // after the terrain changes
private:
    std::vector<std::shared_ptr<const FlowField>> recent_; // most recent first
};
} // namespace rf
