// The air of the whole planet, plants outdoors, and wet weather. Numbers: data/climate.ini, rules: climate.cpp.
#pragma once
#include "sim/fixed.h"
#include <array>
#include <vector>

namespace rf {
enum PlantKind : u8 { NoPlant, Moss, Bushes, Trees, kPlantKinds };
enum Stage : u8 { SMoss, SBushes, STrees, SClouds, SRain, SThunder, kStages }; // what thicker air brings
struct Plant { u8 kind = NoPlant, growth = 0, owner = 0; friend bool operator==(const Plant&, const Plant&) = default; }; // one square of 8 m; growth 1..255

struct PlantType {
    i32 growTicks = 0, spreadTicks = 0; // in daylight and dry weather
    i32 share = 0;                      // percent of the squares it can spread to by itself
    i32 air = 0, oxygen = 0;            // of 100 grown squares a minute: thousandths of a point, units
    std::array<i32, 3> cost{};          // of one square
};
struct GrassParams { i32 from = 0, full = 0, share = 0; }; // only to look at (client/grass.h): not part of the rules, nor of their digest
struct ClimateParams { // growTicks 0: no climate at all
    std::array<i32, kStages> at{};      // air each stage needs, per mille of breathable
    std::array<PlantType, kPlantKinds> plants{};
    i32 greenhouse = 0, airMost = 0, oxygenMost = 0; // thousandths of a point a minute; the last in units
    i32 reach = 0, nightPct = 0, rainPct = 0, stormHarm = 0; // harm: growth lost per minute, of 255
    i32 gapMin = 0, gapMax = 0, rainMin = 0, rainMax = 0, warning = 0;
    i32 thunderPct = 0, rainSolar = 100, thunderSolar = 100, thunderWork = 100, water = 0;
    i32 calmPct = 0, weakPct = 0;       // at breathable air: how much longer between dust storms, and how much weaker they are
    i32 rivalGap = 0, rivalMost = 0;
    GrassParams grass;
    bool on() const { return plants[Moss].growTicks > 0; }
};

struct Shower { u32 from = 0, to = 0; bool thunder = false; }; // the current or next one; to = 0: none is planned
struct Leaves { i32 air = 0, oxygen = 0, squares = 0; };       // what a colony's plants give at every step, in small parts
struct Climate {
    i64 air = 0;                        // points of all colonies together, in the same small parts as supplies
    i64 water = 0;                      // mm of rain fallen so far, in small parts too
    u64 rng = 0;
    u8 stages = 0;                      // one bit for each stage reached
    Shower shower;
    std::vector<Plant> plants;          // Sim::kFog squared, row by row
    std::array<Leaves, 4> leaves{};     // counted now and then
};
} // namespace rf
