// Flying the ship down to the landing site: a side view, so one direction to steer in.
// Floating point is fine here. The colony only learns whether the landing earned a reward.
#pragma once
#include "client/ground.h"
#include "sim/data.h"
#include <functional>
#include <glm/glm.hpp>
#include <string>

namespace rf {
struct LandingRules {
    float gravity = 0, thrust = 0, lean = 0, leanLow = 0, leanSpeed = 0, fuel = 0, steady = 0; // metres, seconds, radians
    float height = 0, side = 0, fall = 0, drift = 0;                      // at the start
    struct Limit { float fall = 0, drift = 0, lean = 0; } clean, rough;   // at touchdown
    float radius = 0;
    Amounts reward{};
    static LandingRules parse(const std::string& ini);
    static LandingRules load(const std::string& dataDir);
};
struct Stick { float lean = 0; bool burn = false; };                      // lean: -1 left, 1 right

class Landing {
public:
    enum class End { Flying, Clean, Rough, Crash };
    enum class Why { None, Missed, Fall, Drift, Lean, Lost };             // what was wrong
    using Height = std::function<float(float)>;                           // of the ground, x metres along the way, from the site's ground
    static constexpr float kFeet = 4.6f, kStep = 1.f / 120;
    Landing(const LandingRules& r, float from);                           // from: -1 comes from the left, 1 from the right
    void update(float dt, Stick s, const Height& ground);
    glm::vec2 pos{}, vel{};                                               // feet of the ship; x along the way, y up
    float lean = 0, engine = 0, fuel = 0, time = 0;                       // engine 0..1, eased
    End end = End::Flying;
    Why why = Why::None;
    float above(const Height& ground) const { return pos.y - ground(pos.x); }
    float safeFall(float height) const;                                   // the engine can still stop this at a height, with time to spare
    const LandingRules& rules() const { return r_; }
private:
    void step(Stick s, const Height& ground);
    LandingRules r_;
    float left_ = 0;
};
// Where it comes from and how it is filmed, for a landing site on a map.
struct Approach {
    static constexpr float kYaw = 0.55f;                                  // looks the same way as the game does afterwards
    glm::vec2 site{}, right{}, back{};
    float ground0 = 0, from = -1, pitch = 0.17f;                          // pitch: raised until no hill hides the ship or the site
    Approach() = default;
    Approach(const Ground& g, glm::vec2 site, const LandingRules& r);
    float ground(const Ground& g, float x) const;                         // height x metres along the way, from the site's
    glm::vec3 world(glm::vec2 p) const { const glm::vec2 q = site + right * p.x; return {q.x, ground0 + p.y, q.y}; }
    struct View { glm::vec3 eye, target; };
    View view(glm::vec2 ship, float height, float dist) const;
    static float distance(glm::vec2 ship, float height);                  // of the camera
};
// Flies the ship well. For the tests, the playtest and pictures.
Stick autopilot(const Landing& l, float above);
} // namespace rf
