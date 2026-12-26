// From the launch pad to Mars: the flight up, and the way across. The landing follows in landing.h.
// Floating point is fine here; the match has not begun.
#pragma once
#include "client/landing.h"
#include <cmath>
#include <glm/glm.hpp>
#include <string>

namespace rf {
struct LaunchRules {
    float countdown = 0, burn1 = 0, push1 = 0, push1End = 0, burn2 = 0, push2 = 0, push2End = 0; // seconds, metres, radians
    float top = 0, turn = 0, turnTime = 0, leanSpeed = 0, help = 0, gust = 0, gustTop = 0, wide = 0, dropAfter = 0;
};
struct TripRules { float days = 0, length = 0, ring = 0, slow = 0; };
struct VoyageRules {
    LaunchRules launch; TripRules trip;
    static VoyageRules parse(const std::string& ini);
    static VoyageRules load(const std::string& dataDir);
};

// Climb along a path that bends over. Keep to it, and drop the first stage when it is empty.
class Launch {
public:
    enum class Part { Ready, Countdown, First, Drop, Second };
    enum class End { Flying, Space, Lost };
    static constexpr float kStep = 1.f / 120;
    explicit Launch(const LaunchRules& r, u64 seed = 1);
    void update(float dt, Stick s);             // s.burn: a fresh press starts the count and drops the stage
    Part part = Part::Ready;
    End end = End::Flying;
    glm::vec2 pos{};                            // x across, y up, metres
    float speed = 0, lean = 0, heading = 0;     // where the nose points and where it flies, from straight up
    float off = 0;                              // from the middle of the path: -1 and 1 are its edges
    float engine = 0, fuel = 1, count = 0;      // fuel: share left in the stage that burns
    float time = 0, waited = 0, wind = 0;       // time: in flight. wind: what gusts do now, radians a second
    float path(float at) const;                 // where the path points at a time of flight
    const LaunchRules& rules() const { return r_; }
private:
    void step(Stick s);
    LaunchRules r_;
    Rng dice_;
    float left_ = 0, burnt_ = 0, gustLeft_ = 0;
    bool was_ = true;                           // a key still held from before does not count
};
// Across to Mars: keep it in the ring. Off course it only takes longer.
class Trip {
public:
    static constexpr float kStep = 1.f / 120;
    explicit Trip(const TripRules& r) : r_(r) {}
    void update(float dt, float steer);         // -1 left, 1 right
    float off = 0, drift = 0, push = 0;         // where the ship points beside Mars: -1 .. 1
    float way = 0, time = 0;                    // way: 0 Earth, 1 Mars
    float days() const { return time / r_.length * r_.days; }
    bool onCourse() const { return std::abs(off) < r_.ring; }
    bool there() const { return way >= 1; }
    const TripRules& rules() const { return r_; }
private:
    TripRules r_;
    float left_ = 0;
};
Stick launchPilot(const Launch& l);             // these fly well, for tests, the playtest and pictures
float tripPilot(const Trip& t);
} // namespace rf
