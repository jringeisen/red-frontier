#include "client/grass.h"
#include <algorithm>
#include <numeric>

namespace rf {
constexpr i32 kSquares = Grass::kSide * Grass::kSide, kCellsPer = kCells / Grass::kSide;

void Grass::found(const Terrain& t, u64 seed, const GrassParams& p) {
    p_ = p;
    std::vector<i64> good(size_t(kSquares), 0);
    i32 low = INT32_MAX, high = INT32_MIN;
    const auto height = [&](i32 i) { return t.heightAt(Terrain::cellCentre(Terrain::cellIndex(i % kSide * kCellsPer + kCellsPer / 2, i / kSide * kCellsPer + kCellsPer / 2))); };
    for (i32 i = 0; i < kSquares; i++) { low = std::min(low, height(i)); high = std::max(high, height(i)); }
    // In patches, sooner on low ground where the air is thickest
    for (i32 i = 0; i < kSquares; i++) good[size_t(i)] = noise2(i % kSide, i / kSide, 17, seed * 31 + 5) + noise2(i % kSide, i / kSide, 6, seed * 31 + 6) / 2 - i64(height(i) - low) * 40000 / std::max(1, high - low);
    std::vector<i32> order(size_t(kSquares), 0);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](i32 a, i32 b) { return good[size_t(a)] > good[size_t(b)]; });
    rank_.assign(size_t(kSquares), 0);
    for (i32 n = 0; n < kSquares; n++) rank_[size_t(order[size_t(n)])] = n * 1000 / kSquares;
}

std::vector<u8> Grass::grown(i32 air, const std::vector<u8>& wet) const {
    std::vector<u8> v(rank_.size(), 0);
    if (rank_.empty() || air < p_.from) return v;
    const i32 share = p_.share * 10, span = std::max(1, p_.full - p_.from), ripe = std::max(1, span / 3); // from the first blade until it is thick
    for (i32 i = 0; i < kSquares; i++) {
        i32 near = 3; // squares to the water
        if (wet.size() == v.size()) for (i32 y = std::max(0, i / kSide - 2); y <= std::min(kSide - 1, i / kSide + 2); y++) for (i32 x = std::max(0, i % kSide - 2); x <= std::min(kSide - 1, i % kSide + 2); x++)
            if (wet[size_t(y * kSide + x)]) near = std::min(near, std::max(std::abs(x - i % kSide), std::abs(y - i / kSide)));
        const i32 rank = std::max(0, rank_[size_t(i)] - (3 - near) * 200);
        if (rank >= share) continue;
        const i32 begins = p_.from + static_cast<i32>(i64(span - ripe) * rank / share);
        v[size_t(i)] = static_cast<u8>(std::clamp((air - begins) * 255 / ripe, 0, 255));
    }
    return v;
}
} // namespace rf
