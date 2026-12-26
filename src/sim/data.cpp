#include "sim/data.h"
#include <algorithm>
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

static void parseColony(GameData& d, const std::string& buildingsIni, const std::string& colonyIni) {
    static const char* const res[kResources] = {"ice", "regolith", "metals"};
    const std::string bf = "buildings.ini", cf = "colony.ini";
    for (const auto& s : parseIni(buildingsIni, bf)) {
        std::vector<std::string> known{"name", "about", "info"};
        const auto text = [&](const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(bf + " [" + s.first + "] " + k + " is missing"); return it->second; };
        const auto opt = [&](const std::string& k, i32 hi) { known.push_back(k); return s.second.count(k) ? getInt(bf, s, k.c_str(), 0, hi) : 0; };
        BuildingType b;
        b.id = s.first; b.name = text("name"); b.about = text("about"); if (s.second.count("info")) b.info = text("info");
        known.push_back("size_m");
        const i32 m = getInt(bf, s, "size_m", 4, 40);
        if (m % 4) throw std::runtime_error(bf + " [" + s.first + "] size_m must be a multiple of 4");
        b.size = m / 2;
        b.buildTicks = opt("build_s", 3600) * kTicksPerSecond;
        b.powerMake = opt("power_make_kw", 100000); b.powerUse = opt("power_use_kw", 100000);
        b.crew = opt("crew", 100); b.housing = opt("housing", 1000);
        b.store = opt("store", 100000); b.oxygenStore = opt("oxygen_store", 100000); b.oxygenMake = opt("oxygen_make", 10000);
        b.age = opt("age", 3); b.solar = opt("solar_kw", 100000); b.heat = opt("heat_kw", 100000); b.battery = opt("battery_kw_min", 100000);
        b.foodMake = opt("food_make", 10000); b.foodStore = opt("food_store", 100000); b.arrivePct = opt("arrive_pct", 1000); b.terraform = opt("terraform", 1000);
        b.sight = (s.second.count("sight_m") ? opt("sight_m", 500) : 50) * kMetre;
        b.garage = opt("garage", 1) != 0; b.lab = opt("lab", 1) != 0;
        b.dropOff = opt("drop_off", 1) != 0; b.onIce = opt("on_ice", 1) != 0;
        for (size_t r = 0; r < kResources; r++) {
            b.cost[r] = opt(std::string("cost_") + res[r], 100000);
            b.make[r] = opt(std::string(res[r]) + "_make", 10000);
            b.use[r] = opt(std::string(res[r]) + "_use", 10000);
        }
        for (const auto& kv : s.second) if (std::find(known.begin(), known.end(), kv.first) == known.end()) throw std::runtime_error(bf + " [" + s.first + "] unknown setting " + kv.first);
        d.buildings.push_back(b);
    }
    if (d.buildings.empty() || d.buildings[0].id != "lander" || d.buildings.size() > 255) throw std::runtime_error(bf + " must start with [lander]");
    ColonyParams& c = d.colony;
    int seen = 0;
    for (const auto& s : parseIni(colonyIni, cf)) {
        const auto get = [&](const char* k, i32 lo, i32 hi) { return getInt(cf, s, k, lo, hi); };
        if (s.first == "start") {
            seen |= 1;
            for (size_t r = 0; r < kResources; r++) c.start[r] = get(res[r], 0, 100000);
            c.startOxygen = get("oxygen", 0, 100000); c.startPeople = get("people", 0, 1000); c.startFood = get("food", 0, 100000);
        } else if (s.first == "gather") {
            seen |= 2;
            c.load = get("load", 1, 10000);
            c.loadTicks = get("load_s", 1, 600) * kTicksPerSecond; c.unloadTicks = get("unload_s", 0, 600) * kTicksPerSecond;
            c.nearAmount = get("near_amount", 1, 1000000); c.farAmount = get("far_amount", 1, 1000000); c.farDeposits = get("far_deposits", 0, 200);
        } else if (s.first == "build") {
            seen |= 4;
            c.pipeRange = get("pipe_range_m", 10, 500) * kMetre; c.flat = cm(get("flat_cm", 10, 2000));
        } else if (s.first == "rover") {
            seen |= 16;
            for (size_t r = 0; r < kResources; r++) c.roverCost[r] = get(res[r], 0, 100000);
            c.roverTicks = get("build_s", 1, 3600) * kTicksPerSecond; c.roverMost = get("most", 1, 1000);
        } else if (s.first == "sky") {
            seen |= 32;
            const auto sec = [&](const char* k) { return get(k, 0, 86400) * kTicksPerSecond; };
            const SkyParams m = d.sky;
            d.sky = {sec("day_s"), sec("sun_up_s"), sec("start_s"), sec("first_storm_s"), sec("storm_gap_min_s"), sec("storm_gap_max_s"), sec("storm_min_s"), sec("storm_max_s"), sec("storm_warning_s"), get("storm_solar_pct", 0, 100), get("storm_speed_pct", 10, 100),
                m.meteorFirst, m.meteorGapMin, m.meteorGapMax, m.meteorWarning, m.meteorRadius, m.meteorDamage};
            if (d.sky.dayTicks && (d.sky.sunTicks < 1 || d.sky.sunTicks > d.sky.dayTicks || d.sky.gapMin > d.sky.gapMax || d.sky.stormMin > d.sky.stormMax)) throw std::runtime_error(cf + " [sky] times do not fit together");
        } else if (s.first == "meteors") { // may be left out
            const auto sec = [&](const char* k, i32 lo) { return get(k, lo, 86400) * kTicksPerSecond; };
            d.sky.meteorFirst = sec("first_s", 1); d.sky.meteorGapMin = sec("gap_min_s", 1); d.sky.meteorGapMax = sec("gap_max_s", 1); d.sky.meteorWarning = sec("warning_s", 1);
            d.sky.meteorRadius = get("radius_m", 1, 100) * kMetre; d.sky.meteorDamage = get("damage_pct", 1, 100);
            if (d.sky.meteorGapMin > d.sky.meteorGapMax || d.sky.meteorWarning * 4 >= d.sky.meteorGapMin || d.sky.meteorWarning >= d.sky.meteorFirst) throw std::runtime_error(cf + " [meteors] times do not fit together");
        } else if (s.first == "people") {
            seen |= 8;
            c.oxygenUse = get("oxygen_use", 0, 1000);
            c.arriveTicks = get("arrive_s", 1, 3600) * kTicksPerSecond; c.waterUse = get("water_use", 0, 1000); c.saveIce = get("save_ice", 0, 100000); c.saveRegolith = get("save_regolith", 0, 100000); c.foodUse = get("food_use", 0, 1000);
            c.grace = {get("grace_s", 0, 3600) * kTicksPerSecond, get("water_grace_s", 0, 3600) * kTicksPerSecond, get("food_grace_s", 0, 3600) * kTicksPerSecond, get("cold_grace_s", 0, 3600) * kTicksPerSecond}; c.lossTicks = get("loss_s", 1, 3600) * kTicksPerSecond;
        }
    }
    if (seen != 63) throw std::runtime_error(cf + " needs [start], [gather], [build], [people], [rover] and [sky]");
}

static void parseProgress(GameData& d, const std::string& agesIni, const std::string& techIni) {
    static const char* const res[kResources] = {"ice", "regolith", "metals"};
    static const char* const perks[kPerks] = {"solar", "battery", "load", "speed", "food", "build", "oxygen", "mining", "storm", "seals"};
    const std::string af = "ages.ini", tf = "tech.ini";
    const auto text = [](const std::string& f, const auto& s, const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(f + " [" + s.first + "] " + k + " is missing"); return it->second; };
    const auto opt = [](const std::string& f, const auto& s, const std::string& k, i32 hi) { return s.second.count(k) ? getInt(f, s, k.c_str(), 0, hi) : 0; };
    for (const auto& s : parseIni(agesIni, af)) {
        AgeType a;
        a.id = s.first; a.name = text(af, s, "name");
        for (size_t r = 0; r < kResources; r++) a.cost[r] = opt(af, s, std::string("cost_") + res[r], 100000);
        a.ticks = opt(af, s, "time_s", 3600) * kTicksPerSecond;
        a.buildings = opt(af, s, "buildings", 1000); a.people = opt(af, s, "people", 1000); a.techs = opt(af, s, "techs", 32);
        d.ages.push_back(a);
    }
    if (d.ages.size() != 4) throw std::runtime_error(af + " needs four ages");
    for (const auto& s : parseIni(techIni, tf)) {
        TechType t;
        t.id = s.first; t.name = text(tf, s, "name"); t.about = text(tf, s, "about"); if (s.second.count("info")) t.info = text(tf, s, "info");
        t.age = getInt(tf, s, "age", 0, 3); t.ticks = getInt(tf, s, "time_s", 1, 3600) * kTicksPerSecond; t.percent = getInt(tf, s, "percent", 1, 100);
        for (size_t r = 0; r < kResources; r++) t.cost[r] = opt(tf, s, std::string("cost_") + res[r], 100000);
        const std::string e = text(tf, s, "effect");
        size_t k = 0;
        while (k < kPerks && e != perks[k]) k++;
        if (k == kPerks) throw std::runtime_error(tf + " [" + s.first + "] unknown effect " + e);
        t.effect = static_cast<Perk>(k);
        if (s.second.count("after")) {
            for (size_t i = 0; i < d.techs.size(); i++) if (d.techs[i].id == text(tf, s, "after")) t.after = static_cast<i32>(i);
            if (t.after < 0) throw std::runtime_error(tf + " [" + s.first + "] after must name an earlier entry");
        }
        d.techs.push_back(t);
    }
    if (d.techs.size() > 32) throw std::runtime_error(tf + " can hold 32 entries");
}

static void parseMatch(GameData& d, const std::string& ini) {
    const std::string mf = "match.ini";
    MatchParams& m = d.match;
    int seen = 0;
    for (const auto& s : parseIni(ini, mf)) {
        const auto get = [&](const char* k, i32 lo, i32 hi) { return getInt(mf, s, k, lo, hi); };
        const auto text = [&](const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(mf + " [" + s.first + "] " + k + " is missing"); return it->second; };
        if (s.first == "goals") { seen |= 1; m.people = get("people", 1, 100000); m.terraform = get("terraform", 1, 100000); m.relief = get("relief", 0, 100); }
        else if (s.first == "start") { seen |= 8; m.depositsPct = get("deposits_pct", 10, 10000); }
        else if (s.first == "sites") {
            seen |= 2;
            m.sites = get("count", 0, 8); m.siteAge = get("age", 0, 3); m.siteRadius = get("radius_m", 5, 60) * kMetre;
            m.claimTicks = get("claim_s", 1, 3600) * kTicksPerSecond; m.holdTicks = get("hold_s", 1, 36000) * kTicksPerSecond;
        } else if (s.first == "rivals") {
            seen |= 4;
            m.apart = get("apart_m", 100, 600) * kMetre;
            std::istringstream words(text("plan"));
            for (std::string w; words >> w;) {
                size_t k = 1;
                while (k < d.buildings.size() && d.buildings[k].id != w) k++;
                if (k >= d.buildings.size()) throw std::runtime_error(mf + " [rivals] plan: unknown building " + w);
                m.plan.push_back(static_cast<u8>(k));
            }
        } else m.levels.push_back({s.first, text("name"), text("about"), get("think_s", 1, 60) * kTicksPerSecond, get("gap_s", 0, 3600) * kTicksPerSecond, get("rovers", 1, 1000), get("plants", 0, 100), get("site_rovers", 0, 20)});
    }
    if (seen != 15 || m.levels.empty()) throw std::runtime_error(mf + " needs [goals], [start], [sites], [rivals] and at least one level");
}

GameData GameData::parse(const std::string& unitsIni, const std::string& worldIni, const std::string& buildingsIni, const std::string& colonyIni, const std::string& agesIni, const std::string& techIni, const std::string& matchIni) {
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
        u.sight = (s.second.count("sight_m") ? getInt("units.ini", s, "sight_m", 1, 500) : 60) * kMetre;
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
    if (!buildingsIni.empty() || !colonyIni.empty()) parseColony(d, buildingsIni, colonyIni);
    if (!agesIni.empty() || !techIni.empty()) parseProgress(d, agesIni, techIni);
    if (!matchIni.empty()) parseMatch(d, matchIni);
    return d;
}

static std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
GameData GameData::load(const std::string& dir) { return parse(slurp(dir + "/units.ini"), slurp(dir + "/world.ini"), slurp(dir + "/buildings.ini"), slurp(dir + "/colony.ini"), slurp(dir + "/ages.ini"), slurp(dir + "/tech.ini"), slurp(dir + "/match.ini")); }
} // namespace rf
