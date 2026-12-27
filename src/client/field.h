// Planting over an area: the squares under a rectangle dragged over the ground, and which of them can be planted and paid for.
#pragma once
#include "sim/sim.h"
#include <vector>

namespace rf {
struct Field {
    std::vector<i32> open;                   // squares where it can be planted, the nearest to the start first
    size_t pays = 0;                         // so many of them, from the front, can be paid for
    i32 squares = 0;                         // in the whole rectangle
    Placing why = Placing::Ok;               // what is wrong at the far corner, or what is lacking

    // a, b: where the drag began and where it is now. yaw: how the camera is turned, so that the rectangle lies as it is
    // seen on the screen and not along the map. waiting: squares ordered already, and what they will cost
    static Field plan(const Sim& s, u8 player, u8 kind, Vec2i a, Vec2i b, float yaw, const std::vector<i32>& waiting = {}, const Amounts& owed = {});
};
} // namespace rf
