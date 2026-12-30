#include "sim/data.h"
#include "sim/terrain.h"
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
    std::vector<std::string> liked; // names of buildings that may come later in the file
    for (const auto& s : parseIni(buildingsIni, bf)) {
        std::vector<std::string> known{"name", "about", "info"};
        const auto text = [&](const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(bf + " [" + s.first + "] " + k + " is missing"); return it->second; };
        const auto opt = [&](const std::string& k, i32 hi) { known.push_back(k); return s.second.count(k) ? getInt(bf, s, k.c_str(), 0, hi) : 0; };
        BuildingType b;
        b.id = s.first; b.name = text("name"); b.about = text("about"); if (s.second.count("info")) b.info = text("info");
        known.push_back("size_m");
        const i32 m = getInt(bf, s, "size_m", 4, 40);
        if (m % 4) throw std::runtime_error(bf + " [" + s.first + "] size_m must be a multiple of 4");
        b.size = b.length = m / 2;
        if (const i32 l = opt("length_m", 120)) { if (l % 4 || l < m) throw std::runtime_error(bf + " [" + s.first + "] length_m must be a multiple of 4 and not less than size_m"); b.length = l / 2; }
        b.flat = cm(opt("flat_cm", 2000));
        b.buildTicks = opt("build_s", 3600) * kTicksPerSecond;
        b.powerMake = opt("power_make_kw", 100000); b.powerUse = opt("power_use_kw", 100000);
        b.crew = opt("crew", 100); b.housing = opt("housing", 1000);
        b.store = opt("store", 100000); b.oxygenStore = opt("oxygen_store", 100000); b.oxygenMake = opt("oxygen_make", 10000);
        b.age = opt("age", 5); b.solar = opt("solar_kw", 100000); b.heat = opt("heat_kw", 100000); b.battery = opt("battery_kw_min", 100000);
        b.foodMake = opt("food_make", 10000); b.foodStore = opt("food_store", 100000); b.arrivePct = opt("arrive_pct", 1000); b.terraform = opt("terraform", 1000);
        b.teach = opt("teach", 100000); b.care = opt("care", 100000);
        b.sight = (s.second.count("sight_m") ? opt("sight_m", 500) : 50) * kMetre;
        b.garage = opt("garage", 1) != 0; b.drones = opt("drones", 1) != 0; b.lab = opt("lab", 1) != 0;
        b.dropOff = opt("drop_off", 1) != 0; b.onIce = opt("on_ice", 1) != 0; b.atWater = opt("at_water", 1) != 0; b.harbour = opt("harbour", 1) != 0; b.airport = opt("airport", 1) != 0; b.launch = opt("launch", 1) != 0;
        for (size_t r = 0; r < kResources; r++) {
            b.cost[r] = opt(std::string("cost_") + res[r], 100000);
            b.make[r] = opt(std::string(res[r]) + "_make", 10000);
            b.use[r] = opt(std::string(res[r]) + "_use", 10000);
        }
        known.push_back("likes"); liked.push_back(s.second.count("likes") ? text("likes") : "");
        b.likesPct = opt("likes_pct", 100); b.loud = opt("loud", 1) != 0; b.quiet = opt("quiet", 1) != 0;
        for (const auto& kv : s.second) if (std::find(known.begin(), known.end(), kv.first) == known.end()) throw std::runtime_error(bf + " [" + s.first + "] unknown setting " + kv.first);
        d.buildings.push_back(b);
    }
    if (d.buildings.empty() || d.buildings[0].id != "lander" || d.buildings.size() > 255) throw std::runtime_error(bf + " must start with [lander]");
    for (size_t i = 0; i < liked.size(); i++) {
        BuildingType& b = d.buildings[i];
        std::istringstream words(liked[i]);
        for (std::string w; words >> w;) {
            size_t k = 0;
            while (k < d.buildings.size() && d.buildings[k].id != w) k++;
            if (k == d.buildings.size()) throw std::runtime_error(bf + " [" + b.id + "] likes: unknown building " + w);
            b.likes.push_back(static_cast<u8>(k));
        }
        if (b.likes.empty() != !b.likesPct) throw std::runtime_error(bf + " [" + b.id + "] likes and likes_pct belong together");
    }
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
            c.homeAmount = get("home_amount", 0, 1000000); c.fieldDeposits = get("field_deposits", 1, 9);
            c.fieldNear = get("field_near_m", 0, 2000) * kMetre; c.fieldFar = get("field_far_m", 1, 2000) * kMetre; c.fieldFarPct = get("field_far_pct", 1, 1000);
            if (c.fieldFar <= c.fieldNear) throw std::runtime_error(cf + " [gather] field_far_m must be more than field_near_m");
        } else if (s.first == "build") {
            seen |= 4;
            c.pipeRange = get("pipe_range_m", 10, 500) * kMetre; c.flat = cm(get("flat_cm", 10, 2000)); c.beside = get("beside_m", 0, 100) * kMetre;
        } else if (s.first == "rover") {
            seen |= 16;
            for (size_t r = 0; r < kResources; r++) c.roverCost[r] = get(res[r], 0, 100000);
            c.roverTicks = get("build_s", 1, 3600) * kTicksPerSecond; c.roverMost = get("most", 1, 1000);
        } else if (s.first == "drone") { // may be left out
            for (size_t r = 0; r < kResources; r++) c.droneCost[r] = get(res[r], 0, 100000);
            c.droneTicks = get("build_s", 1, 3600) * kTicksPerSecond; c.droneMost = get("most", 1, 1000);
            c.droneLoad = get("load", 1, 10000); c.droneLoadTicks = get("load_s", 1, 600) * kTicksPerSecond; c.dronePower = get("power_use_kw", 0, 1000);
        } else if (s.first == "airport") { // may be left out
            c.flightTicks = get("flight_s", 60, 600) * kTicksPerSecond; c.flightSeats = get("seats", 1, 100); c.flightCargo = get("cargo", 0, 10000);
            if (c.flightTicks % 2) c.flightTicks++;
        } else if (s.first == "ship") { // may be left out
            static const char* const parts[kShipParts] = {"metals", "regolith", "ice", "food"};
            for (size_t i = 0; i < kShipParts; i++) { c.ship.need[i] = get(parts[i], 0, 1000000); c.ship.rate[i] = get((std::string(parts[i]) + "_min").c_str(), 1, 100000); }
            c.ship.crew = get("crew", 1, 100); c.ship.boardTicks = get("board_s", 1, 600) * kTicksPerSecond; c.ship.keep = get("keep", 0, 100000);
        } else if (s.first == "city") { // may be left out
            c.cityAge = get("from_age", 0, 255); c.schoolFrom = get("school_people", 0, 100000); c.clinicFrom = get("clinic_people", 0, 100000); c.foodFrom = get("food_people", 0, 100000); c.foodShare = get("food_share_pct", 1, 50);
        } else if (s.first == "road") { // may be left out
            for (size_t r = 0; r < kResources; r++) c.roadCost[r] = get(res[r], 0, 100000);
        } else if (s.first == "boat") { // may be left out
            for (size_t r = 0; r < kResources; r++) c.boatCost[r] = get(res[r], 0, 100000);
            c.boatTicks = get("build_s", 1, 3600) * kTicksPerSecond; c.boatMost = get("most", 1, 5); c.boatFood = get("food", 1, 1000); c.boatShore = get("shore_m", 2, 40) * kMetre;
            c.boatWater = get("water_m2", 100, 100000) * (kMetre / 10) / (kCellSize / 10) * (kMetre / 10) / (kCellSize / 10);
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
            c.arriveTicks = get("arrive_s", 1, 3600) * kTicksPerSecond; c.waterUse = get("water_use", 0, 1000); c.saveIce = get("save_ice", 0, 100000); c.saveRegolith = get("save_regolith", 0, 100000); c.saveSoilPct = get("save_regolith_pct", 0, 1000); c.foodUse = get("food_use", 0, 1000);
            c.grace = {get("grace_s", 0, 3600) * kTicksPerSecond, get("water_grace_s", 0, 3600) * kTicksPerSecond, get("food_grace_s", 0, 3600) * kTicksPerSecond, get("cold_grace_s", 0, 3600) * kTicksPerSecond}; c.lossTicks = get("loss_s", 1, 3600) * kTicksPerSecond;
        }
    }
    if (seen != 63) throw std::runtime_error(cf + " needs [start], [gather], [build], [people], [rover] and [sky]");
}

static void parseProgress(GameData& d, const std::string& agesIni, const std::string& techIni) {
    static const char* const res[kResources] = {"ice", "regolith", "metals"};
    static const char* const perks[kPerks] = {"solar", "battery", "load", "speed", "food", "build", "oxygen", "mining", "storm", "seals", "housing", "arrivals", "camps", "flyers", "pits", "charter", "wild", "overdrive", "garden"};
    const std::string af = "ages.ini", tf = "tech.ini";
    const auto text = [](const std::string& f, const auto& s, const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(f + " [" + s.first + "] " + k + " is missing"); return it->second; };
    const auto opt = [](const std::string& f, const auto& s, const std::string& k, i32 hi) { return s.second.count(k) ? getInt(f, s, k.c_str(), 0, hi) : 0; };
    for (const auto& s : parseIni(agesIni, af)) {
        AgeType a;
        a.id = s.first; a.name = text(af, s, "name");
        for (size_t r = 0; r < kResources; r++) a.cost[r] = opt(af, s, std::string("cost_") + res[r], 100000);
        a.ticks = opt(af, s, "time_s", 3600) * kTicksPerSecond;
        a.buildings = opt(af, s, "buildings", 1000); a.people = opt(af, s, "people", 1000); a.techs = opt(af, s, "techs", 32); a.air = opt(af, s, "air_pct", 100) * 10; a.team = opt(af, s, "people_team", 1000);
        d.ages.push_back(a);
    }
    if (d.ages.size() != 6) throw std::runtime_error(af + " needs six ages");
    for (const auto& s : parseIni(techIni, tf)) {
        TechType t;
        t.id = s.first; t.name = text(tf, s, "name"); t.about = text(tf, s, "about"); if (s.second.count("info")) t.info = text(tf, s, "info");
        t.age = getInt(tf, s, "age", 0, 5); t.ticks = getInt(tf, s, "time_s", 1, 3600) * kTicksPerSecond; t.percent = getInt(tf, s, "percent", 1, 100);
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
        t.withdrawn = opt(tf, s, "withdrawn", 1);
        if (s.second.count("closes")) { // the second side of a fork names the first
            for (size_t i = 0; i < d.techs.size(); i++) if (d.techs[i].id == text(tf, s, "closes") && d.techs[i].closes < 0) t.closes = static_cast<i32>(i);
            if (t.closes < 0) throw std::runtime_error(tf + " [" + s.first + "] closes must name an earlier entry that closes no other");
            d.techs[static_cast<size_t>(t.closes)].closes = static_cast<i32>(d.techs.size());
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
        } else m.levels.push_back({s.first, text("name"), text("about"), get("think_s", 1, 60) * kTicksPerSecond, get("gap_s", 0, 3600) * kTicksPerSecond, get("rovers", 1, 1000), get("plants", 0, 100), get("site_rovers", 0, 20), s.second.count("drones") ? get("drones", 0, 1000) : 0});
    }
    if (seen != 15 || m.levels.empty()) throw std::runtime_error(mf + " needs [goals], [start], [sites], [rivals] and at least one level");
}

static void parseWindows(GameData& d, const std::string& ini) {
    const std::string wf = "windows.ini";
    static const char* const forecasts[kForecasts] = {"forecast.quiet", "forecast.dust", "forecast.meteors", "forecast.cold", "forecast.harvest"};
    static const char* const offers[kOffers] = {"offer.settlers", "offer.reactor", "offer.survey", "offer.crews", "offer.seedlings", "offer.scientists", "offer.metals"};
    static const char* const pays[kPayFood + 1] = {"ice", "regolith", "metals", "food"};
    WindowParams& w = d.window;
    u32 seen = 0;
    const auto all = parseIni(ini, wf);
    if (all.empty()) return;
    for (const auto& s : all) {
        const auto get = [&](const char* k, i32 lo, i32 hi) { return getInt(wf, s, k, lo, hi); };
        const auto text = [&](const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw std::runtime_error(wf + " [" + s.first + "] " + k + " is missing"); return it->second; };
        const auto which = [&](const char* const* names, size_t n) { size_t i = 0; while (i < n && s.first != names[i]) i++; return i; };
        if (s.first == "window") {
            seen |= 1;
            w.days = get("days", 1, 20); w.fromAge = get("from_age", 0, 99); w.each = get("offers", 1, 6); w.twoAge = get("two_from_age", 0, 99); w.twoPct = get("two_pct", 0, 100); w.roomAge = get("two_orders_from_age", 0, 99);
            std::istringstream n(text("price_pct"));
            for (i32& p : w.pricePct) if (!(n >> p) || p < 1 || p > 10000) throw std::runtime_error(wf + " [window] price_pct needs five numbers, 1..10000");
        } else if (s.first == "settler_ship") {
            seen |= 2u << (size_t(kForecasts) + kOffers);
            w.crowd = {text("name"), text("about"), text("advice"), get("age", 0, 99), get("people", 1, 1000), get("every", 1, 20), get("notice_s", 0, 3600) * kTicksPerSecond};
        } else if (const size_t f = which(forecasts, kForecasts); f < kForecasts) {
            seen |= 2u << f;
            w.forecasts[f] = {text("name"), text("about"), text("advice"), get("age", 0, 99), f == FQuiet ? 0 : get("amount", 0, 3600)};
        } else if (const size_t o = which(offers, kOffers); o < kOffers) {
            seen |= 2u << (size_t(kForecasts) + o);
            OfferType& t = w.offers[o];
            t.name = text("name"); t.about = text("about"); t.age = get("age", 0, 99); t.amount = get("amount", 1, 1000); t.more = s.second.count("more") ? get("more", 0, 1000) : 0; t.price = get("price", 0, 100000);
            const std::string pay = text("pay");
            u8 p = 0;
            while (p <= kPayFood && pay != pays[p]) p++;
            if (p > kPayFood) throw std::runtime_error(wf + " [" + s.first + "] pay: ice, regolith, metals or food");
            t.pay = p;
            if (o == OReactor) {
                size_t k = 1;
                while (k < d.buildings.size() && d.buildings[k].id != text("building")) k++;
                if (k >= d.buildings.size()) throw std::runtime_error(wf + " [" + s.first + "] building: unknown building " + text("building"));
                t.building = static_cast<u8>(k);
            }
        } else throw std::runtime_error(wf + " has an unknown part [" + s.first + "]");
    }
    if (seen != (4u << (size_t(kForecasts) + kOffers)) - 1) throw std::runtime_error(wf + " needs [window], [settler_ship], every forecast and every offer");
}

static void parseRegions(GameData& d, const std::string& ini) {
    const std::string rf = "regions.ini";
    for (const auto& s : parseIni(ini, rf)) {
        const auto wrong = [&](const std::string& m) { return std::runtime_error(rf + " [" + s.first + "] " + m); };
        std::vector<std::string> known{"name", "about", "opening"};
        const auto text = [&](const char* k) { const auto it = s.second.find(k); if (it == s.second.end()) throw wrong(std::string(k) + " is missing"); return it->second; };
        const auto opt = [&](const char* k, i32 usual, i32 lo, i32 hi) { known.push_back(k); return s.second.count(k) ? getInt(rf, s, k, lo, hi) : usual; };
        const auto building = [&](const std::string& id) { for (size_t i = 1; i < d.buildings.size(); i++) if (d.buildings[i].id == id) return static_cast<u8>(i); throw wrong("unknown building " + id); };
        const auto colour = [&](const char* k) {
            std::array<i32, 3> c{100, 100, 100};
            known.push_back(k);
            if (const auto it = s.second.find(k); it != s.second.end()) { std::istringstream n(it->second); for (i32& v : c) if (!(n >> v) || v < 10 || v > 500) throw wrong(std::string(k) + " needs three numbers, 10..500"); }
            return c;
        };
        RegionType r;
        r.id = s.first; r.name = text("name"); r.about = text("about"); r.opening = text("opening");
        r.stormGap = opt("storm_gap_pct", 100, 10, 1000); r.stormLength = opt("storm_length_pct", 100, 10, 1000); r.stormSolar = opt("storm_solar_pct", 100, 0, 200);
        r.sun = opt("sun_pct", 100, 20, 130); r.meteorGap = opt("meteor_gap_pct", 100, 20, 1000); r.meteorMetals = opt("meteor_metals", 0, 0, 10000);
        r.riches = {opt("ice_pct", 100, 10, 1000), opt("regolith_pct", 100, 10, 1000), opt("metals_pct", 100, 10, 1000)};
        r.loads = {opt("ice_load_pct", 100, 10, 500), opt("regolith_load_pct", 100, 10, 500), opt("metals_load_pct", 100, 10, 500)};
        r.pileLoad = opt("pile_load_pct", 100, 10, 500); r.orders = opt("two_orders_from_age", -1, 0, 99); r.earlyCost = opt("early_cost_pct", 100, 10, 100);
        r.earlyAge = opt("early_age", 0, 0, 5); r.earthFrom = opt("earth_from_age", -1, 0, 99); r.icePrice = opt("ice_price_pct", 0, 1, 1000); r.metalsFrom = opt("metals_from_age", -1, 0, 99);
        known.insert(known.end(), {"early", "plan"});
        if (s.second.count("early")) r.early = building(text("early"));
        if (s.second.count("plan")) { std::istringstream n(text("plan")); for (std::string b; n >> b;) r.plan.push_back(building(b)); }
        r.ground = colour("ground"); r.sky = colour("sky");
        for (const auto& kv : s.second) if (std::find(known.begin(), known.end(), kv.first) == known.end()) throw wrong("unknown key " + kv.first);
        d.regions.push_back(std::move(r));
        if (d.regions.size() > 32) throw wrong("too many regions");
    }
}
// Always worked out from the usual numbers, so that going from one region to another adds nothing up
GameData GameData::in(u8 where) const {
    if (where == region) return *this;
    if (where && where >= regions.size()) throw std::runtime_error("There is no such region");
    const std::shared_ptr<const GameData> plain = usual ? usual : std::make_shared<const GameData>(*this);
    GameData d = *plain;
    if (!where) return d;
    d.usual = plain; d.region = where;
    const RegionType& r = d.regions[where];
    const auto pct = [](i32& v, i32 p) { v = static_cast<i32>(i64(v) * p / 100); };
    for (i32* v : {&d.sky.firstStorm, &d.sky.gapMin, &d.sky.gapMax}) pct(*v, r.stormGap);
    for (i32* v : {&d.sky.stormMin, &d.sky.stormMax}) pct(*v, r.stormLength);
    pct(d.sky.solarPct, r.stormSolar); pct(d.sky.sunTicks, r.sun);
    for (i32* v : {&d.sky.meteorFirst, &d.sky.meteorGapMin, &d.sky.meteorGapMax}) pct(*v, r.meteorGap);
    d.colony.riches = r.riches; d.colony.loads = r.loads; d.colony.pileLoad = r.pileLoad; d.colony.meteorMetals = r.meteorMetals;
    if (r.early >= 0) { BuildingType& b = d.buildings[static_cast<size_t>(r.early)]; b.age = std::min(b.age, r.earlyAge); for (i32& v : b.cost) pct(v, r.earlyCost); }
    if (!r.plan.empty()) d.match.plan = r.plan;
    if (WindowParams& w = d.window; w.on()) {
        if (r.earthFrom >= 0) { for (OfferType& o : w.offers) if (o.age == w.fromAge) o.age = r.earthFrom; w.fromAge = r.earthFrom; w.near = true; }
        if (r.orders >= 0) w.roomAge = r.orders;
        if (r.metalsFrom >= 0) w.offers[OMetals].age = r.metalsFrom;
        if (r.icePrice) for (OfferType& o : w.offers) if (o.pay == kPayFood) { o.pay = Ice; pct(o.price, r.icePrice); }
    }
    return d;
}

static void parseClimate(GameData& d, const std::string& ini) {
    const std::string cf = "climate.ini";
    static const char* const names[kPlantKinds] = {"", "moss", "bushes", "trees"};
    ClimateParams& c = d.climate;
    int seen = 0;
    for (const auto& s : parseIni(ini, cf)) {
        const auto get = [&](const char* k, i32 lo, i32 hi) { return getInt(cf, s, k, lo, hi); };
        const auto sec = [&](const char* k) { return get(k, 1, 86400) * kTicksPerSecond; };
        if (s.first == "air") { seen |= 1; c.greenhouse = get("greenhouse", 0, 100000); c.airMost = get("plants_most", 0, 1000000); c.oxygenMost = get("oxygen_most", 0, 10000); }
        else if (s.first == "planting") {
            seen |= 2;
            c.reach = get("reach_m", 1, 1000) * kMetre; c.nightPct = get("night_pct", 0, 100); c.rainPct = get("rain_pct", 100, 1000); c.stormHarm = get("storm_harm", 0, 10000);
        } else if (s.first == "weather") {
            seen |= 4;
            c.at[SClouds] = get("clouds_air", 1, 1000); c.at[SRain] = get("rain_air", 1, 1000); c.at[SThunder] = get("thunder_air", 1, 1000);
            c.gapMin = sec("gap_min_s"); c.gapMax = sec("gap_max_s"); c.rainMin = sec("rain_min_s"); c.rainMax = sec("rain_max_s"); c.warning = sec("warning_s");
            c.thunderPct = get("thunder_pct", 0, 100); c.rainSolar = get("rain_solar_pct", 0, 100); c.thunderSolar = get("thunder_solar_pct", 0, 100); c.thunderWork = get("thunder_work_pct", 10, 100);
            c.water = get("water_mm", 0, 1000); c.calmPct = get("dust_gap_pct", 0, 1000); c.weakPct = get("dust_weaker_pct", 0, 100);
            if (c.gapMin > c.gapMax || c.rainMin > c.rainMax || c.at[SClouds] > c.at[SRain] || c.at[SRain] > c.at[SThunder]) throw std::runtime_error(cf + " [weather] numbers do not fit together");
        } else if (s.first == "water") {
            seen |= 128;
            WaterParams& w = d.water;
            constexpr i32 cell = kCellSize / kMetre * (kCellSize / kMetre); // m2
            w.full = get("full_mm", 1, 100000);
            w.lakes = get("lakes", 0, kMostLakes); w.steps = get("steps", 1, kLakeSteps);
            w.lakeMin = get("lake_min_m2", 40, 1000000) / cell; w.lakeMax = get("lake_max_m2", 40, 1000000) / cell;
            w.minDepth = cm(get("lake_depth_cm", 10, 2000)); w.apart = get("lakes_apart_m", 0, 1000) * kMetre;
            w.landPct = get("land_pct", 0, 60); w.cutOffPct = get("cut_off_pct", 0, 20);
            w.rivers = get("rivers", 0, kMostRivers); w.riverMin = get("river_min_m", 10, 1000) * kMetre;
            w.widthMin = cm(get("river_width_min_cm", 100, 3000)); w.widthMax = cm(get("river_width_max_cm", 100, 3000)); w.maxCut = cm(get("river_cut_cm", 50, 1000));
            w.fordPct = get("ford_speed_pct", 10, 100); w.pumpReach = get("pump_reach_m", 2, 100) * kMetre;
            w.landerDry = get("lander_dry_m", 0, 200) * kMetre; w.depositDry = get("deposit_dry_m", 0, 200) * kMetre; w.siteDry = get("site_dry_m", 0, 200) * kMetre;
            if (w.lakeMin > w.lakeMax || w.widthMin > w.widthMax) throw std::runtime_error(cf + " [water] numbers do not fit together");
        } else if (s.first == "grass") {
            seen |= 256;
            c.grass = {get("air", 1, 1000), get("full_air", 1, 1000), get("share_pct", 0, 100)};
            if (c.grass.from >= c.grass.full) throw std::runtime_error(cf + " [grass] numbers do not fit together");
        } else if (s.first == "rivals") { seen |= 8; c.rivalGap = sec("gap_s"); c.rivalMost = get("most", 0, 16384); }
        else for (u8 k = Moss; k < kPlantKinds; k++) if (s.first == names[k]) {
            seen |= 8 << k;
            PlantType& t = c.plants[k];
            c.at[SMoss + k - Moss] = get("air", 1, 1000);
            t.cost = {get("cost_ice", 0, 100000), get("cost_regolith", 0, 100000), 0};
            t.growTicks = sec("grow_s"); t.spreadTicks = sec("spread_s"); t.share = get("share_pct", 0, 100);
            t.air = get("air_make", 0, 100000); t.oxygen = get("oxygen_make", 0, 10000);
        }
    }
    if (seen != 511) throw std::runtime_error(cf + " needs [air], [moss], [bushes], [trees], [grass], [planting], [weather], [water] and [rivals]");
    if (d.colony.pipeRange == 0 || d.match.levels.empty()) throw std::runtime_error(cf + " needs colony.ini and match.ini");
    if (c.at[SMoss] > c.at[SBushes] || c.at[SBushes] > c.at[STrees]) throw std::runtime_error(cf + " must need more air for bushes than for moss, and most for trees");
}

GameData GameData::parse(const std::string& unitsIni, const std::string& worldIni, const std::string& buildingsIni, const std::string& colonyIni, const std::string& agesIni, const std::string& techIni, const std::string& matchIni, const std::string& climateIni, const std::string& windowsIni, const std::string& regionsIni) {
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
        u.flies = s.second.count("flies") && getInt("units.ini", s, "flies", 0, 1);
        const i64 deg = getInt("units.ini", s, "turn_deg_s", 10, 600);
        const i64 t = deg * 285960 / (1000 * kTicksPerSecond); // 285.96 = 16384 * pi / 180
        u.turnSin = static_cast<i32>(t - ((t * t >> 14) * t >> 14) / 6);
        const i64 t2 = t * t >> 14;
        u.turnCos = static_cast<i32>(kDirOne - t2 / 2 + (t2 * t2 >> 14) / 24);
        d.units.push_back(u);
    }
    if (d.units.empty()) throw std::runtime_error("units.ini has no units");
    if (d.units[0].flies || d.units.size() > 255) throw std::runtime_error("units.ini must start with the rover");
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
    for (const BuildingType& b : d.buildings) if (b.harbour && (!d.colony.boatMost || !b.atWater || b.garage || b.drones || b.lab)) throw std::runtime_error("buildings.ini [" + b.id + "] harbour needs at_water and [boat] in colony.ini, and builds nothing else");
    for (const BuildingType& b : d.buildings) if (b.airport && (!d.colony.flightTicks || !b.arrivePct || b.harbour || b.garage || b.drones || b.lab)) throw std::runtime_error("buildings.ini [" + b.id + "] airport needs arrive_pct and [airport] in colony.ini, and builds nothing");
    for (const BuildingType& b : d.buildings) if (b.launch && !d.colony.ship.crew) throw std::runtime_error("buildings.ini [" + b.id + "] launch needs [ship] in colony.ini");
    for (const BuildingType& b : d.buildings) if (b.drones && (!d.drone() || !d.colony.droneMost || b.garage)) throw std::runtime_error("buildings.ini [" + b.id + "] drones needs a unit that flies, [drone] in colony.ini, and no garage");
    if (!agesIni.empty() || !techIni.empty()) parseProgress(d, agesIni, techIni);
    if (!matchIni.empty()) parseMatch(d, matchIni);
    if (!climateIni.empty()) parseClimate(d, climateIni);
    if (!windowsIni.empty()) parseWindows(d, windowsIni);
    if (!regionsIni.empty()) parseRegions(d, regionsIni);
    return d;
}

static std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
GameData GameData::load(const std::string& dir) { return parse(slurp(dir + "/units.ini"), slurp(dir + "/world.ini"), slurp(dir + "/buildings.ini"), slurp(dir + "/colony.ini"), slurp(dir + "/ages.ini"), slurp(dir + "/tech.ini"), slurp(dir + "/match.ini"), slurp(dir + "/climate.ini"), slurp(dir + "/windows.ini"), slurp(dir + "/regions.ini")); }
} // namespace rf
