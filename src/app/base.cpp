// The colony on screen: buildings, deposits, pipes, placing, supplies and messages.
#include "app/game.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>
#include <tuple>

namespace rf {
static const uint32_t kEdge = rgba(0xe08a50, 0.55f), kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0), kBad = rgba(0xff8a70), kWarn = rgba(0xffc861);
static const char* const kNames[kResources] = {"Ice", "Regolith", "Metals"};
static const char* const kLower[kResources] = {"ice", "regolith", "metals"};
enum Icon { IIce = 7, IPower = 10, IOxygen = 11, IPeople = 12, IRover = 13, IFood = 19, ISun = 20, IMoon = 21, IStorm = 22, ILock = 23, IResearch = 24, IAge = 25, IRain = 99 }; // IRain is drawn, not a picture
int Game::buildingIcon(const BuildingType& t) {
    static const char* const ids[] = {"lander", "solar", "extractor", "greenhouse", "refinery", "storage", "dome"};
    for (int i = 0; i < 7; i++) if (t.id == ids[i]) return i;
    static const char* const more[] = {"battery", "garage", "lab", "pad", "atmosphere"};
    if (t.id == "reactor") return 30;
    if (t.id == "dronepad") return 32;
    if (t.id == "pump") return 34;
    if (t.id == "marina") return 44;
    if (t.id == "airport") return 45;
    if (t.id == "school") return 46;
    if (t.id == "clinic") return 47;
    if (t.id == "orchard") return 48;
    if (t.id == "launchsite") return 49;
    for (int i = 0; i < 5; i++) if (t.id == more[i]) return 14 + i;
    return 5;
}
static std::string num(i64 v) { return std::to_string(v); }
static std::string reason(Placing p, const Sim& sim, u8 type, u8 me) {
    switch (p) {
    case Placing::Ok: return "";
    case Placing::Outside: return "Outside the map";
    case Placing::Occupied: return "Something is in the way";
    case Placing::Uneven: return "The ground is too uneven";
    case Placing::OnDeposit: return "Too close to a deposit";
    case Placing::NeedsIce: return sim.skill(me, PPits) ? "Must stand on a free deposit" : "Must stand on a free ice deposit";
    case Placing::TooFar: return "Too far: pipes reach " + num(sim.data().colony.pipeRange / kMetre) + " m";
    case Placing::BlocksWay: return "Would block the way through";
    case Placing::Locked: return "Needs a later age";
    case Placing::Unseen: return "Nobody has been there yet: send a rover to look";
    case Placing::KeySite: return "Too close to a key site";
    case Placing::RiverBed: return sim.climateWet() ? "A river runs here" : "A river will run here one day";
    case Placing::NeedsWater: return sim.climateWet() ? "Must stand within " + num(sim.data().water.pumpReach / kMetre) + " m of a lake or river" : "There is no water yet: it needs rain first";
    case Placing::NeedsLake: return sim.climateWet() ? "Must stand within " + num(sim.data().colony.boatShore / kMetre) + " m of a lake. Rivers and ponds have too few fish" : "There is no lake yet: it needs rain first";
    case Placing::OneAirport: return "One airport is enough for a colony";
    case Placing::OneSite: return sim.team() ? "One launch site is enough for all of you" : "One launch site is enough";
    case Placing::PadOver: return "New people come by plane now: no more landing pads are needed";
    case Placing::AirDone: return "The air can be breathed: no more of these are needed";
    default: break;
    }
    const size_t r = size_t(p) - size_t(Placing::Ice);
    const i32 need = type < sim.data().buildings.size() ? sim.data().buildings[type].cost[r] - sim.colony(me).whole(Resource(r)) : 0;
    return need > 0 ? "Needs " + num(need) + " more " + kLower[r] : std::string("Not enough ") + kLower[r];
}
static std::string colon(int seconds) { return num(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + num(seconds % 60); }
static std::string clockText(int seconds) { return seconds >= 60 ? num(seconds / 60) + " min " + num(seconds % 60) + " s" : num(seconds) + " s"; }
// Why something cannot be ordered, in words. age: the age it belongs to
static std::string blockedText(Sim::Blocked b, const Sim& sim, u8 me, const Amounts& cost, int age, int after) {
    using B = Sim::Blocked;
    const Colony& c = sim.colony(me);
    switch (b) {
    case B::Supplies: for (size_t r = 0; r < kResources; r++) if (c.whole(Resource(r)) < cost[r]) return "Needs " + num(cost[r] - c.whole(Resource(r))) + " more " + kLower[r]; return "";
    case B::Busy: return "One at a time";
    case B::Age: return "Needs the " + sim.data().ages[size_t(age)].name + " age";
    case B::After: return "First: " + sim.data().techs[size_t(std::max(0, after))].name;
    case B::NoLab: return "Needs a research lab";
    case B::Buildings: return "Needs more buildings";
    case B::People: return "Needs more people";
    case B::Techs: return "Needs more research";
    case B::Air: return "Opens when the air of Mars can be breathed";
    case B::Needless: return "Oxygen is free now";
    case B::Closed: return "You have gone the other way";
    case B::Withdrawn: return "No longer on offer";
    default: return "";
    }
}
static glm::vec4 turned(int quarter) { const float a = float(quarter) * glm::half_pi<float>(); return {0, std::sin(a / 2), 0, std::cos(a / 2)}; }

void Game::initBase(const Renderer& r) {
    buildingModel_.clear(); buildingTop_.clear();
    for (const BuildingType& t : sim_.data().buildings) {
        const int m = r.model(t.id) >= 0 ? r.model(t.id) : r.model("storage");
        if (m < 0 || (r.model(t.id) < 0 && t.id == "reactor")) fatal("No model for building " + t.id);
        buildingModel_.push_back(m); buildingTop_.push_back(r.modelHeight(m));
    }
    static const char* const homes[City::kStyles] = {"home_villas", "home_row", "home_flats"};
    for (size_t i = 0; i < homeModel_.size(); i++) { if ((homeModel_[i] = r.model(homes[i])) < 0) fatal("Home model missing"); homeTop_[i] = r.modelHeight(homeModel_[i]); }
    initModern(r);
    static const char* const dep[kResources] = {"dep_ice", "dep_regolith", "dep_metals"};
    for (size_t i = 0; i < kResources; i++) if ((depositModel_[i] = r.model(dep[i])) < 0) fatal("Deposit model missing");
    static const char* const armful[kResources] = {"load_ice", "load_regolith", "load_metals"};
    for (size_t i = 0; i < kResources; i++) if ((loadModel_[i] = r.model(armful[i])) < 0) fatal("Load model missing");
    if ((pipeModel_ = r.model("pipe")) < 0) fatal("Pipe model missing");
    droneModel_ = r.model("drone"); rotorModel_ = r.model("drone_rotor"); cableModel_ = r.model("drone_cable"); hookModel_ = r.model("drone_hook");
    jettyModel_ = r.model("jetty"); jettyHead_ = r.model("jetty_head"); boatModel_ = r.model("boat");
    if (std::min({jettyModel_, jettyHead_, boatModel_}) < 0) fatal("Boat model missing");
    planeModel_ = r.model("plane"); cargoModel_ = r.model("cargo_plane"); propModel_ = r.model("propeller");
    if (std::min({planeModel_, cargoModel_, propModel_}) < 0) fatal("Plane model missing");
    initLaunch(r);
    if (std::min({droneModel_, rotorModel_, cableModel_, hookModel_}) < 0) fatal("Drone model missing");
}

Game::Look Game::lookOf(const Building& b) const {
    const BuildingType& t = sim_.typeOf(b);
    const float built = b.done ? 1.f : float(b.progress) / float(std::max(1, t.buildTicks * 100));
    const int m = modernOf(t);
    if (isHome(t) || m >= 0) {
        const City::Stand s = city_.stand(b.id, double(sim_.tick()) + double(acc_ * kTicksPerSecond));
        const size_t k = size_t(City::style(b.pos));
        if (s.dome <= 0) return m >= 0 ? Look{modernModel_[size_t(m)], modernTop_[size_t(m)], built * s.homes, true} : Look{homeModel_[k], homeTop_[k], built * s.homes, true};
        return {buildingModel_[b.type], buildingTop_[b.type], built * s.dome, false};
    }
    return {buildingModel_[b.type], buildingTop_[b.type], built, t.harbour || t.airport || t.launch || t.civic()};
}
float Game::baseHeight(const Building& b) { // the slab sits on the highest point; its skirt reaches down
    const auto it = baseHeight_.find(b.id);
    if (it != baseHeight_.end()) return it->second;
    const glm::vec2 c = toMetres(b.pos);
    const glm::vec2 h = halfOf(b) - 0.5f;
    float y = -1e9f;
    for (float z = -h.y; z <= h.y; z += 1) for (float x = -h.x; x <= h.x; x += 1) y = std::max(y, ground_.height(c.x + x, c.y + z));
    return baseHeight_[b.id] = y + 0.02f;
}

u32 Game::buildingUnder(glm::vec2 px) const {
    if (!sim_.hasColony()) return 0;
    const glm::vec3 o = cam_.eye, d = cam_.ray(px);
    u32 best = 0;
    float bestT = 1e9f;
    for (const Building& b : shown_) {
        const glm::vec3 c = sitePoint(b.pos);
        const glm::vec2 h = halfOf(b);
        const float top = sim_.typeOf(b).airport ? 2.f : sim_.typeOf(b).launch ? 9.f : b.done && b.type < buildingTop_.size() ? std::max(1.5f, bodyOf(b)) : 1.5f; // most of an airport is flat
        const glm::vec3 lo = c - glm::vec3(h.x, 1, h.y), hi = c + glm::vec3(h.x, top, h.y), a = (lo - o) / d, e = (hi - o) / d, n = glm::min(a, e), f = glm::max(a, e);
        const float t0 = std::max({n.x, n.y, n.z}), t1 = std::min({f.x, f.y, f.z});
        if (t0 <= t1 && t1 > 0 && t0 < bestT) { bestT = t0; best = b.id; }
    }
    return best;
}
u32 Game::depositUnder(glm::vec2 px) const {
    glm::vec3 hit;
    if (!sim_.hasColony() || !cam_.pickGround(px, ground_, hit)) return 0;
    const float reach = std::max(5.5f, 16 * density_ / cam_.pixelsPerMetre(hit));
    for (size_t i = 0; i < depositSeen_.size(); i++) if (const Deposit& d = sim_.deposits()[i]; depositSeen_[i].first > 0 && !depositSeen_[i].second && glm::length(toMetres(d.pos) - glm::vec2(hit.x, hit.z)) < reach) return d.id;
    return 0;
}

std::vector<u8> Game::onOffer() const {
    const auto& types = sim_.data().buildings;
    std::vector<u8> v;
    for (int age = 0; age <= sim_.colony(me_).age; age++) for (size_t i = 1; i < types.size(); i++) if (types[i].age == age && !(types[i].terraform && sim_.breathable()) && !(types[i].arrivePct && !types[i].airport && sim_.airportOf(me_))) v.push_back(static_cast<u8>(i));
    for (size_t i = 1; i < types.size(); i++) if (types[i].age > sim_.colony(me_).age && sim_.kitFor(me_, u8(i))) v.push_back(u8(i)); // from Earth, before its age
    return v;
}

// ---- actions ------------------------------------------------------------------
void Game::startPlacing(u8 type) { placing_ = type; planting_ = 0; check_.age = 9; check_.at = {-1, -1}; }
void Game::press(int action) {
    if (action == Volume) { setVolume((volume_ + 2) % 3); toast(volume_ == 2 ? "Sound: full" : volume_ ? "Sound: low" : "Sound: off"); }
    const bool card = action >= InfoBuilding && action < CloseInfo && info_ != action;
    hear(card ? Sound::Card : Sound::Click, 0.5f);
    if (action == Volume) { settings.volume = volume_; keepSettings(); return; }
    if (action >= OpenMenu) { pressMenu(action); return; }
    if (action > 0 && action < int(sim_.data().buildings.size())) { startPlacing(placing_ == action ? 0 : u8(action)); return; }
    if (action >= Rivals && action < Rivals + 4) { setup_.rivals = action - Rivals; return; }
    if (action >= Level && action < Level + 3) { setup_.level = action - Level; if (net_) { MatchSetup m = net_->setup(); m.level = u8(setup_.level); net_->change(m); } return; }
    if (action >= Region0 && action < Region0 + 8) { pickRegion(action - Region0); return; }
    if (action == Back) { back(); return; }
    if (action >= MapLess && action <= MapRandom) {
        const u64 now = net_ ? net_->setup().seed : setup_.seed;
        SDL_Time t = 0;
        if (action == MapRandom) SDL_GetCurrentTime(&t);
        Rng dice{u64(t)};
        const u64 next = action == MapRandom ? 1 + dice.next() % 9999 : action == MapMore ? now % 9999 + 1 : now > 1 ? now - 1 : 9999;
        if (net_) { MatchSetup m = net_->setup(); m.seed = next; net_->change(m); } else setup_.seed = next;
        return;
    }
    if (action == Tray) { settings.tray = !trayOpen(); if (!settings.tray) placing_ = 0, keys2_ = false; keepSettings(); return; }
    if (action == MapSize) { settings.map = (settings.map + 1) % 3; mapDrag_ = false; keepSettings(); return; }
    if (action == GoalList) { goalList_ = !goalList_; return; }
    if (action == CardClose) { card_ = {}; return; }
    if (action == GuideOff || action == GuideOn) { settings.guide = action == GuideOn; keepSettings(); return; }
    if (action == Begin) { begin(); if (landingOn) startBeginning(); return; }
    if (action >= LandingSkip && action <= VoyageSkip) { if (voyage_) pressVoyage(action); else if (action == LandingPause) pauseLanding(); else pressLanding(action); return; }
    if (action > PlantKind0 && action <= PlantKind0 + int(kLiftRoad)) { startPlanting(u8(action - PlantKind0)); return; }
    if (action == KeepPlaying) { screen_ = Screen::None; if (sim_.result().how != Win::None) warned_ |= 1u << 31; return; } // only this screen: the rules go on for everyone
    if (action == Again) { if (net_) { toMain(); return; } setup_.ask = true; begin(); playing_ = false; behind_ = {Screen::Main}; screen_ = Screen::Start; return; }
    if (action == Leave) { quit = true; return; }
    if (action == CloseInfo) { info_ = 0; return; }
    if (action >= InfoBuilding && action < CloseInfo) { info_ = info_ == action ? 0 : action; return; }
    if (action == Progress) { progress_ = !progress_; return; }
    if (action == Advance && sim_.canAdvance(me_) == Sim::Blocked::No) { Command c; c.type = CommandType::Advance; issue(c); }
    if (action >= Study && action < Study + int(sim_.data().techs.size()) && sim_.canResearch(me_, size_t(action - Study)) == Sim::Blocked::No) { Command c; c.type = CommandType::Research; c.object = u32(action - Study); issue(c); }
    if (action == Train && building_) {
        const Building* g = sim_.findBuilding(building_);
        const bool drones = g && sim_.typeOf(*g).drones, boats = g && sim_.typeOf(*g).harbour;
        const Amounts& cost = boats ? sim_.data().colony.boatCost : drones ? sim_.data().colony.droneCost : sim_.data().colony.roverCost;
        const int most = drones ? sim_.data().colony.droneMost : sim_.data().colony.roverMost;
        const std::string name = drones ? " drones" : " rovers";
        std::string why;
        for (size_t r = 0; r < kResources; r++) if (why.empty() && sim_.colony(me_).whole(Resource(r)) < cost[r]) why = reason(Placing(size_t(Placing::Ice) + r), sim_, 255, me_);
        if (boats) {
            const Harbour* port = sim_.harbour(g->id);
            const int have = (port ? port->boats : 0) + g->queue;
            if (have >= sim_.data().colony.boatMost) why = "This marina has room for " + num(sim_.data().colony.boatMost) + " boats";
            else if (sim_.boatRoom(*g) <= 0) why = "This lake feeds " + num(sim_.lakeFeeds(port ? port->lake : -1)) + (sim_.lakeFeeds(port ? port->lake : -1) == 1 ? " boat, and there is one already" : " boats, and there are that many already");
        } else if (sim_.fleet(me_, drones) >= most) why = "You have all " + num(most) + name + " the colony can run";
        else if (g && g->queue >= 5) why = "Five" + name + " are already on order";
        if (!why.empty()) toast(why), hear(Sound::Refuse, 0.6f);
        else { Command c; c.type = CommandType::Train; c.object = building_; issue(c); }
    }
    if (action >= Cargo0 && action < Cargo0 + int(kResources) && mine(building_)) {
        Command c; c.type = CommandType::Cargo; c.object = building_; c.building = u8(action - Cargo0);
        issue(c);
        toast(std::string("Cargo planes will bring ") + kLower[size_t(action - Cargo0)]);
    }
    if (action == Boost && mine(building_)) { Command c; c.type = CommandType::Overdrive; c.object = building_; c.building = mine(building_)->boost ? 0 : 1; issue(c); return; }
    if (action == ShipLaunch && sim_.canLaunch(me_) == Sim::Launch::Ok) { Command c; c.type = CommandType::Ship; c.object = sim_.launchSite(me_)->id; c.building = 2; issue(c); }
    if (action == WindowCard) { dawn_ = true; return; }
    if (action == WindowGo) { closeDawn(); return; }
    if (action == WindowStop) { closeDawn(); toMain(); return; }
    if (action >= Offer0 && action < Offer0 + int(kOffers)) { order(u8(action - Offer0)); return; }
    if (action == ShipAgain && sim_.shipGone(me_)) startVoyage(1, true);
    if (action == ShipRest && sim_.launchSite(me_)) { Command c; c.type = CommandType::Ship; c.object = sim_.launchSite(me_)->id; c.building = sim_.colony(me_).shipRest ? 0 : 1; issue(c); }
    if (action >= Send0 && action < Send0 + int(kResources)) sendSupplies(Resource(action - Send0));
    if (action == TakeDown && mine(building_)) {
        Command c; c.type = CommandType::Demolish; c.object = building_;
        issue(c);
        building_ = 0;
    }
    if (action == IdleRovers) {
        std::vector<UnitId> idle;
        for (const Unit& u : sim_.units()) if (u.owner == me_ && u.state == UnitState::Idle && u.work.job == Job::None) idle.push_back(u.id);
        if (idle.empty()) toast(sim_.fleet(me_, true) ? "No idle rovers or drones" : "No idle rovers");
        else {
            building_ = deposit_ = 0;
            const glm::vec3 p = unitPoint(idle[0]);
            if (!cam_.visible(p, 1)) cam_.jumpTo({p.x, p.z});
            sel_.set(std::move(idle));
        }
    }
}
void Game::placeHere(bool again) {
    glm::vec3 hit;
    if (!cam_.pickGround(mouse_, ground_, hit)) return;
    const Vec2i at = sim_.snap(placing_, toSim(glm::clamp(glm::vec2(hit.x, hit.z), glm::vec2(1), glm::vec2(Ground::kQuads - 1))));
    const Placing ok = sim_.canPlace(me_, placing_, at, false, turn_);
    if (ok != Placing::Ok) { check_.ok = ok; check_.at = at; check_.type = placing_; check_.turn = turn_; check_.age = 0; hear(Sound::Refuse, 0.6f); return; } // the reason is shown at the cursor
    Command c;
    c.type = CommandType::Place; c.building = placing_; c.target = at; c.turn = turn_;
    const bool crews = sim_.skill(me_, PFlyers); // drones that build
    for (UnitId id : sel_.ids()) if (crews || !sim_.flies(*sim_.find(id))) c.units.push_back(id);
    if (c.units.empty()) { // nobody who can build is chosen: the two nearest, idle ones first
        std::vector<std::pair<i64, UnitId>> near;
        for (const Unit& u : sim_.units()) if (u.owner == me_ && (crews || !sim_.flies(u))) near.emplace_back(i64(dist(u.pos, at)) + (u.work.job == Job::Build ? 400 : u.work.job == Job::Gather || u.state == UnitState::Moving ? 150 : 0) * i64(kMetre), u.id);
        std::sort(near.begin(), near.end());
        for (size_t i = 0; i < near.size() && i < 2; i++) c.units.push_back(near[i].second);
    }
    placed(at, placing_, turn_);
    issue(c);
    if (!again && !practice_) { placing_ = 0; keys2_ = false; }
    check_.age = 9;
}
void Game::sendSupplies(Resource kind) {
    const Building* b = partners(building_);
    if (!b) return;
    const Building* to = nullptr; // the stores nearest to the building that was clicked
    for (const Building& o : sim_.buildings()) if (o.owner == b->owner && o.done && sim_.typeOf(o).dropOff && (!to || dist2(o.pos, b->pos) < dist2(to->pos, b->pos))) to = &o;
    const auto no = [&](const std::string& why) { toast(why); hear(Sound::Refuse, 0.6f); };
    std::erase_if(sent_, [&](const auto& s) { return sim_.tick() > s.second + 2 * kTicksPerSecond; });
    if (!to) return;
    if (sim_.colony(me_).whole(kind) < 1) { no(std::string("You have no ") + kLower[kind] + " to send"); return; }
    if (sim_.colony(b->owner).whole(kind) >= sim_.colony(b->owner).capacity) { no(colonyName(b->owner) + " has no room for more " + kLower[kind]); return; }
    // The nearest rover, idle and empty ones first
    const Unit* best = nullptr; i64 least = 0;
    for (const Unit& u : sim_.units()) {
        if (u.owner != me_ || sim_.flies(u) || u.work.job == Job::Haul || std::any_of(sent_.begin(), sent_.end(), [&](const auto& s) { return s.first == u.id; })) continue;
        const i64 far = dist(u.pos, to->pos) + i64(kMetre) * ((u.work.job == Job::Build ? 4000 : u.work.job == Job::Gather || u.state == UnitState::Moving ? 1000 : 0) + (u.work.cargo ? 2000 : 0));
        if (!best || far < least) { best = &u; least = far; }
    }
    if (!best) { no("All your rovers are already bringing supplies"); return; }
    sent_.emplace_back(best->id, sim_.tick());
    Command c; c.type = CommandType::Send; c.object = to->id; c.building = u8(kind); c.units = {best->id};
    issue(c);
    toast(std::string("A rover takes ") + num(std::min(sim_.colony(me_).whole(kind), sim_.loadSize(*best))) + " " + kLower[kind] + " to " + colonyName(b->owner));
}
void Game::readEvents() {
    if (!sim_.hasColony()) return;
    for (const Event& e : sim_.takeEvents()) {
        hearEvent(e);
        if (sim_.isMatch()) matchEvent(e);
        if (e.type == EventType::MeteorSoon || e.type == EventType::MeteorFell) meteorEvent(e);
        if (e.player != me_ && !(e.player == kNobody && forEveryone(e.type))) continue;
        climateEvent(e);
        windowEvent(e);
        const Building* b = e.type == EventType::MeteorSoon ? nullptr : sim_.findBuilding(e.object);
        const Deposit* d = sim_.findDeposit(e.object);
        switch (e.type) {
        case EventType::Refused: if (const std::string why = Placing(e.detail) >= Placing::ThinAir && Placing(e.detail) <= Placing::TooFarOut ? refusal(Placing(e.detail)) : Placing(e.detail) >= Placing::HasRoad && Placing(e.detail) <= Placing::LakeBed ? roadRefusal(Placing(e.detail)) : reason(Placing(e.detail), sim_, 255, me_); why != lastMessage()) say(why, true); break;
        case EventType::Finished: if (b) say((pit(*b) ? "Open pit" : nameOf(sim_.typeOf(*b))) + (isHome(sim_.typeOf(*b)) ? " are finished" : " finished")); break;
        case EventType::PileLeft: if (d && sim_.visible(me_, d->pos)) say("The meteor has left " + num(d->amount) + " metals"); break;
        case EventType::DepositEmpty: if (d) say(std::string("A deposit of ") + kLower[d->kind] + " is used up", true); break;
        case EventType::Arrived: say("New people have arrived"); break;
        case EventType::Lost: { static const char* const why[kNeeds] = {"no oxygen", "no water", "no food", "the cold"}; say(std::string("One of your people has died: ") + why[e.detail % kNeeds], true); break; }
        case EventType::Lacking: { static const char* const what[kNeeds] = {"Oxygen has run out", "There is no water: bring in ice", "Food has run out", "Homes are freezing: too little power"}; say(what[e.detail % kNeeds], true); break; }
        case EventType::AgeReached: say("Welcome to the " + sim_.data().ages[e.detail].name + " age"); chapterBegins(e.detail);
            for (size_t i = 0; i < sim_.data().techs.size(); i++) if (const TechType& t = sim_.data().techs[i]; t.closes > int(i) && t.age == e.detail) say("A choice for good: " + t.name + " or " + sim_.data().techs[size_t(t.closes)].name + ". Press T");
            break;
        case EventType::TechDone: say(sim_.data().techs[e.object].name + ": " + sim_.data().techs[e.object].about); break;
        case EventType::RoverBuilt: say(sim_.data().units[e.detail].flies ? "A new drone is ready" : "A new rover is ready"); break;
        case EventType::Supplied: if (e.player == me_) say(colonyName(u8(e.detail / 4)) + " has sent you " + num(i32(e.object)) + " " + kLower[e.detail % 4]); break;
        case EventType::PlaneCame: if (b && e.detail) say(num(e.detail) + (e.detail == 1 ? " new person has" : " new people have") + " arrived by plane"); break;
        case EventType::ShipGrew: {
            static const char* const how[] = {"", "The hull stands: now the tanks are filled", "The tanks are full: now food is loaded", "Everything is on board: four people walk to the ship", "Everyone is on board: the ship is ready"};
            if (e.player == me_ && e.detail < std::size(how)) say(how[e.detail]);
            break;
        }
        case EventType::ShipLeft: if (e.player == me_ && !quiet_ && playing_) startVoyage(1, true); break;
        case EventType::BoatBuilt: say("A new boat is ready: it goes fishing by itself"); break;
        case EventType::Damaged: if (b) say("A meteor has hit: " + nameOf(sim_.typeOf(*b)) + ". Select rovers and right-click it to repair it", true); break;
        case EventType::StormSoon: say("A dust storm arrives in " + num(sim_.data().sky.warning / kTicksPerSecond) + " seconds", true); break;
        case EventType::StormBegan: say(sim_.fleet(me_, true) ? "Dust storm: solar fields are dim, rovers slow, and drones stay down" : "Dust storm: solar fields are dim and rovers slow", true); break;
        case EventType::StormOver: say("The dust storm has passed"); break;
        case EventType::Nightfall: say("Night falls: solar fields stop"); break;
        default: break; // the match itself: matchEvent
        }
    }
    milestones(true);
}
void Game::updateBase(float dt) {
    if (!sim_.hasColony()) return;
    followField(); sow();
    for (Message& m : messages_) m.age += dt;
    std::erase_if(messages_, [](const Message& m) { return m.age > m.life(); });
    if (building_ && !shown(building_)) building_ = 0;
    for (size_t i = 0; i < depositSeen_.size(); i++) if (sim_.deposits()[i].id == deposit_ && (depositSeen_[i].first <= 0 || depositSeen_[i].second)) deposit_ = 0;
    const bool free = mouse_.x >= 0 && !overPanel(mouse_) && !dragging_ && !placing_ && !planting_;
    hoverBuilding_ = free ? buildingUnder(mouse_) : 0;
    hoverDeposit_ = free && !hoverBuilding_ ? depositUnder(mouse_) : 0;
    ghostOn_ = false;
    check_.age += dt;
    glm::vec3 hit;
    if (placing_ && mouse_.x >= 0 && !overPanel(mouse_) && cam_.pickGround(mouse_, ground_, hit)) {
        ghostOn_ = true;
        const Vec2i at = sim_.snap(placing_, toSim(glm::clamp(glm::vec2(hit.x, hit.z), glm::vec2(1), glm::vec2(Ground::kQuads - 1))));
        // The full check takes a few milliseconds, so at most ten a second
        const bool moved = !(at == check_.at) || check_.type != placing_ || check_.turn != turn_;
        if (moved) { // the quick check at once, so that the outline never shows what was true of the last place
            const Placing quick = sim_.canPlace(me_, placing_, at, true, turn_);
            if (quick != Placing::Ok) check_.ok = quick, deep_ = false;
            else if (!deep_ || check_.type != placing_) check_.ok = Placing::Ok;
        }
        if (check_.age > 0.3f || (moved && check_.age > 0.1f)) { check_.ok = sim_.canPlace(me_, placing_, at, false, turn_); deep_ = check_.ok != Placing::Ok && sim_.canPlace(me_, placing_, at, true, turn_) == Placing::Ok; check_.age = 0; check_.type = placing_; check_.turn = turn_; }
        check_.at = at;
    }
}

// ---- drawing --------------------------------------------------------------------
void Game::strip(std::vector<DecalVertex>& out, glm::vec2 a, glm::vec2 b, float width, glm::vec4 color) const {
    const float len = glm::length(b - a);
    if (len < 0.01f) return;
    const glm::vec2 d = (b - a) / len, s = glm::vec2(-d.y, d.x) * width * 0.5f;
    const int n = std::max(1, int(len / 1.5f));
    const auto P = [&](float t, float k) { const glm::vec2 q = a + d * (len * t) + s * k; return glm::vec3(q.x, ground_.height(q.x, q.y) + 0.06f, q.y); };
    for (int i = 0; i < n; i++) {
        const float t0 = float(i) / float(n), t1 = float(i + 1) / float(n);
        const DecalVertex A{P(t0, -1), {0, 0, 0, 0}, color}, B{P(t0, 1), {0, 1, 0, 0}, color}, C{P(t1, -1), {0, 0, 0, 0}, color}, D{P(t1, 1), {0, 1, 0, 0}, color};
        for (const auto& v : {A, B, C, B, D, C}) out.push_back(v);
    }
}
void Game::outline(std::vector<DecalVertex>& out, glm::vec2 c, glm::vec2 h, float width, glm::vec4 color) const {
    const glm::vec2 p[4] = {c - h, {c.x + h.x, c.y - h.y}, c + h, {c.x - h.x, c.y + h.y}};
    for (int i = 0; i < 4; i++) strip(out, p[i], p[(i + 1) % 4], width, color);
}

void Game::drawBase(Renderer& r) {
    const auto wide = [&](glm::vec3 p, float metres, float px) { return std::max(metres, px * density_ / cam_.pixelsPerMetre(p)); };
    const glm::vec4 pick(0.25f, 1.25f, 0.80f, 0.95f), hover(0.9f, 1.1f, 1.0f, 0.5f);
    for (size_t i = 0; i < depositSeen_.size(); i++) {
        Deposit d = sim_.deposits()[i];
        std::tie(d.amount, d.extractor) = depositSeen_[i];
        if (d.amount <= 0 || d.extractor) continue;
        const glm::vec3 p = sitePoint(d.pos);
        // Rich piles look bigger
        const float rich = std::clamp(1 + 0.12f * std::log2(float(d.full) / float(sim_.data().colony.nearAmount)), 0.9f, 1.4f);
        const float left = rich * (0.45f + 0.55f * std::sqrt(float(d.amount) / float(d.full)));
        // It lies along the slope, so that no edge hangs in the air
        const float far = 3.5f * left, dx = ground_.height(p.x - far, p.z) - ground_.height(p.x + far, p.z), dz = ground_.height(p.x, p.z - far) - ground_.height(p.x, p.z + far);
        const glm::vec4 yaw = turned(int(d.id));
        const glm::quat lie = glm::rotation(glm::vec3(0, 1, 0), glm::normalize(glm::vec3(dx, 2 * far, dz))) * glm::quat(yaw.w, yaw.x, yaw.y, yaw.z);
        r.models.push_back({depositModel_[d.kind], p, {lie.x, lie.y, lie.z, lie.w}, glm::vec3(1), left, 800, true, true});
        if (d.id == deposit_ || d.id == hoverDeposit_) ring(r.decals, p, 6, wide(p, 0.26f, 2.6f), d.id == deposit_ ? pick : hover);
    }
    if (flight_) return; // nobody has landed yet
    u64 signature = 1;
    for (const Building& b : shown_) {
        const BuildingType& t = sim_.typeOf(b);
        const glm::vec2 c = toMetres(b.pos);
        const glm::vec3 p(c.x, baseHeight(b), c.y);
        const glm::vec2 half = halfOf(b);
        const Look l = lookOf(b);
        const float top = l.up >= 1 && b.done ? 800 : 0.32f + l.full * l.up;
        const bool lit = b.done && b.running != Running::Cut && (t.powerUse == 0 || (b.running == Running::Working && sim_.colony(b.owner).speed > 0)) && sim_.visible(me_, b.pos);
        r.models.push_back({l.model, p, turned(turnOf(b)), kTeam[b.owner % 4], 1, top, lit && (!l.home || air_.lamps > 0.1f), false, false, l.home, !l.home && city_.open()}); // by day nobody needs a lamp at home
        if (!b.done) outline(r.decals, c, half, wide(p, 0.2f, 2), {1.3f, 0.75f, 0.2f, 0.7f});
        if (b.id == building_ || b.id == hoverBuilding_) outline(r.decals, c, half + 0.9f, wide(p, 0.28f, 2.6f), b.id == building_ ? pick : hover);
        signature = (signature ^ (u64(b.id) << 32 | b.pipeTo)) * 0x100000001b3ull;
    }
    if (signature = signature * 4 + (wetAge_ > 0.3f ? 1 : 2); signature != pipesFor_) { // lay the pipes again only when the network changes
        pipesFor_ = signature;
        pipes_.clear();
        const auto covered = [&](glm::vec2 q) { for (const Building& b : shown_) { const glm::vec2 c = glm::abs(toMetres(b.pos) - q); const glm::vec2 h = halfOf(b) - 0.6f; if (c.x < h.x && c.y < h.y) return true; } return false; };
        const auto lay = [&](glm::vec2 a, glm::vec2 e, u8 owner) {
            if (glm::length(e - a) < 0.1f) return;
            const glm::vec2 d = glm::normalize(e - a);
            const int n = int(glm::length(e - a) / 2);
            const float step = glm::length(e - a) / float(std::max(n, 1));
            for (int i = 0; i < n; i++) {
                const glm::vec2 q0 = a + d * step * float(i), q1 = q0 + d * step, m = (q0 + q1) * 0.5f;
                if (covered(m)) continue;
                const float y0 = bed(q0), y1 = bed(q1);
                const glm::vec3 f = glm::normalize(glm::vec3(d.x * step, y1 - y0, d.y * step)), side = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
                const glm::quat q = glm::quat_cast(glm::mat3(f, glm::cross(side, f), side));
                pipes_.push_back({pipeModel_, {m.x, (y0 + y1) / 2, m.y}, {q.x, q.y, q.z, q.w}, kTeam[owner % 4], 1.04f});
            }
        };
        for (const Building& b : shown_) {
            if (const Building* o = shown(b.pipeTo)) lay(toMetres(b.pos), toMetres(o->pos), b.owner);
            if (!sim_.typeOf(b).atWater || sim_.typeOf(b).harbour) continue;
            const glm::vec2 c = toMetres(b.pos); // and one from every pump into the water
            const int far = sim_.data().water.pumpReach / kMetre + 8;
            glm::vec2 best(0); float least = 1e9f;
            for (int z = -far; z <= far; z += 2) for (int x = -far; x <= far; x += 2) {
                const glm::vec2 q = c + glm::vec2(x, z);
                if (const float m = glm::length(q - c); m < least && q.x > 1 && q.y > 1 && q.x < 1023 && q.y < 1023 && sim_.wetAt(toSim(q)) != Wet::Dry) { least = m; best = q; }
            }
            if (least < 1e8f) lay(c, best + glm::normalize(best - c + 0.01f) * 2.f, b.owner);
        }
    }
    // Once the air can be breathed they sink into the ground. Whoever builds still sees where they run
    const float buried = city_.buried(double(sim_.tick()) + double(acc_ * kTicksPerSecond));
    if (buried < 1) for (ModelDraw m : pipes_) { m.pos.y -= 0.75f * buried; r.models.push_back(m); }
    else if (ghostOn_) for (const Building& b : shown_) if (const Building* o = shown(b.pipeTo); o && b.owner == me_) strip(r.decals, toMetres(b.pos), toMetres(o->pos), wide(sitePoint(b.pos), 0.3f, 2.f), {0.3f, 0.9f, 1.2f, 0.45f});
    // Loads on the rovers' roofs
    for (size_t i = 0; i < views_.size(); i++) {
        const Work& w = sim_.units()[i].work;
        if (!w.cargo || !views_[i].seen || sim_.flies(sim_.units()[i])) continue;
        const View& v = views_[i];
        r.models.push_back({depositModel_[w.cargoKind], cargoSpot(v), {v.rot.x, v.rot.y, v.rot.z, v.rot.w}, glm::vec3(1), (v.truck ? 1.3f : 1.f) * (0.10f + 0.10f * float(w.cargo) / float(sim_.data().colony.load)), 800, true, true});
    }
    drawFit(r);
    if (ghostOn_) {
        const BuildingType& t = sim_.data().buildings[placing_];
        const bool ok = check_.ok == Placing::Ok;
        const glm::vec3 color = ok ? glm::vec3(0.25f, 1.2f, 0.75f) : glm::vec3(1.5f, 0.22f, 0.12f);
        const glm::vec2 c = toMetres(check_.at);
        const glm::vec2 half = rf::halfOf(t, turn_);
        glm::vec3 p = sitePoint(check_.at);
        const int fine = t.airport || t.launch ? 10 : 1;          // on the highest point, as it will stand
        for (int a = -fine; a <= fine; a++) for (int b = -fine; b <= fine; b++) if (fine > 1 || (a && b)) p.y = std::max(p.y, ground_.height(c.x + float(a) / float(fine) * half.x, c.y + float(b) / float(fine) * half.y));
        const Jetty jetty = t.harbour ? jettyAt(check_.at, placing_) : Jetty{};
        if (t.harbour && ok) drawJetty(r.models, jetty, p.y + 0.3f, color, true);
        r.models.push_back({isHome(t) ? homeModel_[size_t(City::style(check_.at))] : modernOf(t) >= 0 ? modernModel_[size_t(modernOf(t))] : buildingModel_[placing_], p, turned(jetty.length ? jetty.turn() : turn_), color, 1, 800, true, false, true});
        outline(r.decals, c, half, wide(p, 0.25f, 2.5f), glm::vec4(color, 0.9f));
        const Building* near = nullptr;
        for (const Building& b : sim_.buildings()) if (b.owner == me_ && !b.camp()) if (!near || dist2(b.pos, check_.at) < dist2(near->pos, check_.at)) near = &b;
        if (near && check_.ok != Placing::TooFar && (!t.dropOff || dist(near->pos, check_.at) <= sim_.data().colony.pipeRange)) strip(r.decals, c, toMetres(near->pos), wide(p, 0.35f, 2.5f), glm::vec4(color, 0.6f));
    }
}

// ---- interface --------------------------------------------------------------------
std::string Game::workText(const Unit& u) const {
    const Work& w = u.work;
    if (w.boarding) return "Waiting for the crew to get in";
    const std::string load = w.cargo ? ", " + num(w.cargo) + " " + kLower[w.cargoKind] + " on board" : "";
    if (w.job == Job::Build) { const Building* b = sim_.findBuilding(w.building); return (w.phase == Phase::Load ? "Building: " : "Driving to build: ") + (b ? nameOf(sim_.typeOf(*b)) : "") + load; }
    if (w.job == Job::Haul) {
        const Building* b = sim_.findBuilding(w.building);
        const std::string who = b ? colonyName(b->owner) : "";
        return w.phase == Phase::Go ? std::string("Fetching ") + kLower[w.cargoKind] + " for " + who : w.phase == Phase::Load ? std::string("Loading ") + kLower[w.cargoKind] + " for " + who
             : w.phase == Phase::Home ? "Bringing " + who + " " + num(w.cargo) + " " + kLower[w.cargoKind] : "Unloading for " + who;
    }
    if (!w.deposit && !w.cargo) return "Driving home";
    const Deposit* d = sim_.findDeposit(w.deposit);
    const std::string kind = d ? kLower[d->kind] : "";
    if (w.phase == Phase::Unload && w.timer > 0 && sim_.colony(u.owner).whole(w.cargoKind) >= sim_.colony(u.owner).capacity) return "Waiting: the stores are full of " + std::string(kLower[w.cargoKind]);
    if (sim_.flies(u)) return (u.grounded ? "Down until the storm is over" : w.phase == Phase::Go ? "Flying to the " + kind : w.phase == Phase::Load ? "Winching up " + kind : w.phase == Phase::Home ? "Bringing it home" : "Unloading") + load;
    return (w.phase == Phase::Go ? "Driving to the " + kind : w.phase == Phase::Load ? "Crew is gathering " + kind : w.phase == Phase::Home ? "Bringing it home" : "Unloading") + load;
}

static std::string stateText(const Building& b, const Sim& sim, bool& bad) {
    const BuildingType& t = sim.typeOf(b);
    const Colony& c = sim.colony(b.owner);
    bad = true;
    switch (b.running) {
    case Running::Site: break;
    case Running::Cut: return "Cut off: no pipe reaches it";
    case Running::NoCrew: return "Needs " + num(t.crew + (sim.harbour(b.id) ? sim.harbour(b.id)->boats : 0)) + " free people";
    case Running::NoInput: for (size_t r = 0; r < kResources; r++) if (t.use[r]) return std::string("Needs ") + kLower[r]; return "Needs supplies";
    case Running::Saving: bad = false; return "Waiting: leaves you " + num(t.use[Ice] ? sim.data().colony.saveIce : sim.soilKept(b.owner)) + (t.use[Ice] ? " ice" : " regolith");
    case Running::Resting: bad = false; return t.arrivePct ? "Resting: people come by plane now" : t.terraform ? "Shut down: its work is done" : t.lab ? "Ready for research" : t.harbour ? "Ready to build a boat" : t.drones ? "Ready to build a drone" : "Ready to build a rover";
    case Running::Full: bad = false; return t.oxygenMake ? "Waiting: the tanks are full" : "Waiting: the stores are full";
    case Running::Empty: return "The deposit is used up";
    case Running::Working:
        if (t.powerUse && c.speed <= 0) return "No power";
        if (t.powerUse && c.speed < 1000) return "Low power: runs at " + num(c.speed / 10) + "%";
        bad = false;
        if (t.lab && c.tech >= 0) return "Studying: " + sim.data().techs[size_t(c.tech)].name;
        if (const Airfield* f = sim.airfield(b.id)) {
            const i32 flight = sim.data().colony.flightTicks, left = (f->left(flight) + kTicksPerSecond - 1) / kTicksPerSecond;
            if (f->coming) return std::string(f->coming == CargoFlight ? "A cargo plane is unloaded in " : "A plane with people is here in ") + num(left) + " s";
            if (sim.grounded()) return sim.storm() ? "Planes wait until the dust storm is over" : "Planes wait until the thunder is over";
            return std::string(f->cargoNext(flight) ? "Next: cargo in " : "Next: people in ") + num(left) + " s";
        }
        if (t.harbour && b.queue) return "Building a boat, " + num(i64(b.timer) / (sim.data().colony.boatTicks * 10)) + "%" + (b.queue > 1 ? ", " + num(b.queue - 1) + " waiting" : "");
        if (t.harbour) return sim.storm() ? "In harbour until the dust storm is over" : sim.thunder() ? "In harbour until the thunder is over" : "Fishing";
        if (t.garage) return "Building a rover, " + num(i64(b.timer) / (sim.data().colony.roverTicks * 10)) + "%" + (b.queue > 1 ? ", " + num(b.queue - 1) + " waiting" : "");
        if (t.drones) return "Building a drone, " + num(i64(b.timer) / (sim.data().colony.droneTicks * 10)) + "%" + (b.queue > 1 ? ", " + num(b.queue - 1) + " waiting" : "");
        if (t.solar && !sim.sunlight()) return "Waiting for the sun";
        if (b.camp()) return "Field camp: needs no pipe";
        if (b.boost) return "Overdrive: twice the air";
        return t.powerUse ? "Working" : "Ready";
    }
    bad = b.hurt;
    if (b.hurt) return "Damaged by a meteor, " + num(i64(b.progress) / std::max(1, t.buildTicks)) + "% whole";
    return "Under construction, " + num(i64(b.progress) / std::max(1, t.buildTicks)) + "%";
}

float Game::drawSiteCard(UiCanvas& ui) {
    const float s = uiScale(), pad = 16 * s;
    const Building* b = shown(building_);
    const Deposit* d = sim_.findDeposit(deposit_);
    if (!sel_.ids().empty() || (!b && !d)) return 0;
    // As high as it has to be: name, state, what it does, and buttons if there are any
    const float w = 300 * s, x = pad, ic = 46 * s, tx = x + ic + 12 * s;
    std::vector<std::string> lines;
    if (b && b->owner == me_) for (const std::string& f : b->done && sim_.typeOf(*b).harbour ? boatFacts(*b) : b->done && sim_.typeOf(*b).airport ? flightFacts(*b) : factsOf(sim_.typeOf(*b), b->done ? b->fit : 0, b)) {
        const std::string next = lines.empty() ? f : lines.back() + " · " + f;
        if (lines.empty() || ui.textWidth(12.5f * s, next) > w - ic - 22 * s) lines.push_back(f); else lines.back() = next;
    }
    if (const std::string f = b && b->owner == me_ && b->done ? besideText(*b) : ""; !f.empty()) lines.insert(lines.begin(), f);
    const bool keys = b && b->owner == me_ && b->type != 0;
    const auto over = [&](const Rect& q) { return mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h; };
    const bool ship = b && b->done && sim_.typeOf(*b).launch && (b->owner == me_ || sim_.team());
    const std::vector<ShipLine> cargo = ship ? shipLines() : std::vector<ShipLine>{};
    if (ship) { lines.clear(); for (const ShipLine& l : cargo) lines.push_back(l.text); }
    const bool give = b && !ship && partners(b->id);
    if (give) { const Colony& c = sim_.colony(b->owner); lines = {"They have " + num(c.whole(Ice)) + " ice · " + num(c.whole(Regolith)) + " regolith · " + num(c.whole(Metals)) + " metals"}; }
    const float h = (54 + 15 * float(lines.size()) + (keys || give || ship ? 26 : 0)) * s, y = size_.y - pad - h;
    ui.panel(x, y, w, h, s, 0.90f, kAccent, true);
    panels_.push_back({x, y, w, h});
    if (d) {
        ui.icon(IIce + int(d->kind), x + 10 * s, y + 5 * s, ic);
        ui.text(tx, y + 8 * s, 17 * s, kText, std::string(kNames[d->kind]) + " deposit");
        ui.text(tx, y + 30 * s, 13.5f * s, kDim, num(depositSeen_[size_t(d - sim_.deposits().data())].first) + " of " + num(d->full) + (sim_.visible(me_, d->pos) ? " left" : " left when last seen") + (sim_.loadPct(*d) > 100 ? " · big loads" : sim_.loadPct(*d) < 100 ? " · small loads" : ""));
        infoDot(ui, x + w - 15 * s, y + 16 * s, InfoIce + int(d->kind));
        return h;
    }
    const BuildingType& t = sim_.typeOf(*b);
    ui.icon(iconOf(t), x + 10 * s, y + 5 * s, ic);
    ui.text(tx, y + 8 * s, 17 * s, kText, pit(*b) ? "Open pit" : nameOf(t));
    infoDot(ui, x + w - 15 * s, y + 16 * s, InfoBuilding + int(b->type));
    if (ship) {
        const std::string now = shipSays(sim_, me_);
        const ShipFlow flow = sim_.colony(me_).ship;
        ui.text(tx, y + 30 * s, std::min(13.5f * s, 13.5f * s * (x + w - 12 * s - tx) / std::max(1.f, ui.textWidth(13.5f * s, now))), flow == ShipIdle || flow == ShipShort ? kBad : kAccent, now);
        for (size_t i = 0; i < cargo.size(); i++) {
            const float ly = y + (48 + 15 * float(i)) * s;
            float lx = tx;
            if (!cargo[i].who.empty()) lx += ui.text(lx, ly, 12.5f * s, cargo[i].color, cargo[i].who) + 6 * s;
            ui.text(lx, ly, std::min(12.5f * s, 12.5f * s * (x + w - 10 * s - lx) / std::max(1.f, ui.textWidth(12.5f * s, cargo[i].text))), kDim, cargo[i].text);
        }
        if (sim_.ownStage(sim_.colony(me_)) < ShipCrew || sim_.colony(me_).sent < sim_.crewShare(me_)) {
            const bool rests = sim_.colony(me_).shipRest;
            const std::string label = rests ? "Go on supplying" : "Pause";
            const Rect e{x + 13 * s, y + h - 26 * s, ui.textWidth(13 * s, label) + 16 * s, 20 * s};
            ui.button(e.x, e.y, e.w, e.h, s, rests ? rgba(0x1f7a62, 0.95f) : rgba(0x2b1b15, 0.95f), over(e));
            ui.text(e.x + 8 * s, e.y + 3 * s, 13 * s, kText, label);
            buttons_.push_back({e, ShipRest});
        } else if (const Sim::Launch now = sim_.canLaunch(me_); now == Sim::Launch::Ok || now == Sim::Launch::Gone) {
            const bool gone = now == Sim::Launch::Gone;
            const std::string label = gone ? "Fly it once more" : "Launch the ship";
            const Rect e{x + 13 * s, y + h - 26 * s, ui.textWidth(13 * s, label) + 16 * s, 20 * s};
            ui.button(e.x, e.y, e.w, e.h, s, gone ? rgba(0x2b1b15, 0.95f) : rgba(0x1f7a62, 0.95f), over(e));
            ui.text(e.x + 8 * s, e.y + 3 * s, 13 * s, kText, label);
            buttons_.push_back({e, gone ? int(ShipAgain) : int(ShipLaunch)});
        }
        if (b->owner != me_) return h;
    }
    if (b->owner != me_ && sim_.team()) { // partners have no secrets
        const float after = tx + ui.text(tx, y + 30 * s, 13.5f * s, rgba(kTeamUi[b->owner % 4]), colonyName(b->owner));
        bool bad = false;
        const std::string st = "  ·  " + word(stateText(*b, sim_, bad));
        ui.text(after, y + 30 * s, std::min(13.5f * s, 13.5f * s * (x + w - 12 * s - after) / std::max(1.f, ui.textWidth(13.5f * s, st))), bad ? kBad : kDim, st);
        ui.text(tx, y + 48 * s, std::min(12.5f * s, 12.5f * s * (x + w - 10 * s - tx) / std::max(1.f, ui.textWidth(12.5f * s, lines[0]))), kDim, lines[0]);
        ui.text(x + 10 * s, y + h - 22.5f * s, 12.5f * s, kDim, "Send a load:");
        float cx = x + 88 * s;
        for (size_t r = 0; r < kResources; r++) { // one rover each time
            const Rect e{cx, y + h - 26 * s, (r == 1 ? 76 : r ? 68 : 54) * s, 20 * s};
            const bool some = sim_.colony(me_).whole(Resource(r)) > 0;
            ui.button(e.x, e.y, e.w, e.h, s, some ? rgba(0x1f7a62, 0.95f) : rgba(0x2b1b15, 0.95f), over(e));
            ui.icon(IIce + int(r), e.x + 2 * s, e.y + 2 * s, 16 * s);
            ui.text(e.x + 20 * s, e.y + 3.5f * s, 12 * s, some ? kText : kDim, kNames[r]);
            buttons_.push_back({e, Send0 + int(r)});
            cx += e.w + 3 * s;
        }
        return h;
    }
    if (b->owner != me_) { // rivals keep the rest to themselves
        const float after = tx + ui.text(tx, y + 30 * s, 13.5f * s, rgba(kTeamUi[b->owner % 4]), colonyName(b->owner));
        ui.text(after, y + 30 * s, 13.5f * s, kDim, !sim_.visible(me_, b->pos) ? " · as last seen" : b->done ? " · in use" : " · under construction");
        return h;
    }
    bool bad = false;
    const std::string st = word(stateText(*b, sim_, bad));
    if (!ship) {
    const float fit = std::min(1.f, (w - ic - 22 * s) / std::max(1.f, ui.textWidth(13.5f * s, st)));
    ui.text(tx, y + 30 * s, 13.5f * s * fit, bad ? kBad : kAccent, st);
    for (size_t i = 0; i < lines.size(); i++) ui.text(tx, y + (48 + 15 * float(i)) * s, 12.5f * s, kDim, lines[i]);
    }
    if (keys) {
        const Rect q{x + w - 88 * s, y + h - 26 * s, 80 * s, 20 * s};
        ui.button(q.x, q.y, q.w, q.h, s, rgba(0x6b2a1c, 0.92f), over(q));
        const std::string label = b->progress ? "Take down" : "Cancel";
        ui.text(q.x + (q.w - ui.textWidth(13 * s, label)) / 2, q.y + 3 * s, 13 * s, kText, label);
        buttons_.push_back({q, TakeDown});
        const auto extra = [&](const std::string& text, int action, float width) {
            const Rect e{x + w - 94 * s - width, y + h - 26 * s, width, 20 * s};
            ui.button(e.x, e.y, e.w, e.h, s, rgba(0x1f7a62, 0.95f), over(e));
            ui.text(e.x + 8 * s, e.y + 3 * s, 13 * s, kText, text);
            buttons_.push_back({e, action});
            return e.x + 8 * s + ui.textWidth(13 * s, text);
        };
        if ((t.garage || t.drones || t.harbour) && b->done) {
            float ex = extra(t.harbour ? "Build boat" : t.drones ? "Build drone" : word("Build rover"), Train, 158 * s) + 6 * s;
            const Amounts& cost = t.harbour ? sim_.data().colony.boatCost : t.drones ? sim_.data().colony.droneCost : sim_.data().colony.roverCost;
            for (size_t r = 0; r < kResources; r++) if (cost[r]) { ui.icon(IIce + int(r), ex, y + h - 25 * s, 16 * s); ex += 17 * s + ui.text(ex + 17 * s, y + h - 23 * s, 12.5f * s, sim_.colony(me_).whole(Resource(r)) >= cost[r] ? kText : kBad, num(cost[r])) + 4 * s; }
        }
        if (const Airfield* f = b->done ? sim_.airfield(b->id) : nullptr) { // what the cargo planes bring
            float cx = x + 8 * s;
            for (size_t r = 0; r < kResources; r++) {
                const float cw = (r == 1 ? 72 : 60) * s;
                const Rect e{cx, y + h - 26 * s, cw, 20 * s};
                const bool on = f->cargo == r;
                ui.button(e.x, e.y, e.w, e.h, s, on ? rgba(0x2a8a6e, 0.98f) : rgba(0x2b1b15, 0.95f), false);
                if (on) ui.rect(e.x, e.y + e.h - 2 * s, e.w, 2 * s, kAccent);
                ui.icon(IIce + int(r), e.x + 2 * s, e.y + 2 * s, 16 * s);
                ui.text(e.x + 19 * s, e.y + 3.5f * s, 12 * s, on ? kText : kDim, kNames[r]);
                buttons_.push_back({e, Cargo0 + int(r)});
                cx += cw + 3 * s;
            }
        }
        if (t.lab && b->done) extra("Choose research (T)", Progress, 146 * s);
        if (t.terraform && b->done && !sim_.breathable() && sim_.skill(me_, POverdrive)) extra(b->boost ? "Overdrive off" : "Overdrive on", Boost, 112 * s);
    }
    return h;
}

void Game::buildBaseUi(UiCanvas& ui) {
    const float s = uiScale(), pad = 16 * s, bar = barHeight();
    trayTop_ = size_.y - 70 * s;
    const Colony& c = sim_.colony(me_);
    const auto& types = sim_.data().buildings;

    // Labels over buildings in the world: progress, or why it stands still
    for (const Building& b : sim_.buildings()) {
        if (b.owner != me_) continue;
        const BuildingType& t = sim_.typeOf(b);
        glm::vec2 q;
        const glm::vec3 at = sitePoint(b.pos) + glm::vec3(0, topOf(b) + 1.2f, 0);
        if (!cam_.visible(at, 1) || !cam_.project(at, q)) continue;
        bool bad = false;
        const std::string st = word(stateText(b, sim_, bad));
        if (!b.done) {
            const float w = 74 * s, k = float(b.progress) / float(std::max(1, t.buildTicks * 100));
            ui.panel(q.x - w / 2, q.y - 8 * s, w, 8 * s, s, 0.90f);
            ui.rect(q.x - w / 2 + 1.5f * s, q.y - 6.5f * s, (w - 3 * s) * k, 5 * s, b.hurt ? kWarn : kAccent);
            if (b.hurt) {
                const std::string l = "Damaged: needs repair";
                const float lw = ui.textWidth(13 * s, l) + 14 * s;
                ui.rect(q.x - lw / 2, q.y - 31 * s, lw, 21 * s, rgba(0x3a120b, 0.85f));
                ui.text(q.x - lw / 2 + 7 * s, q.y - 28 * s, 13 * s, kWarn, l);
            }
        } else if (bad && t.powerUse && c.speed < 1000 && b.running == Running::Working) { // the bar at the top says how much is missing
            if (cam_.dist > 230) continue;
            disc(ui, {q.x, q.y - 14 * s}, 13 * s, rgba(0x3a120b, 0.9f));
            ui.icon(IPower, q.x - 9 * s, q.y - 23 * s, 18 * s, 1, 0xff8a70);
        } else if (bad && cam_.dist < 230) {
            const float w = ui.textWidth(13 * s, st) + 14 * s;
            ui.rect(q.x - w / 2, q.y - 22 * s, w, 21 * s, rgba(0x3a120b, 0.85f));
            ui.text(q.x - w / 2 + 7 * s, q.y - 19 * s, 13 * s, kBad, st);
        }
    }

    drawFitLabels(ui);

    // Supplies
    ui.shadow(-20 * s, -20 * s, size_.x + 40 * s, bar + 20 * s, 0, 14 * s, 0.36f);
    ui.box(-20 * s, -20 * s, size_.x + 40 * s, bar + 20 * s, 0, rgba(0x2a211d, 0.93f), rgba(0x15100f, 0.93f));
    ui.rect(0, bar - 1.2f * s, size_.x, 1.2f * s, rgba(0xffe9d8, 0.16f));
    panels_.push_back({0, 0, size_.x, bar});
    int idle = 0;
    for (const Unit& u : sim_.units()) idle += u.owner == me_ && u.state == UnitState::Idle && u.work.job == Job::None;
    const int net = c.oxygenMake - c.oxygenUse;
    struct Item { int icon; std::string big, small; uint32_t color; };
    std::vector<Item> items;
    for (size_t r = 0; r < kResources; r++) items.push_back({IIce + int(r), num(c.whole(Resource(r))), c.whole(Resource(r)) * 10 >= c.capacity * 8 ? "max " + num(c.capacity) : std::string(kNames[r]), c.whole(Resource(r)) >= c.capacity ? kWarn : kText});
    const int stored = c.energyCapacity ? int(c.energy * 100 / c.energyCapacity) : 0;
    const bool drain = c.powerUse > c.powerMake;
    items.push_back({IPower, num(c.powerUse) + " / " + num(c.powerMake) + " kW", c.speed < 1000 ? "Short: runs at " + num(c.speed / 10) + "%" : c.energyCapacity ? "Batteries " + num(stored) + "%" : "Used / made", c.speed < 1000 ? kBad : drain ? kWarn : kText});
    if (sim_.breathable()) items.push_back({IOxygen, "Free", "Oxygen", kText});
    else items.push_back({IOxygen, num(c.wholeOxygen()) + "  " + (net >= 0 ? "+" : "-") + num(std::abs(net)) + "/min", std::string("Oxygen"), c.wholeOxygen() == 0 && c.people ? kBad : net < 0 && c.wholeOxygen() * 60 < -net * 120 ? kWarn : kText});
    const int fed = c.foodMake - c.foodUse;
    items.push_back({IFood, num(c.wholeFood()) + "  " + (fed >= 0 ? "+" : "-") + num(std::abs(fed)) + "/min", std::string("Food"), c.people && !c.wholeFood() ? kBad : fed < 0 && c.wholeFood() * 60 < -fed * 180 ? kWarn : kText});
    items.push_back({IPeople, num(c.people) + " / " + num(c.housing), c.waits ? c.waits == CSchool ? "School?" : c.waits == CClinic ? "Clinic?" : "New food?" : c.crew ? num(c.crew) + " working" : "People", c.waits ? kWarn : kText});
    items.push_back({IRover, num(idle), "Idle", idle ? kWarn : kText});
    const SkyParams& sky = sim_.data().sky;
    if (sky.dayTicks) {
        const int t = sim_.timeOfDay() / kTicksPerSecond, set = sky.sunTicks / kTicksPerSecond, day = sky.dayTicks / kTicksPerSecond;
        const u32 now = sim_.tick(), from = sim_.weather().from;
        const bool soon = !sim_.storm() && from > now && from - now <= u32(sky.warning);
        if (sim_.raining()) items.push_back({IRain, "Day " + num(1 + (i64(sim_.tick()) + sky.startTicks) / sky.dayTicks), (sim_.thunder() ? "Thunder: " : "Rain: ") + num((sim_.shower().to - now) / kTicksPerSecond) + " s", kText});
        else items.push_back({sim_.storm() ? IStorm : sim_.night() ? IMoon : ISun, "Day " + num(1 + (i64(sim_.tick()) + sky.startTicks) / sky.dayTicks),
            sim_.storm() ? "Storm: " + num((sim_.weather().to - now) / kTicksPerSecond) + " s" : soon ? "Storm in " + num((from - now) / kTicksPerSecond) + " s" : sim_.night() ? "Sunrise " + colon(day - t) : "Sunset " + colon(set - t),
            sim_.storm() || soon ? kWarn : kText});
    }
    if (!sim_.data().ages.empty()) items.push_back({IAge, sim_.data().ages[c.age].name, c.advancing ? "Next in " + num((c.advancing + kTicksPerSecond - 1) / kTicksPerSecond) + " s" : c.tech >= 0 ? "Studying" : "Research (T)", progress_ || sim_.canAdvance(me_) == Sim::Blocked::No ? kAccent : kText});
    const auto wideOf = [](int icon) { return icon <= 9 ? 88.f : icon == IPower ? 128.f : icon == IOxygen || icon == IFood ? 126.f : icon == IPeople ? 98.f : icon == IRover ? 68.f : icon == IAge ? 118.f : 116.f; };
    float all = 0;
    for (const Item& i : items) all += wideOf(i.icon);
    const float k = std::min(1.f, (size_.x - 2 * pad - 70 * s) / (all * s));
    drawSpeaker(ui, size_.x - pad - 44 * s, bar / 2, s);
    drawMenuButton(ui, size_.x - pad - 8 * s, bar / 2, s);
    for (Item& i : items) i.small = word(i.small);
    float small = std::min(11.8f, 14.5f * k); // points; smaller only as far as the longest text needs
    for (const Item& i : items) small = std::min(small, 13 * (wideOf(i.icon) - 38) * k / std::max(1.f, ui.textWidth(13, i.small)));
    float x = pad;
    for (size_t i = 0; i < items.size(); i++) {
        const float w = wideOf(items[i].icon) * s * k, ic = 28 * s * k, z = s * k;
        if (items[i].icon == IRain) plantGlyph(ui, kRainCloud, x, (bar - ic) / 2, ic, 1); else ui.icon(items[i].icon == IRover && city_.open() ? 43 : items[i].icon, x, (bar - ic) / 2, ic);
        ui.text(x + ic + 5 * z, 4.5f * s, 16.5f * z, items[i].color, items[i].big);
        ui.text(x + ic + 5 * z, 23.5f * s, small * s, kDim, items[i].small);
        if (items[i].icon == IRover) buttons_.push_back({{x, 0, w, bar}, IdleRovers});
        if (items[i].icon == IAge) buttons_.push_back({{x, 0, w, bar}, Progress});
        const int topic = items[i].icon <= IIce + 2 ? InfoIce + items[i].icon - IIce : items[i].icon == IPower ? InfoPower : items[i].icon == IOxygen ? InfoOxygen : items[i].icon == IFood ? InfoFood : items[i].icon == IPeople ? InfoPeople : items[i].icon == IRover || items[i].icon == IAge ? 0 : InfoSky;
        if (topic) { // the whole item opens its card
            const bool in = mouse_.x >= x && mouse_.x < x + w - 6 * z && mouse_.y >= 0 && mouse_.y < bar;
            if (in || info_ == topic) ui.rect(x - 4 * z, bar - 4 * s, w - 6 * z, 2.5f * s, kAccent);
            buttons_.push_back({{x, 0, w - 6 * z, bar}, topic});
        }
        x += w;
    }

    // Warnings and news, top left
    drawMeteorLabel(ui);
    float y = bar + 12 * s + (showStats ? 100 * s : 0);
    const bool chapter = !card_.title.empty(); // one card at a time: first the chapter, then the ship
    if (!dawn_ || chapter) y += drawGuide(ui, y);
    if ((!dawn_ || !chapter) && !(goalList_ && !mapWide())) y += drawWindow(ui, y);
    const auto note = [&](const std::string& said, uint32_t color, float a) {
        const std::string t = word(said);
        const Rect map = mapFrame(); // in a narrow window the small map is on this side: step round it
        const float w = ui.textWidth(13.5f * s, t) + 20 * s, x0 = map.w > 0 && !mapWide() && y + 26 * s > map.y ? map.x + map.w + 10 * s : pad;
        ui.panel(x0, y, w, 23 * s, s, 0.86f * a, (color & 0xffffff) | uint32_t(float(color >> 24) * a) << 24, true);
        ui.text(x0 + 11 * s, y + 4 * s, 13.5f * s, (color == kEdge ? rgba(0xf6ece4, a) : (color & 0xffffff) | uint32_t(a * 255) << 24), t);
        y += 26 * s;
    };
    // A greenhouse may pause for a few seconds and go on: the warning stays meanwhile
    const auto hold = [&](int i, const std::string& t, uint32_t color) {
        Held& h = held_[i];
        if (!t.empty()) h = {t, color, time_ + (i == 2 ? 0.8f : i ? 4.f : 15.f)}; // batteries that charge again are soon seen to
        else if (time_ > h.until) h.text.clear();
        if (!h.text.empty()) note(h.text, h.color, 1);
    };
    std::string air; uint32_t airColor = kWarn;
    if (c.people && net < 0) {
        const int left = c.wholeOxygen() * 60 / -net;
        if (c.oxygen <= 0) air = "No oxygen! People die unless a greenhouse runs", airColor = kBad;
        else if (left < 240) air = "Oxygen lasts " + (left >= 60 ? num(left / 60) + " min " : std::string()) + num(left % 60) + " s. Build a greenhouse", airColor = left < 90 ? kBad : kWarn;
    }
    if (sim_.breathable()) held_[0].text.clear(); // no longer true
    hold(0, air, airColor);
    if (c.people) {
        if (c.lack[NWater]) note("No water! People drink melted ice: bring some in", kBad, 1);
        if (c.lack[NFood]) note("No food! A greenhouse grows it", kBad, 1);
        if (c.lack[NWarmth]) note("Homes are freezing! They need power at night: batteries, or fewer users", kBad, 1);
        const int lasts = c.powerUse > c.powerMake && c.speed == 1000 ? int(c.energy / 1000 / (c.powerUse - c.powerMake) / kTicksPerSecond) : 999;
        hold(1, lasts < 60 ? "Batteries run out in " + num(lasts) + " s" : "", kWarn);
    }
    hold(2, waitsFor(sim_, me_), kWarn);
    for (size_t p = 0; p < sim_.players(); p++) if (const i32 held = sim_.colony(u8(p)).holding; held && sim_.result().how == Win::None) {
        const std::string left = clockText(std::max(0, sim_.data().match.holdTicks - held + kTicksPerSecond - 1) / kTicksPerSecond);
        note(p == me_ ? "You hold every key site" + std::string(sim_.players() > 1 ? " and win in " : ". Hold on for ") + left : colonyName(u8(p)) + " holds every key site and wins in " + left + ". Break its hold: send more rovers than it has to one of them", p == me_ ? kAccent : kBad, 1);
    }
    for (const Message& m : messages_) note(m.times > 1 ? m.text + " (" + num(m.times) + ")" : m.text, m.warn ? kWarn : kEdge, std::clamp(m.life() - m.age, 0.f, 1.f));

    if (progress_ && !sim_.data().ages.empty()) { drawProgress(ui); return; } // takes the place of the build menu
    if (dawnShown() && (dawnStop_ || !mapWide())) return; // the card has the player's whole attention, or there is no room for both
    // The buildings, bottom centre: one slim row of pictures, kept clear of the cards on both sides. What the mouse is over
    // is explained above it. It folds away to a button; B brings it back for as long as something is being chosen.
    const std::vector<u8> offer = onOffer();
    const size_t n = offer.size();
    const bool open = trayOpen(), airy = gardenShown();
    const float left = 300 * s + 2 * pad, right = mapWide() ? std::min(mapFrame().x, settings.map ? size_.x : size_.x - pad - 176 * s) - pad : size_.x - pad, room = right - left, fold = 20 * s, strip = airy ? 27 * s : 0;
    const bool named = float(n) * 74 * s + fold <= std::min(room, 620 * s); // while there are few, their names fit too
    const size_t rows = (room - fold) / float(std::max<size_t>(n, 1)) < 38 * s && n > 5 ? 2 : 1, across = std::max<size_t>(1, (n + rows - 1) / rows);
    const float least = airy ? (std::min(room, 400 * s) - fold) / float(across) : 0; // as wide as the line of the air above
    const float cw = std::min(std::max((named ? 74 : 46) * s, least), (room - fold) / float(across)), ch = named ? 62 * s : std::min(cw, 46 * s), build = 84 * s;
    const float w = std::min(room, open ? std::max(fold + cw * float(across), airy ? 400 * s : 0) : airy ? 400 * s + build : build), h = open ? ch * float(rows) + strip : std::max(strip, 27 * s);
    const float mx = std::max(left, std::min((size_.x - w) / 2, right - w)), my = size_.y - pad - h;
    ui.panel(mx, my, w, h, s, 0.90f, kEdge);
    panels_.push_back({mx, my, w, h});
    const auto inside = [&](const Rect& q) { return mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h; };
    const Rect flap = open ? Rect{mx, my + strip, fold, h - strip} : Rect{mx, my, build, h};
    const uint32_t mark = inside(flap) ? kAccent : kDim;
    if (inside(flap)) ui.rect(flap.x, flap.y, flap.w, flap.h, rgba(0xffffff, 0.10f));
    const glm::vec2 tip(flap.x + 10 * s, flap.y + flap.h / 2);
    for (float side : {-1.f, 1.f}) ui.line(tip + glm::vec2(4.5f * side, open ? -2.5f : 2.5f) * s, tip + glm::vec2(0, open ? 2.5f : -2.5f) * s, 2 * s, mark);
    const u8 wanted = guideBuilding();
    if (!open) {
        if (wanted) ui.frame(flap.x, flap.y, flap.w, flap.h, 2 * s, rgba(0x7dffd0, 0.55f + 0.45f * std::sin(time_ * 4))); // the next goal asks for one of them
        ui.text(flap.x + 20 * s, flap.y + 5.5f * s, 14 * s, kText, "Build");
        ui.rect(flap.x + 61 * s, flap.y + 6 * s, 15 * s, 15 * s, rgba(0xffffff, 0.14f));
        ui.text(flap.x + 65 * s, flap.y + 7 * s, 11.5f * s, kDim, "B");
    }
    buttons_.push_back({flap, Tray});
    size_t over = 0;
    for (size_t i = 1; open && i <= n; i++) {
        const u8 type = offer[i - 1];
        const BuildingType& t = types[type];
        const Rect q{mx + fold + float((i - 1) % across) * cw, my + strip + float((i - 1) / across) * ch, cw, ch};
        const bool in = inside(q);
        if (in) over = type;
        bool pay = true;
        const bool kit = sim_.kitFor(me_, type);
        for (size_t r = 0; r < kResources; r++) pay = pay && (practice_ || kit || c.whole(Resource(r)) >= t.cost[r]);
        if (placing_ == type) ui.button(q.x + s, q.y + s, cw - 2 * s, ch - 2 * s, s, rgba(0x7dffd0, 0.26f), true);
        else if (in) ui.button(q.x + s, q.y + s, cw - 2 * s, ch - 2 * s, s, rgba(0xffffff, 0.12f), false);
        const float ic = named ? 42 * s : ch - 5 * s;
        ui.icon(iconOf(t), q.x + (cw - ic) / 2, q.y + 2.5f * s, ic, pay ? 1.f : 0.42f);
        if (named) { const float z = std::min(11.5f * s, 11.5f * s * (cw - 4 * s) / ui.textWidth(11.5f * s, nameOf(t))); ui.text(q.x + (cw - ui.textWidth(z, nameOf(t))) / 2, q.y + 45 * s, z, pay ? kText : kDim, nameOf(t)); }
        if (kit) { const float bw = ui.textWidth(10.5f * s, "Free") + 6 * s; ui.rect(q.x + cw - bw - 2 * s, q.y + ch - 15 * s, bw, 13 * s, rgba(0x7dffd0, 0.95f)); ui.text(q.x + cw - bw + s, q.y + ch - 14.5f * s, 10.5f * s, rgba(0x10201a), "Free"); }
        if (type == wanted) ui.frame(q.x + s, q.y + s, cw - 2 * s, ch - 2 * s, 2 * s, rgba(0x7dffd0, 0.55f + 0.45f * std::sin(time_ * 4)));
        if (keys2_) { ui.rect(q.x + 2 * s, q.y + 2 * s, 14 * s, 15 * s, rgba(0x7dffd0, 0.95f)); ui.text(q.x + 5.5f * s, q.y + 3 * s, 12 * s, rgba(0x10201a), i <= std::size(kMenuKeys) ? kMenuKeys[i - 1].label : ""); }
        buttons_.push_back({q, int(type)});
        cornerDot(ui, q, InfoBuilding + int(type), in);
    }
    if (airy) drawGarden(ui, open ? mx : mx + build, my, open ? w : w - build);
    trayTop_ = my;
    std::string hint = gardenHint();
    if (over) hint.clear();
    else if (placing_) {
        hint = nameOf(types[placing_]) + (types[placing_].launch ? ": needs a large, fairly level place · R turns it · Esc cancels" : types[placing_].airport ? ": needs a long, fairly level place · R turns it · Esc cancels" : types[placing_].harbour ? ": click to place · it turns to the water by itself · Esc cancels" : ": click to place · R turns it · Esc cancels");
        if (ghostOn_ && check_.ok == Placing::Ok && sim_.holdsLake(placing_, check_.at, turn_)) hint = "Low ground: a lake would gather here. It stays lower for as long as you build here";
        else if (ghostOn_ && check_.ok == Placing::Ok) if (const std::string to = likesOf(types[placing_]); !to.empty() && !fit_.pct && !fit_.noise) hint = nameOf(types[placing_]) + ": " + gainOf(types[placing_], types[placing_].likesPct) + " beside " + to + (types[placing_].quiet ? ", away from noise" : "");
    } else if (keys2_) hint = "Press the key in the corner of a picture to choose a building";
    else if (!sel_.ids().empty() && hoverDeposit_) hint = std::string("Right-click to gather ") + kLower[sim_.findDeposit(hoverDeposit_)->kind];
    else if (!sel_.ids().empty() && mine(hoverBuilding_) && !mine(hoverBuilding_)->done) hint = !sim_.skill(me_, PFlyers) && dronesIn(sel_.ids()) == int(sel_.ids().size()) ? "Drones cannot build: send rovers" : mine(hoverBuilding_)->hurt ? "Right-click to repair" : "Right-click to help build";
    else if (!sel_.ids().empty() && mine(hoverBuilding_) && sim_.typeOf(*mine(hoverBuilding_)).dropOff) {
        for (UnitId id : sel_.ids()) if (sim_.find(id)->work.cargo) { hint = "Right-click to unload here"; break; }
    }
    else if (const Building* p = !sel_.ids().empty() ? partners(hoverBuilding_) : nullptr; p && dronesIn(sel_.ids()) < int(sel_.ids().size())) {
        bool loaded = false;
        for (UnitId id : sel_.ids()) loaded = loaded || (!sim_.flies(*sim_.find(id)) && sim_.find(id)->work.cargo);
        hint = !p->done ? "Right-click to help " + colonyName(p->owner) + " build" : loaded && sim_.typeOf(*p).dropOff ? "Right-click to give this load to " + colonyName(p->owner) : "Click it to send supplies to " + colonyName(p->owner);
    }
    if (practice_ && hint.empty() && !over) hint = "Practice: everything is free and stands at once. Choose a building";
    bool bad = true;
    if (const std::string why = word(ghostOn_ && check_.ok != Placing::Ok ? reason(check_.ok, sim_, placing_, me_) : plantNote(bad)); !why.empty()) {
        const float wide = ui.textWidth(14.5f * s, why) + 18 * s, hx = std::min(mouse_.x + 18 * s, size_.x - wide - pad), hy = std::max(bar + 4 * s, mouse_.y - 34 * s);
        ui.panel(hx, hy, wide, 26 * s, s, 0.92f, bad ? kBad : 0);
        ui.text(hx + 9 * s, hy + 4.5f * s, 14.5f * s, bad ? kBad : kText, why);
    }
    const auto place = [&](float wide) { return std::clamp(mx + (w - wide) / 2, pad, std::max(pad, size_.x - pad - wide)); };
    if (over) { // name, price and purpose
        const BuildingType& t = types[over];
        const bool kit = sim_.kitFor(me_, u8(over));
        const std::string about = (kit ? "From Earth, free. " : "") + aboutOf(t) + (t.powerUse ? ". Uses " + num(t.powerUse) + " kW" : "");
        float need = ui.textWidth(16 * s, nameOf(t)) + 12 * s;
        for (size_t r = 0; r < kResources; r++) if (t.cost[r] && !kit) need += 24 * s + ui.textWidth(14 * s, num(t.cost[r]));
        const float tw = std::max(need, ui.textWidth(13.5f * s, about)) + 24 * s, th = 48 * s, tx = place(tw), ty = my - th - 4 * s;
        ui.panel(tx, ty, tw, th, s, 0.95f, kAccent);
        float cx = tx + 12 * s + ui.text(tx + 12 * s, ty + 6 * s, 16 * s, kText, nameOf(t)) + 12 * s;
        for (size_t r = 0; r < kResources; r++) if (t.cost[r] && !kit) { ui.icon(IIce + int(r), cx, ty + 7 * s, 17 * s); cx += 18 * s + ui.text(cx + 18 * s, ty + 7.5f * s, 14 * s, practice_ || c.whole(Resource(r)) >= t.cost[r] ? kDim : kBad, num(t.cost[r])) + 6 * s; }
        ui.text(tx + 12 * s, ty + 27 * s, 13.5f * s, kDim, about);
        trayTop_ = ty;
    } else if (!hint.empty()) {
        hint = word(hint);
        const float tw = ui.textWidth(13.5f * s, hint) + 20 * s, tx = place(tw);
        ui.panel(tx, my - 28 * s, tw, 24 * s, s, 0.90f);
        ui.text(tx + 10 * s, my - 24 * s, 13.5f * s, kText, hint);
        trayTop_ = my - 28 * s;
    }
}
bool Game::trayOpen() const { return settings.tray || keys2_; }

// Ages and research, one panel. Opened with T, the bar or a lab.
void Game::drawProgress(UiCanvas& ui) {
    const float s = uiScale(), pad = 16 * s, w = std::min(640 * s, size_.x - 2 * pad), y = barHeight() + 10 * s, in = 14 * s;
    const Colony& c = sim_.colony(me_);
    const auto& ages = sim_.data().ages; const auto& techs = sim_.data().techs;
    // Studies of the City age show once the air allows it, first; what is done then makes room for them
    std::vector<size_t> list;
    const bool open = sim_.breathable();
    int hidden = 0;
    // The forks come first, side by side. Those decided are one line of text, and of those to come only the next is shown
    std::string ways;
    size_t forks = 0;
    for (size_t i = 0, ahead = 0; i < techs.size(); i++) if (const int k = techs[i].closes; k > int(i)) {
        if (c.has(i) || c.has(size_t(k))) ways += (ways.empty() ? "" : ", ") + techs[c.has(i) ? i : size_t(k)].name;
        else if (techs[i].age <= c.age || ((open || !ages[size_t(techs[i].age)].air) && !ahead++)) { list.push_back(i); list.push_back(size_t(k)); forks++; }
    }
    for (int late = open; late >= 0; late--) for (size_t i = 0; i < techs.size(); i++) {
        if (techs[i].closes >= 0 || (techs[i].withdrawn && !c.has(i) && c.tech != int(i))) continue;
        if ((ages[size_t(techs[i].age)].air > 0) != (late > 0)) continue;
        if (open && !late && c.has(i)) hidden++;
        else if (!open || late || techs[i].effect != POxygen || c.tech == int(i)) list.push_back(i);
    }
    const float rows = float((list.size() + 1) / 2), rowH = std::min(50 * s, (size_.y - y - 134 * s) / std::max(1.f, rows)); // a small window and much to study: closer together
    const float h = 118 * s + rows * rowH + 8 * s, x = std::max(pad, rightEdge(y + h) - w);
    ui.panel(x, y, w, h, s, 0.95f, kEdge);
    panels_.push_back(progressRect_ = {x, y, w, h});
    const auto costs = [&](float cx, float cy, const Amounts& cost, float z) {
        for (size_t r = 0; r < kResources; r++) if (cost[r]) { ui.icon(IIce + int(r), cx, cy, 16 * z); cx += 17 * z + ui.text(cx + 17 * z, cy + 1.5f * z, 12.5f * z, c.whole(Resource(r)) >= cost[r] ? kDim : kBad, num(cost[r])) + 6 * z; }
        return cx;
    };
    const auto over = [&](const Rect& q) { return mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h; };
    ui.icon(IAge, x + in, y + 11 * s, 26 * s);
    ui.text(x + in + 34 * s, y + 12 * s, 19 * s, kText, "Age: " + ages[c.age].name);
    if (c.age + 1u < ages.size()) {
        const AgeType& a = ages[c.age + 1u];
        float tx = x + in;
        const auto want = [&](const std::string& t, bool ok) { tx += ui.text(tx, y + 43 * s, 13.5f * s, ok ? kAccent : kBad, t) + 16 * s; };
        tx += ui.text(tx, y + 43 * s, 13.5f * s, kDim, a.name + " needs") + 10 * s;
        if (a.air) want("air " + num(std::min(sim_.air(), a.air) / 10) + " / " + num(a.air / 10) + "%", sim_.air() >= a.air);
        want(num(c.buildings) + " / " + num(a.buildings) + " buildings", c.buildings >= a.buildings);
        want(num(sim_.crowdOf(me_, a)) + " / " + num(sim_.crowdFor(a)) + (sim_.team() && a.team ? " people together" : " people"), sim_.crowdOf(me_, a) >= sim_.crowdFor(a));
        if (a.techs) want(num(c.techCount()) + " / " + num(a.techs) + " studied", c.techCount() >= a.techs);
        if (!a.air) costs(tx, y + 41 * s, a.cost, s);
        else costs(x + in + ui.text(x + in, y + 65 * s, 13 * s, kDim, "and") + 8 * s, y + 63 * s, a.cost, s); // the line above is full
        std::string opens;
        for (const BuildingType& t : sim_.data().buildings) if (t.age == c.age + 1) opens += (opens.empty() ? "Opens: " : ", ") + nameOf(t);
        int studies = 0;
        for (const TechType& t : techs) studies += t.age == c.age + 1 && !t.withdrawn;
        if (opens.empty() || a.air) { if (opens.empty()) opens = "Opens: " + num(studies) + " new studies"; ui.text(x + w - in - ui.textWidth(13 * s, opens), y + 65 * s, 13 * s, kDim, opens); }
        else ui.text(x + in, y + 65 * s, 13 * s, kDim, opens);
        const Sim::Blocked b = sim_.canAdvance(me_);
        const std::string label = c.advancing ? "On the way: " + num((c.advancing + kTicksPerSecond - 1) / kTicksPerSecond) + " s" : "Advance to " + a.name;
        const float bw = ui.textWidth(14.5f * s, label) + 24 * s;
        const Rect q{x + w - in - bw, y + 10 * s, bw, 26 * s};
        ui.button(q.x, q.y, q.w, q.h, s, b == Sim::Blocked::No ? rgba(0x1f7a62, 0.95f) : rgba(0x3a322e, 0.9f), b == Sim::Blocked::No && over(q));
        if (c.advancing) ui.rect(q.x, q.y, q.w * (1 - float(c.advancing) / float(std::max(1, a.ticks))), q.h, rgba(0x1f7a62, 0.9f));
        ui.text(q.x + 12 * s, q.y + 5 * s, 14.5f * s, b == Sim::Blocked::No || c.advancing ? kText : kDim, label);
        buttons_.push_back({q, Advance});
    } else ui.text(x + in, y + 43 * s, 13.5f * s, kDim, "The last age. The whole planet lies ahead");
    ui.rect(x + in, y + 86 * s, w - 2 * in, 1 * s, kEdge);
    ui.icon(IResearch, x + in, y + 91 * s, 22 * s);
    const float said = ui.text(x + in + 28 * s, y + 93 * s, 15 * s, kText, "Research");
    bool why = false;
    const bool tight = rowH < 44 * s;            // one line for each; what it does is said above while the mouse is over it
    const float cw = (w - 2 * in - 8 * s) / 2;
    for (size_t k = 0; k < list.size(); k++) {
        const size_t i = list[k];
        const TechType& t = techs[i];
        const Rect q{x + in + float(k % 2) * (cw + 8 * s), y + 116 * s + float(k / 2) * rowH, cw, rowH - 5 * s};
        const Sim::Blocked b = sim_.canResearch(me_, i);
        const bool known = b == Sim::Blocked::Known, now = c.tech == int(i), can = b == Sim::Blocked::No;
        ui.button(q.x, q.y, q.w, q.h, s, known ? rgba(0x1f5c4c, 0.55f) : can ? rgba(0xffffff, 0.10f) : rgba(0xffffff, 0.035f), can && over(q));
        if (now) { const float done = std::clamp(float(c.techDone) / float(t.ticks) / 1000.f, 0.f, 1.f), z = q.w - 14 * s; const uint32_t rest = rgba(0xffffff, 0.14f), blue = rgba(0x73daff); ui.box(q.x + 7 * s, q.y + q.h - 5 * s, z, 3 * s, 1.5f * s, rest, rest); ui.box(q.x + 7 * s, q.y + q.h - 5 * s, std::max(3 * s, z * done), 3 * s, 1.5f * s, blue, blue); }
        if (can) ui.box(q.x + 3 * s, q.y + 7 * s, 2.5f * s, q.h - 14 * s, 1.2f * s, kAccent, kAccent);
        ui.text(q.x + 9 * s, q.y + 5 * s, 14.5f * s, known || can || now ? kText : kDim, t.name);
        const std::string about = word(t.about);
        if (!tight) ui.text(q.x + 9 * s, q.y + 25 * s, std::min(12 * s, 12 * s * (cw - (k / 2 < forks ? 24 : 14) * s) / std::max(1.f, ui.textWidth(12 * s, about))), kDim, about);
        if (known || now) { const std::string l = known ? "Done" : num(i64(c.techDone) / (t.ticks * 10)) + "%"; ui.text(q.x + q.w - 9 * s - ui.textWidth(13 * s, l), q.y + 6 * s, 13 * s, kAccent, l); }
        else if (b == Sim::Blocked::Age || b == Sim::Blocked::After) {
            const std::string l = blockedText(b, sim_, me_, t.cost, t.age, t.after);
            ui.text(q.x + q.w - (k / 2 < forks && !(k % 2) ? 17 : 9) * s - ui.textWidth(12 * s, l), q.y + 7 * s, 12 * s, kWarn, l);
        } else {
            float cwid = 0;
            for (size_t r = 0; r < kResources; r++) if (t.cost[r]) cwid += 23 * s + ui.textWidth(12.5f * s, num(t.cost[r]));
            costs(q.x + q.w - (k / 2 < forks && !(k % 2) ? 13 : 5) * s - cwid, q.y + 6 * s, t.cost, s);
        }
        buttons_.push_back({q, Study + int(i)});
        infoDot(ui, q.x + 9 * s + ui.textWidth(14.5f * s, t.name) + 14 * s, q.y + 14 * s, InfoTech + int(i), 0.8f);
        if (over(q) && !known && !now && !can) { // say why not
            why = true;
            ui.text(x + in + 110 * s, y + 95 * s, 13 * s, kWarn, word(t.name + ": " + blockedText(b, sim_, me_, t.cost, t.age, t.after)));
        } else if (over(q) && can && t.closes >= 0) {
            why = true;
            ui.text(x + in + 110 * s, y + 95 * s, 13 * s, kWarn, "Closes " + techs[size_t(t.closes)].name + " for the rest of the game");
        }
        if (tight && over(q) && !why) { why = true; ui.text(x + in + 110 * s, y + 95 * s, 13 * s, kText, about); }
        if (k % 2 && k / 2 < forks) { // one or the other
            const glm::vec2 m(q.x - 4 * s, q.y + q.h / 2);
            disc(ui, m, 12 * s, kWarn); disc(ui, m, 10.5f * s, rgba(0x2b1b15));
            ui.text(m.x - ui.textWidth(12.5f * s, "or") / 2, m.y - 8.5f * s, 12.5f * s, kWarn, "or");
        }
    }
    if (!ways.empty() && !why) { hidden = 0; ui.text(x + in + 28 * s + said + 12 * s, y + 95 * s, 13 * s, kDim, "Your way: " + ways); }
    if (hidden && !why) ui.text(x + in + 28 * s + said + 12 * s, y + 95 * s, 13 * s, kDim, num(hidden) + (hidden > 1 ? " earlier studies done" : " earlier study done"));
    if (c.tech < 0) for (size_t i = 0; i < 1; i++) if (sim_.canResearch(me_, i) == Sim::Blocked::NoLab) { const std::string l = word("Build a research lab first"); ui.text(x + w - in - ui.textWidth(13 * s, l), y + 95 * s, 13 * s, kWarn, l); }
}

int Game::buttonAt(glm::vec2 p) const { // the last one drawn is on top; an open card covers what lies under it
    const auto in = [&](const Rect& r) { return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h; };
    int hit = 0;
    for (size_t i = in(infoRect_) ? infoFirst_ : 0; i < buttons_.size(); i++) if (in(buttons_[i].r)) hit = buttons_[i].action;
    return hit;
}
glm::vec2 Game::buttonPoint(int action) const {
    for (const Button& b : buttons_) if (b.action == action) return glm::vec2(b.r.x + b.r.w / 2, b.r.y + b.r.h / 2) / density_;
    return {-1, -1};
}

float Game::demoBase(int count, bool lanes) { // lanes: blocks of 32 m with room for a road between them
    float longest = 0;
    quiet_ = true;
    const auto type = [&](const char* id) { for (size_t i = 0; i < sim_.data().buildings.size(); i++) if (sim_.data().buildings[i].id == id) return static_cast<u8>(i); return u8(0); };
    const auto place = [&](u8 t, Vec2i by) {
        for (i32 r = 0; r < 26; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : std::max(1, 2 * r)) {
            const Vec2i p{by.x + x * 4 * kMetre, by.y + y * 4 * kMetre};
            if (lanes) {
                const Vec2i at = sim_.snap(t, p), hall = sim_.buildings()[0].pos;
                const i32 h = sim_.data().buildings[t].size * kCellSize / 2, f = Sim::kFogCell;
                bool on = false;
                for (i32 k = (at.x - h) / f; k <= (at.x + h - 1) / f; k++) on = on || (k - hall.x / f + 500) % 5 == 3;
                for (i32 k = (at.y - h) / f; k <= (at.y + h - 1) / f; k++) on = on || (k - hall.y / f + 500) % 5 == 3;
                if (on) continue;
            }
            if (sim_.canPlace(me_, t, p) != Placing::Ok) continue;
            Command c; c.type = CommandType::Place; c.building = t; c.target = p; c.turn = static_cast<u8>((x + y) & 3);
            issue(c);
            const auto began = std::chrono::steady_clock::now();
            sim_.step();
            longest = std::max(longest, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
            tickViews(); readEvents();
            return;
        }
    };
    const Vec2i home = sim_.buildings()[0].pos;
    const Deposit* ice = nullptr;
    for (const Deposit& d : sim_.deposits()) if (d.kind == Ice && (!ice || dist2(d.pos, home) < dist2(ice->pos, home))) ice = &d;
    if (ice) {
        const Vec2i to = ice->pos;
        for (int i = 0; i < 5 && sim_.canPlace(me_, type("extractor"), to) == Placing::TooFar; i++) {
            const Building* from = &sim_.buildings()[0];
            for (const Building& b : sim_.buildings()) if (dist2(b.pos, to) < dist2(from->pos, to)) from = &b;
            const Vec2i d = normalize(to.x - from->pos.x, to.y - from->pos.y);
            place(type("solar"), {from->pos.x + d.x * 2, from->pos.y + d.y * 2});
        }
        place(type("extractor"), to);
    }
    static const char* const order[] = {"solar", "greenhouse", "dome", "battery", "garage", "lab", "solar", "refinery", "storage", "pad", "solar", "atmosphere", "dome", "solar", "dronepad"};
    for (int i = 0; int(sim_.buildings().size()) < count && i < count * 2; i++) place(type(order[size_t(i) % std::size(order)]), home);
    quiet_ = false;
    return longest;
}
void Game::showAirport() {
    for (int i = 0; i < 600 && !sim_.breathable(); i++) skip(1);
    u8 kind = 0; for (size_t i = 0; i < sim_.data().buildings.size(); i++) if (sim_.data().buildings[i].airport) kind = u8(i);
    const Vec2i home = sim_.buildings()[0].pos;
    for (i32 r = 6; r < 60; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) for (u8 turn = 0; turn < 2; turn++) {
        const Vec2i q = sim_.snap(kind, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
        if (q.x < 0 || q.y < 0 || q.x >= kWorldSize || q.y >= kWorldSize || sim_.canPlace(me_, kind, q, true, turn) != Placing::Ok || sim_.canPlace(me_, kind, q, false, turn) != Placing::Ok) continue;
        Command c; c.type = CommandType::Place; c.building = kind; c.target = q; c.turn = turn;
        issue(c); skip(2);
        cam_.lookAt(toMetres(q), 120, 0.55f);
        return;
    }
}
void Game::showShore() {
    const auto rises = [&] { int n = 0; for (u8 v : sim_.waterNow().lake) n += v; return n; };
    for (int i = 0; i < 900 && rises() < int(sim_.waterPlan().lakes().size()) * sim_.waterPlan().steps(); i++) skip(1);
    for (int i = 0; i < 100 && sim_.raining(); i++) skip(1);
    u8 marina = 0; for (size_t i = 0; i < sim_.data().buildings.size(); i++) if (sim_.data().buildings[i].harbour) marina = u8(i);
    const Vec2i home = sim_.buildings()[0].pos;
    for (i32 r = 3; r < 100; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q = sim_.snap(marina, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
        if (q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && sim_.canPlace(me_, marina, q, true) == Placing::Ok) { cam_.lookAt(toMetres(q), 110, 0.55f); return; }
    }
}
} // namespace rf
