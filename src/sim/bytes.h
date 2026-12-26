// Values to and from bytes, the same on every computer: whole numbers, low byte first.
// One description of a thing serves both ways: it is handed a Writer or a Reader.
#pragma once
#include "sim/fixed.h"
#include <array>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace rf {
using Bytes = std::vector<u8>;

struct Writer {
    static constexpr bool reading = false;
    Bytes out;
    template <class T> requires(std::is_integral_v<T> || std::is_enum_v<T>) void operator()(T& v) {
        auto n = static_cast<u64>(v);
        for (size_t i = 0; i < sizeof(T); i++, n >>= 8) out.push_back(static_cast<u8>(n));
    }
    void operator()(Vec2i& v) { (*this)(v.x); (*this)(v.y); }
    template <class T, size_t N> void operator()(std::array<T, N>& a) { for (T& v : a) (*this)(v); }
    void operator()(std::string& s) { size(s.size(), 0); for (char& c : s) (*this)(c); }
    size_t size(size_t n, size_t) { auto v = static_cast<u32>(n); (*this)(v); return n; }
    template <class T> void put(T v) { (*this)(v); }
    void block(const Bytes& b) { size(b.size(), 0); out.insert(out.end(), b.begin(), b.end()); }
};

// Throws std::runtime_error rather than read past the end or accept a wild size.
struct Reader {
    static constexpr bool reading = true;
    std::span<const u8> in;
    void need(size_t n) const { if (in.size() < n) throw std::runtime_error("the data ends too early"); }
    template <class T> requires(std::is_integral_v<T> || std::is_enum_v<T>) void operator()(T& v) {
        need(sizeof(T));
        u64 n = 0;
        for (size_t i = 0; i < sizeof(T); i++) n |= u64(in[i]) << (i * 8);
        in = in.subspan(sizeof(T));
        if constexpr (std::is_same_v<T, bool>) { if (n > 1) throw std::runtime_error("bad data"); }
        v = static_cast<T>(n);
    }
    void operator()(Vec2i& v) { (*this)(v.x); (*this)(v.y); }
    template <class T, size_t N> void operator()(std::array<T, N>& a) { for (T& v : a) (*this)(v); }
    void operator()(std::string& s) { s.resize(size(0, 4096)); for (char& c : s) (*this)(c); }
    size_t size(size_t, size_t most) { u32 n = 0; (*this)(n); if (n > most) throw std::runtime_error("bad data"); return n; }
    template <class T> T get() { T v{}; (*this)(v); return v; }
    Bytes block(size_t most) { const size_t n = size(0, most); need(n); Bytes b(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(n)); in = in.subspan(n); return b; }
};
// A list of things described by f(archive, item)
template <class A, class T, class F> void each(A& a, std::vector<T>& v, size_t most, F&& f) {
    const size_t n = a.size(v.size(), most);
    if constexpr (A::reading) { v.clear(); v.resize(n); }
    for (T& x : v) f(a, x);
}
inline u64 digestOf(std::span<const u8> b) { u64 h = 0xcbf29ce484222325ull; for (u8 c : b) { h ^= c; h *= 0x100000001b3ull; } return h; }
} // namespace rf
