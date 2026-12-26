// Game data loaded from data/*.ini. Integers only, so every platform reads the same values.
#pragma once
#include "sim/fixed.h"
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
struct GameData {
    std::vector<UnitType> units;
    WorldParams world;
    static GameData parse(const std::string& unitsIni, const std::string& worldIni);
    static GameData load(const std::string& dataDir);
};
} // namespace rf
