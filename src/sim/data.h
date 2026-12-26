// Game data loaded from data/*.ini. Integers only, so every platform reads the same values.
#pragma once
#include "sim/fixed.h"
#include <array>
#include <map>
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
};
struct WorldParams {
    i32 hillHeight = 0, plateauHeight = 0, plateau2Height = 0, duneHeight = 0;
    i32 craters = 0, craterMaxRadius = 0, boulders = 0, maxStep = 0, startRovers = 0;
};
enum Resource : u8 { Ice, Regolith, Metals, kResources };
using Amounts = std::array<i32, kResources>;
struct BuildingType {
    std::string id, name, about, info;
    i32 size = 0;              // cells per side, always even
    i32 buildTicks = 0;        // for one rover
    i32 powerMake = 0, powerUse = 0, crew = 0, housing = 0, store = 0, oxygenStore = 0, oxygenMake = 0;
    i32 age = 0, solar = 0, heat = 0, battery = 0, foodMake = 0, foodStore = 0, arrivePct = 0, sight = 0, terraform = 0; // battery in kW minutes
    Amounts cost{}, make{}, use{}; // make and use per minute
    bool dropOff = false, onIce = false, garage = false, lab = false;
};
enum Perk : u8 { PSolar, PBattery, PLoad, PSpeed, PFood, PBuild, POxygen, PMining, PStorm, PSeals, kPerks };
struct TechType {
    std::string id, name, about, info;
    i32 age = 0, ticks = 0, percent = 0, after = -1; // after: index of the research needed first
    Perk effect = PSolar;
    Amounts cost{};
};
struct AgeType { std::string id, name; Amounts cost{}; i32 ticks = 0, buildings = 0, people = 0, techs = 0; };
enum Need : u8 { NOxygen, NWater, NFood, NWarmth, kNeeds };
struct SkyParams { // dayTicks 0: always afternoon, never a storm
    i32 dayTicks = 0, sunTicks = 0, startTicks = 0, firstStorm = 0, gapMin = 0, gapMax = 0, stormMin = 0, stormMax = 0, warning = 0, solarPct = 100, speedPct = 100;
    i32 meteorFirst = 0, meteorGapMin = 0, meteorGapMax = 0, meteorWarning = 0, meteorRadius = 0, meteorDamage = 0; // gaps are per colony; meteorGapMax 0: none
};
struct ColonyParams {
    Amounts start{};
    i32 startOxygen = 0, startPeople = 0;
    i32 load = 0, loadTicks = 0, unloadTicks = 0, nearAmount = 0, farAmount = 0, farDeposits = 0;
    i32 pipeRange = 0, flat = 0;
    i32 startFood = 0;
    i32 oxygenUse = 0, saveIce = 0, saveRegolith = 0, waterUse = 0, foodUse = 0, arriveTicks = 0, lossTicks = 0;
    std::array<i32, kNeeds> grace{};
    Amounts roverCost{};
    i32 roverTicks = 0, roverMost = 0;
};
// Matches: goals, key sites and computer rivals (data/match.ini)
struct RivalLevel { std::string id, name, about; i32 thinkTicks = 0, gapTicks = 0, rovers = 0, plants = 0, siteRovers = 0; };
struct MatchParams {
    i32 people = 0, terraform = 0, relief = 0;
    i32 sites = 0, siteAge = 0, siteRadius = 0, claimTicks = 0, holdTicks = 0;
    i32 apart = 0, depositsPct = 100;
    std::vector<u8> plan;          // building types
    std::vector<RivalLevel> levels;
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
    static GameData parse(const std::string& unitsIni, const std::string& worldIni, const std::string& buildingsIni = "", const std::string& colonyIni = "",
                          const std::string& agesIni = "", const std::string& techIni = "", const std::string& matchIni = "");
    static GameData load(const std::string& dataDir);
    u64 digest(bool numbers) const; // equal for equal rules. Without numbers: only the lists and the maps, which a saved game needs
};
} // namespace rf
