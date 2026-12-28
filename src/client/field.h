// Planting over an area: the squares under a rectangle dragged over the ground, and which of them can be planted and paid for.
#pragma once
#include "sim/sim.h"
#include <vector>

namespace rf {
constexpr u8 kLayRoad = kPlantKinds, kLiftRoad = kPlantKinds + 1; // go on after the kinds of plants
constexpr u8 kRainCloud = 0; // drawn like them, and must keep a number of its own
static_assert(kRainCloud != Moss && kRainCloud != Bushes && kRainCloud != Trees && kRainCloud != kLayRoad && kRainCloud != kLiftRoad);
struct Field {
    std::vector<i32> open;                   // squares where it can be planted, the nearest to the start first
    std::vector<i32> shut;                   // roads only: squares on the way where none can lie
    size_t pays = 0;                         // so many of them, from the front, can be paid for
    i32 squares = 0;                         // in the whole rectangle
    Placing why = Placing::Ok;               // what is wrong at the far corner, or what is lacking

    // a, b: where the drag began and where it is now. yaw: how the camera is turned, so that the rectangle lies as it is
    // seen on the screen and not along the map. waiting: squares ordered already, and what they will cost
    static Field plan(const Sim& s, u8 player, u8 kind, Vec2i a, Vec2i b, float yaw, const std::vector<i32>& waiting = {}, const Amounts& owed = {});
    // Roads run along the map: straight on, and round one corner at most
    static Field road(const Sim& s, u8 player, bool lay, Vec2i a, Vec2i b, const std::vector<i32>& waiting = {}, const Amounts& owed = {});
};
} // namespace rf
