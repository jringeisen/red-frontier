// Ways on foot through a city: from the front door of one home to that of another, along the pavement and round whatever
// stands between them. Only to look at: the rules know nothing of it.
#pragma once
#include "client/city.h"
#include <glm/glm.hpp>
#include <functional>
#include <vector>

namespace rf {
struct Door { glm::vec2 door, gate; };            // where one goes in, and where the path to it meets the pavement
Door doorOf(glm::vec2 home, int turn, int style, u32 pick); // as the homes in tools/make_city.py and make_real.py stand

class Streets {
public:
    static constexpr float kPlot = 8, kInner = 6.75f; // half of a home's plot; inside of the second is garden, outside of it pavement
    struct Block { glm::vec2 c, half; };
    std::vector<glm::vec2> homes;                 // their middles
    std::vector<Block> blocks;                    // everything else one walks around
    std::function<bool(glm::vec2)> ground;        // can one walk on the open ground here?
    bool open(glm::vec2 p) const;
    bool open(glm::vec2 a, glm::vec2 b) const;    // the straight line between them
    // The way between two places on the pavement; empty when there is none, or only a very long one
    std::vector<glm::vec2> path(glm::vec2 from, glm::vec2 to) const;
};

struct Walk {
    std::vector<glm::vec2> points;
    std::vector<float> along;                     // metres from the start to each point
    void set(std::vector<glm::vec2> p);
    float length() const { return along.empty() ? 0 : along.back(); }
    glm::vec2 at(float metres) const;
    glm::vec2 place(float metres, glm::vec2& face) const; // on the right-hand side, and round the corners in a curve
};
} // namespace rf
