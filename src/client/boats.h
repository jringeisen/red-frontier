// Fishing boats: which way a jetty runs out into a lake, where one can sail, and what each boat is doing. Only to look at:
// the rules count the boats of a marina and what they bring home, nothing else.
#pragma once
#include "client/walks.h"

namespace rf {
struct Jetty {
    glm::vec2 from{0}, dir{1, 0};                 // where it leaves the plot of the marina, and the way it runs
    float shore = 0, length = 0;                  // metres to the water and to its head; length 0: there is no water
    glm::vec2 at(float along, float side = 0) const { return from + dir * along + glm::vec2(-dir.y, dir.x) * side; }
    int turn() const;                             // quarter turns that make the marina face the water
    static Jetty find(glm::vec2 marina, float half, const std::function<bool(glm::vec2)>& water);
};
struct Berth { glm::vec2 pos{0}, face{1, 0}, in{0}, out{0}; }; // where a boat lies, and where it comes in and goes out

class Bay { // a lake as boats see it
public:
    static constexpr float kCell = 2;             // metres
    // water: is there a lake at this point? Asked in the square of 'reach' metres round the head of the jetty
    void found(const Jetty& own, const std::vector<Jetty>& all, float reach, const std::function<bool(glm::vec2)>& water);
    bool open(glm::vec2 p) const { return room(p) > 0; }
    int room(glm::vec2 p) const;                  // cells to the nearest shore or jetty, 0: no boat can be here
    std::vector<glm::vec2> path(glm::vec2 a, glm::vec2 b) const; // empty: there is none
    std::vector<Berth> berths;                    // the best first
    std::vector<glm::vec2> grounds;               // where there is fish and room to turn
private:
    int index(glm::vec2 p) const;                 // -1: outside
    glm::vec2 centre(int i) const { return corner_ + (glm::vec2(i % n_, i / n_) + 0.5f) * kCell; }
    bool clear(glm::vec2 a, glm::vec2 b) const;
    void measure();                               // from open or not to the distance
    glm::vec2 corner_{0};
    int n_ = 0;
    std::vector<uint8_t> room_;
};

struct Boat {
    enum Doing : uint8_t { Moored, Leaving, Sailing, Fishing, Homing, Landing };
    Doing doing = Moored;
    size_t berth = 0;
    glm::vec2 pos{0}, before{0}, goal{0}, port{0}; // port: its berth
    float yaw = 0, yawBefore = 0, speed = 0, wait = 0, along = 0, dodge = 0; // dodge: metres to the right of its way, round another boat
    u32 seed = 1;
    Walk way;
    struct Foam { glm::vec2 p, d; float age; };
    std::vector<Foam> wake;                       // behind it, the oldest first
    void moor(const Bay& bay, size_t at, u32 id);
    // One step of dt seconds. stay: a storm blows, or nobody is there to sail. fleet: all boats of the lake, this one among
    // them; those earlier in the list go first
    void step(const Bay& bay, bool stay, const std::vector<Boat*>& fleet, float dt);
    bool out() const { return doing != Moored; }
    bool atJetty() const;                         // on its way in or out, where there is room for one only
private:
    float rnd() { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.f; }
    bool head(const Bay& bay, glm::vec2 to, Doing as);
    void go(const std::vector<glm::vec2>& points, Doing as) { way.set(points); along = dodge = 0; doing = as; }
    bool blocked(const std::vector<Boat*>& fleet, glm::vec2 course) const;
    void turnTo(glm::vec2 d, float dt);
};
} // namespace rf
