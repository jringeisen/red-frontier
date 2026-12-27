// Integer maths used by the simulation. No floating point anywhere in src/sim.
#pragma once
#include <cstdint>

namespace rf {
using i32 = int32_t;
using i64 = int64_t;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

constexpr i32 kMetre = 1024;      // world units per metre
constexpr i32 kDirOne = 1 << 14;  // length of a direction vector
constexpr i32 kTicksPerSecond = 20;

constexpr i32 cm(i64 v) { return static_cast<i32>(v * kMetre / 100); }

struct Vec2i {
    i32 x = 0, y = 0;
    friend bool operator==(const Vec2i&, const Vec2i&) = default;
};

inline u32 isqrt64(u64 v) {
    u64 r = 0, bit = u64(1) << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return static_cast<u32>(r);
}
inline i64 dist2(Vec2i a, Vec2i b) {
    const i64 dx = i64(a.x) - b.x, dy = i64(a.y) - b.y;
    // Unsigned on purpose: defined even past i64 range, which only wild (corrupt) positions reach.
    // Real positions stay in [0, kWorldSize), so the result is identical to dx*dx + dy*dy there.
    const u64 d = u64(dx) * u64(dx) + u64(dy) * u64(dy);
    return d > u64(INT64_MAX) ? INT64_MAX : i64(d);
}
inline i32 dist(Vec2i a, Vec2i b) { return static_cast<i32>(isqrt64(static_cast<u64>(dist2(a, b)))); }

// Scale (x,y) to length kDirOne. Zero stays zero.
inline Vec2i normalize(i64 x, i64 y) {
    while (x > (i64(1) << 30) || x < -(i64(1) << 30) || y > (i64(1) << 30) || y < -(i64(1) << 30)) { x /= 2; y /= 2; }
    const i64 len = isqrt64(static_cast<u64>(x * x + y * y));
    if (len == 0) return {};
    return {static_cast<i32>(x * kDirOne / len), static_cast<i32>(y * kDirOne / len)};
}

inline i64 floorDiv(i64 a, i64 b) {
    i64 q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return q;
}

// Small self-contained generator (splitmix64): identical on every platform.
struct Rng {
    u64 state = 0;
    u64 next() {
        u64 z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    i32 range(i32 lo, i32 hi) { // inclusive
        return lo + static_cast<i32>(next() % static_cast<u64>(i64(hi) - lo + 1));
    }
};

struct Hasher { // FNV-1a over little-endian bytes of each value
    u64 h = 0xcbf29ce484222325ull;
    void add(u64 v) { for (int i = 0; i < 8; i++) { h ^= (v >> (i * 8)) & 0xff; h *= 0x100000001b3ull; } }
    void add(i32 v) { add(static_cast<u64>(static_cast<u32>(v))); }
};
} // namespace rf
