#include "app/renderer.h"
#include "stb_image.h"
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
} // namespace rf
