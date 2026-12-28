// The look of a square of road: which way it opens, and where its asphalt ends.
#pragma once
#include <glm/glm.hpp>
#include <vector>

namespace rf {
enum RoadWay : int { East = 1, South = 2, West = 4, North = 8 }; // the neighbours that are road too: +x, +y, -x, -y
constexpr float kTile = 8, kRoadHalf = 2.7f, kPavementHalf = 4; // metres
float roadEdge(int ways, glm::vec2 p);            // p: from the middle of the square. Metres to the edge of the asphalt, above 0 on it
struct Dash { glm::vec2 a, b; };
std::vector<Dash> roadDashes(int ways);           // the line in the middle; none where roads meet
} // namespace rf
