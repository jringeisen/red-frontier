// Information cards: what a thing is, what it does and how to use it. Opened with the small "i".
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kEdge = rgba(0xe08a50, 0.55f), kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0);
static const char* const kLower[kResources] = {"ice", "regolith", "metals"};
enum Icon { IIce = 7, IPower = 10, IOxygen = 11, IPeople = 12, IRover = 13, IFood = 19, ISun = 20, IResearch = 24, IFlag = 27 };
static std::string num(i64 v) { return std::to_string(v); }

void Game::disc(UiCanvas& ui, glm::vec2 c, float radius, uint32_t color) const {
    const uint32_t clear = color & 0xffffff;
    constexpr int n = 24;
    const float edge = std::max(1.f, 0.75f * density_);
    const size_t from = ui.verts.size();
    ui.rect(0, 0, 1, 1, color); // for the corner of the texture that is plain white
    const glm::vec2 uv = ui.verts[from].uv;
    ui.verts.resize(from);
    for (int i = 0; i < n; i++) {
        const float a = float(i) * glm::two_pi<float>() / n, b = float(i + 1) * glm::two_pi<float>() / n;
        const glm::vec2 p(std::cos(a), std::sin(a)), q(std::cos(b), std::sin(b));
        const UiVertex o{c, uv, color}, p0{c + p * (radius - edge), uv, color}, q0{c + q * (radius - edge), uv, color}, p1{c + p * radius, uv, clear}, q1{c + q * radius, uv, clear};
        for (const UiVertex& v : {o, p0, q0, p0, p1, q0, q0, p1, q1}) ui.verts.push_back(v);
    }
}
// The small round button. (x, y) is its middle; it answers to clicks a little outside it too.
void Game::infoDot(UiCanvas& ui, float x, float y, int topic, float z) {
    const float s = uiScale() * z, r = 8.5f * s, reach = 11 * s;
    const bool over = std::abs(mouse_.x - x) < reach && std::abs(mouse_.y - y) < reach, open = info_ == topic;
    disc(ui, {x, y}, r + 1.2f * s, over || open ? kAccent : rgba(0x7dffd0, 0.65f));
    disc(ui, {x, y}, r, open || over ? rgba(0x1f7a62) : rgba(0x14332b));
    ui.rect(x - 1.1f * s, y - 1.6f * s, 2.2f * s, 6.2f * s, kText);
    disc(ui, {x, y - 4.2f * s}, 1.7f * s, kText);
    buttons_.push_back({{x - reach, y - reach, 2 * reach, 2 * reach}, topic});
}
std::vector<std::string> Game::factsOf(const BuildingType& t, i32 fit, const Building* b) const {
    std::vector<std::string> f;
    if (done(t)) return {"its " + num(t.crew) + " crew are free", "uses nothing any more"};
    const i32 drive = b && t.terraform ? sim_.drive(*b) : 100;
    const Amounts make = b ? sim_.makes(*b) : t.make;
    for (size_t r = 0; r < kResources; r++) if (t.use[r]) f.push_back("uses " + num(t.use[r] * drive / 100) + " " + kLower[r] + "/min");
    for (size_t r = 0; r < kResources; r++) if (make[r]) f.push_back("makes " + num(make[r] * (100 + fit) / 100) + " " + kLower[r] + "/min");
    if (t.oxygenMake) f.push_back("makes " + num(t.oxygenMake * (100 + fit) / 100) + " oxygen/min");
    if (t.foodMake) f.push_back("makes " + num(t.foodMake * (100 + fit) / 100) + " food/min");
    if (t.solar) f.push_back(num(t.solar) + " kW in sunlight");
    if (t.battery) f.push_back("holds " + num(t.battery) + " kW for a minute");
    if (t.arrivePct) f.push_back(t.airport ? "brings people twice as fast as a landing pad" : "arrivals " + num(t.arrivePct) + "% faster");
    if (t.heat) f.push_back("+" + num(t.heat) + " kW at night");
    if (t.powerMake) f.push_back("makes " + num(t.powerMake) + " kW");
    if (t.powerUse) f.push_back("uses " + num(t.powerUse * drive / 100) + " kW");
    if (t.housing) f.push_back("homes for " + num(sim_.beds(me_, t) * (100 + fit) / 100));
    if (t.store) f.push_back("stores " + num(t.store));
    if (t.teach || t.care) f.push_back("enough for " + num(t.teach + t.care) + " people");
    return f;
}

std::vector<std::string> Game::boatFacts(const Building& b) const { // for the card of a marina
    const ColonyParams& c = sim_.data().colony;
    const Harbour* h = sim_.harbour(b.id);
    if (!h) return {};
    const i32 feeds = sim_.lakeFeeds(h->lake), there = sim_.lakeBoats(h->lake);
    return {num(h->boats) + " of " + num(c.boatMost) + " boats", num(c.boatFood) + " food/min each", "uses " + num(sim_.typeOf(b).powerUse) + " kW",
        "lake feeds " + num(feeds) + (feeds == 1 ? " boat, " : " boats, ") + num(there) + " there"};
}

std::vector<std::string> Game::flightFacts(const Building& b) const { // for the card of an airport
    const ColonyParams& c = sim_.data().colony;
    const Colony& own = sim_.colony(b.owner);
    const i32 n = sim_.waiting(b.owner), homes = std::max(0, own.housing - own.people);
    std::string who = n ? num(n) + (n == 1 ? " person waits for the plane" : " people wait for the plane") : homes ? "nobody waits for the plane yet" : "no free homes: nobody can come";
    if (!n && own.waits) who = std::string("nobody comes: the city needs ") + (own.waits == CSchool ? "a school" : own.waits == CClinic ? "a clinic" : "other food");
    return {who, "uses " + num(sim_.typeOf(b).powerUse) + " kW", "cargo planes bring " + num(c.flightCargo) + " every " + num(c.flightTicks * 2 / kTicksPerSecond / 60) + " min of:"};
}

Game::Card Game::cardFor(int topic) const {
    Card k = cardOf(topic);
    k.title = word(k.title); k.kind = word(k.kind); k.text = word(k.text);
    for (std::string& f : k.facts) f = word(f);
    return k;
}
Game::Card Game::cardOf(int topic) const {
    const GameData& d = sim_.data();
    const ColonyParams& c = d.colony;
    if (topic >= InfoAir && topic <= InfoTrees) return climateCard(topic);
    Card k;
    const auto per = [](i32 ticks) { return num(ticks / kTicksPerSecond) + " s"; };
    if (topic >= InfoBuilding && topic < InfoBuilding + int(d.buildings.size())) {
        const BuildingType& t = d.buildings[size_t(topic - InfoBuilding)];
        k = {nameOf(t), "Building, " + d.ages[size_t(t.age)].name + " age", storyOf(t), iconOf(t), {}, t.cost};
        for (std::string f : factsOf(t)) { f[0] = char(std::toupper(static_cast<unsigned char>(f[0]))); k.facts.push_back(f); }
        if (const std::string to = likesOf(t); !to.empty()) k.facts.push_back(gainOf(t, t.likesPct) + " beside " + to + (t.quiet ? ", if nothing loud is near" : ""));
        if (t.loud) k.facts.push_back("Loud: homes beside it have no extra room");
        if (t.oxygenStore) k.facts.push_back("Stores " + num(t.oxygenStore) + " oxygen");
        if (t.foodStore) k.facts.push_back("Stores " + num(t.foodStore) + " food");
        if (t.crew && !done(t)) k.facts.push_back("Needs " + num(t.crew) + " people to work");
        if (t.dropOff) k.facts.push_back("Rovers can unload here");
        if (t.buildTicks && topic > InfoBuilding) k.facts.push_back("One rover builds it in " + per(t.buildTicks));
        if (t.drones) for (size_t r = 0; r < kResources; r++) if (c.droneCost[r]) k.facts.push_back("A drone costs " + num(c.droneCost[r]) + " " + kLower[r]);
        if (t.harbour) {
            k.facts.push_back("Each boat brings " + num(c.boatFood) + " food a minute and needs one more person");
            std::string price;
            for (size_t r = 0; r < kResources; r++) if (c.boatCost[r]) price += (price.empty() ? "" : " and ") + num(c.boatCost[r]) + " " + kLower[r];
            k.facts.push_back("A boat costs " + price);
            k.facts.push_back("A lake feeds one boat for every " + num(i64(c.boatWater) * (kCellSize / kMetre) * (kCellSize / kMetre)) + " square metres of water");
        }
        if (t.airport) {
            k.facts.push_back("A plane brings up to " + num(c.flightSeats) + " people, once a minute, as long as there are free homes");
            k.facts.push_back("Every " + num(c.flightTicks * 2 / kTicksPerSecond / 60) + " minutes a cargo plane brings " + num(c.flightCargo) + " ice, regolith or metals, free of charge");
            k.facts.push_back("Planes wait while a dust storm or a thunderstorm blows");
        }
        if (t.garage) for (size_t r = 0; r < kResources; r++) if (c.roverCost[r]) k.facts.push_back("A rover costs " + num(c.roverCost[r]) + " " + kLower[r]);
        return k;
    }
    if (topic >= InfoTech && topic < InfoTech + int(d.techs.size())) {
        const TechType& t = d.techs[size_t(topic - InfoTech)];
        k = {t.name, "Research, " + d.ages[size_t(t.age)].name + " age", t.info.empty() ? t.about + "." : t.info, IResearch, {t.about}, t.cost};
        k.facts.push_back("Takes " + per(t.ticks) + " in a lab at full power");
        if (d.ages[size_t(t.age)].air) k.facts.push_back("That age opens once the air can be breathed");
        if (t.closes >= 0) k.facts.push_back("One of two ways: it closes " + d.techs[size_t(t.closes)].name + " for the rest of the game");
        if (t.after >= 0) k.facts.push_back("Study " + d.techs[size_t(t.after)].name + " first");
        k.facts.push_back("Works for the whole colony, for good");
        return k;
    }
    switch (topic) {
    case InfoIce: return {"Ice", "Supply", "Frozen water from under the dust. People drink it once it is melted, and greenhouses split it into oxygen. It is the supply a colony dies without.", IIce,
        {"Gather it with rovers, or build an ice extractor on a deposit", "Once it has rained, water pumps beside lakes and rivers fill the same tanks", "Used by people, greenhouses and atmosphere plants, and to build domes and labs"}, {}};
    case InfoRegolith: return {"Regolith", "Supply", "The loose soil of Mars. Pressed and baked it makes walls and foundations, so nearly every building needs some.", IIce + 1,
        {"Gather it from the brown heaps", "A refinery turns it into metals"}, {}};
    case InfoMetals: return {"Metals", "Supply", "Iron and nickel, partly from old meteorites. Needed for machines, solar fields and rovers. Deposits run out, so plan a refinery in time.", IIce + 2,
        {"Gather them from the dark rocks", "Or make them from regolith in a refinery"}, {}};
    case InfoPower: return {"Power", "Colony need", "The first number is what your buildings use, the second what you make. With too little, everything that needs power slows down by the same share.", IPower,
        {"Solar fields work by day only", "Batteries carry you through nights and storms", "Homes need extra heat at night"}, {}};
    case InfoOxygen: if (sim_.breathable()) return {"Oxygen", "No longer a need", "The air of Mars can be breathed, so nobody uses oxygen from the tanks any more.", IOxygen,
        {"People still need food, water and warmth", "Greenhouses go on growing food", "New people no longer wait for full tanks"}, {}};
        return {"Oxygen", "Colony need", "People breathe it all the time. The number with a sign shows how fast your tanks fill or empty.", IOxygen,
        {"Greenhouses make it from ice", "Domes and greenhouses add room to store it", "Without it people start to die after " + per(c.grace[NOxygen]), "Free for everybody once the air of Mars reaches 100%"}, {}};
    case InfoFood: return {"Food", "Colony need", "Grown in greenhouses. It runs down slowly, so a shortage is easy to miss until it is close.", IFood,
        {"Greenhouses grow it and store some", "In the City age, orchards and fishing boats bring other kinds of food", "Without it people start to die after " + per(c.grace[NFood])}, {}};
    case InfoPeople: if (const Colony& own = sim_.colony(me_); own.age >= c.cityAge) {
        const auto upTo = [&](i32 from, i32 now) { return num(std::max(from, now)); };
        const i32 fed = c.foodUse ? own.foodOther * 100 / (c.foodShare * c.foodUse) : 0;
        return {"People", "Colony", "The first number is how many live here, the second how many homes you have. New people come by themselves when there is a free home, food to spare and all that a city of this size needs. If something is missing they wait. Nobody leaves for it.", IPeople,
            {"Schools: enough for up to " + upTo(c.schoolFrom, own.taught) + " people", "Clinics: enough for up to " + upTo(c.clinicFrom, own.cared) + " people",
             "Food of another kind: enough for up to " + upTo(c.foodFrom, fed) + " people", own.waits ? waitsFor(sim_, me_) : "Nothing is missing just now"}, {}};
    }
        return {"People", "Colony", "The first number is how many live here, the second how many homes you have. They run greenhouses, refineries and labs. New people come by themselves when there is a free home and " + std::string(sim_.breathable() ? "food" : "oxygen") + " to spare.", IPeople,
        {city_.open() ? "Houses and apartments give them homes" : "Habitat domes add homes", "A landing pad brings people faster", sim_.contest() ? "First to " + num(d.match.people) + " people wins" : "More people open the next age"}, {}};
    case InfoSky: return {"Day, night, storms, meteors", "Weather", "The sun drives your solar fields, so everything changes at sunset. Dust storms come now and then, and you are warned " + per(d.sky.warning) + " before one arrives.", ISun,
        {"Night: no solar power, and homes need heat", "Dust storm: solar power falls to " + num(d.sky.solarPct) + "% at worst, and rovers are slower", "Meteors: a ring shows the place " + per(d.sky.meteorWarning) + " ahead. Rovers repair what is hit"}, {}};
    case InfoRover: return {"Rover", "Vehicle with a crew of " + num(kCrew), "Drives your crew to work. At a deposit the crew gets out, digs by hand and carries the pieces back, then drives home when the rover is full. They go on by themselves until you stop them.", city_.open() ? 43 : int(IRover),
        {"Right-click a deposit to gather", "Right-click a building site to help build: more rovers, faster work", "Carries " + num(c.load) + " at a time", "Build more in a rover garage, up to " + num(c.roverMost)}, {}};
    case InfoDrone: return {"Drone", "Flies by itself", "Flies straight over cliffs, craters and buildings, hovers over a deposit and winches its load up. No crew is needed. It cannot build, repair or claim key sites: that is what rovers and their people are for.", 33,
        {"Right-click a deposit to gather", "Carries " + num(c.droneLoad) + " at a time, a rover " + num(c.load), "Each one at work uses " + num(c.dronePower) + " kW. Short of power it loads more slowly", "A dust storm keeps it on the ground. It goes on by itself afterwards", "Build more on a drone pad, up to " + num(c.droneMost)}, {}};
    case InfoSite: return {"Key site", "Goal", "An old relay mast. " + std::string(sim_.team() ? "Any of you can light it with a rover, and it stays lit for all. With every one of them lit, all of Mars can hear you." : "Whoever has the most rovers close by claims it. Hold every one of them long enough" + std::string(sim_.contest() ? " and you win." : ", and all of Mars can hear you.")), IFlag,
        sim_.team() ? std::vector<std::string>{"Park a rover inside the ring for " + per(d.match.claimTicks), "Its settlement must have reached the " + d.ages[size_t(d.match.siteAge)].name + " age", num(sim_.sitesOf(me_)) + " of " + num(i64(sim_.sites().size())) + " are lit"} :
        std::vector<std::string>{"Park rovers inside the ring for " + per(d.match.claimTicks), "Claiming starts in the " + d.ages[size_t(d.match.siteAge)].name + " age", "Hold all " + num(i64(sim_.sites().size())) + " for " + num(d.match.holdTicks / (60 * kTicksPerSecond)) + " min" + (sim_.players() > 1 ? " to win" : ""), "Anyone can break a hold by bringing more rovers"}, {}};
    default: return {};
    }
}

bool Game::cardFits(int topic, std::string& bad) {
    const Card k = cardFor(topic);
    if (k.title.empty()) return true; // no such thing
    if (!canvas_) return false;
    const int was = info_;
    info_ = topic;
    const size_t verts = canvas_->verts.size(), had = buttons_.size(), panels = panels_.size();
    drawInfo(*canvas_);
    const bool ok = k.text.size() > 40 && !k.kind.empty() && k.facts.size() >= 2 && infoRect_.y + infoRect_.h < size_.y - 8 && infoRect_.x + infoRect_.w <= size_.x;
    if (!ok) bad += k.title + " ";
    canvas_->verts.resize(verts); buttons_.resize(had); panels_.resize(panels);
    info_ = was; infoRect_ = {};
    return ok;
}
void Game::drawInfo(UiCanvas& ui) {
    canvas_ = &ui;
    infoRect_ = {};
    if (!info_) return;
    const Card k = cardFor(info_);
    if (k.title.empty()) { info_ = 0; return; }
    const float s = std::min(uiScale(), size_.y / 560), pad = 16 * s, in = 16 * s, w = std::min(392 * s, size_.x - 2 * pad), top = sim_.hasColony() ? barHeight() + 10 * uiScale() : 16 * uiScale();
    const auto wrap = [&](const std::string& t, float size, float width) {
        std::vector<std::string> out;
        std::string line;
        for (size_t i = 0; i < t.size();) {
            const size_t e = std::min(t.find(' ', i), t.size());
            const std::string word = t.substr(i, e - i), next = line.empty() ? word : line + " " + word;
            if (!line.empty() && ui.textWidth(size, next) > width) { out.push_back(line); line = word; } else line = next;
            i = e + 1;
        }
        if (!line.empty()) out.push_back(line);
        return out;
    };
    const auto text = wrap(k.text, 14.5f * s, w - 2 * in);
    std::vector<std::vector<std::string>> facts;
    size_t rows = 0;
    for (const std::string& f : k.facts) { facts.push_back(wrap(f, 13.5f * s, w - 2 * in - 14 * s)); rows += facts.back().size(); }
    bool costs = false;
    for (i32 c : k.cost) costs = costs || c;
    const float h = 92 * s + float(text.size()) * 19 * s + (rows ? 14 * s + float(rows) * 18 * s + float(facts.size()) * 3 * s : 0) + (costs ? 32 * s : 0) + 10 * s;
    const float x = progress_ ? pad : std::max(pad, rightEdge(top + h) - w), y = top; // the ages panel is on the right
    ui.panel(x, y, w, h, s, 0.97f, kAccent);
    panels_.push_back({x, y, w, h});
    infoRect_ = {x, y, w, h};
    infoFirst_ = buttons_.size();
    if (k.icon < 0) plantGlyph(ui, -k.icon, x + in + 4 * s, y + 18 * s, 54 * s, 1); else ui.icon(k.icon, x + in - 4 * s, y + 13 * s, 66 * s);
    ui.text(x + in + 72 * s, y + 22 * s, 22 * s, kText, k.title);
    ui.text(x + in + 72 * s, y + 51 * s, 13.5f * s, kAccent, k.kind);
    const Rect q{x + w - 34 * s, y + 8 * s, 26 * s, 26 * s}; // close
    const bool over = mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h;
    if (over) ui.rect(q.x, q.y, q.w, q.h, rgba(0xffffff, 0.14f));
    ui.line({q.x + 8 * s, q.y + 8 * s}, {q.x + 18 * s, q.y + 18 * s}, 2 * s, kText);
    ui.line({q.x + 18 * s, q.y + 8 * s}, {q.x + 8 * s, q.y + 18 * s}, 2 * s, kText);
    buttons_.push_back({q, CloseInfo});
    float ty = y + 88 * s;
    for (const std::string& l : text) { ui.text(x + in, ty, 14.5f * s, kText, l); ty += 19 * s; }
    if (rows) { ui.rect(x + in, ty + 5 * s, w - 2 * in, std::max(1.f, s), kEdge); ty += 14 * s; }
    for (const auto& f : facts) {
        disc(ui, {x + in + 4 * s, ty + 9 * s}, 2.6f * s, kAccent);
        for (const std::string& l : f) { ui.text(x + in + 14 * s, ty, 13.5f * s, kDim, l); ty += 18 * s; }
        ty += 3 * s;
    }
    if (costs) {
        float cx = x + in + ui.text(x + in, ty + 6 * s, 13.5f * s, kDim, "Costs") + 10 * s;
        for (size_t r = 0; r < kResources; r++) if (k.cost[r]) { ui.icon(IIce + int(r), cx, ty + 3 * s, 21 * s); cx += 24 * s; cx += ui.text(cx, ty + 6 * s, 13.5f * s, kText, num(k.cost[r])) + 12 * s; }
    }
}
} // namespace rf
