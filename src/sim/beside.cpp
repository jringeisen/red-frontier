// Neighbours: some buildings work better beside certain others (buildings.ini, likes), and homes want no noise.
// Follows from where the buildings stand, so it is worked out again when they change and is never saved.
#include "sim/sim.h"

namespace rf {
bool Sim::adjoins(const Block& a, const Block& b) const { // from edge to edge, across corners too
    const i32 x = std::max(a.x - b.x - b.w, b.x - a.x - a.w), y = std::max(a.y - b.y - b.h, b.y - a.y - a.h);
    return std::max(x, y) * kCellSize <= data_.colony.beside;
}
bool Sim::likes(const BuildingType& t, u8 other) const { return std::find(t.likes.begin(), t.likes.end(), other) != t.likes.end(); }

Fit Sim::fitAt(u8 player, u8 type, Vec2i p, i32 turn, u32 self) const {
    const BuildingType& t = data_.buildings[type];
    const Block at = footprint(type, p, turn);
    Fit f;
    bool liked = false;
    const bool keen = suits(player, t);
    for (const Building& o : buildings_) {
        if (o.owner != player || o.id == self || !adjoins(at, footprint(o))) continue;
        const BuildingType& ot = typeOf(o);
        if (keen && t.quiet && ot.loud) { f.noise = true; f.links.push_back({o.id, false, false}); }
        if (keen && likes(t, o.type)) { liked = true; f.links.push_back({o.id, true, false}); }
        // What it changes for the other
        if (!suits(player, ot) || !(likes(ot, type) || (ot.quiet && t.loud))) continue;
        bool had = false, noisy = false;
        const Block b = footprint(o);
        for (const Building& q : buildings_) if (q.owner == player && q.id != o.id && q.id != self && adjoins(b, footprint(q))) { had = had || likes(ot, q.type); noisy = noisy || (ot.quiet && typeOf(q).loud); }
        const bool before = had && !noisy, after = (had || likes(ot, type)) && !noisy && !(ot.quiet && t.loud);
        if (before == after) continue;
        f.others += after ? ot.likesPct : -ot.likesPct;
        f.links.push_back({o.id, after, true});
    }
    f.pct = liked && !f.noise ? t.likesPct : 0;
    if (f.noise) std::erase_if(f.links, [](const Fit::Link& l) { return l.good && !l.theirs; }); // what spoils it is what matters
    if (const i32 more = t.housing && type ? skill(player, PGarden) : 0; more && greenAt(at)) { f.green = true; f.pct += more; }
    return f;
}
// Trees that are more than sprouts, or a lake or river
bool Sim::greenAt(const Block& b) const {
    const i32 n = kFogCell / kCellSize, r = data_.colony.beside / kCellSize;
    if (!climate_.plants.empty())
        for (i32 y = std::max(0, (b.y - r) / n); y <= std::min(kFog - 1, (b.y + b.h + r - 1) / n); y++) for (i32 x = std::max(0, (b.x - r) / n); x <= std::min(kFog - 1, (b.x + b.w + r - 1) / n); x++)
            if (const Plant& p = plantAt(y * kFog + x); p.kind == Trees && p.growth >= 64) return true;
    if (hasWater()) for (i32 y = std::max(0, b.y - r); y < std::min(kCells, b.y + b.h + r); y++) for (i32 x = std::max(0, b.x - r); x < std::min(kCells, b.x + b.w + r); x++)
        if (plan_.wet(wetNow_, Terrain::cellIndex(x, y)) != Wet::Dry) return true;
    return false;
}

void Sim::stepBeside() { // once for each change; the finished ones that pipes reach count
    for (Building& b : buildings_) {
        const BuildingType& t = typeOf(b);
        b.fit = 0;
        if (b.green) b.fit = skill(b.owner, PGarden);
        if (!suits(b.owner, t)) continue;
        const Block at = footprint(b);
        bool liked = false, noise = false;
        for (const Building& o : buildings_) {
            if (o.owner != b.owner || o.id == b.id || !o.done || !o.linked) continue;
            const bool good = likes(t, o.type), bad = t.quiet && typeOf(o).loud;
            if ((good || bad) && adjoins(at, footprint(o))) { liked = liked || good; noise = noise || bad; }
        }
        if (liked && !noise) b.fit += t.likesPct;
    }
}
} // namespace rf
