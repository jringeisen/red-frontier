#include "client/planes.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
namespace {
constexpr float kDown = -9, kTouch = -31, kFast = 21, kSlow = 5.5f; // wheels down at this second and place, at this speed; taxiing
constexpr float kTurnX = 13, kBackX = -29, kLeave = 6, kLift = 19;  // corners of the way over the ground; when it sets off again
constexpr float kRound = (kStandZ - kRunwayZ) / 2;                   // radius of the turns between runway and stand
constexpr float kArc = kRound * glm::pi<float>();

float ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
}

glm::vec2 Flightway::world(glm::vec2 p) const {
    const float a = float(turn_) * glm::half_pi<float>(), c = std::round(std::cos(a)), s = std::round(std::sin(a));
    return site_ + glm::vec2(p.x * c + p.y * s, -p.x * s + p.y * c); // as the models turn
}
float Flightway::height(const std::vector<float>& way, float m) const {
    if (m <= 0 || way.empty()) return 0;
    const float k = std::min(m / kStep, float(way.size()) - 1.001f);
    const size_t i = size_t(k);
    return glm::mix(way[i], way[i + 1], k - float(i));
}
void Flightway::lay(glm::vec2 site, int turn, float deck, const std::function<float(glm::vec2)>& top) {
    site_ = site; turn_ = turn; deck_ = deck;
    // How a plane gets over all that stands on its way; from: where its wheels leave the runway, dir: outwards along x
    const auto way = [&](float from, float dir, float slope, float most) {
        std::vector<float> need(kSteps, 0), h(kSteps);
        for (size_t i = 0; i < kSteps; i++) {
            const float x = from + dir * kStep * float(i);
            if (std::abs(x) > 41) for (float z : {-6.f, -3.f, 0.f, 3.f, 6.f}) need[i] = std::max(need[i], top(world({x, kRunwayZ + z})) - deck + std::min(4.5f, 1 + 0.15f * (std::abs(x) - 41)));
        }
        for (size_t i = 0; i < kSteps; i++) h[i] = std::max(need[i], std::min(most, slope * kStep * std::max(0.f, float(i) - 1)));
        // No steeper than it can fly: it starts to climb in time, and sinks slowly
        float steep = 0.42f * kStep;                  // steeper only where a cliff stands right behind the runway
        for (size_t i = 1; i < kSteps; i++) steep = std::max(steep, need[i] / (float(i) - 0.5f) * 1.02f);
        for (size_t i = 1; i < kSteps; i++) h[i] = std::max(h[i], h[i - 1] - steep);
        for (size_t i = kSteps - 1; i > 0; i--) h[i - 1] = std::max(h[i - 1], h[i] - steep);
        for (int round = 0; round < 12; round++) { std::vector<float> s = h; for (size_t i = 1; i + 1 < kSteps; i++) s[i] = std::max((h[i - 1] + h[i] + h[i + 1]) / 3, need[i]); h = s; }
        h[0] = 0;
        return std::pair{h, steep};
    };
    std::pair<std::vector<float>, float> a[2], b[2];
    float cost[2];
    for (int k = 0; k < 2; k++) { // k = 0: in over the end at -x, out over the other
        const float s = k ? -1.f : 1.f;
        a[k] = way(s * kTouch, -s, 0.11f, 62); b[k] = way(s * 27, s, 0.17f, 80);
        cost[k] = 20 * a[k].second + 10 * b[k].second;
        for (size_t i = 1; i < 30; i++) cost[k] += 0.1f * std::max(a[k].first[i] - 0.11f * kStep * float(i), 0.f);
    }
    const int best = cost[1] < cost[0] - 0.01f;
    side_ = best ? 1 : -1;
    in_ = std::move(a[best].first); out_ = std::move(b[best].first);
}
PlanePose Flightway::at(float t) const {
    PlanePose p;
    if (t < -kInSight || t > kGone || in_.empty()) return p;
    p.there = true;
    const float s = side_ < 0 ? 1.f : -1.f;           // everything below as if it came in over the end at -x
    glm::vec2 q(0), d(1, 0);
    float y = 0;
    p.prop = 9;
    const auto turnBack = [&](float m, float x, float way) { // half a circle: way 1 from the runway to the stand, round the end at +x; -1 back
        const float a = m / kRound;
        q = {x + way * kRound * std::sin(a), way > 0 ? kRunwayZ + kRound * (1 - std::cos(a)) : kStandZ - kRound * (1 - std::cos(a))};
        d = {way * std::cos(a), way * std::sin(a)};
    };
    if (t < kDown) {                                  // in the air: slower and slower
        const float k = kDown - t, m = kFast * k + 0.9f * k * k;
        q = {kTouch - m, kRunwayZ}; y = height(in_, m);
        const float e = 12; p.pitch = std::atan2(height(in_, std::max(0.f, m - e)) - height(in_, m + e), 2 * e) * 0.6f * ease(m / 24) + 0.05f; // its nose a little up
        p.size = ease((t + kInSight) / 1.5f); p.speed = kFast + 1.8f * k;
    } else if (t < 0) {
        // Brakes to walking pace on the runway, turns round its end and rolls to the terminal
        const float run = kTurnX - kTouch, brake = 2 * run / (kFast + kSlow), k = t - kDown, rest = kArc + kTurnX;
        const float left = -kDown - brake;            // seconds for the rest, ending at a stand
        p.ground = true;
        if (k < brake) { const float m = kFast * k - (kFast - kSlow) * k * k / (2 * brake); q = {kTouch + m, kRunwayZ}; p.speed = kFast - (kFast - kSlow) * k / brake; p.pitch = 0.05f * (1 - ease(k / 0.8f)); }
        else {
            const float u = (k - brake) / left, m0 = kSlow * left / rest; // starts at kSlow, ends at 0, smooth all along
            const float m = rest * (((m0 - 2) * u + (3 - 2 * m0)) * u + m0) * u;
            p.speed = rest / left * ((3 * (m0 - 2) * u + 2 * (3 - 2 * m0)) * u + m0);
            if (m < kArc) turnBack(m, kTurnX, 1); else { q = {kTurnX - (m - kArc), kStandZ}; d = {-1, 0}; }
        }
    } else if (t < kLeave) { q = {0, kStandZ}; d = {-1, 0}; p.ground = true; p.prop = t < 1.2f ? 9 * (1 - t / 1.2f) : t > kLeave - 1.6f ? 9 * (t - kLeave + 1.6f) / 1.6f : 0; }
    else if (t < kLift) {
        // On along the apron, round to the runway, and away
        const float to = -kBackX - kRound, taxi = to + kArc, roll = 27 - kBackX - kRound, go = 2 * roll / kFast, slow = kLift - kLeave - go, k = t - kLeave;
        p.ground = true;
        if (k < slow) {
            const float u = k / slow, m = taxi * u * u * (3 - 2 * u);
            p.speed = taxi / slow * 6 * u * (1 - u);
            if (m < to) { q = {-m, kStandZ}; d = {-1, 0}; } else turnBack(m - to, -to, -1);
        } else { const float j = k - slow, f = kFast / go; q = {-to + f * j * j / 2, kRunwayZ}; p.speed = f * j; p.prop = 11; p.pitch = 0.08f * ease((j - go + 1) / 1); }
    } else {
        const float k = t - kLift, m = kFast * k + 1.1f * k * k;
        q = {27 + m, kRunwayZ}; y = height(out_, m); p.prop = 11; p.speed = kFast + 2.2f * k;
        const float e = 12; p.pitch = 0.08f + std::atan2(height(out_, m + e) - height(out_, std::max(0.f, m - e)), 2 * e) * 0.6f * ease(m / 24);
        p.size = ease((kGone - t) / 1.5f);
    }
    const glm::vec2 w = world({q.x * s, q.y}), f = world({(q.x + d.x) * s, q.y + d.y}) - w;
    p.pos = {w.x, deck_ + y, w.y};
    p.yaw = -std::atan2(f.y, f.x);
    return p;
}
} // namespace rf
