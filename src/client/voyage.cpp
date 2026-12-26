#include "client/voyage.h"
#include "client/numbers.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace rf {
VoyageRules VoyageRules::parse(const std::string& text) {
    const std::string file = "voyage.ini";
    const Ini ini = parseIni(text, file);
    const auto num = [&](const char* s, const char* k, i32 lo, i32 hi) { return float(iniNumber(ini, file, s, k, lo, hi)); };
    constexpr float deg = 3.14159265f / 180;
    VoyageRules v;
    LaunchRules& l = v.launch;
    l.countdown = num("launch", "countdown_s", 0, 60);
    l.burn1 = num("launch", "first_burn_s", 1, 600); l.push1 = num("launch", "first_push_m_s2", 1, 1000); l.push1End = num("launch", "first_push_end_m_s2", 1, 1000);
    l.burn2 = num("launch", "second_burn_s", 1, 600); l.push2 = num("launch", "second_push_m_s2", 1, 1000); l.push2End = num("launch", "second_push_end_m_s2", 1, 1000);
    l.top = num("launch", "top_km", 1, 1000) * 1000; l.turn = num("launch", "turn_deg", 0, 75) * deg; l.turnTime = num("launch", "turn_s", 1, 1000);
    l.leanSpeed = num("launch", "lean_deg_s", 1, 90) * deg; l.help = num("launch", "help_tenths_deg_s", 0, 900) / 10 * deg;
    l.gust = num("launch", "gust_deg_s", 0, 90) * deg; l.gustTop = num("launch", "gust_km", 0, 1000) * 1000;
    l.wide = num("launch", "wide_tenths_s", 1, 1000) / 10; l.dropAfter = num("launch", "drop_s", 1, 60);
    v.trip = {num("trip", "days", 1, 10000), num("trip", "length_s", 1, 600), num("trip", "ring_percent", 5, 90) / 100, num("trip", "off_course_percent", 10, 100) / 100};
    return v;
}
VoyageRules VoyageRules::load(const std::string& dir) {
    std::ifstream f(dir + "/voyage.ini", std::ios::binary);
    if (!f) throw std::runtime_error("Missing file " + dir + "/voyage.ini");
    return parse({std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()});
}

Launch::Launch(const LaunchRules& r, u64 seed) : count(r.countdown), r_(r), dice_{seed * 2654435761u + 17} {}
float Launch::path(float at) const { return r_.turn * std::clamp((at - 4) / std::max(1.f, r_.turnTime - 4), 0.f, 1.f); }

void Launch::update(float dt, Stick s) { // in steps of one size, so it flies the same at any frame rate
    for (left_ += std::min(dt, 0.1f); left_ >= kStep && end == End::Flying; left_ -= kStep) step(s);
}
void Launch::step(Stick s) {
    const bool press = s.burn && !was_;
    was_ = s.burn;
    if (part == Part::Ready) { waited += kStep; if (press) part = Part::Countdown; return; }
    if (part == Part::Countdown) {
        count -= kStep;
        engine = std::clamp(1 - count / 1.2f, 0.f, 1.f);        // it lights before it lifts
        if (count <= 0) { count = 0; part = Part::First; }
        return;
    }
    time += kStep;
    const float burn = part == Part::First ? r_.burn1 : r_.burn2;
    if (part == Part::Drop) {
        engine = std::max(0.f, engine - kStep / 0.3f);
        waited += kStep;
        if (press || waited >= r_.dropAfter) { part = Part::Second; burnt_ = 0; fuel = 1; }
    } else {
        const float k = std::min(1.f, burnt_ / burn);
        engine = std::clamp(engine + (fuel > 0 ? kStep : -kStep) / 0.4f, 0.f, 1.f);
        speed += engine * (part == Part::First ? glm::mix(r_.push1, r_.push1End, k) : glm::mix(r_.push2, r_.push2End, k)) * kStep;
        burnt_ += kStep;
        fuel = std::max(0.f, 1 - burnt_ / burn);
        if (part == Part::First && fuel <= 0) { part = Part::Drop; waited = 0; }
    }
    // Wind, in short gusts from either side
    if ((gustLeft_ -= kStep) <= 0) {
        const auto rnd = [&] { return float(dice_.next() >> 40) / float(1 << 24); };
        gustLeft_ = 1 + 1.6f * rnd();
        wind = r_.gust * (rnd() * 2 - 1);
    }
    const float air = r_.gustTop > 0 && time > 3 ? std::clamp(1 - pos.y / r_.gustTop, 0.f, 1.f) : 0, want = path(time), hand = std::clamp(s.lean, -1.f, 1.f);
    lean += (hand * r_.leanSpeed + wind * air) * kStep;
    if (hand == 0) lean += std::clamp(want - lean, -r_.help * kStep, r_.help * kStep);
    lean = std::clamp(lean, -1.5f, 1.5f);
    heading += (lean - heading) * (1 - std::exp(-kStep * 2.2f));
    off += std::sin(heading - want) / r_.wide * kStep;
    pos += speed * glm::vec2(std::sin(heading), std::cos(heading)) * kStep;
    if (std::abs(off) >= 1) end = End::Lost;
    else if (pos.y >= r_.top) end = End::Space;
}
Stick launchPilot(const Launch& l) {
    if (l.part == Launch::Part::Ready || l.part == Launch::Part::Drop) return {0, std::fmod(l.waited, 0.4f) > 0.2f};
    const float aim = l.path(l.time + 0.5f) - std::clamp(l.off * 0.9f, -0.35f, 0.35f), d = aim - l.lean;
    return {std::abs(d) > 0.025f ? (d > 0 ? 1.f : -1.f) : 0.f, false};
}

void Trip::update(float dt, float steer) {
    for (left_ += std::min(dt, 0.1f); left_ >= kStep && !there(); left_ -= kStep) {
        push += (std::clamp(steer, -1.f, 1.f) - push) * (1 - std::exp(-kStep * 12));
        // The ship wanders by itself, to one side and then to the other
        const float wander = 0.16f * std::sin(time * 0.83f + 0.6f) + 0.10f * std::sin(time * 1.9f);
        drift += (push * 1.5f + wander - drift * 1.1f) * kStep;
        off += drift * kStep;
        if (std::abs(off) > 1) { off = std::clamp(off, -1.f, 1.f); drift = 0; }
        way = std::min(1.f, way + (onCourse() ? 1 : r_.slow) * kStep / r_.length);
        time += kStep;
    }
}
float tripPilot(const Trip& t) { const float p = t.off + t.drift * 0.6f; return std::abs(p) > 0.06f ? (p > 0 ? -1.f : 1.f) : 0.f; }
} // namespace rf
