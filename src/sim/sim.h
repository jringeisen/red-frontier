// The whole game state. Advances only through step(), changes only through Commands.
#pragma once
#include "sim/colony.h"
#include "sim/bytes.h"
#include "sim/flowfield.h"
#include "sim/water.h"
#include <algorithm>
#include <map>
#include <utility>

namespace rf {
using UnitId = u32;

enum class CommandType : u8 { Move = 1, Stop = 2, Gather = 3, Build = 4, Place = 5, Demolish = 6,
    Advance = 7, Research = 8, Train = 9, Handover = 10,
    Plant = 11, Road = 12, Cargo = 13, Send = 14, Ship = 15, Order = 16, Overdrive = 17 }; // Overdrive: object: which atmosphere plant, building 1 on, 0 off. Order: building: which Offer, or the same again to take it back. // Ship: building 1 keeps the supplies for the ship back, 0 lets them flow, 2 launches it. // Send, in a team: units fetch a load of supply building and bring it to the partner's stores object. target: where, building: which PlantKind. Road: building 1 lays a square of road, 0 takes it up. Cargo: object: which airport, building: which supply its planes bring. Handover: the computer runs this colony from now on, building: how well; object 1: a person runs it again.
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
bool savedByTeam(const std::vector<u8>& save); // a look at the first bytes only
constexpr u32 kSaveVersion = 15; // from 4, of version 0.5.0, on they can be read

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
    bool grounded = false;     // drones: kept down by a dust storm, at `rest`. The order waits
    Vec2i rest;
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
    bool team = false;         // all colonies settle Mars together: shared sight, nobody wins, nobody is lost
    u8 region = 0;             // index in regions.ini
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
    enum class Blocked : u8 { No, Last, Busy, Supplies, Buildings, People, Techs, Age, Known, After, NoLab, Air, Needless, Closed, Withdrawn }; // Needless: oxygen is free. Closed: the other side of the fork was taken
    Blocked canAdvance(u8 player) const;
    Blocked canResearch(u8 player, size_t tech) const;
    bool never(u8 player, size_t tech) const { const Blocked b = canResearch(player, tech); return b == Blocked::Closed || b == Blocked::Withdrawn || b == Blocked::Needless; } // nor later
    i32 skill(u8 player, Perk p) const { i32 n = 0; for (size_t i = 0; i < data_.techs.size(); i++) if (data_.techs[i].effect == p && colonies_[player].has(i)) n += data_.techs[i].percent; return n; } // percent gained by research
    Amounts makes(const Building& b) const;             // a minute at full speed, without the gains; what a pit makes depends on its deposit
    i32 drive(const Building& b) const { return b.boost ? 100 + skill(b.owner, POverdrive) : 100; } // percent of what an atmosphere plant takes and makes
    bool greenAt(const Block& b) const;                 // trees or water beside it
    bool suits(u8 player, const BuildingType& t) const { return !t.likes.empty() && !(t.housing && skill(player, PHousing)); } // tall houses gain nothing from neighbours
    Block footprint(u8 type, Vec2i p, i32 turn = 0) const { const Vec2i n = data_.buildings[type].cells(turn); return {p.x / kCellSize - n.x / 2, p.y / kCellSize - n.y / 2, n.x, n.y}; }
    Block footprint(const Building& b) const { return footprint(b.type, b.pos, b.turn); }
    bool holdsLake(u8 type, Vec2i p, i32 turn = 0) const { return onLakeBed(footprint(type, snap(type, p), turn)); } // a building here keeps a lake from rising
    Vec2i snap(u8 type, Vec2i p) const;                 // where a building placed at p would stand
    Placing canPlace(u8 player, u8 type, Vec2i p) const; // the same check the Place command makes
    Placing canPlace(u8 player, u8 type, Vec2i p, bool quick, i32 turn = 0) const; // quick leaves out the slow check that the way stays open
    Fit fitAt(u8 player, u8 type, Vec2i p, i32 turn, u32 self = 0) const; // p as snapped. Building sites count too: it is a look ahead. self: a building that stands there already
    bool adjoins(const Block& a, const Block& b) const;
    bool likes(const BuildingType& t, u8 other) const;
    // Climate (climate.cpp): the same air and weather for everyone
    i32 air() const;                                    // per mille of breathable
    i32 beds(u8 player, const BuildingType& t) const { return &t == data_.buildings.data() ? t.housing : t.housing * (100 + colonies_[player].perks[PHousing]) / 100; } // the lander stays as it is
    i32 homesIn(const Building& b) const { return beds(b.owner, typeOf(b)) * (100 + b.fit) / 100; }
    bool breathable() const { return data_.climate.on() && air() >= 1000; } // people need no oxygen from the tanks
    bool stage(Stage s) const { return climate_.stages >> s & 1; }
    const std::vector<Plant>& plants() const { return climate_.plants; } // squares like the fog of war; empty without a climate
    static i32 squareOf(Vec2i p) { return p.y / kFogCell * kFog + p.x / kFogCell; }
    const Plant& plantAt(i32 square) const { return climate_.plants[static_cast<size_t>(square)]; }
    const Leaves& leaves(u8 player) const { return climate_.leaves[player]; }
    i32 cloudiness() const;                             // 0..1000
    i32 rain() const;                                   // 0..1000: how hard it rains now
    bool raining() const { return climate_.shower.to && tick_ >= climate_.shower.from && tick_ < climate_.shower.to && !storm(); }
    bool thunder() const { return raining() && climate_.shower.thunder; }
    const Shower& shower() const { return climate_.shower; }
    i64 waterFallen() const { return climate_.water; }  // mm everywhere, in parts of 1 / kSupply
    i32 dustForce() const;                              // percent: dust storms weaken as the air thickens
    Placing canPlant(u8 player, u8 kind, Vec2i p) const; // the same check the Plant command makes
    // Roads (roads.cpp): squares like those of the plants, laid by hand in a city. They are for the looks; a building replaces them
    Placing canRoad(u8 player, bool lay, Vec2i p) const; // the same check the Road command makes
    const std::vector<u8>& roads() const { return roads_; } // whose, plus 1; empty until the first
    u8 roadAt(i32 square) const { return roads_.empty() ? u8(0) : roads_[static_cast<size_t>(square)]; }
    // Lakes and rivers (flood.cpp), filled by the rain
    bool hasWater() const { return !plan_.lakes().empty() || !plan_.rivers().empty(); }
    const WaterPlan& waterPlan() const { return plan_; } // where they will be; only for the game itself to know
    const WaterState& waterNow() const { return wetNow_; }
    i32 waterShare() const;                             // 0..kWaterFull: of the rain that fills everything
    bool climateWet() const { return climate_.water > 0; } // it has rained
    Wet wetAt(Vec2i p) const;
    // harbour.cpp: marinas and their boats
    const Harbour* harbour(u32 building) const;         // of a marina, or none
    const std::vector<Harbour>& harbours() const { return harbours_; }
    i32 lakeFeeds(i32 lake) const;                      // boats that find enough fish in it as it stands
    i32 lakeBoats(i32 lake) const;                      // of everybody, those on order too
    i32 boatRoom(const Building& marina) const;         // how many more can be ordered there
    bool boatsIn() const { return storm() || thunder(); } // they wait in harbour
    // airport.cpp: planes come by a timetable; how they fly is worked out from it on screen (client/planes.h)
    const Airfield* airfield(u32 building) const;       // of an airport, or none
    const std::vector<Airfield>& airfields() const { return airfields_; }
    const Building* airportOf(u8 player) const;         // built and joined up; from then on landing pads rest
    bool grounded() const { return storm() || thunder(); } // no plane sets out
    i32 waiting(u8 player) const;                       // people who will be on the next plane
    // ship.cpp: the ship to a new world
    const Building* launchSite(u8 player) const;        // also one that is being built; in a team, whoever built it
    ShipStage shipStage(u8 player) const;               // of the whole ship
    ShipStage ownStage(const Colony& c) const;          // what this settlement gives now
    i32 shipShare(u8 player, size_t part) const;        // per mille of what all have to give
    i32 crewShare(u8 player) const;
    i32 soilKept(u8 player) const;                      // regolith that refineries leave
    bool hullWaits(u8 player) const;                    // for regolith: refineries leave it some
    i32 shipCrew(u8 player) const;                      // on board
    enum class Launch : u8 { Ok, NotReady, Storm, Gone };
    Launch canLaunch(u8 player) const;                  // in a team anybody can give the word
    bool shipGone(u8 player) const { return colonies_[player].gone; }
    i32 crowdFor(const AgeType& a) const { return team_ && a.team ? a.team * static_cast<i32>(colonies_.size()) : a.people; } // people an age needs
    i32 crowdOf(u8 player, const AgeType& a) const { return a.team ? peopleOf(player) : colonies_[player].people; }           // and how many count
    // window.cpp: the supply ship from Earth
    const Window& window() const { return window_; }
    bool brings(Forecast f) const;                      // now
    bool foretold(Forecast f) const;                    // for this window
    bool crowdComes() const { return window_.number && window_.crowd == window_.number; } // the next ship is a settler ship
    i32 crowdRoom(u8 player) const;                     // so many of its people would find a home now, after those that were ordered
    i32 heatPct() const;                                // of what homes need at night
    i32 offerPrice(u8 player, Offer o) const;
    i32 offerAmount(u8 player, Offer o) const;
    size_t shipRoom(u8 player) const { return (colonies_[player].age >= data_.window.roomAge ? 2 : 1) + (skill(player, PCharter) ? 1 : 0); } // orders it takes
    bool canOrder(u8 player, Offer o) const;
    bool kitFor(u8 player, u8 building) const;          // it can be placed without cost, whatever the age
    // Matches
    bool isMatch() const { return match_; }
    bool team() const { return team_; }
    bool contest() const { return match_ && !team_ && colonies_.size() > 1; } // somebody can win
    i32 peopleOf(u8 player) const { if (!team_) return colonies_[player].people; i32 n = 0; for (const Colony& c : colonies_) n += c.people; return n; } // in a team, everybody's
    i32 sitesOf(u8 player) const { i32 n = 0; for (const KeySite& s : sites_) n += team_ ? s.owner != kNobody : s.owner == player; return n; }
    size_t players() const { return colonies_.size(); }
    const std::vector<KeySite>& sites() const { return sites_; }
    const Result& result() const { return result_; }
    bool computer(u8 player) const { for (const Brain& b : brains_) if (b.player == player) return true; return false; }
    // Fog of war. Without a match everything is seen.
    static constexpr i32 kFog = 128, kFogCell = kWorldSize / kFog; // squares of 8 m
    enum : u8 { Explored = 1, Visible = 2 };
    u8 sight(u8 player, Vec2i p) const { return match_ ? sight_[player][static_cast<size_t>(std::clamp(p.y / kFogCell, 0, kFog - 1) * kFog + std::clamp(p.x / kFogCell, 0, kFog - 1))] : u8(Explored | Visible); }
    bool sandbox() const { return sandbox_; }
    bool explored(u8 player, Vec2i p) const { return sight(player, p) & Explored; }
    bool visible(u8 player, Vec2i p) const { return sight(player, p) & Visible; }
    const std::vector<u8>& sightMap(u8 player) const { return sight_[player]; }
    std::vector<Event> takeEvents() { return std::exchange(events_, {}); } // for messages on screen

    const UnitType& typeOf(const Unit& u) const { return data_.units[u.type]; }
    bool flies(const Unit& u) const { return data_.units[u.type].flies; }
    i32 fleet(u8 player, bool drones) const;            // rovers or drones it has, and those on order
    u8 region() const { return data_.region; }        // index in regions.ini
    i32 loadPct(const Deposit& d) const;              // of a usual load, in this region
    i32 loadSize(const Unit& u) const;
    bool canLand(const Unit& u, Vec2i p) const;         // level ground or a place on its own pad, and nobody there

private:
    Sim() = default;
    template <class A> void archiveAll(A& a);
    void checkLoaded(const std::vector<i32>& goals) const;
    void blockGround();                       // buildings and masts stand in the way
    void spawnRovers(i32 count);
    void execute(const Command& c);
    void orderMove(const std::vector<size_t>& who, Vec2i target);
    std::vector<Vec2i> arrivalSlots(const FlowField& f, Vec2i target, Vec2i forward, size_t count, i32 spacing) const;
    static constexpr i32 kGrid = 128, kGridCell = kWorldSize / kGrid; // neighbour grid: cells are wider than any two touching units
    void rebuildGrid();
    template <class F> void nearby(Vec2i p, F&& f) const;
    void chooseAim(Unit& u) const;
    void steer(size_t i, Vec2i& velocity, Vec2i& heading, i32& speed) const;
    void fly(size_t i, Vec2i& velocity, Vec2i& heading, i32& speed) const; // the same for drones
    void separate();
    void tradePlaces();
    void tryMove(Unit& u, i64 dx, i64 dy) const;

    // colony.cpp
    size_t foundColony(u64 seed);             // the first of the far deposits
    i32 rich(Resource kind, i32 amount) const;       // what a deposit holds in this region
    void meteorPile();
    bool left(const Deposit& d) const { return data_.colony.meteorMetals && d.kind == Metals && d.full == data_.colony.meteorMetals; } // by a meteor
    void fillFields(size_t from, size_t to, i32 percent); // far deposits: the further from every lander, the richer
    void executeColony(const Command& c, const std::vector<size_t>& who);
    void stepColony();
    void stepWorker(Unit& u);
    void stepEconomy(Colony& c, u8 player);
    void giveGather(Unit& u, u32 deposit);
    void giveBuild(Unit& u, u32 building);
    void nextBuild(Unit& u);
    void giveHaul(Unit& u, u32 store, Resource kind, bool asItIs); // asItIs: bring what is on board already
    void stepHaul(Unit& u);
    void goOn(Unit& u);                       // after helping: back to the deposit, or home
    const Building* storeOf(u8 player, Vec2i near) const;
    void recall(Unit& u);                     // crew back to the rover
    void stepWeather();
    void stepMeteors();
    void stepProgress(Colony& c, u8 player);
    void spawnUnit(const Building& garage);
    void stepDrones();                        // storms
    Vec2i landingSpot(const Unit& u) const;
    void flyTo(Unit& u, Vec2i p);
    void flyToSite(Unit& u, Vec2i site);
    void orderFlight(const std::vector<size_t>& who, Vec2i target);
    const Amounts& unitCost(const BuildingType& garage) const { return garage.harbour ? data_.colony.boatCost : garage.drones ? data_.colony.droneCost : data_.colony.roverCost; }
    i32 topSpeed(const Unit& u) const;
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
    void stepBeside();
    void reroute();                           // everyone on the road, after the ground has changed
    std::vector<Block> obstacles() const;     // buildings, masts, lakes
    bool squeeze(const Unit& a, const Unit& b) const;
    bool offRoad(const Unit& u) const { const Vec2i c = Terrain::cellOf(u.pos); return terrain_.region(Terrain::cellIndex(c.x, c.y)) != terrain_.mainRegion(); }
    void tell(EventType t, u8 player, u32 object = 0, u8 detail = 0) { events_.push_back({t, player, object, detail}); }
    void hashColony(Hasher& h) const;
    // climate.cpp
    void foundClimate(u64 seed);
    void stepClimate();
    void stepRain();
    void countLeaves();
    void growRow(i32 row);
    void breathe(Colony& c, const BuildingType& t, i64 speed);
    void addAir(Colony& c, i64 made);
    void stepLeaves(Colony& c, u8 player);
    i32 sunPercent(const Colony& c) const;    // what the weather leaves of the sun
    Placing openSquare(i32 square) const;
    void plant(const Command& c);
    void clearPlants(const Block& f);
    void road(const Command& c);
    void clearRoads(const Block& f);
    void hashRoads(Hasher& h) const;
    void stepAirport(Colony& c, u8 player, bool welcome);
    void hashAirports(Hasher& h) const;
    void stepShip();
    void stepWindow();
    void unload(u8 player);
    void drawOffers(u8 player);
    void drawForecast();
    void strike();
    void giveBack(Colony& c, size_t berth) const;
    void orderOffer(u8 player, u8 offer);
    bool useful(u8 player, Offer o) const;
    Vec2i landerOf(u8 player) const;
    Vec2i crowded(u8 player, i32 roll) const;
    void hashWindow(Hasher& h) const;
    void launch(u8 player);
    void hashShip(Hasher& h) const;
    void tendGarden(const Brain& b, const Amounts& goal);
    bool climateSound() const;
    void hashClimate(Hasher& h) const;
    // flood.cpp
    static constexpr i32 kShore = 3;          // cells between a lake and any building
    void foundWater();
    void stepWater();
    void drown(size_t lake);
    bool onRiverBed(const Block& b) const;
    bool onLakeBed(const Block& b) const;
    bool waterNear(u8 player, const Block& b) const;
    Vec2i shoreFor(u8 player, bool fish = false) const; // fish: only lakes with room for a boat
    i32 lakeFor(u8 player, const Block& b) const;       // the lake a marina there would use, or -1
    void hashWater(Hasher& h) const;
    // match.cpp
    void foundMatch(const SimConfig& cfg, size_t far);
    void stepSight();
    void stepMatch();
    void hashMatch(Hasher& h) const;
    // rival.cpp
    void think(Brain& b);
    Vec2i findSpot(u8 player, u8 type, Vec2i by, i32 turn = 0, i32 reach = 45) const; // {-1, -1} if there is none. reach: in steps of 4 m

    GameData data_;
    u64 seed_ = 1;
    Terrain terrain_;
    FlowFieldCache fields_;
    std::vector<Unit> units_;  // ascending id
    std::vector<Command> pending_;
    u32 tick_ = 0;
    u32 nextOrder_ = 1;
    std::vector<u32> gridStart_, gridItems_;

    bool sandbox_ = false, match_ = false, team_ = false;
    std::vector<Harbour> harbours_;
    std::vector<u8> roads_;
    std::vector<Airfield> airfields_;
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
    Climate climate_;
    Window window_;
    std::vector<WaterPlace> wetPlaces_;       // what the plan of the water was made for
    WaterPlan plan_;                          // follows from the map and these places
    WaterState wetNow_;
    std::map<u32, std::vector<Vec2i>> spots_; // follows from the state above, so it is not hashed
    std::vector<Event> events_;               // messages for the screen; never read by the rules
};

template <class F> void Sim::nearby(Vec2i p, F&& f) const {
    const i32 cx = p.x / kGridCell, cy = p.y / kGridCell;
    for (i32 y = std::max(0, cy - 1); y <= std::min(kGrid - 1, cy + 1); y++)
        for (i32 x = std::max(0, cx - 1); x <= std::min(kGrid - 1, cx + 1); x++) {
            const size_t c = static_cast<size_t>(y * kGrid + x);
            for (u32 k = gridStart_[c]; k < gridStart_[c + 1]; k++) f(static_cast<size_t>(gridItems_[k]));
        }
}
} // namespace rf
