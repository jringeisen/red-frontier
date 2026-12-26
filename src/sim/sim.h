// The whole game state. Advances only through step(), changes only through Commands.
#pragma once
#include "sim/colony.h"
#include "sim/bytes.h"
#include "sim/flowfield.h"
#include <algorithm>
#include <map>
#include <utility>

namespace rf {
using UnitId = u32;

enum class CommandType : u8 { Move = 1, Stop = 2, Gather = 3, Build = 4, Place = 5, Demolish = 6,
    Advance = 7, Research = 8, Train = 9, Handover = 10 }; // Handover: the computer runs this colony from now on, building: how well.
    // next age; object: which research; object: which garage
struct Command {
    u32 tick = 0;              // executes at the start of this tick (or as soon as possible)
    u8 player = 0;
    CommandType type = CommandType::Move;
    Vec2i target;              // world units
    std::vector<UnitId> units;
    u32 object = 0;            // Gather: deposit id. Build, Demolish: building id. Build on finished stores: unload there
    u8 building = 0;           // Place: building type
    u8 turn = 0;               // Place: quarter turns, looks only
};
template <class A> void archive(A& a, Command& c); // for Writer and Reader
template <class A> void archive(A& a, Building& b);
constexpr u32 kSaveVersion = 2;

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
    Work work;                 // gathering or building; only used in colony games
};

struct SimConfig {
    u64 seed = 1;
    i32 rovers = 0;            // 0 = use world.ini
    bool colony = false;       // lander, deposits and buildings; off = driving only
    bool sandbox = false;      // buildings are free and finished at once (tests, pictures)
    bool match = false;        // goals, key sites and fog of war
    i32 rivals = 0;            // computer-run colonies, 0..3
    i32 level = 1;             // their difficulty: index in match.ini
    bool watch = false;        // the computer plays colony 0 as well (tests)
    Amounts gift{};            // added to the first colony's supplies at the start
    i32 humans = 1;            // the first colonies are people's; rivals counts all but the first
};

class Sim {
public:
    Sim(GameData data, SimConfig cfg);
    Sim(GameData data, Terrain terrain, i32 rovers, bool colony = false); // tests

    void queue(Command c);     // invalid parts are ignored when it executes
    void step();
    Bytes save() const;        // everything; loading it goes on exactly as if nothing had happened
    static Sim load(GameData data, const Bytes& from); // throws std::runtime_error

    u32 tick() const { return tick_; }
    u64 seed() const { return seed_; }
    u64 hash() const;          // of everything that can change
    const std::vector<Unit>& units() const { return units_; }
    const Unit* find(UnitId id) const;
    const Terrain& terrain() const { return terrain_; }
    const GameData& data() const { return data_; }
    // Colony
    bool hasColony() const { return !colonies_.empty(); }
    const std::vector<Building>& buildings() const { return buildings_; }
    const std::vector<Deposit>& deposits() const { return deposits_; }
    const Colony& colony(u8 player) const { return colonies_[player]; }
    const Building* findBuilding(u32 id) const;
    const Deposit* findDeposit(u32 id) const;
    const BuildingType& typeOf(const Building& b) const { return data_.buildings[b.type]; }
    // Sky: the same for everyone
    i32 timeOfDay() const { return data_.sky.dayTicks ? static_cast<i32>((tick_ + static_cast<u32>(data_.sky.startTicks)) % static_cast<u32>(data_.sky.dayTicks)) : 0; }
    i32 sunlight() const;                               // 0..1000 for solar fields, before storms
    bool night() const { return data_.sky.dayTicks && timeOfDay() >= data_.sky.sunTicks; }
    bool storm() const { return data_.sky.dayTicks && tick_ >= weather_.from && tick_ < weather_.to; }
    const Weather& weather() const { return weather_; }
    bool meteors() const { return data_.sky.dayTicks && data_.sky.meteorGapMax; }
    const Meteor& meteor() const { return meteor_; }
    bool meteorComing() const { return meteors() && tick_ < meteor_.at && meteor_.at - tick_ < static_cast<u32>(data_.sky.meteorWarning); } // its place is known
    enum class Blocked : u8 { No, Last, Busy, Supplies, Buildings, People, Techs, Age, Known, After, NoLab };
    Blocked canAdvance(u8 player) const;
    Blocked canResearch(u8 player, size_t tech) const;
    Vec2i snap(u8 type, Vec2i p) const;                 // where a building placed at p would stand
    Placing canPlace(u8 player, u8 type, Vec2i p) const; // the same check the Place command makes
    Placing canPlace(u8 player, u8 type, Vec2i p, bool quick) const; // quick leaves out the slow check that the way stays open
    // Matches
    bool isMatch() const { return match_; }
    size_t players() const { return colonies_.size(); }
    const std::vector<KeySite>& sites() const { return sites_; }
    const Result& result() const { return result_; }
    bool computer(u8 player) const { for (const Brain& b : brains_) if (b.player == player) return true; return false; }
    // Fog of war. Without a match everything is seen.
    static constexpr i32 kFog = 128, kFogCell = kWorldSize / kFog; // squares of 8 m
    enum : u8 { Explored = 1, Visible = 2 };
    u8 sight(u8 player, Vec2i p) const { return match_ ? sight_[player][static_cast<size_t>(std::clamp(p.y / kFogCell, 0, kFog - 1) * kFog + std::clamp(p.x / kFogCell, 0, kFog - 1))] : u8(Explored | Visible); }
    bool explored(u8 player, Vec2i p) const { return sight(player, p) & Explored; }
    bool visible(u8 player, Vec2i p) const { return sight(player, p) & Visible; }
    const std::vector<u8>& sightMap(u8 player) const { return sight_[player]; }
    std::vector<Event> takeEvents() { return std::exchange(events_, {}); } // for messages on screen

    const UnitType& typeOf(const Unit& u) const { return data_.units[u.type]; }

private:
    Sim() = default;
    template <class A> void archiveAll(A& a);
    void checkLoaded(const std::vector<i32>& goals) const;
    void blockGround();                       // buildings and masts stand in the way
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

    // colony.cpp
    void foundColony(u64 seed);
    void executeColony(const Command& c, const std::vector<size_t>& who);
    void stepColony();
    void stepWorker(Unit& u);
    void stepEconomy(Colony& c, u8 player);
    void giveGather(Unit& u, u32 deposit);
    void giveBuild(Unit& u, u32 building);
    void nextBuild(Unit& u);
    void recall(Unit& u);                     // crew back to the rover
    void stepWeather();
    void stepMeteors();
    void stepProgress(Colony& c, u8 player);
    void spawnRover(const Building& garage);
    i32 topSpeed(const Unit& u) const;
    i32 loadSize(const Unit& u) const;
    bool slowed(const Unit& u) const;         // storms: outside work goes at half speed
    bool affords(u8 player, const Amounts& cost) const;
    void pay(u8 player, const Amounts& cost);
    void bringHome(Unit& u);
    void backToDeposit(Unit& u);
    void sendTo(Unit& u, u32 site);
    bool atSite(const Unit& u) const;
    const std::vector<Vec2i>& spots(u32 site);
    Vec2i sitePos(u32 site, i32& reach) const;
    void addBuilding(u8 player, u8 type, Vec2i p, u8 turn, bool done);
    void buildingsChanged();
    bool offRoad(const Unit& u) const { const Vec2i c = Terrain::cellOf(u.pos); return terrain_.region(Terrain::cellIndex(c.x, c.y)) != terrain_.mainRegion(); }
    Block footprint(u8 type, Vec2i p) const { const i32 n = data_.buildings[type].size; return {p.x / kCellSize - n / 2, p.y / kCellSize - n / 2, n}; }
    void tell(EventType t, u8 player, u32 object = 0, u8 detail = 0) { events_.push_back({t, player, object, detail}); }
    void hashColony(Hasher& h) const;
    // match.cpp
    void foundMatch(const SimConfig& cfg);
    void stepSight();
    void stepMatch();
    void hashMatch(Hasher& h) const;
    // rival.cpp
    void think(Brain& b);
    Vec2i findSpot(u8 player, u8 type, Vec2i by) const; // {-1, -1} if there is none

    GameData data_;
    u64 seed_ = 1;
    Terrain terrain_;
    FlowFieldCache fields_;
    std::vector<Unit> units_;  // ascending id
    std::vector<Command> pending_;
    u32 tick_ = 0;
    u32 nextOrder_ = 1;
    std::vector<u32> gridStart_, gridItems_;

    bool sandbox_ = false, match_ = false;
    std::vector<KeySite> sites_;
    std::vector<std::vector<u8>> sight_; // one per player
    std::vector<Brain> brains_;
    Result result_;
    std::vector<Colony> colonies_;       // one per player
    std::vector<Building> buildings_;    // ascending id
    std::vector<Deposit> deposits_;      // ascending id
    u32 nextBuilding_ = 1;
    Weather weather_;
    Meteor meteor_;
    std::map<u32, std::vector<Vec2i>> spots_; // follows from the state above, so it is not hashed
    std::vector<Event> events_;               // messages for the screen; never read by the rules
};
} // namespace rf
