// Cargo drones on screen: how high they fly, their rotors, and the winch that takes a load up and down.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>

namespace rf {
static constexpr float kSize = kDroneSize, kArm = kDroneArm, kHub = kDroneHub, kRoof = 8.5f; // roofs count up to here: antennas are thin

// What a drone stands on or hovers over: the ground, a landing place on its pad, a roof
float Game::under(glm::vec2 p, bool landing) {
    float y = ground_.height(std::clamp(p.x, 0.f, 1023.f), std::clamp(p.y, 0.f, 1023.f));
    for (const Building& b : shown_) {
        const glm::vec2 d = glm::abs(toMetres(b.pos) - p);
        const glm::vec2 half = halfOf(b) + (landing ? 0.f : 2.f);
        if (d.x > half.x || d.y > half.y) continue;
        const Look l = lookOf(b);
        y = std::max(y, baseHeight(b) + (sim_.typeOf(b).drones ? 0.53f : l.home ? l.full : std::min(l.full, kRoof)) * l.up);
    }
    return y;
}

void Game::tickDrone(size_t i) { // is it standing? Only for the eye: the rules do not care
    const Unit& u = sim_.units()[i];
    View& v = views_[i];
    v.landed = (u.grounded ? dist(u.pos, u.rest) < kMetre / 2 : u.state == UnitState::Idle && u.work.job == Job::None) && sim_.canLand(u, u.pos);
    for (size_t k = 0; v.landed && k < views_.size(); k++) // it makes room for a rover that comes through
        if (const Unit& o = sim_.units()[k]; !sim_.flies(o) && dist(o.pos, u.pos) < 6 * kMetre) v.landed = false;
}

void Game::updateDrone(size_t i, float dt) {
    const Unit& u = sim_.units()[i];
    View& v = views_[i];
    const float a = std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f);
    const glm::vec2 p = glm::mix(v.prev, v.cur, a), way = (v.cur - v.prev) * float(kTicksPerSecond);
    glm::vec2 h = glm::mix(v.prevH, v.curH, a);
    h = glm::length(h) > 1e-3f ? glm::normalize(h) : v.curH;
    const float speed = glm::length(way);
    float want = under(p, v.landed);
    if (!v.landed) {
        const auto clear = [&](glm::vec2 q) { q = glm::clamp(q, glm::vec2(0), glm::vec2(1023)); return std::max(ground_.height(q.x, q.y) + (speed > 5 ? 9.f : 6.f), under(q, false) + 3.5f); };
        want = clear(p);
        for (float ahead : {0.5f, 1.f, 1.5f}) want = std::max(want, clear(p + way * ahead)); // climbs before the cliff
    }
    const auto ease = [&](float rate) { return dt > 1 ? 1.f : 1 - std::exp(-dt * rate); };
    const bool still = v.landed && v.pos.y - want < 0.15f;
    const float bob = v.landed ? 0 : 0.16f * std::sin(time_ * 1.7f + float(u.id) * 2.1f);
    v.height += (want - v.height) * ease(want > v.height ? 3.2f : v.landed ? 1.6f : 1.2f);
    v.pos = {p.x, std::max(v.height + bob, ground_.height(p.x, p.y)), p.y};
    v.rotor += ((still ? 0.f : 1.f) - v.rotor) * ease(1.4f);
    v.wheel = std::fmod(v.wheel + dt * 27 * v.rotor, glm::two_pi<float>());
    const float turn = v.prevH.x * v.curH.y - v.prevH.y * v.curH.x;
    v.tilt += (glm::vec2(-0.0135f * std::min(speed, 20.f), std::clamp(turn * 2.2f, -0.3f, 0.3f) * std::min(1.f, speed / 10)) - v.tilt) * ease(5);
    v.rot = glm::angleAxis(-std::atan2(h.y, h.x), glm::vec3(0, 1, 0)) * glm::angleAxis(v.tilt.y, glm::vec3(1, 0, 0)) * glm::angleAxis(v.tilt.x, glm::vec3(0, 0, 1));
    // The hook: down in the first quarter of the work, up again in the last
    const Work& w = u.work;
    const bool works = !u.grounded && u.state == UnitState::Idle && w.timer > 0 && (w.phase == Phase::Load || w.phase == Phase::Unload);
    const bool builds = w.job == Job::Build && works; // beams go down one after the other
    const float full = float(w.phase == Phase::Load ? sim_.data().colony.droneLoadTicks : sim_.data().colony.unloadTicks), done = builds ? std::fmod(time_ + float(u.id) * 1.7f, 6.f) / 6 : works ? 1 - float(w.timer) / std::max(1.f, full) : 0;
    v.winch += ((works ? std::clamp(std::min(done, 1 - done) * 4, 0.f, 1.f) : 0.f) - v.winch) * ease(6);
    v.holds = works && !builds ? (w.phase == Phase::Load) == (done > 0.5f) : w.cargo > 0;
    v.trackOn = false;
}

void Game::drawDrones(Renderer& r) {
    for (size_t i = 0; i < views_.size(); i++) {
        const View& v = views_[i];
        const Unit& u = sim_.units()[i];
        if (!sim_.flies(u) || !v.seen) continue;
        const glm::vec3 team = kTeam[u.owner % 4];
        const auto quat = [](const glm::quat& q) { return glm::vec4(q.x, q.y, q.z, q.w); };
        r.models.push_back({droneModel_, v.pos, quat(v.rot), team, kSize});
        for (int k = 0; k < 4; k++) { // neighbours turn against each other
            const float x = k & 1 ? 1.f : -1.f, z = k & 2 ? 1.f : -1.f;
            r.models.push_back({rotorModel_, v.pos + v.rot * (glm::vec3(x * kArm, kHub, z * kArm) * kSize), quat(v.rot * glm::angleAxis(v.wheel * x * z + float(k), glm::vec3(0, 1, 0))), team, kSize});
        }
        if (cam_.pixelsPerMetre(v.pos) < 3) continue;
        const Work& w = u.work;
        const bool out = v.winch > 0.02f;
        if (v.landed || (!out && !v.holds)) continue;
        const Deposit* pile = w.job == Job::Gather ? sim_.findDeposit(w.deposit) : nullptr;
        const glm::vec3 from = v.pos + v.rot * glm::vec3(0, 0.62f * kSize, 0), high = {from.x, v.pos.y - 0.35f, from.z};
        glm::vec3 low = {from.x, std::clamp(under({v.pos.x, v.pos.z}, true) + 0.75f, v.pos.y - 12, high.y), from.z};
        if (pile && w.phase == Phase::Load) { // it reaches for the edge of the pile
            const glm::vec2 c = toMetres(pile->pos), d = glm::vec2(from.x, from.z) - c;
            const glm::vec2 at = c + d * std::min(1.f, 2.2f / std::max(0.1f, glm::length(d)));
            low = {at.x, std::min(ground_.height(at.x, at.y) + 1.5f, high.y), at.y};
        }
        const glm::vec3 hook = glm::mix(high, low, v.winch), line = from - hook, up = glm::normalize(line);
        const glm::vec4 slant = quat(glm::rotation(glm::vec3(0, 1, 0), up));
        const float length = glm::length(line);
        for (float y = 0; y < length; y += 1) { const float len = std::min(1.f, length - y); r.models.push_back({cableModel_, hook + up * (y + len), slant, team, len}); }
        r.models.push_back({hookModel_, hook, quat(glm::angleAxis(-std::atan2(v.curH.y, v.curH.x), glm::vec3(0, 1, 0))), team, 1});
        if (v.holds && (pile || w.cargo)) r.models.push_back({depositModel_[w.cargo ? w.cargoKind : pile->kind], hook - glm::vec3(0, 0.72f, 0), {0, 0, 0, 1}, glm::vec3(1), 0.15f, 800, true, true});
    }
}
} // namespace rf
