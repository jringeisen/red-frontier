// The launch site on screen: the rocket grows piece by piece under the crane, frost creeps up its tanks, trucks bring food and
// four volunteers walk to the lift. Only to look at; the rules of it are in sim/ship.cpp.
#include "app/game.h"
#include "client/launchsite.h"
#include <algorithm>
#include <cmath>

namespace rf {
static std::string num(i64 v) { return std::to_string(v); }

void Game::initLaunch(const Renderer& r) {
    for (int i = 0; i < kRocketParts; i++) if ((rocketModel_[size_t(i)] = r.model("rocket" + std::to_string(i))) < 0) fatal("Rocket model missing");
    frostModel_ = r.model("rocket_frost"); craneModel_ = r.model("crane_hook"); supplyModel_ = r.model("supply_truck"); jibModel_ = r.model("launch_crane"); armsModel_ = r.model("launch_arms");
    if (std::min({frostModel_, craneModel_, supplyModel_, jibModel_, armsModel_}) < 0) fatal("Launch site model missing");
}
static glm::vec2 turnedBy(glm::vec2 v, int quarter) { for (int i = 0; i < (quarter & 3); i++) v = {v.y, -v.x}; return v; }

void Game::tickLaunch(float dt) {
    for (const Building& b : shown_) {
        if (!sim_.typeOf(b).launch || !b.done || !sim_.visible(me_, b.pos)) continue;
        const RocketLook l = rocketLook(sim_, b.owner);
        const glm::vec2 c = toMetres(b.pos), at = c + turnedBy({kRocketX, 0}, b.turn);
        if (!l.vapour || !cam_.visible({at.x, baseHeight(b) + 20, at.y}, 40)) continue;
        for (frostDebt_ += dt * 14; frostDebt_ > 1; frostDebt_ -= 1) { // cold vapour sinks along the hull and drifts off
            const float a = rnd() * 6.28f, up = kRocketDeck + 7 + rnd() * std::max(1.f, 15 * l.frost);
            const glm::vec3 d(std::cos(a), 0, std::sin(a));
            puff(glm::vec3(at.x, baseHeight(b) + up, at.y) + d * 2.9f, d * (0.5f + rnd()) + glm::vec3(0.9f, -1.1f - rnd(), 0.3f), 2.2f + 1.8f * rnd(), 0.8f + 0.8f * rnd(), 0.42f, baseHeight(b) - 3);
            if (!puffs_.empty() && puffs_.back().age == 0) puffs_.back().seed += kVapour;
        }
    }
}

void Game::drawLaunch(Renderer& r) {
    const float part = std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f);
    const float now = float(double(sim_.tick() % (kTicksPerSecond * 86400)) / kTicksPerSecond + double(acc_));
    for (const Building& b : shown_) {
        if (!sim_.typeOf(b).launch || !b.done) continue;
        const glm::vec2 c = toMetres(b.pos);
        const float base = baseHeight(b), a = float(b.turn & 3) * 1.5707963f;
        const glm::vec4 rot{0, std::sin(a / 2), 0, std::cos(a / 2)};
        const glm::vec3 color = kTeam[b.owner % 4];
        const auto world = [&](glm::vec3 p) { const glm::vec2 q = turnedBy({p.x, p.z}, b.turn); return glm::vec3(c.x + q.x, base + p.y, c.y + q.y); };
        const bool lit = b.running == Running::Working && sim_.visible(me_, b.pos);
        const RocketLook l = rocketLook(sim_, b.owner);
        const auto piece = [&](int k, float lift) { r.models.push_back({rocketModel_[size_t(k)], world({kRocketX, kRocketDeck + lift, 0}), rot, color, 1, 800, lit, true}); };
        for (int k = 0; k < l.whole; k++) piece(k, 0);
        float hook = kJib - 0.6f;
        // The crane swings aside when the rocket is ready, the arms when the engines are about to burn
        const bool ready = l.gone || l.stage == ShipReady;
        const rf::Launch* fly = b.owner == me_ || sim_.team() ? launching() : nullptr;
        const float arms = !l.gone ? 0.f : fly && fly->part == rf::Launch::Part::Ready ? 0.f : fly && fly->part == rf::Launch::Part::Countdown ? 1 - fly->count / std::max(0.1f, fly->rules().countdown) : 1.f;
        const auto swing = [&](int model, float by) { const float q = (a + by) / 2; r.models.push_back({model, world({kTowerX, 0, 0}), {0, std::sin(q), 0, std::cos(q)}, color, 1, 800, lit, true}); };
        swing(jibModel_, ready ? 2.3f : 0.f); swing(armsModel_, 1.9f * arms * arms * (3 - 2 * arms));
        if (l.whole < kRocketParts && !l.gone) { piece(l.whole, l.lift); hook = kRocketDeck + l.lift + kRocketCut[l.whole + 1] + 2.4f; }
        if (!ready) r.models.push_back({craneModel_, world({kRocketX, hook, 0}), rot, color, 1, kJib - hook, lit, true});
        if (l.frost > 0.02f) r.models.push_back({frostModel_, world({kRocketX, kRocketDeck, 0}), rot, color, 1, kRocketCut[1] + 10.3f * l.frost, false, true});
        if (lit && air_.lamps > 0) for (const glm::vec2 q : {glm::vec2(8, 0), glm::vec2(-2, 7), glm::vec2(-2, -7), glm::vec2(12, 12)}) { const glm::vec3 p = world({q.x, 0, q.y}); r.lamps.push_back({{p.x, p.z, 15, 0}, {glm::vec3(2.6f, 2.3f, 1.8f) * 0.8f, 0}}); }
        if (!sim_.visible(me_, b.pos)) continue;
        const auto facing = [&](glm::vec2 f) { const glm::vec2 d = turnedBy(f, b.turn); const float yaw = -std::atan2(d.y, d.x); return glm::vec4(0, std::sin(yaw / 2), 0, std::cos(yaw / 2)); };
        if (l.trucks) {
            const SitePose t = truckPose(now);
            if (t.size > 0.02f) {
                glm::vec3 p = world(t.pos);
                if (t.pos.x > 19.5f) p.y = glm::mix(p.y, ground_.height(std::clamp(p.x, 0.f, 1023.f), std::clamp(p.z, 0.f, 1023.f)), std::min(1.f, (t.pos.x - 19.5f) / 4));
                r.models.push_back({supplyModel_, p, facing(t.face), color, t.size, 800, air_.lamps > 0.1f, true});
            }
        }
        if (l.stage == ShipCrew) for (size_t i = 0; i < sim_.players(); i++) if (sim_.team() || i == b.owner) {
            const Colony& o = sim_.colony(u8(i));
            const int left = sim_.crewShare(u8(i)) - o.sent;
            for (int k = 0; k < left; k++) { // one walks, the others wait their turn at the door
                const float way = k ? 0 : (float(o.boarding) + (o.ship == ShipFlows ? part : 0.f)) / float(std::max(1, sim_.data().colony.ship.boardTicks));
                SitePose v = volunteerPose(way);
                if (k || way <= 0) v.pos += glm::vec3(0.8f * float(k), 0, -0.9f - 0.9f * float(i)), v.face = {0, 1};
                const float beat = std::fmod(v.walked * kStep, 6.2831853f);
                r.people.push_back({world(v.pos), facing(v.face), kTeam[i % 4], !k && o.ship == ShipFlows ? 10 + beat : 0});
            }
        }
    }
}

std::vector<Game::ShipLine> Game::shipLines() const {
    std::vector<ShipLine> v;
    const ShipParams& p = sim_.data().colony.ship;
    const auto given = [&](const Colony& c, size_t part) { return c.given[part] / kSupply; };
    const auto pct = [&](const Colony& c, size_t part) { return p.need[part] ? given(c, part) * 100 / p.need[part] : 100; };
    if (!sim_.team()) {
        const Colony& c = sim_.colony(me_);
        const auto of = [&](size_t part, const char* what) { return num(given(c, part)) + "/" + num(p.need[part]) + " " + what; };
        v.push_back({"", 0, "Hull: " + of(ShipMetals, "metals") + ", " + of(ShipRegolith, "regolith")});
        v.push_back({"", 0, "Fuel: " + of(ShipIce, "ice") + " · " + of(ShipFood, "food")});
        v.push_back({"", 0, "On board: " + num(c.sent) + " of " + num(p.crew) + " people"});
        return v;
    }
    for (size_t i = 0; i < sim_.players(); i++) {
        const Colony& c = sim_.colony(u8(i));
        v.push_back({i == me_ ? "You" : colonyName(u8(i)), i == me_ ? rgba(0xf6ece4) : rgba(kTeamUi[i % 4]), "hull " + num((pct(c, ShipMetals) * p.need[ShipMetals] + pct(c, ShipRegolith) * p.need[ShipRegolith]) / std::max<i64>(1, p.need[ShipMetals] + p.need[ShipRegolith])) + "% · fuel " + num(pct(c, ShipIce)) + "% · food " + num(pct(c, ShipFood)) + "%"});
    }
    v.push_back({"", 0, "On board: " + num(sim_.shipCrew(me_)) + " of " + num(p.crew) + " people"});
    return v;
}
} // namespace rf
