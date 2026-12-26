// Rover crews in space suits, and the light of day, night and storms.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
// ---- crews --------------------------------------------------------------------
// Is somebody else already working here?
bool Game::taken(glm::vec2 spot, const View::Person* self) const {
    for (const View& v : views_) {
        if (std::abs(v.cur.x - spot.x) > 30 || std::abs(v.cur.y - spot.y) > 30) continue;
        for (const View::Person& o : v.crew) if (&o != self && o.what != CrewPose::Inside && glm::length(o.goal - spot) < 1.15f) return true;
    }
    return false;
}
// The simulation says how far along each person is; this works out where that is.
void Game::tickCrew(size_t i) {
    const Unit& u = sim_.units()[i];
    View& v = views_[i];
    const glm::vec2 right(-v.curH.y, v.curH.x);
    for (int k = 0; k < kCrew; k++) {
        View::Person& p = v.crew[k];
        p.prev = p.cur;
        const CrewPose c = crewPose(u.work, k, sim_.data().colony.loadTicks);
        if (c.what == CrewPose::Inside) {
            // Called back: they run in while the rover waits
            p.cur = u.work.boarding > 0 ? p.cur * float(u.work.boarding - 1) / float(u.work.boarding) : 0;
            p.what = p.cur > 0 ? CrewPose::Walking : CrewPose::Inside;
            p.carrying = false;
            continue;
        }
        if (p.cur <= 0) { // stepping out: choose the place to work
            glm::vec2 at = v.cur, to = v.cur;
            const float spread = k ? 0.5f : -0.5f;
            if (u.work.job == Job::Build) {
                if (const Building* b = sim_.findBuilding(u.work.building)) {
                    const glm::vec2 m = toMetres(b->pos), d = glm::normalize(v.cur - m + glm::vec2(1e-3f));
                    const float half = float(sim_.typeOf(*b).size) * kCellSize / kMetre / 2 - 0.1f;
                    at = m; to = m + d * (half / std::max(std::abs(d.x), std::abs(d.y))) + glm::vec2(-d.y, d.x) * spread * 3.f;
                }
            } else if (const Deposit* d = sim_.findDeposit(u.work.deposit)) {
                at = toMetres(d->pos);
                const glm::vec2 a = v.cur - at;
                const float far = glm::length(a), turn = std::atan2(a.y, a.x) + spread * 0.55f + 0.12f * float(int(u.id * 7 % 5) - 2);
                const float left = 0.45f + 0.55f * std::sqrt(float(d->amount) / float(std::max(1, d->full)));
                const float ring = std::min(4.6f * left + 0.3f, std::max(1.f, far - 2.9f)), step = 1.2f / std::max(1.f, ring);
                for (int n = 0; n < 9; n++) { // the nearest free place along the edge of the pile
                    const float at2 = turn + step * float((n + 1) / 2) * (n & 1 ? 1.f : -1.f);
                    to = at + glm::vec2(std::cos(at2), std::sin(at2)) * ring;
                    if (!taken(to, &p)) break;
                }
            }
            p.goal = to;
            v.side = glm::dot(at - v.cur, right) >= 0 ? 1.f : -1.f;
        }
        p.cur = float(c.out) / 1000;
        p.what = c.what;
        p.carrying = c.carrying;
    }
}
void Game::crewSpot(const View& v, const View::Person& c, glm::vec3& pos, glm::vec2& face) const {
    const float a = glm::mix(c.prev, c.cur, std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f));
    const glm::vec3 f = v.rot * glm::vec3(1, 0, 0), s = v.rot * glm::vec3(0, 0, 1);
    const float back = &c == &v.crew[0] ? 0.3f : -0.8f;
    const glm::vec2 door = glm::vec2(v.pos.x, v.pos.z) + glm::vec2(f.x, f.z) * back + glm::vec2(s.x, s.z) * (v.side * 1.9f);
    const glm::vec2 q = glm::mix(door, c.goal, a);
    pos = {q.x, ground_.height(q.x, q.y), q.y};
    const glm::vec2 way = c.goal - door;
    face = glm::length(way) > 0.05f ? glm::normalize(way) : glm::vec2(1, 0);
    if (c.what == CrewPose::Walking && c.cur < c.prev) face = -face;
}
int Game::peopleOut() const { int n = 0; for (const View& v : views_) for (const auto& c : v.crew) n += c.what != CrewPose::Inside; return n; }

void Game::drawCrews(Renderer& r) {
    for (size_t i = 0; i < views_.size(); i++) {
        View& v = views_[i];
        if (!v.seen) continue;
        for (View::Person& c : v.crew) {
            if (c.what == CrewPose::Inside || (c.cur <= 0 && c.prev <= 0)) continue;
            glm::vec3 p; glm::vec2 face;
            crewSpot(v, c, p, face);
            const bool dig = c.what == CrewPose::Working;
            const float walked = glm::mix(c.prev, c.cur, std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f)) * glm::length(c.goal - glm::vec2(v.pos.x, v.pos.z));
            const float t = dig ? digPhase(i, &c == &v.crew[1]) : std::fmod(walked * 2.6f + float(i) * 1.7f + (&c == &v.crew[1] ? 2.1f : 0.f), glm::two_pi<float>());
            const float yaw = -std::atan2(face.y, face.x);
            const glm::vec4 rot(0, std::sin(yaw / 2), 0, std::cos(yaw / 2));
            const int pose = dig ? 2 : c.carrying ? 3 : 1;
            if (!dig) p.y += 0.07f * std::abs(std::cos(t)); // light steps in low gravity
            r.people.push_back({p, rot, kTeam[sim_.units()[i].owner % 4], float(pose) * 10 + t});
            const Deposit* d = c.carrying ? sim_.findDeposit(sim_.units()[i].work.deposit) : nullptr;
            if (d && cam_.pixelsPerMetre(p) > 9) r.models.push_back({loadModel_[d->kind], p + glm::vec3(face.x * 0.66f, 1.13f, face.y * 0.66f), rot, glm::vec3(1), 1.15f, 800, true, true});
        }
    }
}

// ---- sky ------------------------------------------------------------------------
static float ease(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

// t: 0 sunrise, 1 sunset, 2 the next sunrise
static Atmosphere lightAt(float t, float storm, float zoom) {
    Atmosphere a;
    const glm::vec3 nightLow(0.050f, 0.056f, 0.085f), nightHigh(0.012f, 0.015f, 0.028f), nightAmb(0.150f, 0.185f, 0.29f);
    const float day = t < 1 ? ease(0, 0.13f, t) * ease(0, 0.13f, 1 - t) : 0;
    const float up = t < 1 ? std::sin(t * glm::pi<float>()) : 0;
    const float dusk = t < 1 ? 1 - ease(0.f, 0.5f, up) : 0;
    if (t < 1) {
        const float el = std::max(glm::radians(9.f), glm::radians(51.3f) * up), az = std::atan2(-0.42f, -0.80f) + (0.82f - t) * 2.5f;
        a.sunDir = {std::cos(az) * std::cos(el), std::sin(el), std::sin(az) * std::cos(el)};
        const glm::vec3 low(1.0f, 0.62f, 0.40f), mid(1.0f, 0.80f, 0.62f), high(1.0f, 0.87f, 0.75f);
        a.sun = (up < 0.536f ? glm::mix(low, mid, up / 0.536f) : glm::mix(mid, high, (up - 0.536f) / 0.464f)) * 5.2f * day;
    } else {
        a.sunDir = {0.42f, 0.80f, 0.30f};                       // starlight and a small moon
        a.sun = glm::vec3(0.30f, 0.42f, 0.72f) * 0.85f * ease(0, 0.14f, t - 1) * ease(0, 0.14f, 2 - t);
    }
    a.low = glm::mix(nightLow, glm::mix(a.low, glm::vec3(0.62f, 0.44f, 0.38f), dusk), day);
    a.high = glm::mix(nightHigh, a.high, day);
    a.ambient = glm::mix(nightAmb, glm::vec3(1), day);
    a.glow = day; a.stars = 1 - ease(0, 0.6f, day);
    a.lamps = 1 - ease(0.15f, 0.75f, day);
    a.exposure = 1 + 0.55f * (1 - day);
    // Storm: brown light from everywhere, hardly any sun
    a.sun *= 1 - 0.78f * storm;
    a.low = glm::mix(a.low, glm::mix(nightLow * glm::vec3(1.3f, 1.0f, 0.75f), glm::vec3(0.66f, 0.37f, 0.20f), day), storm);
    a.high = glm::mix(a.high, a.low * 0.7f, storm);
    a.ambient *= glm::mix(glm::vec3(1), glm::vec3(1.0f, 0.80f, 0.64f), storm);
    a.glow *= 1 - storm; a.stars *= 1 - storm; a.storm = storm;
    a.lamps = std::max(a.lamps, 0.45f * storm);
    a.haze += storm * std::min(0.0060f, 0.70f / std::max(zoom, 60.f));
    return a;
}
void Game::updateSky(float dt) {
    const SkyParams& k = sim_.data().sky;
    if (!sim_.hasColony() || (!k.dayTicks && skyTime_ < 0)) { air_ = Atmosphere{}; stormShown_ = 0; return; }
    float t = skyTime_;
    if (t < 0) {
        const float now = std::fmod(float(sim_.timeOfDay()) + acc_ * kTicksPerSecond, float(k.dayTicks)), sun = float(k.sunTicks);
        t = now < sun ? now / sun : 1 + (now - sun) / std::max(1.f, float(k.dayTicks) - sun);
    }
    const float want = skyStorm_ || sim_.storm() ? 1.f : 0.f;
    stormShown_ += std::clamp(want - stormShown_, -dt / 7, dt / 7);
    if (skyStorm_) stormShown_ = 1;
    air_ = lightAt(t, stormShown_, cam_.dist);
    // Thicker air scatters more blue: the sky changes as the planet does
    greenShown_ += (greenShare() - greenShown_) * std::min(1.f, dt > 1 ? 1.f : dt * 0.5f);
    if (const float g = greenShown_ * 0.75f * (1 - stormShown_); g > 0) {
        const float light = std::max({air_.low.x, air_.low.y, air_.low.z}) / 0.80f, up = std::max({air_.high.x, air_.high.y, air_.high.z}) / 0.30f;
        air_.low = glm::mix(air_.low, glm::vec3(0.58f, 0.68f, 0.80f) * light, g);
        air_.high = glm::mix(air_.high, glm::vec3(0.12f, 0.22f, 0.42f) * up, g);
        air_.ambient *= glm::mix(glm::vec3(1), glm::vec3(0.92f, 1.02f, 1.16f), g);
    }
}
void Game::drawLamps(Renderer& r) {
    const glm::vec3 warm(2.9f, 1.75f, 0.85f), white(3.0f, 2.6f, 2.0f);
    for (const View& v : views_) {
        if (!v.seen || !cam_.visible(v.pos, 24)) continue;
        const glm::vec3 f = v.rot * glm::vec3(1, 0, 0);
        r.lamps.push_back({{v.pos.x + f.x * 1.8f, v.pos.z + f.z * 1.8f, 21, 1}, {white, std::atan2(f.z, f.x)}});
        for (const auto& c : v.crew) if (c.what != CrewPose::Inside) { glm::vec3 p; glm::vec2 face; crewSpot(v, c, p, face); r.lamps.push_back({{p.x + face.x, p.z + face.y, 4.2f, 0}, {white * 0.42f, 0}}); }
    }
    if (!sim_.hasColony()) return;
    for (const Building& b : shown_) {
        if (!sim_.visible(me_, b.pos)) continue;
        const Colony& col = sim_.colony(b.owner);
        const BuildingType& t = sim_.typeOf(b);
        const glm::vec2 c = toMetres(b.pos);
        const float half = float(t.size) * kCellSize / kMetre / 2;
        if (!cam_.visible(sitePoint(b.pos), half * 3)) continue;
        const bool on = b.done && b.running != Running::Cut && (!t.powerUse || (b.running == Running::Working && col.speed > 0));
        if (!on && b.done) continue;
        const glm::vec3 tone = t.id == "greenhouse" ? glm::vec3(2.3f, 1.1f, 2.0f) : t.id == "lab" ? glm::vec3(1.0f, 1.8f, 2.6f) : t.id == "battery" || t.id == "atmosphere" ? glm::vec3(0.7f, 2.0f, 1.1f) : warm;
        r.lamps.push_back({{c.x, c.y, half * 2.5f, 0}, {tone * (b.done ? 0.8f : 0.4f), 0}});
        for (int k = 0; b.done && k < 4; k++) r.lamps.push_back({{c.x + (k & 1 ? 1.f : -1.f) * half * 0.9f, c.y + (k & 2 ? 1.f : -1.f) * half * 0.9f, 6, 0}, {warm * 0.55f, 0}});
    }
}
} // namespace rf
