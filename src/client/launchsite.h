// What is to be seen on the launch site: how far the crane has let a piece of the rocket down, where the truck with provisions is
// and where a volunteer walks. Worked out from the state of the game alone, so everybody sees the same. Only to look at.
#pragma once
#include "sim/sim.h"
#include <glm/glm.hpp>

namespace rf {
// Places on the site, as built in tools/make_launch.py: x along it, z across (which is -y there)
constexpr float kTowerX = -10.5f; // what stands on it turns about this axis
constexpr float kRocketX = -2, kRocketDeck = 3.2f, kJib = 55.7f, kSiteFloor = 0.3f;
constexpr int kRocketParts = 6;
constexpr float kRocketCut[kRocketParts + 1] = {0, 6, 14.5f, 22, 27.5f, 34, 42};

struct RocketLook {
    int whole = 0;                       // so many pieces stand on each other
    float lift = 0;                      // the next one hangs on the crane, so high above its place
    float frost = 0;                     // 0..1: how high the tanks are filled
    bool vapour = false, trucks = false, gone = false; // gone: it has taken off
    int crew = 0;                        // so many are on board
    ShipStage stage = ShipHull;
};
RocketLook rocketLook(const Sim& s, u8 player);
struct SitePose { glm::vec3 pos{0}; glm::vec2 face{1, 0}; float size = 1, walked = 0; }; // on the site, before it is turned
SitePose truckPose(float seconds);               // comes, unloads and leaves again, over and over
SitePose volunteerPose(float part);              // from the control building up to the lift; part: 0..1
} // namespace rf
