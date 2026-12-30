// Buildings, deposits, supplies and people.
#pragma once
#include "sim/data.h"
#include <bit>

namespace rf {
// Supplies are kept in very small parts, so a rate per minute is exact at 20 steps a second:
// each step moves (rate per minute) * (0..1000 thousandths of full speed) parts.
constexpr i64 kSupply = i64(60) * kTicksPerSecond * 1000;

struct Deposit { u32 id = 0; Resource kind = Ice; Vec2i pos; i32 amount = 0, full = 0; u32 extractor = 0; };

enum class Running : u8 { Site, Working, Cut, NoCrew, NoInput, Full, Empty, Resting, Saving };
struct Building {
    u32 id = 0;
    u8 owner = 0, type = 0, turn = 0;
    Vec2i pos;                  // centre
    i32 progress = 0;           // rover-steps of work done
    bool done = false;
    bool linked = false;        // joined to the lander by pipes
    u32 pipeTo = 0;             // the building its pipe leads to
    u32 deposit = 0;            // extractors
    i32 queue = 0, timer = 0;   // garages: rovers ordered, thousandths of steps done on the first
    Running running = Running::Site;
    i32 fit = 0;                // percent more, thanks to its neighbours; worked out anew, never saved
    bool kit = false;           // from a kit: nothing was paid for it
    bool green = false;         // homes: trees or water beside it
    bool boost = false;         // atmosphere plants: overdrive is on
    bool camp() const { return linked && type && !pipeTo; } // stores out in the field: they work without a pipe, and none leads on from them
    bool hurt = false;          // hit by a meteor: a building site again until rovers have repaired it
};
struct Harbour { u32 building = 0; i32 lake = 0, boats = 0; }; // one for every marina, in the order of the buildings
// One for every airport, in the order of the buildings. Its clock goes round in two flight times: a cargo plane is
// unloaded after half of one, planes with people at the end of each. A plane that is on its way always lands.
enum Flight : u8 { NoFlight, PeopleFlight, CargoFlight };
constexpr i32 kApproach = 22 * kTicksPerSecond; // from when a plane comes into sight until it is unloaded
struct Airfield {
    u32 building = 0;
    u8 cargo = Metals;             // which Resource
    i32 clock = 0;
    u8 coming = NoFlight, was = NoFlight; // the plane on its way, and the one before
    i32 since = 0;                 // steps since that one was unloaded
    i32 left(i32 flight) const { return clock < flight / 2 ? flight / 2 - clock : clock < flight ? flight - clock : 2 * flight - clock; } // until the next one is
    bool cargoNext(i32 flight) const { return clock < flight / 2; }
};
// One window between two ships (window.cpp), the same for everybody
struct Window {
    u16 number = 0;                // 0: Earth has not called yet
    u32 from = 0, next = 0;        // next: when the ship lands
    std::array<u8, 2> forecast{};  // which Forecast; the second mostly FQuiet
    bool struck = false;           // it has come true
    u8 shower = 0;                 // meteors still to come
    u64 rng = 0;
    u16 crowd = 0;                 // the last window with a settler ship at its end
};
enum Kit : u8 { KReactor, KSeeds, kKits };
constexpr size_t kShipRoom = 3; // the most orders in one ship
struct Report { std::array<u8, kShipRoom> came{}; std::array<i32, kShipRoom> amount{}; i32 people = 0, buildings = 0, lost = 0, hurt = 0, settled = -1; }; // came: Offer + 1. people, buildings: how many more. settled: from a settler ship; -1: it was none
struct Colony {
    std::array<i64, kResources> stock{};
    i64 oxygen = 0;
    i32 people = 0;
    i64 food = 0;
    i64 energy = 0;                // in batteries: thousandths of a kW for one step
    std::array<i32, kNeeds> lack{}; // steps each need has gone unmet
    i32 arriving = 0;              // steps towards the next arrival
    u8 age = 0;
    i32 advancing = 0;             // steps left until the next age; 0 when not on the way
    u32 techs = 0;                 // one bit each
    i32 tech = -1, techDone = 0;   // being studied, thousandths of steps done
    // The ship to a new world: what this settlement has given, and people who have gone on board
    std::array<i64, kShipParts> given{};
    i32 sent = 0, boarding = 0;
    bool shipRest = false;         // the player keeps the supplies for now
    u32 gone = 0;                  // the step in which the ship took off; 0: not yet. In a team, for everybody
    // The supply ship. Offers are numbered from 1; 0 is none
    std::array<u8, 6> offers{};
    std::array<u8, kShipRoom> ordered{}; // one, one more from the City on, and one more with the charter
    std::array<i32, kShipRoom> paid{};
    std::array<u16, kKits> kits{}; // things to place without cost
    bool crews = false, guests = false; // storm crews and scientists are here
    u16 window = 0;                // the last one it has heard of
    Report report, before;         // of the last window; and people and buildings at the start of this one, with what was lost since
    // Matches only
    bool out = false;              // everyone lost and no more relief: this colony is over
    i32 reliefs = 0;               // relief crews that have come
    i64 terraform = 0;             // points, in the same small parts as supplies
    i32 holding = 0;               // steps it has held every key site
    // Worked out again every step, for display
    i32 capacity = 0, oxygenCapacity = 0, housing = 0, crew = 0, powerMake = 0, powerUse = 0, speed = 1000;
    i32 oxygenMake = 0, oxygenUse = 0; // per minute, as now running
    i32 foodCapacity = 0, foodMake = 0, foodUse = 0, buildings = 0, arrivePct = 0;
    i64 energyCapacity = 0;
    std::array<i32, kPerks> perks{}; // percent gained by research
    i32 taught = 0, cared = 0;     // so many people have a school and a clinic
    i32 foodOther = 0;             // a minute, from all kinds of food but the biggest
    i32 limit = INT32_MAX;         // more people than this do not come
    CityNeed waits = CNone;        // for want of this
    ShipFlow ship = ShipNoSite;    // how it goes with the supplies
    bool coming(u8 offer) const { for (u8 o : ordered) if (o == offer + 1) return true; return false; }
    bool has(size_t t) const { return techs >> t & 1; }
    i32 techCount() const { return std::popcount(techs); }
    i32 wholeFood() const { return static_cast<i32>(food / kSupply); }
    i32 whole(Resource r) const { return static_cast<i32>(stock[r] / kSupply); }
    i32 wholeOxygen() const { return static_cast<i32>(oxygen / kSupply); }
};

// What a building at some place would gain from its neighbours, and they from it (beside.cpp)
struct Fit {
    struct Link { u32 id; bool good, theirs; }; // theirs: the neighbour gains or loses, not the new one
    i32 pct = 0, others = 0;       // percent for itself; and for all neighbours together
    bool noise = false;            // something loud spoils it
    bool green = false;            // trees or water count too
    std::vector<Link> links;
    i32 score() const { return pct + others; }
};
enum class Placing : u8 { Ok, Outside, Occupied, Uneven, OnDeposit, NeedsIce, TooFar, BlocksWay, Locked, Ice, Regolith, Metals, Unseen, KeySite,
    ThinAir, Planted, TooFarOut, // for plants
    RiverBed, NeedsWater,
    AirDone,     // atmosphere plants, once the air can be breathed
    NeedsLake,   // marinas
    HasRoad, NoRoad, LakeBed, // for roads
    OneAirport, PadOver,
    OneSite };   // for the ship
enum class EventType : u8 { Refused, Finished, DepositEmpty, Arrived, Lost, Lacking, AgeReached, TechDone, RoverBuilt, StormSoon, StormBegan, StormOver, Nightfall,
    MeteorSoon, MeteorFell, Damaged, // sky news has player kNobody: it is for everyone. Damaged: object is the building, player its owner
    SiteTaken, SiteLost, HoldsAll, ColonyOut, GameOver,
    StageReached, RainSoon, RainBegan, RainOver, WaterCame,
    BoatBuilt,
    PlaneCame, Supplied,
    ShipGrew,    // object: the launch site; detail: the stage that begins
    ShipLeft,    // for everyone whose ship it is; object: the launch site
    WindowBegan, // object: its number
    ShipCame,    // object: how much of it; detail: Offer + 1, or 0
    ForecastCame, // for everyone; object: which
    CrowdSoon,    // for everyone: a settler ship is on its way; object: how many people at most
    CrowdCame,    // object: how many found a home
    PileLeft };   // for everyone: a meteor has left metals; object: the deposit
    // for everyone too. WaterCame: object 0 the first lake, 1 the first river. object: which stage; PlaneCame: object: the airport, detail: how many people. 1 for the first rain ever. detail: thunder. SiteTaken, SiteLost: object: site. GameOver: player is the winner, detail how
// Supplied: a partner's rover has unloaded. player: who got it; object: how much; detail: which supply + 4 * the sender
constexpr u8 kNobody = 255;
constexpr bool forEveryone(EventType t) { return (t >= EventType::StormSoon && t <= EventType::MeteorFell) || (t >= EventType::StageReached && t <= EventType::WaterCame) || t == EventType::ForecastCame || t == EventType::CrowdSoon || t == EventType::PileLeft; }
struct KeySite { Vec2i pos; u8 owner = kNobody, claimant = kNobody; i32 claim = 0; }; // claim: steps the claimant has gathered
enum class Win : u8 { None, Terraform, People, Sites, Last };
struct Result { Win how = Win::None; u8 winner = kNobody; u32 tick = 0; };
struct Brain { u8 player = 0, level = 0; u32 step = 0, wait = 0, scouted = 0, sent = 0; u64 rng = 0; u32 full = 0; }; // a computer-run colony; full: no room was found, look again then; step in the plan, next times to build, scout and send rovers to key sites
struct Event { EventType type; u8 player; u32 object; u8 detail; };

enum class Job : u8 { None, Gather, Build, Haul }; // Haul: a load from the own stores (Go, Load) to a partner's (Home, Unload)
enum class Phase : u8 { Go, Load, Home, Unload };
struct Work {
    Job job = Job::None;
    Phase phase = Phase::Go;
    u32 deposit = 0, building = 0; // what to gather; what to build. Gathering resumes after building
    u32 site = 0;                  // where it is heading or working
    i32 timer = 0;
    Resource cargoKind = Ice;
    i32 cargo = 0;
    i32 boarding = 0;              // steps until the crew is back inside; the rover waits for them
};
struct Weather { u32 from = 0, to = 0; u64 rng = 0; }; // the current or next storm
struct Meteor { u32 at = 0; Vec2i where; u64 rng = 0; }; // the next one; where is chosen when the warning is given

// The two people of a rover, worked out from its work timer: `out` is how far they are on
// the way from the door (0) to the work (1000).
constexpr i32 kCrew = 2, kCrewWalk = 3 * kTicksPerSecond, kCrewGap = kTicksPerSecond, kBoardMost = 30;
struct CrewPose { i32 out = 0; enum : u8 { Inside, Walking, Working } what = Inside; bool carrying = false; };
CrewPose crewPose(const Work& w, i32 person, i32 loadTicks);
// Sites: deposits and buildings share one number range
constexpr u32 kDepositSite = u32(1) << 31;
} // namespace rf
