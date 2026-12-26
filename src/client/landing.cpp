#include "client/landing.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace rf {
LandingRules LandingRules::parse(const std::string& text) {
    const std::string file = "landing.ini";
    const Ini ini = parseIni(text, file);
    const auto get = [&](const char* section, const char* key, i32 lo, i32 hi) {
        for (const auto& [name, keys] : ini) if (name == section) if (const auto it = keys.find(key); it != keys.end()) {
            size_t used = 0; long v = 0;
            try { v = std::stol(it->second, &used); } catch (const std::exception&) { used = 0; }
            if (!used || used != it->second.size() || v < lo || v > hi) throw std::runtime_error(file + ": [" + section + "] " + key + " must be a number from " + std::to_string(lo) + " to " + std::to_string(hi));
            return static_cast<i32>(v);
        }
        throw std::runtime_error(file + ": [" + section + "] " + key + " is missing");
    };
    const auto num = [&](const char* s, const char* k, i32 lo, i32 hi) { return float(get(s, k, lo, hi)); };
    constexpr float deg = 3.14159265f / 180;
    LandingRules r;
    r.gravity = num("ship", "gravity_cm_s2", 1, 5000) / 100; r.thrust = num("ship", "thrust_cm_s2", 1, 10000) / 100;
    if (r.thrust < r.gravity * 1.2f) throw std::runtime_error(file + ": the engine is too weak for this gravity");
    r.steady = num("ship", "steady_cm_s2", 0, 1000) / 100;
    r.lean = num("ship", "lean_deg", 1, 60) * deg; r.leanLow = std::min(r.lean, num("ship", "lean_low_deg", 1, 60) * deg); r.leanSpeed = num("ship", "lean_deg_s", 1, 720) * deg; r.fuel = num("ship", "fuel_s", 1, 1000);
    r.height = num("start", "height_m", 20, 1000); r.side = num("start", "side_m", 0, 300); r.fall = num("start", "fall_m_s", 0, 100); r.drift = num("start", "drift_m_s", 0, 100);
    const auto limit = [&](const char* s) { return Limit{num(s, "fall_cm_s", 1, 5000) / 100, num(s, "drift_cm_s", 1, 5000) / 100, num(s, "lean_deg", 1, 60) * deg}; };
    r.clean = limit("clean"); r.rough = limit("rough");
    r.radius = num("site", "radius_m", 2, 60);
    r.reward = {get("reward", "ice", 0, 200), get("reward", "regolith", 0, 200), get("reward", "metals", 0, 200)};
    return r;
}
LandingRules LandingRules::load(const std::string& dir) {
    std::ifstream f(dir + "/landing.ini", std::ios::binary);
    if (!f) throw std::runtime_error("Missing file " + dir + "/landing.ini");
    return parse({std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()});
}

Landing::Landing(const LandingRules& r, float from) : pos(from * r.side, r.height), vel(-from * r.drift, -r.fall), fuel(r.fuel), r_(r) {}

float Landing::safeFall(float h) const { return std::max(r_.clean.fall * 0.8f, std::min(r_.fall * 1.1f, std::sqrt(2 * 0.30f * (r_.thrust - r_.gravity) * std::max(0.f, h - 5)))); }

void Landing::update(float dt, Stick s, const Height& ground) { // in steps of one size, so it flies the same at any frame rate
    for (left_ += std::min(dt, 0.1f); left_ >= kStep && end == End::Flying; left_ -= kStep) step(s, ground);
}
void Landing::step(Stick s, const Height& ground) {
    const float low = std::clamp((above(ground) - 6) / 40, 0.f, 1.f), want = std::clamp(s.lean, -1.f, 1.f) * (r_.leanLow + (r_.lean - r_.leanLow) * low);
    lean += std::clamp(want - lean, -r_.leanSpeed * kStep, r_.leanSpeed * kStep);
    const float power = s.burn && fuel > 0 ? 1.f : 0.f;
    engine += std::clamp(power - engine, -kStep / 0.12f, kStep / 0.12f);
    if (fuel <= 0) engine = std::min(engine, 0.f);
    fuel = std::max(0.f, fuel - engine * kStep);
    vel += glm::vec2(std::sin(lean) * engine * r_.thrust, std::cos(lean) * engine * r_.thrust - r_.gravity) * kStep;
    if (std::abs(s.lean) < 0.05f) vel.x -= std::clamp(vel.x, -r_.steady * kStep, r_.steady * kStep); // small jets
    pos += vel * kStep;
    time += kStep;
    if (std::abs(pos.x) > r_.side + 130 || pos.y > r_.height + 150) { end = End::Crash; why = Why::Lost; return; }
    const glm::vec2 foot(std::cos(lean) * kFeet, -std::sin(lean) * kFeet);
    float deep = 0;
    for (float k : {-1.f, 1.f}) deep = std::max(deep, ground(pos.x + foot.x * k) - (pos.y + foot.y * k));
    if (deep <= 0) return;
    pos.y += deep;
    const float fall = -vel.y, drift = std::abs(vel.x), tilt = std::abs(lean);
    const auto fault = [&](const LandingRules::Limit& m) { return fall > m.fall ? Why::Fall : drift > m.drift ? Why::Drift : tilt > m.lean ? Why::Lean : Why::None; };
    if ((why = fault(r_.rough)) != Why::None) end = End::Crash;
    else if (std::abs(pos.x) > r_.radius) { end = End::Crash; why = Why::Missed; }
    else end = (why = fault(r_.clean)) == Why::None ? End::Clean : End::Rough;
    engine = 0;
}

Approach::Approach(const Ground& g, glm::vec2 s, const LandingRules& r) : site(s), right(std::cos(kYaw), std::sin(kYaw)), back(-std::sin(kYaw), std::cos(kYaw)), ground0(g.height(s.x, s.y)) {
    // From the side with the lower hills, and never from beyond the edge of the map
    float worst[2] = {-1e9f, -1e9f};
    for (int k = 0; k < 2; k++) for (float x = 0; x < r.side + 60; x += 6) {
        const glm::vec2 q = site + right * (k ? x : -x);
        worst[k] = std::max(worst[k], q.x < 5 || q.y < 5 || q.x > 1019 || q.y > 1019 ? 1e6f : ground(g, k ? x : -x));
    }
    from = worst[1] < worst[0] - 4 ? 1.f : -1.f;
    const auto clear = [&] {
        for (float h : {2.f, 15.f, 40.f, 80.f, 130.f}) {
            const glm::vec2 ship(from * h * 0.25f, h);
            const glm::vec3 eye = view(ship, h, distance(ship, h)).eye;
            for (glm::vec2 p : {ship + glm::vec2(0, 4), glm::vec2(0, 2.5f)}) {
                const glm::vec3 to = world(p) - eye;
                for (float t = 0.02f; t < 0.98f; t += 0.02f) { const glm::vec3 q = eye + to * t; if (q.x > 1 && q.z > 1 && q.x < Ground::kQuads - 1 && q.z < Ground::kQuads - 1 && q.y < g.height(q.x, q.z) + 0.6f) return false; }
            }
        }
        return true;
    };
    while (pitch < 0.95f && !clear()) pitch += 0.06f;
}
float Approach::ground(const Ground& g, float x) const { const glm::vec2 q = glm::clamp(site + right * x, glm::vec2(1), glm::vec2(Ground::kQuads - 1)); return g.height(q.x, q.y) - ground0; }
// The nearer the ground, the closer the view, and the more of the site is in it.
float Approach::distance(glm::vec2 ship, float h) { return std::clamp(44 + std::max(0.f, h) * 1.6f + std::abs(ship.x) * 0.5f, 46.f, 200.f); }
Approach::View Approach::view(glm::vec2 ship, float h, float dist) const {
    const float low = std::clamp(1 - std::max(0.f, h) / 260, 0.f, 1.f), mid = 0.58f * low * low * (3 - 2 * low), p = pitch + 0.20f * (1 - low);
    const float aside = std::clamp(ship.x * mid, -0.32f * dist, 0.32f * dist); // the ship itself always stays in the picture
    const glm::vec3 target = world({ship.x - aside, ship.y * (1 - mid) + 2.5f - dist * (0.03f + 0.07f * low)});
    return {target + glm::vec3(back.x * std::cos(p), std::sin(p), back.y * std::cos(p)) * dist, target};
}

Stick autopilot(const Landing& l, float above) {
    Stick s;
    // Arrive over the site before coming down on it
    const float want = std::clamp(-l.pos.x * 0.16f, -14.f, 14.f), off = want - l.vel.x;
    if (above > 12 || std::abs(l.vel.x) > 1) s.lean = std::clamp(off * 0.35f, -1.f, 1.f);
    if (above < 5) s.lean = std::clamp(-l.vel.x * 0.4f, -0.2f, 0.2f);
    const float most = above < 6 ? 1.4f : std::min(l.safeFall(above) * 0.85f, 26.f);
    s.burn = -l.vel.y > most || (std::abs(off) > 3 && std::abs(s.lean) > 0.6f && l.vel.y < 0 && above > 30 && -l.vel.y > most * 0.45f);
    return s;
}
} // namespace rf
