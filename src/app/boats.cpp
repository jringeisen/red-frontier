// Marinas on screen: the jetty, the boats that sail out and come home, their foam and their lights. Only to look at.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
constexpr float kReach = 104;                     // metres round a jetty in which its boats sail

bool Game::lakeHere(glm::vec2 p) const { return p.x > 1 && p.y > 1 && p.x < 1023 && p.y < 1023 && sim_.wetAt(toSim(p)) == Wet::Lake; }
Jetty Game::jettyAt(Vec2i at, u8 type) const {
    return Jetty::find(toMetres(at), float(sim_.data().buildings[type].size) * kCellSize / kMetre / 2 - 0.4f, [this](glm::vec2 p) { return lakeHere(p); });
}
const Game::Fleet* Game::fleetOf(u32 marina) const {
    for (const Fleet& f : fleets_) if (f.marina == marina) return &f;
    return nullptr;
}
int Game::turnOf(const Building& b) const { const Fleet* f = fleetOf(b.id); return f ? f->jetty.turn() : b.turn; }

void Game::tickBoats() {
    // Which marinas there are, and how high the water stands
    u64 h = 9;
    const auto mix = [&](u64 v) { h = (h ^ v) * 0x100000001b3ull; };
    bool any = false;
    for (const Building& b : shown_) if (sim_.typeOf(b).harbour) { any = true; mix(b.id); mix(b.done); }
    if (!any) { fleets_.clear(); fleetsFor_ = 0; return; }
    for (u8 n : sim_.waterNow().lake) mix(n);
    if (h != fleetsFor_) {
        fleetsFor_ = h;
        std::erase_if(fleets_, [&](const Fleet& f) { return !shown(f.marina); });
        std::vector<Jetty> all;
        for (const Building& b : shown_) if (sim_.typeOf(b).harbour) {
            Fleet* f = const_cast<Fleet*>(fleetOf(b.id));
            if (!f) { fleets_.push_back({}); f = &fleets_.back(); f->marina = b.id; }
            f->jetty = jettyAt(b.pos, b.type);
            if (b.done) all.push_back(f->jetty);
        }
        for (Fleet& f : fleets_) {
            if (!f.jetty.length || !shown(f.marina)->done) continue;
            f.bay.found(f.jetty, all, kReach, [this](glm::vec2 p) { return lakeHere(p); });
            for (Boat& b : f.boats) if (!b.out()) b.moor(f.bay, b.berth, f.marina);
        }
    }
    for (Fleet& f : fleets_) {
        const Building* home = sim_.findBuilding(f.marina);
        const Harbour* port = sim_.harbour(f.marina);
        const size_t count = home && port && home->done && !f.bay.berths.empty() ? size_t(std::max(0, port->boats)) : 0;
        while (f.boats.size() > count) f.boats.pop_back();
        while (f.boats.size() < count) { Boat b; b.moor(f.bay, std::min(f.boats.size(), f.bay.berths.size() - 1), f.marina); f.boats.push_back(std::move(b)); }
        if (!count) continue;
        // With the stores full, without a crew or without power they stay where they are
        const bool stay = sim_.boatsIn() || home->running != Running::Working || sim_.colony(home->owner).speed <= 0;
        std::vector<Boat*> all;
        for (Fleet& o : fleets_) for (Boat& b : o.boats) if (glm::length(b.pos - f.jetty.from) < 2 * kReach) all.push_back(&b);
        for (Boat& b : f.boats) b.step(f.bay, stay, all, 1.f / kTicksPerSecond);
    }
}
int Game::boatsOut() const { int n = 0; for (const Fleet& f : fleets_) for (const Boat& b : f.boats) n += b.out(); return n; }
std::vector<glm::vec2> Game::boatsAt() const { std::vector<glm::vec2> v; for (const Fleet& f : fleets_) for (const Boat& b : f.boats) v.push_back(b.pos); return v; }

float Game::lakeLevel(glm::vec2 p) const {
    const std::optional<i32> h = sim_.waterPlan().surface(sim_.waterNow(), toSim(p));
    return h ? float(*h) / float(kMetre) : ground_.height(p.x, p.y);
}
// From the slab of the marina, a little down or up to the water, then level to its head
void Game::drawJetty(std::vector<ModelDraw>& out, const Jetty& j, float slab, glm::vec3 color, bool plan) const {
    if (j.length < 4) return;
    const float deck = lakeLevel(j.at(j.shore + 2)) + 0.62f, slope = std::max(3.f, j.shore + 1), yaw = -std::atan2(j.dir.y, j.dir.x);
    const auto top = [&](float a) {               // above the highest ground beside it, all across
        float y = glm::mix(slab, deck, std::clamp(a / slope, 0.f, 1.f));
        for (float x = -2; x <= 2; x += 0.5f) for (float z = -1.4f; z <= 1.4f; z += 0.35f) if (a + x > 0) { const glm::vec2 q = j.at(a + x, z); y = std::max(y, ground_.height(q.x, q.y) + 0.15f); }
        return y;
    };
    const int n = int(j.length / 2 + 0.5f);
    for (int i = 0; i < n; i++) {
        const float a = float(i) * 2, y0 = top(a), y1 = top(a + 2);
        const glm::vec2 q = j.at(a + 1);
        const glm::quat r = glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(std::atan2(y1 - y0, 2.f), glm::vec3(0, 0, 1));
        out.push_back({i == n - 1 ? jettyHead_ : jettyModel_, {q.x, (y0 + y1) / 2, q.y}, {r.x, r.y, r.z, r.w}, color, 1, 800, air_.lamps > 0.1f, false, plan, true});
    }
}

void Game::drawBoats(Renderer& r) {
    const float part = std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f), day = 1 - 0.86f * air_.lamps;
    const glm::vec3 warm(2.9f, 1.75f, 0.85f), white(3.0f, 2.6f, 2.0f);
    for (const Fleet& f : fleets_) {
        const Building* home = shown(f.marina);
        if (!home) continue;
        const Jetty& j = f.jetty;
        const bool seen = sim_.visible(me_, home->pos);
        if (home->done && j.length) {
            drawJetty(r.models, j, baseHeight(*home) + 0.3f, kTeam[home->owner % 4], false);
            const glm::vec2 end = j.at(j.length - 1);
            if (seen && air_.lamps > 0) r.lamps.push_back({{end.x, end.y, 9, 0}, {warm, 0}});
        }
        for (const Boat& b : f.boats) {
            const glm::vec2 p = glm::mix(b.before, b.pos, part);
            if (home->owner != me_ && !sim_.visible(me_, toSim(p))) continue; // others see them only where they look
            const float yaw = b.yawBefore + std::remainder(b.yaw - b.yawBefore, glm::two_pi<float>()) * part, t = time_ + float(b.seed % 97), y = lakeLevel(p);
            if (!cam_.visible({p.x, y, p.y}, 14)) continue;
            const glm::vec2 d(std::cos(yaw), std::sin(yaw));
            const float swell = sim_.boatsIn() ? 2.2f : 1.f; // storms rock them
            const glm::quat q = glm::angleAxis(-yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(0.022f * swell * std::sin(t * 1.3f) + 0.012f * b.speed, glm::vec3(0, 0, 1)) * glm::angleAxis(0.035f * swell * std::sin(t * 1.7f + 1), glm::vec3(1, 0, 0));
            r.models.push_back({boatModel_, {p.x, y + 0.05f * swell * std::sin(t * 1.1f), p.y}, {q.x, q.y, q.z, q.w}, kTeam[home->owner % 4], 1, 800, air_.lamps > 0.1f, false, false, true});
            if (air_.lamps > 0) {
                r.lamps.push_back({{p.x, p.y, 8, 0}, {white * 0.55f, 0}});
                if (b.out()) r.lamps.push_back({{p.x + d.x * 3, p.y + d.y * 3, 17, 1}, {white * 0.8f, std::atan2(d.y, d.x)}});
            }
            // Foam: two lines that part behind it, and the churned water between them
            const auto band = [&](glm::vec2 a, glm::vec2 e, glm::vec2 na, glm::vec2 ne, float wa, float we, float fa, float fe) {
                const auto V = [&](glm::vec2 q2, float v, float fade) { return DecalVertex{{q2.x, y + 0.03f, q2.y}, {0, v, 0, 0}, glm::vec4(glm::vec3(0.62f, 0.66f, 0.66f) * day, fade)}; };
                const DecalVertex A = V(a - na * wa, 0, fa), B = V(a + na * wa, 1, fa), C = V(e - ne * we, 0, fe), D = V(e + ne * we, 1, fe);
                for (const DecalVertex& v : {A, B, C, B, D, C}) r.decals.push_back(v);
            };
            for (size_t i = 0; i < b.wake.size(); i++) {
                const Boat::Foam& o = b.wake[i];
                const bool last = i + 1 == b.wake.size();
                const Boat::Foam next = last ? Boat::Foam{p - d * 3.2f, d, 0} : b.wake[i + 1];
                if (glm::length(next.p - o.p) > 3) continue; // it lay still in between
                const auto fade = [](float age) { return std::clamp(1 - age / 6, 0.f, 1.f); };
                const glm::vec2 n0(-o.d.y, o.d.x), n1(-next.d.y, next.d.x);
                band(o.p, next.p, n0, n1, 0.55f + o.age * 0.12f, 0.55f + next.age * 0.12f, 0.34f * fade(o.age * 1.6f), 0.34f * fade(next.age * 1.6f));
                for (float s : {-1.f, 1.f}) band(o.p + n0 * s * (1.0f + o.age * 0.55f), next.p + n1 * s * (1.0f + next.age * 0.55f), n0, n1, 0.26f, 0.26f, 0.30f * fade(o.age), 0.30f * fade(next.age));
            }
        }
    }
}
float Game::jettyBuried() const {
    float worst = -1e9f;
    std::vector<ModelDraw> parts;
    for (const Fleet& f : fleets_) if (const Building* b = shown(f.marina)) if (const auto it = baseHeight_.find(b->id); it != baseHeight_.end()) drawJetty(parts, f.jetty, it->second + 0.3f, glm::vec3(1), false);
    for (const ModelDraw& m : parts) {
        const glm::quat q(m.rot.w, m.rot.x, m.rot.y, m.rot.z);
        for (float x = -1; x <= 1; x += 0.25f) for (float z = -1.2f; z <= 1.2f; z += 0.3f) { const glm::vec3 p = m.pos + q * glm::vec3(x, 0, z); worst = std::max(worst, ground_.height(p.x, p.z) - p.y); }
    }
    return worst;
}
} // namespace rf
