#include "client/roads.h"
#include <algorithm>
#include <cmath>

namespace rf {
static const glm::vec2 kWay[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
// A bend turns round the corner of the square that lies between its two ways
static bool bend(int ways, glm::vec2& corner) {
    for (int i = 0; i < 4; i++) if (const int k = (i + 1) % 4; ways == (1 << i | 1 << k)) { corner = (kWay[i] + kWay[k]) * (kTile / 2); return true; }
    return false;
}
float roadEdge(int ways, glm::vec2 p) {
    if (glm::vec2 c; bend(ways, c)) return kRoadHalf - std::abs(glm::length(p - c) - kTile / 2);
    float in = kRoadHalf - glm::length(p);        // a round end
    for (int i = 0; i < 4; i++) if (ways >> i & 1) if (const float along = glm::dot(p, kWay[i]); along > 0) in = std::max(in, kRoadHalf - std::abs(p.x * kWay[i].y - p.y * kWay[i].x));
    return in;
}
std::vector<Dash> roadDashes(int ways) {
    std::vector<Dash> v;
    if (glm::vec2 c; bend(ways, c)) {
        const glm::vec2 m = -glm::normalize(c), n(-m.y, m.x);
        const auto on = [&](float a) { return c + (m * std::cos(a) + n * std::sin(a)) * (kTile / 2); };
        for (float a : {-0.39f, 0.39f}) v.push_back({on(a - 0.2f), on(a + 0.2f)});
    } else if (ways == (East | West) || ways == (South | North)) {
        const glm::vec2 d = ways & East ? kWay[0] : kWay[1];
        for (float a : {-2.f, 2.f}) v.push_back({d * (a - 0.85f), d * (a + 0.85f)});
    } else for (int i = 0; i < 4; i++) if (ways == 1 << i) v.push_back({kWay[i] * 1.15f, kWay[i] * 2.85f});
    return v;
}
} // namespace rf
