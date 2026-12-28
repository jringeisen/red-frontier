#include "app/renderer.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace rf {
void UiCanvas::load(const std::string& dir) {
    int n = 0;
    stbi_uc* px = stbi_load((dir + "/ui/font.png").c_str(), &aw, &ah, &n, 1);
    if (!px) fatal("Missing assets/ui/font.png");
    fontH_ = ah;
    int iw = 0, ih = 0;
    stbi_uc* ic = stbi_load((dir + "/ui/icons.png").c_str(), &iw, &ih, &n, 4);
    if (!ic || iw != aw) fatal("Missing or wrong assets/ui/icons.png");
    ah += ih;
    atlas.resize(size_t(aw) * size_t(ah) * 4);
    for (size_t i = 0; i < size_t(aw) * size_t(fontH_); i++) for (size_t k = 0; k < 4; k++) atlas[i * 4 + k] = px[i];
    for (size_t i = 0, o = size_t(aw) * size_t(fontH_) * 4; i < size_t(iw) * size_t(ih) * 4; i++) atlas[o + i] = i % 4 == 3 ? ic[i] : uint8_t(ic[i] * ic[i | 3] / 255);
    stbi_image_free(px); stbi_image_free(ic);
    for (int y = fontH_ - 8; y < fontH_; y++) for (int x = aw - 8; x < aw; x++) for (int k = 0; k < 4; k++) atlas[size_t(y * aw + x) * 4 + size_t(k)] = 255; // solid patch for rectangles
    std::ifstream f(dir + "/ui/font.txt");
    std::string tag;
    f >> tag >> size_;
    uint32_t cp;
    Glyph g{};
    while (f >> cp >> g.x >> g.y >> g.w >> g.h >> g.ox >> g.oy >> g.adv) { g.ok = true; if (cp < 128) ascii_[cp] = g; else extra_.emplace_back(cp, g); }
}
const UiCanvas::Glyph& UiCanvas::glyph(uint32_t cp) const {
    if (cp < 128 && ascii_[cp].ok) return ascii_[cp];
    for (const auto& e : extra_) if (e.first == cp) return e.second;
    return ascii_['?'];
}
static uint32_t nextCp(const std::string& s, size_t& i) {
    const auto c = static_cast<uint8_t>(s[i++]);
    if (c < 0x80) return c;
    const int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
    uint32_t v = c & (0x3f >> n);
    for (int k = 0; k < n && i < s.size(); k++) v = v << 6 | (static_cast<uint8_t>(s[i++]) & 0x3f);
    return v;
}
void UiCanvas::rect(float x, float y, float w, float h, uint32_t c) {
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah));
    const UiVertex a{{x, y}, uv, c}, b{{x + w, y}, uv, c}, d{{x, y + h}, uv, c}, e{{x + w, y + h}, uv, c};
    for (const auto& v : {a, b, d, b, e, d}) verts.push_back(v);
}
void UiCanvas::icon(int n, float x, float y, float size, float a, uint32_t rgb) {
    constexpr float cell = 192;
    const float u = float(n % 5) * cell, v = float(fontH_) + float(n / 5) * cell;
    const auto P = [&](float i, float j) { return UiVertex{{x + i * size, y + j * size}, {(u + 1 + i * (cell - 2)) / float(aw), (v + 1 + j * (cell - 2)) / float(ah)}, rgba(rgb, a)}; };
    for (const auto& q : {P(0, 0), P(1, 0), P(0, 1), P(1, 0), P(1, 1), P(0, 1)}) verts.push_back(q);
}
void UiCanvas::line(glm::vec2 a, glm::vec2 b, float w, uint32_t c) {
    const float len = glm::length(b - a);
    if (len < 1e-3f) return;
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah)), d = (b - a) / len, s = glm::vec2(-d.y, d.x) * w * 0.5f;
    const UiVertex p{a - s, uv, c}, q{b - s, uv, c}, r{a + s, uv, c}, t{b + s, uv, c};
    for (const auto& v : {p, q, r, q, t, r}) verts.push_back(v);
}
void UiCanvas::picture(float x, float y, float w, float h) {
    pictureAt = verts.size();
    const auto P = [&](float i, float j) { return UiVertex{{x + i * w, y + j * h}, {i, j}, rgba(0xffffff)}; };
    for (const auto& q : {P(0, 0), P(1, 0), P(0, 1), P(1, 0), P(1, 1), P(0, 1)}) verts.push_back(q);
}
void UiCanvas::frame(float x, float y, float w, float h, float t, uint32_t c) {
    rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y + t, t, h - 2 * t, c); rect(x + w - t, y + t, t, h - 2 * t, c);
}
float UiCanvas::textWidth(float size, const std::string& s) const {
    float w = 0;
    for (size_t i = 0; i < s.size();) w += glyph(nextCp(s, i)).adv;
    return w * size / size_;
}
float UiCanvas::text(float x, float y, float size, uint32_t c, const std::string& s) {
    const float k = size / size_, base = y + size * 0.93f, x0 = x;
    for (size_t i = 0; i < s.size();) {
        const Glyph& g = glyph(nextCp(s, i));
        if (g.w > 0) {
            const float l = x + g.ox * k, t = base + g.oy * k, r = l + g.w * k, b = t + g.h * k;
            const float u0 = g.x / float(aw), v0 = g.y / float(ah), u1 = (g.x + g.w) / float(aw), v1 = (g.y + g.h) / float(ah);
            const UiVertex A{{l, t}, {u0, v0}, c}, B{{r, t}, {u1, v0}, c}, D{{l, b}, {u0, v1}, c}, E{{r, b}, {u1, v1}, c};
            for (const auto& v : {A, B, D, B, E, D}) verts.push_back(v);
        }
        x += g.adv * k;
    }
    return x - x0;
}

// ---- panels and buttons ----------------------------------------------------------------
namespace {
constexpr int kBend = 6, kRound = 4 * (kBend + 1);           // steps in each corner
std::array<glm::vec2, kRound> outline(float x, float y, float w, float h, float r) {
    std::array<glm::vec2, kRound> p;
    r = std::clamp(r, 0.f, std::min(w, h) / 2);
    const glm::vec2 mid[4] = {{x + w - r, y + r}, {x + w - r, y + h - r}, {x + r, y + h - r}, {x + r, y + r}};
    for (int c = 0; c < 4; c++) for (int i = 0; i <= kBend; i++) {
        const float a = (float(c) - 1 + float(i) / kBend) * 1.5707963f;
        p[size_t(c * (kBend + 1) + i)] = mid[c] + glm::vec2(std::cos(a), std::sin(a)) * r;
    }
    return p;
}
uint32_t blend(uint32_t a, uint32_t b, float t) {
    uint32_t o = 0;
    for (int k = 0; k < 32; k += 8) o |= uint32_t(glm::mix(float(a >> k & 255), float(b >> k & 255), std::clamp(t, 0.f, 1.f)) + 0.5f) << k;
    return o;
}
uint32_t faded(uint32_t c, float a) { return (c & 0xffffff) | uint32_t(float(c >> 24) * a + 0.5f) << 24; }
} // namespace
void UiCanvas::box(float x, float y, float w, float h, float r, uint32_t top, uint32_t bottom) {
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah));
    const auto in = outline(x + 0.5f, y + 0.5f, w - 1, h - 1, r - 0.5f), out = outline(x - 0.5f, y - 0.5f, w + 1, h + 1, r + 0.5f);
    const auto at = [&](glm::vec2 p, float a) { return UiVertex{p, uv, faded(blend(top, bottom, (p.y - y) / h), a)}; };
    const UiVertex mid = at({x + w / 2, y + h / 2}, 1);
    for (size_t i = 0; i < kRound; i++) {
        const size_t j = (i + 1) % kRound;
        for (const UiVertex& v : {mid, at(in[i], 1), at(in[j], 1), at(in[i], 1), at(out[i], 0), at(in[j], 1), at(in[j], 1), at(out[i], 0), at(out[j], 0)}) verts.push_back(v);
    }
}
void UiCanvas::ring(float x, float y, float w, float h, float r, float t, uint32_t top, uint32_t bottom) {
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah));
    const std::array<glm::vec2, kRound> p[4] = {outline(x - 0.5f, y - 0.5f, w + 1, h + 1, r + 0.5f), outline(x + 0.5f, y + 0.5f, w - 1, h - 1, r - 0.5f),
        outline(x + t - 0.5f, y + t - 0.5f, w - 2 * t + 1, h - 2 * t + 1, r - t + 0.5f), outline(x + t + 0.5f, y + t + 0.5f, w - 2 * t - 1, h - 2 * t - 1, r - t - 0.5f)};
    const auto at = [&](int k, size_t i) { return UiVertex{p[k][i], uv, faded(blend(top, bottom, (p[k][i].y - y) / h), k == 1 || k == 2 ? 1.f : 0.f)}; };
    for (size_t i = 0; i < kRound; i++) for (int k = 0; k < 3; k++) {
        const size_t j = (i + 1) % kRound;
        for (const UiVertex& v : {at(k, i), at(k, j), at(k + 1, i), at(k + 1, i), at(k, j), at(k + 1, j)}) verts.push_back(v);
    }
}
void UiCanvas::shadow(float x, float y, float w, float h, float r, float blur, float alpha) {
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah));
    constexpr int n = 5;
    std::array<glm::vec2, kRound> p[n + 1];
    float a[n + 1];
    for (int k = 0; k <= n; k++) { const float t = float(k) / n, d = blur * t; p[k] = outline(x - d, y - d * 0.8f, w + 2 * d, h + 2 * d, r + d); a[k] = alpha * (1 - t) * (1 - t); }
    for (size_t i = 0; i < kRound; i++) for (int k = 0; k < n; k++) {
        const size_t j = (i + 1) % kRound;
        const UiVertex A{p[k][i], uv, rgba(0, a[k])}, B{p[k][j], uv, rgba(0, a[k])}, C{p[k + 1][i], uv, rgba(0, a[k + 1])}, D{p[k + 1][j], uv, rgba(0, a[k + 1])};
        for (const UiVertex& v : {A, B, C, C, B, D}) verts.push_back(v);
    }
}
void UiCanvas::panel(float x, float y, float w, float h, float s, float alpha, uint32_t accent, bool left) {
    const float r = std::min(8 * s, h * 0.24f), blur = std::min(16 * s, h * 0.45f), solid = std::min(1.f, alpha);
    shadow(x, y, w, h, r, blur, 0.24f * solid);
    box(x, y, w, h, r, rgba(0x251d1a, solid), rgba(0x15100f, solid));
    ring(x, y, w, h, r, std::max(1.f, s), rgba(0xffe9d8, 0.20f * solid), rgba(0xffe9d8, 0.07f * solid));
    if (!accent) return;
    if (left) box(x + 4 * s, y + std::min(8 * s, h * 0.24f), 3 * s, h - 2 * std::min(8 * s, h * 0.24f), 1.5f * s, accent, accent);
    else box(x + r, y - 0.5f * s, w - 2 * r, 2.5f * s, 1.2f * s, accent, accent);
}
void UiCanvas::button(float x, float y, float w, float h, float s, uint32_t c, bool over) {
    const float r = std::min(6 * s, h * 0.25f), a = float(c >> 24) / 255;
    box(x, y, w, h, r, blend(c, rgba(0xffffff, a), over ? 0.17f : 0.09f), over ? blend(c, rgba(0xffffff, a), 0.06f) : c);
    ring(x, y, w, h, r, std::max(1.f, s), rgba(0xffffff, (over ? 0.42f : 0.15f) * a), rgba(0xffffff, (over ? 0.24f : 0.05f) * a));
}
void UiCanvas::fade(float x, float y, float w, float h, uint32_t left, uint32_t right) {
    const glm::vec2 uv((float(aw) - 4) / float(aw), (float(fontH_) - 4) / float(ah));
    const UiVertex a{{x, y}, uv, left}, b{{x + w, y}, uv, right}, d{{x, y + h}, uv, left}, e{{x + w, y + h}, uv, right};
    for (const auto& v : {a, b, d, b, e, d}) verts.push_back(v);
}
} // namespace rf
