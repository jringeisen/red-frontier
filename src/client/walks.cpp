#include "client/walks.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace rf {
static float square(glm::vec2 d) { return std::max(std::abs(d.x), std::abs(d.y)); }

Door doorOf(glm::vec2 home, int turn, int style, u32 pick) {
    glm::vec2 at(2.9f, 0);                        // apartments: one door for all. The front is +X
    if (style == 0) at = {1.0f, pick % 2 ? 3.5f : -3.5f};
    if (style == 1) { const int k = int(pick % 5); at = {k % 2 ? 1.9f : 1.65f, 5.62f - 2.5f * float(k)}; }
    const auto turned = [&](glm::vec2 v) { for (int i = 0; i < (turn & 3); i++) v = {v.y, -v.x}; return home + v; };
    return {turned(at), turned({7, at.y})};
}

bool Streets::open(glm::vec2 p) const {
    bool pavement = false;
    for (const glm::vec2& h : homes) if (const float d = square(p - h); d < kInner) return false; else pavement |= d <= kPlot;
    for (const Block& b : blocks) if (const glm::vec2 d = glm::abs(p - b.c); d.x < b.half.x && d.y < b.half.y) return false;
    return pavement || !ground || ground(p);
}
bool Streets::open(glm::vec2 a, glm::vec2 b) const {
    const int n = std::max(1, int(std::ceil(glm::length(b - a) / 0.4f)));
    for (int i = 0; i <= n; i++) if (!open(glm::mix(a, b, float(i) / float(n)))) return false;
    return true;
}
std::vector<glm::vec2> Streets::path(glm::vec2 from, glm::vec2 to) const {
    constexpr float margin = 26;                  // how far out of the way one goes
    if (glm::length(to - from) > 130) return {};
    if (open(from, to)) return {from, to};
    const glm::vec2 lo = glm::floor(glm::min(from, to) - margin), hi = glm::ceil(glm::max(from, to) + margin);
    const int w = int(hi.x - lo.x) + 1, h = int(hi.y - lo.y) + 1;
    const auto node = [&](glm::vec2 p) { const glm::ivec2 c(glm::round(p - lo)); return c.y * w + c.x; };
    const auto place = [&](int i) { return lo + glm::vec2(i % w, i / w); };
    const int start = node(from), end = node(to);
    std::vector<float> cost(size_t(w) * size_t(h), 1e9f);
    std::vector<int> back(cost.size(), -1);
    std::vector<int8_t> known(cost.size(), -1);
    const auto free = [&](int i) { int8_t& k = known[size_t(i)]; if (k < 0) k = open(place(i)); return k == 1 || i == end; };
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> next;
    cost[size_t(start)] = 0; next.push({0, start});
    while (!next.empty()) {
        const auto [far, i] = next.top(); next.pop();
        if (i == end) break;
        const float so = cost[size_t(i)];
        if (far > so + glm::length(place(i) - to) + 0.01f) continue; // a better way here was found since
        const int x = i % w, y = i / w;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            if ((!dx && !dy) || x + dx < 0 || y + dy < 0 || x + dx >= w || y + dy >= h) continue;
            const int k = i + dy * w + dx;
            if (!free(k) || (dx && dy && (!free(i + dx) || !free(i + dy * w)))) continue;
            const float c = so + (dx && dy ? 1.41421f : 1.f);
            if (c >= cost[size_t(k)] - 1e-4f) continue;
            cost[size_t(k)] = c; back[size_t(k)] = i;
            next.push({c + glm::length(place(k) - to), k});
        }
    }
    if (back[size_t(end)] < 0) return {};
    std::vector<glm::vec2> steps{to};
    for (int i = back[size_t(end)]; i >= 0 && i != start; i = back[size_t(i)]) steps.push_back(place(i));
    steps.push_back(from);
    std::reverse(steps.begin(), steps.end());
    std::vector<glm::vec2> out{from};             // straight on wherever nothing is in the way
    for (size_t i = 0; i + 1 < steps.size();) {
        size_t k = i + 1;
        while (k + 1 < steps.size() && open(steps[i], steps[k + 1])) k++;
        out.push_back(steps[k]); i = k;
    }
    return out;
}

void Walk::set(std::vector<glm::vec2> p) {
    points = std::move(p); along.clear();
    float m = 0;
    for (size_t i = 0; i < points.size(); i++) { if (i) m += glm::length(points[i] - points[i - 1]); along.push_back(m); }
}
glm::vec2 Walk::at(float m) const {
    if (points.empty()) return glm::vec2(0);
    const size_t i = size_t(std::upper_bound(along.begin(), along.end(), m) - along.begin());
    if (!i) return points.front();
    if (i >= points.size()) return points.back();
    return glm::mix(points[i - 1], points[i], (m - along[i - 1]) / std::max(1e-4f, along[i] - along[i - 1]));
}
glm::vec2 Walk::place(float m, glm::vec2& face) const {
    const float ends = std::min(m, length() - m), round = std::clamp(ends, 0.f, 0.7f);
    const glm::vec2 a = at(m - 0.7f), b = at(m + 0.7f), d = b - a;
    face = glm::length(d) > 0.01f ? glm::normalize(d) : glm::vec2(1, 0);
    return glm::mix(at(m), (at(m - round) + at(m + round)) * 0.5f, 0.6f) + glm::vec2(-face.y, face.x) * 0.45f * std::clamp((ends - 3) / 3, 0.f, 1.f);
}
} // namespace rf
