// How planes come and go at an airport: worked out from its timetable alone (Airfield in sim/colony.h), so everybody sees the
// same and nothing has to be kept. Only to look at: the rules know nothing of it.
#pragma once
#include <functional>
#include <glm/glm.hpp>
#include <vector>

namespace rf {
// Places on the site, as built in tools/make_airport.py: x along it, z across
constexpr float kRunwayZ = -6.5f, kStandZ = 1, kPlaneDeck = 0.37f; // the last: how high the runway lies above the slab's foot
constexpr float kInSight = 22, kGone = 29.5f;          // seconds before and after unloading in which a plane is about

struct PlanePose {
    bool there = false, ground = false;
    glm::vec3 pos{0};                                // where its wheels stand
    float yaw = 0, pitch = 0, prop = 0, size = 1;    // prop: turns a second; size: it grows into sight far away
    float speed = 0;
};

class Flightway {
public:
    // site: the middle; turn: quarter turns; deck: height of the runway; top: highest thing at a place (ground, roofs)
    void lay(glm::vec2 site, int turn, float deck, const std::function<float(glm::vec2)>& top);
    PlanePose at(float t) const;                     // t: seconds since it was unloaded, below 0 before
    glm::vec2 world(glm::vec2 local) const;          // from the site to the map
    int from() const { return side_; }               // which end they come in over: -1 or 1
private:
    static constexpr float kStep = 4;
    static constexpr size_t kSteps = 150;
    float height(const std::vector<float>& way, float metres) const;
    glm::vec2 site_{0};
    int turn_ = 0, side_ = -1;
    float deck_ = 0;
    std::vector<float> in_, out_;                    // height above the runway, every kStep metres outwards from where wheels leave it
};
} // namespace rf
