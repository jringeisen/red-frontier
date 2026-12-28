// Airports on screen: planes that come and go by the timetable, their propellers and lights. Only to look at.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
void Game::tickPlanes() {
    // Which way in is best changes only with what is built
    u64 h = 13;
    bool any = false;
    for (const Building& b : shown_) { if (sim_.typeOf(b).airport && b.done) any = true; h = (h ^ (u64(b.id) << 1 | u64(b.done))) * 0x100000001b3ull; }
    if (!any) { flights_.clear(); flightsFor_ = 0; return; }
    if (h == flightsFor_) return;
    flightsFor_ = h;
    flights_.clear();
    const auto top = [&](glm::vec2 p) {
        float y = ground_.height(std::clamp(p.x, 0.f, 1023.f), std::clamp(p.y, 0.f, 1023.f));
        for (const Building& b : shown_) { const glm::vec2 d = glm::abs(toMetres(b.pos) - p), e = halfOf(b) + 1.f; if (d.x < e.x && d.y < e.y) y = std::max(y, baseHeight(b) + lookOf(b).full); }
        return y;
    };
    for (const Building& b : shown_) if (sim_.typeOf(b).airport && b.done) {
        flights_.push_back({});
        flights_.back().airport = b.id;
        flights_.back().way.lay(toMetres(b.pos), b.turn, baseHeight(b) + kPlaneDeck, top);
    }
}
float Game::flightTime(const Airfield& f, bool coming) const {
    const float part = std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f);
    if (!coming) return (float(f.since) + part) / kTicksPerSecond;
    return -(float(f.left(sim_.data().colony.flightTicks)) - part) / kTicksPerSecond;
}
std::vector<std::pair<glm::vec3, int>> Game::planesAt() const {
    std::vector<std::pair<glm::vec3, int>> v;
    for (const Flights& f : flights_) if (const Airfield* a = sim_.airfield(f.airport)) for (bool next : {false, true}) if (const int kind = next ? a->coming : a->was)
        if (const PlanePose p = f.way.at(flightTime(*a, next)); p.there) v.push_back({p.pos, kind});
    return v;
}
void Game::drawPlanes(Renderer& r) {
    const glm::vec3 warm(2.9f, 1.75f, 0.85f), white(3.0f, 2.8f, 2.4f);
    for (const Flights& f : flights_) {
        const Building* home = shown(f.airport);
        const Airfield* a = sim_.airfield(f.airport);
        if (!home || !a) continue;
        const glm::vec3 color = kTeam[home->owner % 4];
        const bool on = home->done && home->running == Running::Working && sim_.visible(me_, home->pos);
        if (on && air_.lamps > 0) { // the runway, the apron and the front of the terminal
            for (int k = 0; k < 7; k++) { const glm::vec2 q = f.way.world({-36.f + 12.f * float(k), kRunwayZ}); r.lamps.push_back({{q.x, q.y, 9, 0}, {warm * 0.6f, 0}}); }
            for (int k = 0; k < 3; k++) { const glm::vec2 q = f.way.world({-10.f + 11.f * float(k), 3}); r.lamps.push_back({{q.x, q.y, 11, 0}, {warm * 0.7f, 0}}); }
        }
        for (bool next : {false, true}) {
            const int kind = next ? a->coming : a->was;
            if (!kind) continue;
            const PlanePose p = f.way.at(flightTime(*a, next));
            if (!p.there || p.size <= 0.01f) continue;
            const Vec2i at = toSim({std::clamp(p.pos.x, 1.f, 1022.f), std::clamp(p.pos.z, 1.f, 1022.f)});
            if (home->owner != me_ && !sim_.visible(me_, at)) continue; // others see them only where they look
            if (!cam_.visible(p.pos, 14)) continue;
            const glm::quat q = glm::angleAxis(p.yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(p.pitch, glm::vec3(0, 0, 1));
            const bool dark = air_.lamps > 0.1f;
            r.models.push_back({kind == CargoFlight ? cargoModel_ : planeModel_, p.pos, {q.x, q.y, q.z, q.w}, color, p.size, 800, dark, true, false, true});
            const float turn = p.prop > 0 ? time_ * glm::two_pi<float>() * p.prop * 0.37f : 0.4f; // slower than they are, or they would seem to stand
            for (float side : {-1.f, 1.f}) {
                const glm::quat s = q * glm::angleAxis(side * turn, glm::vec3(1, 0, 0));
                r.models.push_back({propModel_, p.pos + q * glm::vec3(2.35f, 2.28f, side * 2.1f) * p.size, {s.x, s.y, s.z, s.w}, color, p.size, 800, false, true, false, true});
            }
            if (air_.lamps > 0) {
                const glm::vec2 d(std::cos(p.yaw), -std::sin(p.yaw));
                if (p.pos.y - ground_.height(std::clamp(p.pos.x, 0.f, 1023.f), std::clamp(p.pos.z, 0.f, 1023.f)) < 14 && p.prop > 0) r.lamps.push_back({{p.pos.x + d.x * 4, p.pos.z + d.y * 4, 22, 1}, {white * 0.9f, std::atan2(d.y, d.x)}});
            }
        }
    }
}
} // namespace rf
