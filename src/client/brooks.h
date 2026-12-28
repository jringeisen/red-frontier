// The small beginnings of rivers. The rules (sim/water.h) let a river start where it is wide enough to slow a rover down;
// a real one does not start there. So the picture adds the brooks that run together above every spring and join on the way,
// and lets the river itself widen slowly. Drawing only: nothing here slows anyone, and a building simply cuts off what comes
// from above it.
#pragma once
#include "sim/water.h"
#include <glm/glm.hpp>
#include <vector>

namespace rf {
struct Stream { std::vector<glm::vec4> points; friend bool operator==(const Stream&, const Stream&) = default; };    // x, height of the surface, z, width, in metres; from the spring down
struct Brook {
    i32 river = -1, into = -1, at = 0;               // the river it feeds; the brook it runs into (-1: the river itself), and at which of its points
    std::vector<glm::vec4> points;                   // as in Stream, with the width it has when the river is full
};

std::vector<Brook> findBrooks(const Terrain& t, const WaterPlan& w);
// Everything that runs now. built: x0, z0, x1, z1 of the ground that is in use, in metres.
std::vector<Stream> streamsOf(const WaterPlan& w, const WaterState& s, const std::vector<Brook>& brooks, const std::vector<glm::vec4>& built);
std::vector<float> lakesOf(const WaterPlan& w, const WaterState& s, float dry); // height of the lakes in metres for every cell
} // namespace rf
