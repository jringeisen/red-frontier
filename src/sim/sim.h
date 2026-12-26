// The whole game state. Advances only through step(), changes only through Commands.
#pragma once
#include "sim/flowfield.h"

namespace rf {
using UnitId = u32;

enum class CommandType : u8 { Move = 1, Stop = 2 };
struct Command {
    u32 tick = 0;              // executes at the start of this tick (or as soon as possible)
    u8 player = 0;
    CommandType type = CommandType::Move;
    Vec2i target;              // world units
    std::vector<UnitId> units;
};

enum class UnitState : u8 { Idle, Moving };
struct Unit {
    UnitId id = 0;
    u8 owner = 0;
    u8 type = 0;
    UnitState state = UnitState::Idle;
    Vec2i pos;
    Vec2i heading{kDirOne, 0};
    i32 speed = 0;
    Vec2i slot;                // where this unit should stop
    i32 bestDistance = 0;      // closest it has been to the slot, for the give-up rule
    i32 stuckTicks = 0;
    bool aiming = false;       // near the end: drive straight at `aim` instead of using the field
    Vec2i aim;
    i32 trades = 0;            // places swapped during this order (limited)
    i32 aimRest = 0;           // distance from aim to the slot
    u32 order = 0;             // units sent together share this; they may trade places
    std::shared_ptr<const FlowField> field;
};

struct SimConfig {
    u64 seed = 1;
    i32 rovers = 0;            // 0 = use world.ini
};

class Sim {
public:
    Sim(GameData data, SimConfig cfg);
    Sim(GameData data, Terrain terrain, i32 rovers); // tests

    void queue(Command c);     // invalid parts are ignored when it executes
    void step();

    u32 tick() const { return tick_; }
    u64 hash() const;          // of everything that can change
    const std::vector<Unit>& units() const { return units_; }
    const Unit* find(UnitId id) const;
    const Terrain& terrain() const { return terrain_; }
    const GameData& data() const { return data_; }
    const UnitType& typeOf(const Unit& u) const { return data_.units[u.type]; }

private:
    void spawnRovers(i32 count);
    void execute(const Command& c);
    void orderMove(const std::vector<size_t>& who, Vec2i target);
    std::vector<Vec2i> arrivalSlots(const FlowField& f, Vec2i target, Vec2i forward, size_t count, i32 spacing) const;
    void rebuildGrid();
    template <class F> void nearby(Vec2i p, F&& f) const;
    void chooseAim(Unit& u) const;
    void steer(size_t i, Vec2i& velocity, Vec2i& heading, i32& speed) const;
    void separate();
    void tradePlaces();
    void tryMove(Unit& u, i64 dx, i64 dy) const;

    GameData data_;
    Terrain terrain_;
    FlowFieldCache fields_;
    std::vector<Unit> units_;  // ascending id
    std::vector<Command> pending_;
    u32 tick_ = 0;
    u32 nextOrder_ = 1;
    std::vector<u32> gridStart_, gridItems_;
};
} // namespace rf
