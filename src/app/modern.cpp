// The rest of a colony once the air can be breathed: a town hall, farms and factories in place of the first base, dump trucks
// in place of rovers. Only looks and words: every one of them does, holds and costs what the old one did.
#include "app/game.h"
#include <algorithm>
#include <cmath>

namespace rf {
struct Modern { const char *id, *name, *about, *info; int icon; float body; }; // body: height that a click hits, without masts and chimneys
static const Modern kModern[] = {
    {"lander", "Town hall", "Where the city began", "The ship that brought the first people here stands in the square in front. The town hall still gives a little power, a few homes and room for supplies, and everything else joins up with it by pipes under the streets.", 36, 6.8f},
    {"greenhouse", "Farm", "Grows food in the open air. Needs 2 crew", "Wheat and vegetables grow under the open sky now, with a barn and silos beside the field. A farm still needs ice for water, power and crew. Without farms a city goes hungry.", 37, 2.6f},
    {"storage", "Warehouse", "Drop-off point. Holds 400 more of everything", "Trucks unload here, so one close to far deposits saves them a long way. Every warehouse also lets you hold more of each supply.", 38, 4.2f},
    {"battery", "Substation", "Stores 60 kW for a minute, for nights and storms", "Fills up when you make more power than you use, and feeds the city at night and in storms. Several of them last longer.", 39, 2.4f},
    {"refinery", "Factory", "Turns regolith into metals. Needs 2 crew", "Melts the metals out of plain soil, which never runs out. Deposits do, so a growing city lives on its factories.", 40, 5.0f},
    {"garage", "Truck depot", "Builds trucks", "Puts together new dump trucks, with a crew for each. More trucks bring in more supplies and build faster.", 41, 5.0f},
    {"lab", "University", "Studies improvements. Needs 2 crew while it works", "Studies one improvement at a time, for the whole city. Choose what comes next in the ages and research panel.", 42, 6.2f},
};

int Game::modernOf(const BuildingType& t) const {
    if (city_.open()) for (size_t i = 0; i < std::size(kModern); i++) if (t.id == kModern[i].id) return int(i);
    return -1;
}
void Game::initModern(const Renderer& r) {
    static_assert(std::size(kModern) == kModernKinds);
    for (size_t i = 0; i < std::size(kModern); i++) {
        if ((modernModel_[i] = r.model(std::string("city_") + kModern[i].id)) < 0) fatal(std::string("City model missing: ") + kModern[i].id);
        modernTop_[i] = r.modelHeight(modernModel_[i]);
    }
}
std::string Game::nameOf(const BuildingType& t) const { const int m = modernOf(t); return isHome(t) ? "Homes" : m >= 0 ? kModern[m].name : t.name; }
bool Game::done(const BuildingType& t) const { return t.terraform && sim_.breathable() && &t != sim_.data().buildings.data(); }
std::string Game::aboutOf(const BuildingType& t) const { const int m = modernOf(t); return done(t) ? "It made the air. Not needed any more" : m >= 0 ? kModern[m].about : t.about; }
std::string Game::storyOf(const BuildingType& t) const {
    const int m = modernOf(t);
    if (done(t)) return "It filled the thin air of Mars until people could breathe outside. Now it stands still, and its crew, power and ice are free for other work. Take it down to make room, or keep it as a landmark.";
    if (isHome(t)) return "Family houses, town houses and apartments: nobody needs a dome any more. People arrive by themselves while there is a free home and food to spare. It needs heat at night.";
    return m >= 0 ? kModern[m].info : t.info.empty() ? t.about + "." : t.info;
}
int Game::iconOf(const BuildingType& t) const { const int m = modernOf(t); return isHome(t) ? 35 : m >= 0 ? kModern[m].icon : buildingIcon(t); }

float Game::bodyOf(const Building& b) const { const int m = modernOf(sim_.typeOf(b)); return m >= 0 && lookOf(b).home ? kModern[m].body : topOf(b) * 0.85f; }

// The words that change with them, in any text of the game
std::string Game::word(std::string s) const {
    if (!city_.open()) return s;
    static const std::pair<const char*, const char*> swaps[] = {
        {"over garage", "over depot"}, {"a research lab", "a university"}, {"a storage", "a warehouse"}, {"storages", "warehouses"}, {"Storage", "Warehouse"}, {"the lander", "the town hall"}, {"batteries", "substations"}, {"Batteries", "Substations"}, {"Battery", "Substation"}, {"Dense substations", "Dense batteries"}, {"Habitat domes", "Houses"}, {"Domes", "Homes"}, {" domes", " homes"}, {"rover", "truck"}, {"Rover", "Truck"}, {"greenhouse", "farm"}, {"Greenhouse", "Farm"}, {"refinery", "factory"}, {"refineries", "factories"}, {"Refinery", "Factory"}, {" labs", " universities"}, {" a lab ", " a university "}};
    for (const auto& [from, to] : swaps) for (size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += std::string_view(to).size()) s.replace(at, std::string_view(from).size(), to);
    return s;
}

// ---- trucks -------------------------------------------------------------------------------
bool Game::isTruck(size_t i) const {
    const Unit& u = sim_.units()[i];
    return !sim_.flies(u) && city_.stand(u.id, double(sim_.tick())).dome <= 0;
}
int Game::trucksShown() const { int n = 0; for (size_t i = 0; i < views_.size(); i++) n += isTruck(i); return n; }

void Game::updateTruck(size_t i, float dt) {
    View& v = views_[i];
    const Work& w = sim_.units()[i].work;
    const bool now = isTruck(i);
    if (now != v.truck && dt < 1 && v.seen && !quiet_ && cam_.visible(v.pos, 6)) // the change happens in a cloud of dust
        for (int k = 0; k < 26; k++) { const float a = rnd() * 6.28f; const glm::vec3 d(std::cos(a), 0, std::sin(a)); puff(v.pos + d * (0.8f + rnd() * 1.6f) + glm::vec3(0, 0.3f + rnd() * 1.8f, 0), d * (0.8f + rnd()) + glm::vec3(0, 0.6f, 0), 1.3f + rnd(), 1.4f + rnd(), 0.55f, v.pos.y); }
    v.truck = now;
    const float want = now && w.job != Job::None && w.phase == Phase::Unload && w.timer > 0 && w.cargo ? 1.f : 0.f;
    v.tip = dt > 1 ? want : v.tip + std::clamp(want - v.tip, -dt / 1.2f, dt / 0.8f);
}
bool Game::onStreet(glm::vec2 p) const {
    constexpr int n = int(Renderer::kTownSide);
    const int x = int(p.x + 0.5f), y = int(p.y + 0.5f);
    return city_.open() && x >= 0 && y >= 0 && x < n && y < n && !town_.empty() && town_[(size_t(y) * n + size_t(x)) * 4 + size_t(Paved)] > 128;
}
glm::vec3 Game::cargoSpot(const View& v) const {
    if (!v.truck) return v.pos + v.rot * glm::vec3(0.75f, 2.52f, 0); // on the roof
    const glm::vec2 hinge = glm::vec2(-2.45f, 1.28f) * 0.92f, d = glm::vec2(-0.95f, 1.42f) * 0.92f - hinge; // in the bed, which turns about its hinge
    const float a = v.tip * kTipped, s = std::sin(a), c = std::cos(a);
    return v.pos + v.rot * glm::vec3(hinge.x + d.x * c - d.y * s, hinge.y + d.x * s + d.y * c, 0);
}
} // namespace rf
