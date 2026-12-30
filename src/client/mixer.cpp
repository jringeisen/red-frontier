#include "client/mixer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace rf {
const char* Mixer::name(Sound s) {
    static const char* const n[kSounds] = {"click", "card", "order", "refuse", "place", "unload", "wrench", "weld", "built", "rover_ready", "arrived", "research", "age", "warning", "storm_warning", "lost", "night", "claimed", "win", "lose", "meteor", "impact", "fit",
        "dig_ice", "dig_soil", "dig_metal", "hammer", "thunder", "engine", "wind", "storm", "hum", "rocket", "rain", "plane"};
    return n[size_t(s)];
}
int Mixer::versions(Sound s) { return s == Sound::Thunder ? 2 : s >= Sound::DigIce && s <= Sound::Hammer ? 3 : 0; }

static std::vector<float> readWav(const std::string& path, uint32_t sides = 1) { // 16-bit at our own rate: all the game uses
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("Missing sound " + path);
    const std::vector<char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto u = [&](size_t at, int bytes) { uint32_t v = 0; for (int i = 0; i < bytes; i++) v |= uint32_t(uint8_t(b[at + size_t(i)])) << (8 * i); return v; };
    const auto wrong = [&] { return std::runtime_error(path + " must be a 16-bit " + (sides == 1 ? "mono" : "stereo") + " WAV at " + std::to_string(Mixer::kRate) + " Hz"); };
    if (b.size() < 44 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) throw wrong();
    bool known = false;
    for (size_t at = 12; at + 8 <= b.size();) {
        const size_t size = u(at + 4, 4), body = at + 8;
        if (size > b.size() - body) throw wrong();
        if (!std::memcmp(b.data() + at, "fmt ", 4)) {
            if (size < 16 || u(body, 2) != 1 || u(body + 2, 2) != sides || u(body + 4, 4) != uint32_t(Mixer::kRate) || u(body + 14, 2) != 16) throw wrong();
            known = true;
        } else if (!std::memcmp(b.data() + at, "data", 4)) {
            if (!known || size < 64) throw wrong();
            std::vector<float> out(size / 2);
            for (size_t i = 0; i < out.size(); i++) out[i] = float(int16_t(uint16_t(u(body + i * 2, 2)))) / 32768.f;
            return out;
        }
        at = body + size + (size & 1);
    }
    throw wrong();
}
void Mixer::load(const std::string& dir) {
    for (size_t i = 0; i < kSounds; i++) {
        const Sound s = Sound(i);
        clips_[i].clear();
        if (!versions(s)) clips_[i].push_back(readWav(dir + "/" + name(s) + ".wav"));
        for (int k = 1; k <= versions(s); k++) clips_[i].push_back(readWav(dir + "/" + name(s) + "_" + std::to_string(k) + ".wav"));
    }
}
void Mixer::loadMusic(const std::string& dir) {
    for (size_t i = 0; i < kPieces; i++) tunes_[i] = {readWav(dir + "/story_" + std::to_string(i + 1) + ".wav", 2)};
    piece_ = -1;
}
void Mixer::music(int piece, float volume, bool held) {
    loud_ = volume; held_ = held;
    if (piece < 0 || piece >= int(kPieces)) piece = -1;
    if (piece == piece_) return;
    for (Tune& t : tunes_) if (t.on && double(t.at) < (kScene - 0.6) * kRate) t.fading = true; // cut short
    piece_ = piece;
    if (piece >= 0 && !tunes_[size_t(piece)].clip.empty()) { Tune& t = tunes_[size_t(piece)]; t.at = 0; t.on = true; t.fading = false; t.gain = 1; }
}
void Mixer::play(Sound s, float volume, float pan, float pitch) {
    const auto& c = clips_[size_t(s)];
    if (c.empty() || s >= Sound::Engine || volume < 0.004f) return;
    // Many of one kind in the same instant only get loud, not richer: three at most
    if (clock_ - lately_[size_t(s)] > kRate / 25) { lately_[size_t(s)] = clock_; together_[size_t(s)] = 0; }
    if (++together_[size_t(s)] > 3) { together_[size_t(s)] = 3; return; }
    dice_ = dice_ * 1664525u + 1013904223u;
    size_t k = c.size() > 1 ? (dice_ >> 16) % c.size() : 0;
    if (c.size() > 1 && k == last_[size_t(s)]) k = (k + 1) % c.size(); // never the same version twice running
    last_[size_t(s)] = uint8_t(k);
    // A free voice, else the quietest one if this is louder
    Voice* v = nullptr;
    for (Voice& o : voices_) if (!o.clip) { v = &o; break; }
    if (!v) { v = &*std::min_element(voices_.begin(), voices_.end(), [](const Voice& a, const Voice& b) { return a.left + a.right < b.left + b.right; }); if (v->left + v->right > volume * 1.4f) return; }
    const float a = (std::clamp(pan, -1.f, 1.f) + 1) * 0.785398f; // equal loudness from side to side
    *v = {&c[k], 0, double(std::clamp(pitch, 0.25f, 4.f)), volume * std::cos(a), volume * std::sin(a)};
    played[size_t(s)]++;
}
void Mixer::loop(Sound s, float volume, float pitch) {
    if (s < Sound::Engine || s >= Sound::Count) return;
    Loop& l = loops_[size_t(s) - size_t(Sound::Engine)];
    l.want = std::clamp(volume, 0.f, 1.5f); l.wantPitch = std::clamp(pitch, 0.25f, 4.f);
}
size_t Mixer::playing() const { return size_t(std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.clip != nullptr; })); }

void Mixer::mix(float* out, size_t frames) {
    std::fill(out, out + frames * 2, 0.f);
    clock_ += frames;
    for (Voice& v : voices_) {
        if (!v.clip) continue;
        const auto& c = *v.clip;
        for (size_t i = 0; i < frames; i++) {
            const size_t k = size_t(v.at);
            if (k + 1 >= c.size()) { v.clip = nullptr; break; }
            const float t = float(v.at - double(k)), x = c[k] + (c[k + 1] - c[k]) * t;
            out[i * 2] += x * v.left; out[i * 2 + 1] += x * v.right;
            v.at += v.step;
        }
    }
    constexpr float ease = 1.f / (0.25f * kRate);
    for (size_t n = 0; n < kLoops; n++) {
        Loop& l = loops_[n];
        const auto& all = clips_[size_t(Sound::Engine) + n];
        if (all.empty() || (l.now < 1e-4f && l.want < 1e-4f)) { l.now = 0; continue; }
        const auto& c = all[0];
        const double size = double(c.size());
        for (size_t i = 0; i < frames; i++) {
            l.now += (l.want - l.now) * ease; l.pitch += (l.wantPitch - l.pitch) * ease;
            // Two readings a third of the way apart make the repeat harder to notice, and the sound wider
            const auto at = [&](double p) { const size_t k = size_t(p); const float t = float(p - double(k)), a = c[k], b = c[k + 1 < c.size() ? k + 1 : 0]; return a + (b - a) * t; };
            double other = l.at + size * 0.37;
            if (other >= size) other -= size;
            const float a = at(l.at) * l.now, b = at(other) * l.now;
            out[i * 2] += a * 0.75f + b * 0.35f; out[i * 2 + 1] += a * 0.35f + b * 0.75f;
            l.at += double(l.pitch);
            if (l.at >= size) l.at -= size;
        }
    }
    for (size_t i = 0; i < frames; i++) {
        flow_ = std::clamp(flow_ + (held_ ? -1.f : 1.f) / (0.15f * kRate), 0.f, 1.f);
        if (flow_ <= 0) break;                    // only the pause can bring it here
        for (Tune& t : tunes_) {
            if (!t.on) continue;
            if (t.fading) t.gain -= 1.f / (0.9f * kRate);
            if (t.gain <= 0 || (t.at + 1) * 2 > t.clip.size()) { t.on = false; continue; }
            const float g = t.gain * t.gain * flow_ * loud_;
            out[i * 2] += t.clip[t.at * 2] * g; out[i * 2 + 1] += t.clip[t.at * 2 + 1] * g; t.at++;
        }
    }
    for (size_t i = 0; i < frames; i++) {
        master_ += (want_ - master_) * (1.f / (0.05f * kRate));
        for (size_t k = 0; k < 2; k++) { // round off peaks instead of cutting them
            const float x = out[i * 2 + k] * master_, m = std::abs(x);
            out[i * 2 + k] = m <= 0.7f ? x : std::copysign(0.7f + 0.3f * std::tanh((m - 0.7f) / 0.3f), x);
        }
    }
}
} // namespace rf
