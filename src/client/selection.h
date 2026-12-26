// Which units the player has picked, and Ctrl+number groups. Client side only: the
// simulation never knows about selection, it just receives commands with unit ids.
#pragma once
#include "client/camera.h"
#include "sim/sim.h"
#include <array>

namespace rf {
struct Pickable { UnitId id; u8 owner; u8 type; glm::vec3 pos; float radius; };

class Selection {
public:
    const std::vector<UnitId>& ids() const { return ids_; }
    bool has(UnitId id) const;
    void clear() { ids_.clear(); }
    void set(std::vector<UnitId> v);
    void add(const std::vector<UnitId>& v);
    void toggle(UnitId id);
    void saveGroup(size_t n) { groups_[n] = ids_; }
    bool recallGroup(size_t n);                           // false when the group is empty
    const std::array<std::vector<UnitId>, 10>& groups() const { return groups_; }
    void setGroup(size_t n, std::vector<UnitId> v) { groups_[n] = std::move(v); }
    // Forget units that no longer exist
    void prune(const Sim& sim);
private:
    std::vector<UnitId> ids_;                             // sorted, unique
    std::array<std::vector<UnitId>, 10> groups_;
};
// Unit under the cursor (0 = none). Small or distant units get a minimum clickable size.
UnitId pickUnit(const Camera& cam, const std::vector<Pickable>& units, glm::vec2 px, float minRadiusPx);
std::vector<UnitId> pickBox(const Camera& cam, const std::vector<Pickable>& units, glm::vec2 a, glm::vec2 b, u8 owner);
} // namespace rf
