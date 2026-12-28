#include "client/launchsite.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace rf {
RocketLook rocketLook(const Sim& s, u8 player) {
    RocketLook l;
    const Building* site = s.launchSite(player);
    if (!site || !site->done || s.shipGone(player)) { l.crew = s.shipCrew(player); l.gone = s.shipGone(player); return l; }
    const ShipParams& p = s.data().colony.ship;
    l.stage = s.shipStage(player);
    l.crew = s.shipCrew(player);
    const float all = float(p.need[ShipMetals] + p.need[ShipRegolith]);
    const float hull = l.stage > ShipHull ? 1.f : (float(s.shipShare(player, ShipMetals)) * float(p.need[ShipMetals]) + float(s.shipShare(player, ShipRegolith)) * float(p.need[ShipRegolith])) / (1000 * std::max(1.f, all));
    const float at = hull * kRocketParts;
    l.whole = l.stage > ShipHull ? kRocketParts : std::min(kRocketParts - 1, int(at));
    const float left = 1 - std::clamp(at - float(l.whole), 0.f, 1.f);
    l.lift = l.whole < kRocketParts ? (l.whole ? 7.f : 2.5f) * left : 0; // the first must stay below the arms of the tower
    l.frost = l.stage > ShipFuel ? 1.f : l.stage == ShipFuel ? float(s.shipShare(player, ShipIce)) / 1000 : 0.f;
    l.vapour = l.frost > 0.02f;
    if (l.stage == ShipProvisions) for (size_t i = 0; i < s.players(); i++) if (s.team() || i == player) l.trucks = l.trucks || s.colony(static_cast<u8>(i)).ship == ShipFlows;
    return l;
}
namespace {
struct Way { // a line through points, walked at an even pace
    std::vector<glm::vec3> p;
    std::vector<float> at;
    explicit Way(std::vector<glm::vec3> points) : p(std::move(points)) { at.push_back(0); for (size_t i = 1; i < p.size(); i++) at.push_back(at.back() + glm::length(p[i] - p[i - 1])); }
    float length() const { return at.back(); }
    glm::vec3 spot(float m) const {
        m = std::clamp(m, 0.f, length());
        size_t i = 1;
        while (i + 1 < p.size() && at[i] < m) i++;
        return glm::mix(p[i - 1], p[i], (m - at[i - 1]) / std::max(1e-3f, at[i] - at[i - 1]));
    }
    glm::vec2 face(float m, float reach) const { const glm::vec3 d = spot(m + reach) - spot(m - reach); const float l = std::hypot(d.x, d.z); return l > 1e-3f ? glm::vec2(d.x, d.z) / l : glm::vec2(1, 0); }
};
void bend(std::vector<glm::vec3>& p, glm::vec2 c, float r, float from, float to) { for (int i = 0; i <= 8; i++) { const float a = from + (to - from) * float(i) / 8; p.push_back({c.x + std::cos(a) * r, kSiteFloor, c.y + std::sin(a) * r}); } }
constexpr float kPi = 3.14159265f;
} // namespace

SitePose truckPose(float seconds) {
    static const Way way = [] {
        std::vector<glm::vec3> p{{27, kSiteFloor, -1.4f}};
        bend(p, {13.4f, 1}, 2.4f, -kPi / 2, -kPi);          // in at the gate and round to the ramp
        bend(p, {12.6f, 12.4f}, 1.6f, kPi, 0);              // about at the end of the lane
        bend(p, {16.3f, 3.5f}, 2.1f, kPi, 1.5f * kPi);      // and out again
        p.push_back({27, kSiteFloor, 1.4f});
        return Way(p);
    }();
    constexpr float speed = 3.6f, stop = 21, stay = 14, pause = 6;
    const float drive = way.length() / speed, round = drive + stay + pause, t = std::fmod(std::max(0.f, seconds), round), first = stop / speed;
    const float m = t < first ? t * speed : t < first + stay ? stop : std::min(way.length(), (t - stay) * speed);
    SitePose q;
    q.pos = way.spot(m); q.face = way.face(m, 1.3f); q.walked = m;
    q.size = std::clamp((26.5f - q.pos.x) / 3.f, 0.f, 1.f);
    if (t > drive + stay) q.size = 0;
    return q;
}
SitePose volunteerPose(float part) {
    static const Way way = [] {
        const float top = kRocketDeck - 0.48f;
        std::vector<glm::vec3> p{{9.3f, kSiteFloor, -13.2f}, {10, kSiteFloor, -12}, {10, kSiteFloor, -3}, {8, kSiteFloor, 0}, {4.8f, kSiteFloor, 0}, {2.2f, top - 0.2f, 0}};
        for (int i = 0; i <= 12; i++) { const float a = 0.16f + (kPi - 0.32f) * float(i) / 12; p.push_back({kRocketX + std::cos(a) * 3.95f, top, std::sin(a) * 3.95f}); }
        p.push_back({-6.6f, kRocketDeck - 0.85f, 0}); p.push_back({-9.3f, kRocketDeck - 0.85f, 0});
        return Way(p);
    }();
    const float m = std::clamp(part, 0.f, 1.f) * way.length();
    return {way.spot(m), way.face(m, 0.35f), 1, m};
}
} // namespace rf
