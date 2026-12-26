// Buildings, deposits, supplies and people.
#pragma once
#include "sim/data.h"

namespace rf {
// Supplies are kept in very small parts, so a rate per minute is exact at 20 steps a second:
// each step moves (rate per minute) * (0..1000 thousandths of full speed) parts.
constexpr i64 kSupply = i64(60) * kTicksPerSecond * 1000;

struct Deposit { u32 id = 0; Resource kind = Ice; Vec2i pos; i32 amount = 0, full = 0; u32 extractor = 0; };

enum class Running : u8 { Site, Working, Cut, NoCrew, NoInput, Full, Empty };
struct Building {
    u32 id = 0;
    u8 owner = 0, type = 0, turn = 0;
    Vec2i pos;                  // centre
    i32 progress = 0;           // rover-steps of work done
    bool done = false;
    bool linked = false;        // joined to the lander by pipes
    u32 pipeTo = 0;             // the building its pipe leads to
    u32 deposit = 0;            // extractors
    Running running = Running::Site;
};
struct Colony {
    std::array<i64, kResources> stock{};
    i64 oxygen = 0;
    i32 people = 0;
    i32 airless = 0, arriving = 0; // steps without oxygen; steps towards the next arrival
    // Worked out again every step, for display
    i32 capacity = 0, oxygenCapacity = 0, housing = 0, crew = 0, powerMake = 0, powerUse = 0, speed = 1000;
    i32 oxygenMake = 0, oxygenUse = 0; // per minute, as now running
    i32 whole(Resource r) const { return static_cast<i32>(stock[r] / kSupply); }
    i32 wholeOxygen() const { return static_cast<i32>(oxygen / kSupply); }
};

enum class Placing : u8 { Ok, Outside, Occupied, Uneven, OnDeposit, NeedsIce, TooFar, BlocksWay, Ice, Regolith, Metals };
enum class EventType : u8 { Refused, Finished, DepositEmpty, Arrived, Lost, OxygenOut };
struct Event { EventType type; u8 player; u32 object; u8 detail; };

enum class Job : u8 { None, Gather, Build };
enum class Phase : u8 { Go, Load, Home, Unload };
struct Work {
    Job job = Job::None;
    Phase phase = Phase::Go;
    u32 deposit = 0, building = 0; // what to gather; what to build. Gathering resumes after building
    u32 site = 0;                  // where it is heading or working
    i32 timer = 0;
    Resource cargoKind = Ice;
    i32 cargo = 0;
};
// Sites: deposits and buildings share one number range
constexpr u32 kDepositSite = u32(1) << 31;
} // namespace rf
