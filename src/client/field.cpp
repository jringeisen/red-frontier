#include "client/field.h"
#include <algorithm>
#include <cmath>

namespace rf {
Field Field::plan(const Sim& s, u8 player, u8 kind, Vec2i a, Vec2i b, float yaw, const std::vector<i32>& waiting, const Amounts& owed) {
    const auto inside = [](Vec2i p) { return Vec2i{std::clamp(p.x, 0, kWorldSize - 1), std::clamp(p.y, 0, kWorldSize - 1)}; };
    const auto square = [](Vec2i p) { return Vec2i{p.x / Sim::kFogCell, p.y / Sim::kFogCell}; };
    const auto lacks = [](Placing p) { return p >= Placing::Ice && p <= Placing::Metals; }; // the place itself is good
    a = inside(a); b = inside(b);
    const Vec2i first = square(a), last = square(b);
    // Along the screen, from the middle of the rectangle. Half a square more on each side: a thin one has no gaps either
    const float c = std::cos(yaw), n = std::sin(yaw), cell = float(Sim::kFogCell), mx = (float(a.x) + float(b.x)) / 2, my = (float(a.y) + float(b.y)) / 2;
    const float dx = float(b.x - a.x) / 2, dy = float(b.y - a.y) / 2, w = std::abs(dx * c + dy * n) + cell / 2, h = std::abs(dy * c - dx * n) + cell / 2;
    const float rx = std::abs(w * c) + std::abs(h * n), ry = std::abs(w * n) + std::abs(h * c); // how far its corners reach
    const Vec2i from = square(inside({i32(mx - rx), i32(my - ry)})), to = square(inside({i32(mx + rx), i32(my + ry)}));
    const auto covers = [&](i32 x, i32 y) {
        if (first.x == last.x && first.y == last.y) return x == first.x && y == first.y; // a click
        if ((x == first.x && y == first.y) || (x == last.x && y == last.y)) return true;
        const float qx = (float(x) + 0.5f) * cell - mx, qy = (float(y) + 0.5f) * cell - my;
        return std::abs(qx * c + qy * n) <= w && std::abs(qy * c - qx * n) <= h;
    };
    Field f;
    for (i32 y = from.y; y <= to.y; y++) for (i32 x = from.x; x <= to.x; x++) {
        if (!covers(x, y)) continue;
        f.squares++;
        const i32 i = y * Sim::kFog + x;
        const Placing p = s.canPlant(player, kind, {x * Sim::kFogCell + Sim::kFogCell / 2, y * Sim::kFogCell + Sim::kFogCell / 2});
        const bool taken = std::find(waiting.begin(), waiting.end(), i) != waiting.end();
        if (x == last.x && y == last.y) f.why = taken ? Placing::Planted : p;
        if (!taken && (p == Placing::Ok || lacks(p))) f.open.push_back(i);
    }
    const auto away = [&](i32 i) { const i32 ax = i % Sim::kFog - first.x, ay = i / Sim::kFog - first.y; return ax * ax + ay * ay; };
    std::stable_sort(f.open.begin(), f.open.end(), [&](i32 l, i32 r) { return away(l) < away(r); });
    f.pays = f.open.size();
    const size_t gifts = kind < kPlantKinds ? s.colony(player).kits[KSeeds] : 0, promised = std::min(gifts, waiting.size()); // seedlings from Earth go first
    if (kind < kPlantKinds && !s.sandbox()) for (size_t r = 0; r < kResources; r++) if (const i32 cost = s.data().climate.plants[kind].cost[r]; cost > 0) {
        const size_t most = gifts - promised + size_t(std::max(0, s.colony(player).whole(Resource(r)) - (owed[r] - i32(promised) * cost)) / cost);
        if (most < f.pays) { f.pays = most; f.why = static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r); }
    }
    return f;
}
Field Field::road(const Sim& s, u8 player, bool lay, Vec2i a, Vec2i b, const std::vector<i32>& waiting, const Amounts& owed) {
    const auto square = [](Vec2i p) { return Vec2i{std::clamp(p.x, 0, kWorldSize - 1) / Sim::kFogCell, std::clamp(p.y, 0, kWorldSize - 1) / Sim::kFogCell}; };
    Vec2i at = square(a);
    const Vec2i to = square(b);
    const bool wide = std::abs(to.x - at.x) >= std::abs(to.y - at.y); // the longer way first
    Field f;
    for (;;) {
        f.squares++;
        const i32 i = at.y * Sim::kFog + at.x;
        const Placing p = s.canRoad(player, lay, {at.x * Sim::kFogCell + Sim::kFogCell / 2, at.y * Sim::kFogCell + Sim::kFogCell / 2});
        const bool taken = std::find(waiting.begin(), waiting.end(), i) != waiting.end();
        f.why = taken ? lay ? Placing::HasRoad : Placing::NoRoad : p;
        if (!taken) { if (p == Placing::Ok || (p >= Placing::Ice && p <= Placing::Metals)) f.open.push_back(i); else if (p != Placing::HasRoad && p != Placing::NoRoad) f.shut.push_back(i); }
        if (at.x == to.x && at.y == to.y) break;
        if (at.x != to.x && (wide || at.y == to.y)) at.x += to.x > at.x ? 1 : -1; else at.y += to.y > at.y ? 1 : -1;
    }
    f.pays = f.open.size();
    if (lay && f.pays && !s.sandbox()) for (size_t r = 0; r < kResources; r++) if (const i32 cost = s.data().colony.roadCost[r]; cost > 0) {
        const size_t most = size_t(std::max(0, s.colony(player).whole(Resource(r)) - owed[r]) / cost);
        if (most < f.pays) { f.pays = most; f.why = static_cast<Placing>(static_cast<size_t>(Placing::Ice) + r); }
    }
    return f;
}
} // namespace rf
