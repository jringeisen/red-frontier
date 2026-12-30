// Adds up sounds. Knows nothing of windows or devices, so tests can listen in.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rf {
enum class Sound : uint8_t { Click, Card, Order, Refuse, Place, Unload, Wrench, Weld, Built, RoverReady, Arrived, Research, Age, Warning, StormWarning, Lost, Night, Claimed, Win, Lose, Meteor, Impact, Fit,
    DigIce, DigSoil, DigMetal, Hammer, Thunder,   // these have several versions
    Engine, Wind, Storm, Hum, Rocket, Rain, Plane, Count };            // these go round for ever
constexpr size_t kSounds = size_t(Sound::Count), kLoops = 7, kPieces = 5;

class Mixer {
public:
    static constexpr int kRate = 32000;
    static constexpr size_t kVoices = 40;
    void load(const std::string& dir);            // throws when a file is missing or of the wrong kind
    // pan: -1 left, 1 right. pitch: 1 as recorded.
    void play(Sound s, float volume = 1, float pan = 0, float pitch = 1);
    void loop(Sound s, float volume, float pitch = 1); // eases to it
    void loadMusic(const std::string& dir);       // the pieces of the story, in stereo
    // Which piece plays (-1: none). A new one starts at once and the last rings on, or fades away when it is cut short. held: everything waits
    void music(int piece, float volume = 1, bool held = false);
    void master(float volume) { want_ = volume; }
    void mix(float* stereo, size_t frames);       // overwrites
    // For tests
    int piece() const { return piece_; }
    double musicAt(size_t piece) const { return tunes_[piece].on ? double(tunes_[piece].at) / kRate : -1; } // seconds into it; -1: silent
    const std::vector<float>& tune(size_t piece) const { return tunes_[piece].clip; } // left, right, left ...
    static constexpr float kScene = 8.5f;         // after this long a piece only rings on
    size_t playing() const;
    float loopVolume(Sound s) const { return loops_[size_t(s) - size_t(Sound::Engine)].want; }
    std::array<size_t, kSounds> played{};
    const std::vector<std::vector<float>>& clips(Sound s) const { return clips_[size_t(s)]; }
    static const char* name(Sound s);
    static int versions(Sound s);                 // files name_1, name_2 ...; 0: just name
private:
    struct Voice { const std::vector<float>* clip = nullptr; double at = 0, step = 1; float left = 0, right = 0; };
    struct Loop { double at = 0; float now = 0, want = 0, pitch = 1, wantPitch = 1; };
    std::array<std::vector<std::vector<float>>, kSounds> clips_;
    std::array<Voice, kVoices> voices_{};
    std::array<Loop, kLoops> loops_{};
    struct Tune { std::vector<float> clip; size_t at = 0; bool on = false, fading = false; float gain = 1; };
    std::array<Tune, kPieces> tunes_;
    int piece_ = -1;
    bool held_ = false;
    float loud_ = 1, flow_ = 1;                   // flow: 1 the music plays, 0 it waits
    std::array<uint8_t, kSounds> last_{};
    std::array<uint64_t, kSounds> lately_{};      // when each kind last began, in samples
    std::array<uint8_t, kSounds> together_{};     // and how many began with it
    uint64_t clock_ = kRate;
    float master_ = 1, want_ = 1;
    uint32_t dice_ = 1;
};
} // namespace rf
