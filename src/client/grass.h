// Wild grass: it comes up by itself where and when the air allows it, belongs to nobody and changes nothing in the game.
// Worked out from the map, the air and the water alone, so it is the same for everybody and need not be saved.
#pragma once
#include "sim/data.h"
#include "sim/terrain.h"
#include <vector>

namespace rf {
class Grass {
public:
    static constexpr i32 kSide = 128; // squares of 8 m
    void found(const Terrain& t, u64 seed, const GrassParams& p); // which ground is good, once for a map
    // How well it grows in each square, 0..255. air: per mille of breathable. wet: squares with water in them (or empty)
    std::vector<u8> grown(i32 air, const std::vector<u8>& wet) const;
    bool founded() const { return !rank_.empty(); }
private:
    std::vector<i32> rank_; // 0: the best ground, 999: the worst
    GrassParams p_;
};
} // namespace rf
