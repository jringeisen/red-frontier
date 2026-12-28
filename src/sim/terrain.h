#pragma once
#include "sim/data.h"
#include <vector>

namespace rf {
constexpr i32 kCells = 512;               // cells per side
constexpr i32 kCellSize = 2 * kMetre;     // 2 m
constexpr i32 kWorldSize = kCells * kCellSize;
constexpr i32 kVerts = kCells + 1;

struct Boulder { Vec2i pos; i32 radius; i32 variant; };
struct Block {                                // cells taken by a building
    i32 x = 0, y = 0, w = 0, h = 0;
    Block() = default;
    Block(i32 left, i32 top, i32 size) : x(left), y(top), w(size), h(size) {}
    Block(i32 left, i32 top, i32 wide, i32 high) : x(left), y(top), w(wide), h(high) {}
    bool meets(const Block& o) const { return x < o.x + o.w && x + w > o.x && y < o.y + o.h && y + h > o.y; }
};
struct Crater { Vec2i pos; i32 radius; i32 depth; };

class Terrain {
public:
    static Terrain generate(u64 seed, const WorldParams& p);
    // For tests: heights are kVerts*kVerts.
    static Terrain fromHeights(std::vector<i32> heights, const WorldParams& p, Vec2i start);

    i32 heightAt(Vec2i p) const;                       // bilinear, clamped to the map
    i32 vertex(i32 x, i32 y) const { return heights_[size_t(y) * kVerts + size_t(x)]; }
    static i32 cellIndex(i32 cx, i32 cy) { return cy * kCells + cx; }
    static Vec2i cellOf(Vec2i p);
    static Vec2i cellCentre(i32 idx) { return {(idx % kCells) * kCellSize + kCellSize / 2, (idx / kCells) * kCellSize + kCellSize / 2}; }
    static bool inside(i32 cx, i32 cy) { return cx >= 0 && cy >= 0 && cx < kCells && cy < kCells; }

    // Steep/occupied ground, widened by one cell so vehicles keep clear of it.
    bool passable(i32 idx) const { return cost_[size_t(idx)] != 0; }
    bool passableAt(Vec2i p) const { const Vec2i c = cellOf(p); return passable(cellIndex(c.x, c.y)); }
    i32 cost(i32 idx) const { return cost_[size_t(idx)]; }
    i32 region(i32 idx) const { return region_[size_t(idx)]; } // 0 = blocked
    // Nearest passable cell in the given region (-1 = none).
    i32 nearestInRegion(Vec2i p, i32 region) const;
    bool lineClear(Vec2i a, Vec2i b) const;
    i32 passablePercent() const;                        // share of the map in the start region

    // Buildings change where vehicles can drive.
    void setBlocks(std::vector<Block> b) { blocks_ = std::move(b); buildNavigation(maxStep_); }
    i32 mainRegion() const { return mainRegion_; }      // the largest connected area
    i32 mainCells() const { return mainCells_; }

    Vec2i start() const { return start_; }
    const std::vector<Boulder>& boulders() const { return boulders_; }
    const std::vector<Crater>& craters() const { return craters_; }
    const std::vector<i32>& heights() const { return heights_; }
    u64 hash() const;

private:
    void buildNavigation(i32 maxStep);
    std::vector<i32> heights_;
    std::vector<u8> cost_;
    std::vector<u16> region_;
    std::vector<Boulder> boulders_;
    std::vector<Crater> craters_;
    std::vector<Block> blocks_;
    i32 maxStep_ = 0, mainRegion_ = 0, mainCells_ = 0;
    Vec2i start_;
};

i32 noise2(i64 x, i64 y, i32 period, u64 seed); // gradient noise, about -46000..46000
} // namespace rf
