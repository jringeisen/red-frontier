// Life in the city once the air can be breathed: residents who visit each other on foot. Only to look at.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
constexpr int kPerHome = 3, kMostOut = 90;
constexpr float kPace = 1.5f;                     // metres a second

const Building* Game::homeOf(u32 id) const {
    const Building* b = shown(id);
    if (!b || !b->done || !isHome(sim_.typeOf(*b))) return nullptr;
    const Look l = lookOf(*b);
    return l.home && l.up >= 1 ? b : nullptr;
}
Door Game::frontDoor(const Building& b, u32 who) const { return doorOf(toMetres(b.pos), b.turn, City::style(b.pos), who); }

// What stands where, whenever that has changed. Whoever finds the way blocked looks for another one.
void Game::seeStreets() {
    u64 h = 5;
    const auto mix = [&](u64 v) { h = (h ^ v) * 0x100000001b3ull; };
    for (const Building& b : shown_) mix(u64(b.id) << 1 | u64(homeOf(b.id) != nullptr));
    for (const Deposit& d : sim_.deposits()) mix(d.amount > 0);
    mix(sim_.climateWet());
    for (size_t p = 0; p < sim_.players(); p++) mix(u64(sim_.colony(u8(p)).people));
    if (h == streetsFor_) return;
    streetsFor_ = h;
    streets_.homes.clear(); streets_.blocks.clear();
    std::vector<u32> homes;
    for (const Building& b : shown_) {
        if (homeOf(b.id)) { streets_.homes.push_back(toMetres(b.pos)); homes.push_back(b.id); }
        else streets_.blocks.push_back({toMetres(b.pos), halfOf(b) + 0.3f});
    }
    for (const Deposit& d : sim_.deposits()) if (d.amount > 0) streets_.blocks.push_back({toMetres(d.pos), glm::vec2(5.5f)});
    for (const KeySite& k : sim_.sites()) streets_.blocks.push_back({toMetres(k.pos), glm::vec2(2.5f)});
    streets_.ground = [this](glm::vec2 p) {
        if (p.x < 2 || p.y < 2 || p.x > 1021 || p.y > 1021) return false;
        return sim_.terrain().passableAt(toSim(p)) && !(sim_.climateWet() && sim_.wetAt(toSim(p)) != Wet::Dry);
    };
    std::erase_if(residents_, [&](const Resident& r) { return !homeOf(r.from); });
    // Never more of them than people live in the colony: nobody walks through a city that has died out
    int room[4] = {};
    for (size_t p = 0; p < sim_.players() && p < 4; p++) room[p] = sim_.colony(u8(p)).people;
    std::erase_if(residents_, [&](const Resident& r) { return --room[shown(r.from)->owner % 4] < 0; });
    for (u32 id : homes) {
        int here = 0, &left = room[shown(id)->owner % 4];
        for (const Resident& r : residents_) here += r.home == id;
        for (; here < kPerHome && left > 0 && int(residents_.size()) < kMostOut; here++, left--) {
            Resident r; r.home = r.from = id; r.who = residentsBorn_++; r.wait = rnd() * 25;
            residents_.push_back(std::move(r));
        }
    }
    for (Resident& r : residents_) {
        if (r.wait > 0) continue;
        bool clear = homeOf(r.to) != nullptr;
        const auto& p = r.walk.points; // but for the garden paths at both ends
        for (size_t i = 1; clear && i + 2 < p.size(); i++) if (r.walk.along[i + 1] > r.along) clear = streets_.open(p[i], p[i + 1]);
        if (clear) continue;
        const Building* to = homeOf(r.to) ? homeOf(r.to) : homeOf(r.from);
        const glm::vec2 at = r.walk.at(r.along);
        const Door d = frontDoor(*to, r.who);
        std::vector<glm::vec2> way = streets_.open(at) ? streets_.path(at, d.gate) : std::vector<glm::vec2>{};
        if (way.empty()) { r.wait = 5 + rnd() * 20; continue; } // nowhere to go
        way.push_back(d.door);
        r.to = to->id; r.walk.set(std::move(way)); r.along = r.before = 0;
    }
}
void Game::leaveHome(Resident& r) {
    const Building* here = homeOf(r.from);
    if (!here) return;
    r.wait = 6 + rnd() * 22;                      // unless a way is found
    if (sim_.storm() || sim_.thunder() || (sim_.night() && rnd() > 0.25f) || (sim_.raining() && rnd() > 0.4f)) return;
    std::vector<const Building*> near;            // neighbours of the same colony, the nearest first
    for (const Building& b : shown_) if (b.id != here->id && b.owner == here->owner && homeOf(b.id)) near.push_back(&b);
    std::sort(near.begin(), near.end(), [&](auto* a, auto* b) { return dist2(a->pos, here->pos) < dist2(b->pos, here->pos); });
    near.resize(std::min<size_t>(near.size(), 4));
    const Door out = frontDoor(*here, r.who);
    std::vector<glm::vec2> way{out.door};
    const Building* to = here;
    if (!near.empty() && rnd() < 0.85f) {
        to = near[size_t(rnd() * float(near.size())) % near.size()];
        const std::vector<glm::vec2> found = streets_.path(out.gate, frontDoor(*to, r.who).gate);
        if (found.empty()) to = here; else way.insert(way.end(), found.begin(), found.end());
    }
    if (to == here) { // once round the block
        const glm::vec2 c = toMetres(here->pos);
        const float turn = rnd() < 0.5f ? 1.f : -1.f, first = std::atan2(out.gate.y - c.y, out.gate.x - c.x);
        way.push_back(out.gate);
        std::vector<std::pair<float, glm::vec2>> corners;
        for (float x : {-7.f, 7.f}) for (float y : {-7.f, 7.f}) { float a = turn * (std::atan2(y, x) - first); if (a < 0) a += glm::two_pi<float>(); corners.push_back({a, c + glm::vec2(x, y)}); }
        std::sort(corners.begin(), corners.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (const auto& [a, p] : corners) way.push_back(p);
        way.push_back(out.gate);
    }
    way.push_back(frontDoor(*to, r.who).door);
    r.to = to->id; r.walk.set(std::move(way)); r.along = r.before = 0; r.wait = 0;
}
void Game::tickResidents() {
    if (!city_.open()) { residents_.clear(); streetsFor_ = 0; return; }
    if (!streetsFor_ || sim_.tick() % 10 == 0) seeStreets();
    const float step = kPace * (sim_.raining() ? 1.8f : 1.f) / kTicksPerSecond;
    for (Resident& r : residents_) {
        r.before = r.along;
        if (r.wait > 0) { if ((r.wait -= 1.f / kTicksPerSecond) <= 0) leaveHome(r); continue; }
        r.along += step * (0.88f + 0.06f * float(r.who * 7 % 5));
        if (r.along >= r.walk.length()) { r.from = r.to; r.wait = 6 + rnd() * 22; }
    }
}
bool Game::residentAt(const Resident& r, glm::vec2& p, glm::vec2& face, float& walked) const {
    if (r.wait > 0) return false;
    walked = glm::mix(r.before, r.along, std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f));
    p = r.walk.place(walked, face);
    // Out of the way of a rover
    for (size_t i = 0; i < views_.size(); i++) {
        const View& v = views_[i];
        const glm::vec2 q = p - glm::vec2(v.pos.x, v.pos.z), side(-face.y, face.x);
        if (!v.seen || std::abs(q.x) > 3.5f || std::abs(q.y) > 3.5f || sim_.flies(sim_.units()[i])) continue;
        const float a = glm::dot(q, face), l = glm::dot(q, side), room = std::sqrt(std::max(0.f, 3.4f * 3.4f - a * a));
        if (std::abs(l) < room) p += side * ((l < 0 ? -room : room) - l);
    }
    return true;
}
std::vector<glm::vec2> Game::residentsOut() const {
    std::vector<glm::vec2> v;
    glm::vec2 p, f; float w;
    for (const Resident& r : residents_) if (residentAt(r, p, f, w)) v.push_back(p);
    return v;
}
static const glm::vec3 wear[] = {{0.62f, 0.10f, 0.08f}, {0.75f, 0.50f, 0.08f}, {0.10f, 0.32f, 0.14f}, {0.08f, 0.16f, 0.42f}, {0.36f, 0.12f, 0.34f}, {0.60f, 0.58f, 0.52f}, {0.06f, 0.34f, 0.38f}};
// Children in the yard of a school by day, when it does not rain. Where they are follows from the clock alone
void Game::drawChildren(Renderer& r) {
    children_ = 0;
    if (!city_.open() || sim_.night() || sim_.raining() || sim_.storm() || sim_.thunder()) return;
    const float now = float(double(sim_.tick() % (kTicksPerSecond * 86400)) / kTicksPerSecond + double(acc_));
    for (const Building& b : shown_) {
        if (!sim_.typeOf(b).teach || !b.done || b.running != Running::Working || !sim_.visible(me_, b.pos) || !cam_.visible(sitePoint(b.pos), 12)) continue;
        const glm::vec2 c = toMetres(b.pos);
        const float floor = baseHeight(b) + 0.18f;    // as in tools/make_civic.py, which has y the other way round
        const auto put = [&](glm::vec2 at, glm::vec2 face, float up, float step, u32 who) {
            children_++;
            for (int i = 0; i < (b.turn & 3); i++) at = {at.y, -at.x}, face = {face.y, -face.x};
            const float yaw = -std::atan2(face.y, face.x);
            r.people.push_back({{c.x + at.x, floor + up, c.y + at.y}, {0, std::sin(yaw / 2), 0, std::cos(yaw / 2)}, wear[who * 3 % std::size(wear)], step, 1 + int(who % 2), 0.62f + 0.05f * float(who % 3)});
        };
        const auto dice = [&](u32 n, u32 k) { u32 h = (n * 73856093u) ^ (k * 19349663u) ^ (b.id * 83492791u); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return float(h % 1000) / 1000.f; };
        for (u32 k = 0; k < 6; k++) { // they run from place to place on the open middle of the yard, and stop for a breath
            constexpr float leg = 3.2f;
            const float t = now / leg + float(k) * 0.37f;
            const u32 n = u32(t);
            const auto spot = [&](u32 i) { return glm::vec2(1.9f + 3.7f * dice(i, k * 2), -1.8f + 3.3f * dice(i, k * 2 + 1)); };
            const glm::vec2 from = spot(n), to = spot(n + 1), way = to - from;
            const float far = glm::length(way), go = std::min(1.f, (t - float(n)) * 1.35f), at = go * far;
            const bool runs = go < 1 && far > 0.3f;
            const float beat = std::fmod(at * 5.2f + float(k), glm::two_pi<float>());
            put(from + way * go, far > 0.01f ? way / far : glm::vec2(1, 0), runs ? 0.10f * std::abs(std::cos(beat)) : 0, runs ? 10 + beat : 0, k + b.id);
        }
        { // one hops along the chalk squares and back
            const float t = std::fmod(now * 1.6f + float(b.id), 10.f), i = t < 5 ? t : 10 - t, h = i - std::floor(i);
            put({-0.35f, 6.3f - i * 0.46f}, {0, t < 5 ? -1.f : 1.f}, 0.8f * h * (1 - h), 0, 7 + b.id);
        }
        put({5.6f, -5.35f}, {0.2f, 1}, 1.45f, 0, 8 + b.id);   // one looks down from the top of the slide
        put({5.45f, 2.9f}, {-1, 0.1f}, 0, 0, 9 + b.id);       // and one stands at the sand
    }
}
void Game::drawResidents(Renderer& r) {
    drawChildren(r);
    glm::vec2 q, face; float walked;
    for (const Resident& one : residents_) {
        if (!residentAt(one, q, face, walked) || !sim_.visible(me_, toSim(q))) continue;
        glm::vec3 p(q.x, ground_.height(q.x, q.y), q.y);
        for (u32 id : {one.from, one.to}) if (const Building* b = shown(id)) { // the pavement is a step above the street
            const glm::vec2 d = glm::abs(q - toMetres(b->pos));
            p.y = glm::mix(p.y, std::max(p.y, baseHeight(*b) + 0.32f), std::clamp((8.1f - std::max(d.x, d.y)) / 0.6f, 0.f, 1.f));
        }
        const float t = std::fmod(walked * 2.6f + float(one.who) * 1.7f, glm::two_pi<float>()), yaw = -std::atan2(face.y, face.x);
        p.y += 0.07f * std::abs(std::cos(t));
        r.people.push_back({p, {0, std::sin(yaw / 2), 0, std::cos(yaw / 2)}, wear[one.who * 5 % std::size(wear)], 10 + t, 1 + int(one.who % 2)});
    }
}
} // namespace rf
