// Game data loaded from data/*.ini. Integers only, so every platform reads the same values.
#pragma once
#include "sim/climate.h"
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rf {
using IniSection = std::map<std::string, std::string>;
using Ini = std::vector<std::pair<std::string, IniSection>>;

// Throws std::runtime_error with "file:line: message".
Ini parseIni(const std::string& text, const std::string& fileName);

struct UnitType {
    std::string id, name;
    i32 radius = 0;   // world units
    i32 speed = 0;    // world units per tick
    i32 accel = 0;    // world units per tick^2
    i32 sight = 0;    // world units
    i32 turnSin = 0, turnCos = kDirOne; // rotation allowed per tick
    bool flies = false;                 // a drone: straight over everything, gathers by itself, does nothing else
};
struct WorldParams {
    i32 hillHeight = 0, plateauHeight = 0, plateau2Height = 0, duneHeight = 0;
    i32 craters = 0, craterMaxRadius = 0, boulders = 0, maxStep = 0, startRovers = 0;
};
enum Resource : u8 { Ice, Regolith, Metals, kResources };
using Amounts = std::array<i32, kResources>;
struct BuildingType {
    std::string id, name, about, info;
    i32 size = 0, length = 0;  // cells across and along, both even; the same for all but the airport
    Vec2i cells(i32 turn) const { return turn & 1 ? Vec2i{size, length} : Vec2i{length, size}; } // along x and y
    i32 flat = 0;              // how uneven its ground may be; 0: like the others
    i32 buildTicks = 0;        // for one rover
    i32 powerMake = 0, powerUse = 0, crew = 0, housing = 0, store = 0, oxygenStore = 0, oxygenMake = 0;
    i32 age = 0, solar = 0, heat = 0, battery = 0, foodMake = 0, foodStore = 0, arrivePct = 0, sight = 0, terraform = 0; // battery in kW minutes
    i32 teach = 0, care = 0;   // schools and clinics: enough for so many people
    bool orchard() const { return foodMake && !oxygenMake; }
    // Neighbours (beside.cpp): beside one of these it does so much more; quiet: not beside anything loud
    std::vector<u8> likes;
    i32 likesPct = 0;
    bool loud = false, quiet = false;
    bool civic() const { return teach || care || orchard(); } // came with the city
    Amounts cost{}, make{}, use{}; // make and use per minute
    bool dropOff = false, onIce = false, garage = false, lab = false, drones = false, atWater = false, harbour = false, airport = false, launch = false; // launch: the site of the ship. harbour: a marina, orders boats. garage builds rovers, drones builds drones
};
enum Perk : u8 { PSolar, PBattery, PLoad, PSpeed, PFood, PBuild, POxygen, PMining, PStorm, PSeals, PHousing, PArrive,
    PCamps, PFlyers, PPits, PCharter, PWild, POverdrive, PGarden, kPerks }; // new ones at the end: they are part of a saved game
struct TechType {
    std::string id, name, about, info;
    i32 age = 0, ticks = 0, percent = 0, after = -1; // after: index of the research needed first
    i32 closes = -1;           // a fork: whoever studies this one can never study that one
    bool withdrawn = false;    // no longer on offer; who has it keeps it
    Perk effect = PSolar;
    Amounts cost{};
};
struct AgeType { std::string id, name; Amounts cost{}; i32 ticks = 0, buildings = 0, people = 0, techs = 0, air = 0, team = 0; }; // team: people for each settlement, all counted together. // air: per mille of breathable
enum Need : u8 { NOxygen, NWater, NFood, NWarmth, kNeeds };
struct SkyParams { // dayTicks 0: always afternoon, never a storm
    i32 dayTicks = 0, sunTicks = 0, startTicks = 0, firstStorm = 0, gapMin = 0, gapMax = 0, stormMin = 0, stormMax = 0, warning = 0, solarPct = 100, speedPct = 100;
    i32 meteorFirst = 0, meteorGapMin = 0, meteorGapMax = 0, meteorWarning = 0, meteorRadius = 0, meteorDamage = 0; // gaps are per colony; meteorGapMax 0: none
};
enum CityNeed : u8 { CNone, CSchool, CClinic, CFood }; // what new people wait for
// What the ship to a new world takes from each settlement, and how much a minute flows to it. crew 0: there is no such ship
enum ShipPart : u8 { ShipMetals, ShipRegolith, ShipIce, ShipFood, kShipParts };
enum ShipStage : u8 { ShipHull, ShipFuel, ShipProvisions, ShipCrew, ShipReady };
enum ShipFlow : u8 { ShipNoSite, ShipFlows, ShipShort, ShipPaused, ShipIdle, ShipTooEarly, ShipWaits, ShipDone, ShipAway }; // Short: the stores have nothing to spare. Idle: the site does not work. Waits: for the partners
struct ShipParams { std::array<i32, kShipParts> need{}, rate{}; i32 crew = 0, boardTicks = 1, keep = 0; }; // keep: what stays in the stores
struct ColonyParams {
    ShipParams ship;
    i32 cityAge = 255, schoolFrom = 0, clinicFrom = 0, foodFrom = 0, foodShare = 0; // [city]; age 255: no such needs
    Amounts start{};
    Amounts riches{100, 100, 100}; // what lies in the ground, in percent: the region
    Amounts loads{100, 100, 100};  // what a rover brings at a time, in percent: the region
    i32 meteorMetals = 0, pileLoad = 100; // what a meteor leaves, and the loads from there
    i32 startOxygen = 0, startPeople = 0;
    i32 load = 0, loadTicks = 0, unloadTicks = 0, nearAmount = 0, farAmount = 0, farDeposits = 0;
    i32 homeAmount = 0, fieldDeposits = 1, fieldNear = 0, fieldFar = 1, fieldFarPct = 100; // fields far from every lander are richer
    i32 pipeRange = 0, flat = 0, beside = 0; // beside: neighbours stand this close, from edge to edge
    i32 startFood = 0;
    i32 oxygenUse = 0, saveIce = 0, saveRegolith = 0, saveSoilPct = 0, waterUse = 0, foodUse = 0, arriveTicks = 0, lossTicks = 0;
    std::array<i32, kNeeds> grace{};
    Amounts roverCost{};
    i32 roverTicks = 0, roverMost = 0;
    Amounts droneCost{};
    i32 droneTicks = 0, droneMost = 0, droneLoad = 0, droneLoadTicks = 0, dronePower = 0; // droneMost 0: there are none
    Amounts boatCost{};
    i32 flightTicks = 0, flightSeats = 0, flightCargo = 0; // airport: from one plane with people to the next, and what a cargo plane brings; those come half as often
    Amounts roadCost{};        // of a square of road
    i32 boatTicks = 0, boatMost = 0, boatFood = 0, boatWater = 0, boatShore = 0; // boatShore: from a marina to the water. boatWater: cells of a lake that one boat needs
};
// Matches: goals, key sites and computer rivals (data/match.ini)
struct RivalLevel { std::string id, name, about; i32 thinkTicks = 0, gapTicks = 0, rovers = 0, plants = 0, siteRovers = 0, drones = 0; };
struct MatchParams {
    i32 people = 0, terraform = 0, relief = 0;
    i32 sites = 0, siteAge = 0, siteRadius = 0, claimTicks = 0, holdTicks = 0;
    i32 apart = 0, depositsPct = 100;
    std::vector<u8> plan;          // building types
    std::vector<RivalLevel> levels;
};
constexpr i32 kLakeSteps = 12, kMostLakes = 24, kMostRivers = 24; // the most the settings may ask for
// Lengths in world units, areas in cells. Wild values are brought into range by WaterPlan::make.
struct WaterParams {
    i32 lakes = 9, steps = 8;                    // most lakes on a map; rises from dry to full
    i32 lakeMin = 150, lakeMax = 5000;           // cells
    i32 minDepth = 3 * kMetre / 2;               // at the deepest point
    i32 apart = 130 * kMetre;                    // between the deepest points of two lakes
    i32 landPct = 12;                            // most of the main drivable ground all lakes together may take
    i32 cutOffPct = 1;                           // of that, the most that may be left as islands and dead ends once all are full; for a while up to twice that
    i32 rivers = 12;
    i32 riverMin = 90 * kMetre;                  // shortest river
    i32 widthMin = 3 * kMetre, widthMax = 9 * kMetre;
    i32 maxCut = 7 * kMetre / 2;                 // deepest bed below the ground, water included
    // For the game (flood.cpp)
    i32 full = 0;                                // mm of rain that fill everything
    i32 fordPct = 100;                           // speed of a rover in a river
    i32 landerDry = 0, depositDry = 0, siteDry = 0; // this far around them it stays dry
    i32 pumpReach = 0;                           // from a pump to the water
};
// The supply ship from Earth (window.cpp). days 0: there is none
enum Forecast : u8 { FQuiet, FDust, FMeteors, FCold, FHarvest, kForecasts };
enum Offer : u8 { OSettlers, OReactor, OSurvey, OCrews, OSeeds, OGuests, OMetals, kOffers };
constexpr u8 kPayFood = kResources; // OfferType::pay: a Resource, or this
struct ForecastType { std::string name, about, advice; i32 age = 0, amount = 0; };
struct OfferType { std::string name, about; i32 age = 0, amount = 1, more = 0, price = 0; // more: with every age after the second
    u8 pay = kPayFood, building = 0; };
// From this age on every so many windows the ship brings a crowd of its own accord: as many as find a home. notice: steps ahead of landing
struct SettlerShip { std::string name, about, advice; i32 age = 99, people = 0, every = 2, notice = 0; };
struct WindowParams {
    bool near = false;                     // the first ship comes at the next dawn: the region
    i32 days = 0, fromAge = 0, each = 0, twoAge = 0, twoPct = 0, roomAge = 0; // roomAge: from then on the ship takes two orders
    std::array<i32, 5> pricePct{100, 100, 100, 100, 100}; // from the second age on
    std::array<ForecastType, kForecasts> forecasts;
    std::array<OfferType, kOffers> offers;
    SettlerShip crowd;
    bool on() const { return days > 0; }
};
// A part of Mars to land in: what it changes, in percent of the other files, and what is its own
struct RegionType {
    std::string id, name, about, opening;
    i32 stormGap = 100, stormLength = 100, stormSolar = 100, sun = 100, meteorGap = 100, meteorMetals = 0, pileLoad = 100, orders = -1, earlyCost = 100; // orders: two for each ship from this age on
    Amounts riches{100, 100, 100}, loads{100, 100, 100};
    i32 early = -1, earlyAge = 0;                                  // a building that comes sooner
    i32 earthFrom = -1, icePrice = 0, metalsFrom = -1;             // supply ships from this age on; paid in ice; and with metals on offer. -1, 0: as elsewhere
    std::vector<u8> plan;                                          // of computer players; empty: the usual one
    std::array<i32, 3> ground{100, 100, 100}, sky{100, 100, 100};  // only to look at
};
struct GameData {
    std::vector<UnitType> units;
    WorldParams world;
    std::vector<BuildingType> buildings; // [0] is the lander
    ColonyParams colony;
    SkyParams sky;
    std::vector<AgeType> ages;   // [0] is where everyone starts
    std::vector<TechType> techs; // at most 32
    MatchParams match;
    ClimateParams climate;
    WaterParams water;
    WindowParams window;
    std::vector<RegionType> regions;       // the first one changes nothing. Empty: there is only one Mars
    u8 region = 0;                         // these numbers hold there
    std::shared_ptr<const GameData> usual; // the numbers without a region; none when these are they
    GameData in(u8 where) const;           // the same rules in another region
    u8 drone() const { for (size_t i = 1; i < units.size(); i++) if (units[i].flies) return static_cast<u8>(i); return 0; } // unit type; 0 (the rover) if there is none
    static GameData parse(const std::string& unitsIni, const std::string& worldIni, const std::string& buildingsIni = "", const std::string& colonyIni = "",
                          const std::string& agesIni = "", const std::string& techIni = "", const std::string& matchIni = "", const std::string& climateIni = "", const std::string& windowsIni = "", const std::string& regionsIni = "");
    static GameData load(const std::string& dataDir);
    u64 digest(bool numbers) const; // equal for equal rules. Without numbers: only the lists and the maps, which a saved game needs
    bool opens(u64 rules) const;    // a game saved under rules with this digest(false), also those of version 0.5.0 and the ones before the marina
};
} // namespace rf
