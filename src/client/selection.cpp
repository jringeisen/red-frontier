#include "client/selection.h"
#include <algorithm>

namespace rf {
static void tidy(std::vector<UnitId>& v) { std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); }
bool Selection::has(UnitId id) const { return std::binary_search(ids_.begin(), ids_.end(), id); }
void Selection::set(std::vector<UnitId> v) { ids_ = std::move(v); tidy(ids_); }
void Selection::add(const std::vector<UnitId>& v) { ids_.insert(ids_.end(), v.begin(), v.end()); tidy(ids_); }
void Selection::toggle(UnitId id) {
    const auto it = std::lower_bound(ids_.begin(), ids_.end(), id);
    if (it != ids_.end() && *it == id) ids_.erase(it); else ids_.insert(it, id);
}
bool Selection::recallGroup(size_t n) { if (groups_[n].empty()) return false; ids_ = groups_[n]; return true; }
void Selection::prune(const Sim& sim) {
    const auto gone = [&](UnitId id) { return sim.find(id) == nullptr; };
    std::erase_if(ids_, gone);
    for (auto& g : groups_) std::erase_if(g, gone);
}
UnitId pickUnit(const Camera& cam, const std::vector<Pickable>& units, glm::vec2 px, float minPx) {
    UnitId best = 0;
    float bestScore = 1;
    for (const auto& u : units) {
        glm::vec2 s;
        if (!cam.project(u.pos, s)) continue;
        const float r = std::max(minPx, u.radius * 1.15f * cam.pixelsPerMetre(u.pos)), score = glm::length(px - s) / r;
        if (score < bestScore) { bestScore = score; best = u.id; }
    }
    return best;
}
std::vector<UnitId> pickBox(const Camera& cam, const std::vector<Pickable>& units, glm::vec2 a, glm::vec2 b, u8 owner) {
    const glm::vec2 lo = glm::min(a, b), hi = glm::max(a, b);
    std::vector<UnitId> out;
    for (const auto& u : units) {
        glm::vec2 s;
        if (u.owner == owner && cam.project(u.pos, s) && s.x >= lo.x && s.y >= lo.y && s.x <= hi.x && s.y <= hi.y) out.push_back(u.id);
    }
    return out;
}
} // namespace rf
