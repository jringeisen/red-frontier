// Lakes and rivers: planned once from the bare map, then filled step by step by the water that has fallen.
// Heights are never changed. Lakes stop vehicles, rivers only slow them down.
#pragma once
#include "sim/terrain.h"
#include <optional>
#include <utility>

namespace rf {
constexpr i32 kWaterFull = 1000; // the final amount of water, in per mille
constexpr size_t kMostWaterPlaces = 4096;

struct WaterPlace { Vec2i pos; i32 radius = 0; }; // stays dry this far out, rivers included

struct Lake {
    Vec2i deepest;
    i32 bottom = 0;                              // height there
    std::vector<i32> levels;                     // water surface after each rise; the last is the final one
    std::vector<i32> cells;                      // under water in the end, in the order of cell numbers
};
struct RiverPoint {
    Vec2i pos;
    i32 width = 0;                               // when full
    i32 surface = 0;                             // height of the water, never rises downstream, never above the ground beside it
    i32 cut = 0;                                 // how far the drawn ground at pos must be lowered to make the bed
};
struct River {
    i32 from = -1;                               // the lake it flows out of, or -1: a spring
    i32 lake = -1, river = -1;                   // where it ends: a lake, an earlier river, or (both -1) the edge of the map
    std::vector<RiverPoint> points;              // downstream, about 4 m apart. The last ones may lie under a lake
};
enum class Wet : u8 { Dry, River, Lake };

// How far everything has risen. This is all that changes during a game, and all a saved game needs.
struct WaterState {
    std::vector<u8> lake, river;                 // rises so far, 0 = dry
    friend bool operator==(const WaterState&, const WaterState&) = default;
};

enum class Rise : u8 { Ready, Full, Building, CutsOff };

class WaterPlan {
public:
    // Pure function of its inputs. The terrain must be as generated, without buildings.
    // More than kMostWaterPlaces places: a plan without water.
    static WaterPlan make(const Terrain& bare, std::vector<WaterPlace> dry, WaterParams p);

    const std::vector<Lake>& lakes() const { return lakes_; }
    const std::vector<River>& rivers() const { return rivers_; }
    i32 steps() const { return steps_; }
    u64 hash() const;

    WaterState dry() const { return {std::vector<u8>(lakes_.size(), 0), std::vector<u8>(rivers_.size(), 0)}; }
    WaterState at(i32 water) const;              // where everything should stand, if nothing is in the way
    void setRivers(WaterState& s, i32 water) const; // rivers follow the water and the lakes they flow out of, nothing holds them
    bool fits(const WaterState& s) const;        // false: not a state of this plan (a damaged save)

    // Queries. The state must fit.
    Wet wet(const WaterState& s, i32 cell) const;
    std::optional<i32> surface(const WaterState& s, Vec2i p) const; // height of the water at a point, if any
    i32 lakeAt(i32 cell) const { return lakeOf_[size_t(cell)] == kNone ? -1 : lakeOf_[size_t(cell)]; } // -1: never under a lake
    bool riverBed(i32 cell) const { return riverOf_[size_t(cell)] != kNone; } // a river runs here sooner or later
    i32 lakeRise(i32 cell) const { return lakeFrom_[size_t(cell)]; } // the rise that covers it, if lakeAt() is a lake
    i32 level(const WaterState& s, size_t lake) const { return s.lake[lake] ? lakes_[lake].levels[size_t(s.lake[lake] - 1)] : lakes_[lake].bottom; }
    i32 width(const WaterState& s, size_t river, size_t point) const; // of a river now
    std::pair<size_t, size_t> shown(const WaterState& s, size_t river) const; // points [first, second) not hidden under a lake
    std::vector<i32> changed(const WaterState& a, const WaterState& b) const; // cells whose wet() differs, ascending
    std::vector<Block> blocks(const WaterState& s) const; // lake cells as squares for Terrain::setBlocks, few and large

    // May this lake rise by one step now? 'now' is the ground with buildings and lakes as they stand. Building: water would
    // come within 'margin' cells of a footprint. CutsOff: one of the
    // places in 'joined' (sites, deposits) would no longer lie beside the main drivable ground.
    Rise mayRise(const Terrain& now, const WaterState& s, size_t lake, const std::vector<Block>& footprints, i32 margin,
                 const std::vector<Vec2i>& joined) const;
    // Where vehicles must go before (or as) this lake rises: one answer each, the same point if it can stay.
    // {-1,-1}: nowhere to go, so the lake must wait.
    std::vector<Vec2i> wayOut(const Terrain& now, const WaterState& s, size_t lake, const std::vector<Vec2i>& vehicles) const;

private:
    static constexpr u8 kNone = 255;
    std::vector<u8> mainAfter(const Terrain& now, const WaterState& s, size_t lake) const; // 1: main drivable ground once it has risen
    i32 steps_ = 1;
    std::vector<Lake> lakes_;
    std::vector<River> rivers_;
    std::vector<u8> lakeOf_, lakeFrom_;          // per cell: which lake, and the rise that covers it
    std::vector<u8> riverOf_, riverFrom_;
    std::vector<u16> riverPoint_;                // nearest point of that river
};
} // namespace rf
