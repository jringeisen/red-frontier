#include "sim/data.h"
#include <charconv>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace rf {
static std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

Ini parseIni(const std::string& text, const std::string& fileName) {
    Ini out;
    std::istringstream in(text);
    std::string line;
    for (int n = 1; std::getline(in, line); n++) {
        const auto err = [&](const std::string& m) { return std::runtime_error(fileName + ":" + std::to_string(n) + ": " + m); };
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            if (line.back() != ']') throw err("missing ]");
            out.emplace_back(trim(line.substr(1, line.size() - 2)), IniSection{});
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) throw err("expected key = value");
        if (out.empty()) throw err("value before any [section]");
        const std::string key = trim(line.substr(0, eq));
        if (!out.back().second.emplace(key, trim(line.substr(eq + 1))).second) throw err("duplicate key " + key);
    }
    return out;
}

static i32 getInt(const std::string& file, const std::pair<std::string, IniSection>& s, const char* key, i32 lo, i32 hi) {
    const auto it = s.second.find(key);
    const std::string where = file + " [" + s.first + "] " + key;
    if (it == s.second.end()) throw std::runtime_error(where + " is missing");
    i32 v = 0;
    const char *b = it->second.data(), *e = b + it->second.size();
    const auto r = std::from_chars(b, e, v);
    if (r.ec != std::errc() || r.ptr != e) throw std::runtime_error(where + " is not a whole number");
    if (v < lo || v > hi) throw std::runtime_error(where + " must be " + std::to_string(lo) + ".." + std::to_string(hi));
    return v;
}

GameData GameData::parse(const std::string& unitsIni, const std::string& worldIni) {
    GameData d;
    for (const auto& s : parseIni(unitsIni, "units.ini")) {
        UnitType u;
        u.id = s.first;
        const auto name = s.second.find("name");
        u.name = name == s.second.end() ? u.id : name->second;
        u.radius = cm(getInt("units.ini", s, "radius_cm", 30, 380));
        u.speed = cm(getInt("units.ini", s, "speed_cm_s", 1, 3000)) / kTicksPerSecond;
        u.accel = cm(getInt("units.ini", s, "accel_cm_s2", 1, 10000)) / (kTicksPerSecond * kTicksPerSecond);
        if (u.accel < 1) u.accel = 1;
        // sin/cos of the per-tick turn, by series, in fixed point with 14 bits
        const i64 deg = getInt("units.ini", s, "turn_deg_s", 10, 600);
        const i64 t = deg * 285960 / (1000 * kTicksPerSecond); // 285.96 = 16384 * pi / 180
        u.turnSin = static_cast<i32>(t - ((t * t >> 14) * t >> 14) / 6);
        const i64 t2 = t * t >> 14;
        u.turnCos = static_cast<i32>(kDirOne - t2 / 2 + (t2 * t2 >> 14) / 24);
        d.units.push_back(u);
    }
    if (d.units.empty()) throw std::runtime_error("units.ini has no units");
    bool world = false, start = false;
    for (const auto& s : parseIni(worldIni, "world.ini")) {
        const auto get = [&](const char* k, i32 lo, i32 hi) { return getInt("world.ini", s, k, lo, hi); };
        if (s.first == "world") {
            world = true;
            d.world.hillHeight = cm(get("hill_height_cm", 0, 10000));
            d.world.plateauHeight = cm(get("plateau_height_cm", 0, 10000));
            d.world.plateau2Height = cm(get("plateau2_height_cm", 0, 10000));
            d.world.duneHeight = cm(get("dune_height_cm", 0, 1000));
            d.world.craters = get("craters", 0, 500);
            d.world.craterMaxRadius = cm(get("crater_max_radius_cm", 1000, 20000));
            d.world.boulders = get("boulders", 0, 5000);
            d.world.maxStep = cm(get("max_step_cm", 10, 1000));
        } else if (s.first == "start") {
            start = true;
            d.world.startRovers = get("rovers", 1, 2000);
        }
    }
    if (!world || !start) throw std::runtime_error("world.ini needs [world] and [start]");
    return d;
}

static std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
GameData GameData::load(const std::string& dir) { return parse(slurp(dir + "/units.ini"), slurp(dir + "/world.ini")); }
} // namespace rf
