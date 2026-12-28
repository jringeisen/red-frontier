#include "client/boats.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <queue>

namespace rf {
constexpr float kPi = glm::pi<float>();
static glm::vec2 toward(float yaw) { return {std::cos(yaw), std::sin(yaw)}; }

// ---- the jetty ----------------------------------------------------------------------------
int Jetty::turn() const { return std::abs(dir.x) >= std::abs(dir.y) ? (dir.x > 0 ? 0 : 2) : dir.y > 0 ? 3 : 1; }
Jetty Jetty::find(glm::vec2 c, float half, const std::function<bool(glm::vec2)>& water) {
    Jetty best; float least = 1e9f;
    for (float narrow : {4.f, 1.f}) for (int k = 0; !(narrow < 2 && best.length > 0) && k < 64; k++) {
        Jetty j; j.dir = toward(float(k) * kPi / 32);
        const float side = std::max(std::abs(j.dir.x), std::abs(j.dir.y));
        j.from = c + j.dir * (half / side);
        while (j.shore < 20 && !water(j.at(j.shore))) j.shore += 0.5f;
        if (j.shore >= 20) continue;
        float run = 0;                            // how far the water goes on
        while (run < 16 && water(j.at(j.shore + run))) run += 1;
        if (run < narrow) continue;
        j.length = std::ceil((j.shore + 8) / 2) * 2;
        float cost = j.shore + (1 - side) * 16 - run * 0.6f; // straight out of the gate looks best
        for (float a : {1.f, 4.f, 7.f}) for (float b : {-3.f, 3.f}) cost += water(j.at(j.length - a, b)) ? 0 : 1.5f; // boats lie on both sides
        if (cost < least) { least = cost; best = j; }
    }
    return best;
}

// ---- the lake -----------------------------------------------------------------------------
int Bay::index(glm::vec2 p) const {
    const glm::vec2 q = glm::floor((p - corner_) / kCell);
    return q.x < 0 || q.y < 0 || q.x >= float(n_) || q.y >= float(n_) ? -1 : int(q.y) * n_ + int(q.x);
}
int Bay::room(glm::vec2 p) const { const int i = index(p); return i < 0 ? 0 : room_[size_t(i)]; }
void Bay::measure() {
    for (uint8_t& r : room_) if (r) r = 255;
    std::queue<int> next;
    for (int i = 0; i < n_ * n_; i++) if (const int x = i % n_, y = i / n_; room_[size_t(i)] && (x == 0 || y == 0 || x == n_ - 1 || y == n_ - 1)) room_[size_t(i)] = 1, next.push(i);
    const auto spread = [&](int i, int d) {
        for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) {
            const int x = i % n_ + u, y = i / n_ + v;
            if (x < 0 || y < 0 || x >= n_ || y >= n_) continue;
            if (uint8_t& r = room_[size_t(y * n_ + x)]; r == 255) { r = uint8_t(std::min(d, 200)); next.push(y * n_ + x); }
        }
    };
    for (int i = 0; i < n_ * n_; i++) if (!room_[size_t(i)]) spread(i, 1);
    while (!next.empty()) { const int i = next.front(); next.pop(); spread(i, room_[size_t(i)] + 1); }
}
void Bay::found(const Jetty& own, const std::vector<Jetty>& all, float reach, const std::function<bool(glm::vec2)>& water) {
    const glm::vec2 head = own.at(own.length);
    n_ = int(reach / kCell) * 2;
    corner_ = glm::floor(head / kCell) * kCell - reach;
    room_.assign(size_t(n_) * size_t(n_), 0);
    for (int i = 0; i < n_ * n_; i++) {
        const glm::vec2 p = centre(i);
        bool wet = water(p);
        for (const Jetty& j : all) if (wet && j.length > 0) { // nobody sails through a jetty
            const glm::vec2 q = p - j.from;
            const float a = glm::dot(q, j.dir), b = std::abs(q.x * j.dir.y - q.y * j.dir.x);
            wet = a < -1 || a > j.length + 1 || b > 2;
        }
        room_[size_t(i)] = wet ? 255 : 0;
    }
    measure();

    // Berths: on both sides of the jetty, then at anchor further out
    berths.clear();
    const glm::vec2 side(-own.dir.y, own.dir.x);
    std::vector<Berth> poor;
    const auto berth = [&](glm::vec2 p, glm::vec2 face, bool backs) {
        const Berth b{p, face, backs ? p - face * 9.f : p - face * 8.f, backs ? p - face * 9.f : p + face * 8.f};
        bool good = open(b.in) && open(b.out);
        for (float a = backs ? -9.f : -8.f; a <= (backs ? 3.f : 8.f); a += 0.5f) for (float s : {-1.f, 1.f}) good = good && water(p + face * a + glm::vec2(-face.y, face.x) * s);
        (good ? berths : poor).push_back(b);
    };
    for (float s : {1.f, -1.f}) berth(own.at(own.length - 4, s * 3.1f), -own.dir, true); // the bow to the shore: they back out
    for (float s : {1.f, -1.f}) berth(own.at(own.length - 4, s * 6.1f), -own.dir, true); // a second one beside the first
    for (float a : {12.f, 17.f, 22.f}) berth(own.at(own.length + a), side, false);
    if (berths.empty()) for (const Berth& b : poor) if (open(b.pos) && open(b.in) && open(b.out)) berths.push_back(b);

    // Nobody sails over a boat that lies in its berth
    for (size_t k = 0; k < std::min<size_t>(berths.size(), 3); k++) for (int i = 0; i < n_ * n_; i++) {
        const glm::vec2 q = centre(i) - berths[k].pos;
        const float a = std::abs(glm::dot(q, berths[k].face)), b = glm::length(q - berths[k].face * glm::dot(q, berths[k].face));
        if (a < 5 && b < 3) room_[size_t(i)] = 0;
    }
    measure();

    // Fishing grounds: with room all round, and not at the other end of a long lake
    grounds.clear();
    int most = 0;
    const auto near = [&](int i) { const float d = glm::length(centre(i) - head); return d > 12 && d < 85; };
    for (int i = 0; i < n_ * n_; i++) if (near(i)) most = std::max(most, int(room_[size_t(i)]));
    for (int i = 0; most && i < n_ * n_; i++) if (near(i) && room_[size_t(i)] >= std::min(4, most)) grounds.push_back(centre(i));
}
bool Bay::clear(glm::vec2 a, glm::vec2 b) const {
    const int n = std::max(1, int(glm::length(b - a)));
    for (int i = 0; i <= n; i++) if (room(glm::mix(a, b, float(i) / float(n))) < 2) return false;
    return true;
}
std::vector<glm::vec2> Bay::path(glm::vec2 a, glm::vec2 b) const {
    int from = index(a); const int to = index(b);
    if (from >= 0 && !room_[size_t(from)]) {      // squeezed against something: first to the nearest open water
        float least = 1e9f; const int i = from;
        for (int v = -3; v <= 3; v++) for (int u = -3; u <= 3; u++) {
            const int x = i % n_ + u, y = i / n_ + v;
            if (x < 0 || y < 0 || x >= n_ || y >= n_ || !room_[size_t(y * n_ + x)]) continue;
            if (const float d = glm::length(centre(y * n_ + x) - a); d < least) { least = d; from = y * n_ + x; }
        }
    }
    if (from < 0 || to < 0 || !room_[size_t(from)] || !room_[size_t(to)]) return {};
    std::vector<float> cost(room_.size(), 1e9f);
    std::vector<int> back(room_.size(), -1);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> next;
    cost[size_t(from)] = 0; next.push({0, from});
    while (!next.empty()) {
        const auto [c, i] = next.top(); next.pop();
        if (c > cost[size_t(i)]) continue;
        if (i == to) break;
        for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) {
            const int x = i % n_ + u, y = i / n_ + v, k = y * n_ + x;
            if ((!u && !v) || x < 0 || y < 0 || x >= n_ || y >= n_ || !room_[size_t(k)] || !room_[size_t(i / n_ * n_ + x)] || !room_[size_t(y * n_ + i % n_)]) continue; // not round a corner either
            const float step = (u && v ? 1.414f : 1.f) * (room_[size_t(k)] < 2 ? 9.f : room_[size_t(k)] < 3 ? 2.5f : 1.f); // well off the shore
            if (c + step < cost[size_t(k)]) { cost[size_t(k)] = c + step; back[size_t(k)] = i; next.push({c + step, k}); }
        }
    }
    if (from != to && back[size_t(to)] < 0) return {};
    std::vector<glm::vec2> steps{b};
    for (int i = back[size_t(to)]; i >= 0 && i != from; i = back[size_t(i)]) steps.push_back(centre(i));
    steps.push_back(a);
    std::reverse(steps.begin(), steps.end());
    std::vector<glm::vec2> out{a};
    for (size_t i = 0; i + 1 < steps.size();) {
        size_t k = i + 1;
        while (k + 1 < steps.size() && clear(steps[i], steps[k + 1])) k++;
        out.push_back(steps[k]); i = k;
    }
    return out;
}

// ---- a boat -------------------------------------------------------------------------------
void Boat::moor(const Bay& bay, size_t at, u32 id) {
    berth = at; seed = id * 7919u + u32(at) * 104729u + 17;
    if (at < bay.berths.size()) { pos = before = bay.berths[at].pos; yaw = yawBefore = std::atan2(bay.berths[at].face.y, bay.berths[at].face.x); }
    port = pos;
    doing = Moored; speed = 0; wait = 2 + float(at) * 4 + rnd() * 3; wake.clear();
}
void Boat::turnTo(glm::vec2 d, float dt) {
    float by = std::remainder(std::atan2(d.y, d.x) - yaw, 2 * kPi);
    by = std::clamp(by, -0.85f * dt, 0.85f * dt);
    yaw = std::remainder(yaw + by, 2 * kPi);
}
bool Boat::head(const Bay& bay, glm::vec2 to, Doing as) {
    const std::vector<glm::vec2> w = bay.path(pos, to);
    if (w.empty()) return false;
    go(w, as);
    return true;
}
constexpr float kGate = 15;                       // metres before the berth
bool Boat::atJetty() const { return doing == Leaving || doing == Landing || (doing == Homing && way.length() - along < kGate) || (doing == Sailing && along < 11); }
bool Boat::blocked(const std::vector<Boat*>& fleet, glm::vec2 course) const {
    bool first = true;                            // those earlier in the list have the right of way
    for (const Boat* o : fleet) {
        if (o == this) { first = false; continue; }
        const glm::vec2 q = o->pos - pos;
        if (o->out() && glm::length(q) < (first ? 11 : 6.5f) && glm::dot(q, course) > 0.25f * glm::length(q)) return true;
    }
    return false;
}
void Boat::step(const Bay& bay, bool stay, const std::vector<Boat*>& fleet, float dt) {
    before = pos; yawBefore = yaw;
    for (Foam& f : wake) f.age += dt;
    std::erase_if(wake, [](const Foam& f) { return f.age > 6; });
    if (berth >= bay.berths.size()) return;
    const Berth& home = bay.berths[berth];
    if (stay && (doing == Sailing || doing == Fishing)) { if (!head(bay, home.in, Homing)) { doing = Fishing; wait = 3; } }
    if (doing == Moored) {
        speed = 0;
        if (stay) { wait = std::max(wait, 3 + float(berth) * 4); return; } // they do not all leave at once
        if ((wait -= dt) > 0 || bay.grounds.empty()) return;
        float best = -1;
        for (int k = 0; k < 6; k++) { // where no other boat is
            const glm::vec2 g = bay.grounds[size_t(rnd() * float(bay.grounds.size())) % bay.grounds.size()];
            float apart = 60;
            for (const Boat* o : fleet) if (o != this && o->out()) apart = std::min(apart, glm::length(o->goal - g));
            if (apart > best) { best = apart; goal = g; }
        }
        for (const Boat* o : fleet) if (o != this && glm::length(o->port - port) < 30 && (o->atJetty() || (o->out() && glm::length(o->pos - home.out) < 9))) { wait = 1.5f; return; } // one at a time at the jetty
        if (bay.path(home.out, goal).empty()) { wait = 10; return; }
        go({pos, home.out}, Leaving);
        return;
    }
    if (doing == Fishing) { // slowly round in a wide curve, the net behind it
        speed += std::clamp(0.45f - speed, -dt, dt);
        yaw = std::remainder(yaw + 0.16f * dt, 2 * kPi);
        if (const glm::vec2 q = pos + toward(yaw) * speed * dt; bay.room(q) >= 2) pos = q;
        if ((wait -= dt) <= 0 && !head(bay, home.in, Homing)) wait = 3;
        return;
    }
    const bool slow = doing == Leaving || doing == Landing;
    const float left = way.length() - along, most = slow ? 1.4f : stay ? 4.6f : 3.6f;
    glm::vec2 face = home.face;                   // along the jetty it keeps its bow where it is
    float part = 1;
    if (!slow) {
        const glm::vec2 d = way.at(along + 3) - way.at(std::max(0.f, along - 2));
        face = glm::length(d) > 0.01f ? glm::normalize(d) : toward(yaw);
        part = std::max(0.08f, glm::dot(face, toward(yaw))); // it swings round first
    } else if (doing == Landing) part = std::max(0.f, glm::dot(face, toward(yaw)) * 3 - 2);
    turnTo(face, dt);
    if (!atJetty() && blocked(fleet, face)) part *= 0.12f; // whoever has the jetty goes on
    if (doing == Homing && left >= kGate && left < kGate + 4) for (const Boat* o : fleet) if (o != this && glm::length(o->port - port) < 30 && o->atJetty()) part = 0;
    const float want = std::min(most, 0.35f + left * 0.45f) * part;
    speed += std::clamp(want - speed, -2.5f * dt, 1.1f * dt);
    if (doing == Homing && part <= 0) speed = std::min(speed, std::max(0.f, left - kGate - 0.05f)); // it waits outside
    along += speed * dt;
    const float ends = std::min(along, way.length() - along), round = std::clamp(ends, 0.f, 3.f);
    pos = slow ? way.at(along) : (way.at(along - round) + way.at(along) + way.at(along + round)) / 3.f;
    float aside = 0;                              // round whoever is ahead, on the nearer side; to the right if both would do
    const glm::vec2 right(-face.y, face.x);
    if (!slow && along > 5 && way.length() - along > 12) for (const Boat* o : fleet) {
        if (o == this || !o->out()) continue;
        const float a = glm::dot(o->pos - pos, face), l = glm::dot(o->pos - pos, right);
        if (a > -5 && a < 15 && std::abs(l) < 5.5f) { const float by = l > 0.4f ? l - 5.5f : 5.5f + l; if (std::abs(by) > std::abs(aside)) aside = by; }
    }
    dodge += std::clamp(aside - dodge, -1.3f * dt, 1.3f * dt);
    if (slow) dodge = 0;
    const glm::vec2 aim = pos + right * dodge;
    if (bay.room(aim) >= 2) pos = aim;
    else { dodge -= std::clamp(dodge, -3 * dt, 3 * dt); if (const glm::vec2 less = pos + right * dodge; bay.open(less)) pos = less; }
    if (!slow && !bay.open(pos)) pos = way.at(along); // no short cuts over land
    if (const glm::vec2 by = pos - before; glm::length(by) > 6 * dt) if (const glm::vec2 near = before + glm::normalize(by) * 6.f * dt; slow || bay.open(near)) pos = near; // and no leaps
    if (!slow && speed > 0.8f && (wake.empty() || wake.back().age > 0.25f)) wake.push_back({pos - toward(yaw) * 3.2f, toward(yaw), 0});
    if (along < way.length() - 0.02f) return;
    switch (doing) {
    case Leaving: if (!head(bay, stay ? home.in : goal, stay ? Homing : Sailing)) { doing = Fishing; wait = 3; } break;
    case Sailing: doing = Fishing; wait = 14 + rnd() * 14; break;
    case Homing: go({pos, home.pos}, Landing); break;
    case Landing: doing = Moored; speed = 0; wait = 7 + rnd() * 7; break;
    default: break;
    }
}
} // namespace rf
