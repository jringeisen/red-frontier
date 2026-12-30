// The mixer joined to the computer's loudspeakers. Without a device it still mixes, for the playtest.
#pragma once
#include "client/mixer.h"
#include <SDL3/SDL.h>

namespace rf {
class Audio {
public:
    ~Audio() { close(); }
    void load(const std::string& dir) { mix_.load(dir); mix_.loadMusic(dir + "/../music"); }
    bool open();                                  // false: no sound device; the game goes on in silence
    void close();
    void play(Sound s, float volume = 1, float pan = 0, float pitch = 1) { const Hold h(stream_); mix_.play(s, volume, pan, pitch); }
    void loop(Sound s, float volume, float pitch = 1) { const Hold h(stream_); mix_.loop(s, volume, pitch); }
    void music(int piece, float volume, bool held) { const Hold h(stream_); mix_.music(piece, volume, held); }
    void master(float v) { const Hold h(stream_); mix_.master(v); }
    void advance(float dt);                       // only does something without a device
    const Mixer& mixer() const { return mix_; }   // only without a device
    const std::vector<float>& last() const { return scratch_; } // what was mixed last, without a device
    float peak = 0;                               // loudest sample so far, without a device
private:
    struct Hold { SDL_AudioStream* s; explicit Hold(SDL_AudioStream* a) : s(a) { if (s) SDL_LockAudioStream(s); } ~Hold() { if (s) SDL_UnlockAudioStream(s); } Hold(const Hold&) = delete; Hold& operator=(const Hold&) = delete; };
    static void SDLCALL feed(void* self, SDL_AudioStream* s, int more, int total);
    Mixer mix_;
    SDL_AudioStream* stream_ = nullptr;
    std::vector<float> scratch_;
    float left_ = 0;
};
} // namespace rf
