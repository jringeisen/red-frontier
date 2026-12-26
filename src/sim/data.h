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
    i32 turnSin = 0, turnCos = kDirOne; // rotation allowed per tick
};
struct WorldParams {
    i32 hillHeight = 0, plateauHeight = 0, plateau2Height = 0, duneHeight = 0;
    i32 craters = 0, craterMaxRadius = 0, boulders = 0, maxStep = 0, startRovers = 0;
};
enum Resource : u8 { Ice, Regolith, Metals, kResources };
using Amounts = std::array<i32, kResources>;
struct BuildingType {
    std::string id, name, about;
    i32 size = 0;              // cells per side, always even
    i32 buildTicks = 0;        // for one rover
    i32 powerMake = 0, powerUse = 0, crew = 0, housing = 0, store = 0, oxygenStore = 0, oxygenMake = 0;
    Amounts cost{}, make{}, use{}; // make and use per minute
    bool dropOff = false, onIce = false;
};
struct ColonyParams {
    Amounts start{};
    i32 startOxygen = 0, startPeople = 0;
    i32 load = 0, loadTicks = 0, unloadTicks = 0, nearAmount = 0, farAmount = 0, farDeposits = 0;
    i32 pipeRange = 0, flat = 0;
    i32 oxygenUse = 0, arriveTicks = 0, graceTicks = 0, lossTicks = 0;
};
struct GameData {
    std::vector<UnitType> units;
    WorldParams world;
    std::vector<BuildingType> buildings; // [0] is the lander
    ColonyParams colony;
    static GameData parse(const std::string& unitsIni, const std::string& worldIni, const std::string& buildingsIni = "", const std::string& colonyIni = "");
    static GameData load(const std::string& dataDir);
};
} // namespace rf
