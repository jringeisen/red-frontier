#include "app/audio.h"
#include <algorithm>
#include <cmath>

namespace rf {
void SDLCALL Audio::feed(void* self, SDL_AudioStream* s, int more, int) { // on SDL's own thread, with the stream locked
    float block[512 * 2];
    for (int left = more / int(2 * sizeof(float)); left > 0;) {
        const int n = std::min(left, 512);
        static_cast<Audio*>(self)->mix_.mix(block, size_t(n));
        if (!SDL_PutAudioStreamData(s, block, n * int(2 * sizeof(float)))) return;
        left -= n;
    }
}
bool Audio::open() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, Mixer::kRate}; // SDL converts to what the device wants, and follows a change of device
    SDL_AudioStream* s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, this);
    if (!s) { SDL_QuitSubSystem(SDL_INIT_AUDIO); return false; }
    stream_ = s;
    SDL_ResumeAudioStreamDevice(s);
    return true;
}
void Audio::close() {
    if (!stream_) return;
    SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}
void Audio::advance(float dt) {
    if (stream_) return;
    left_ += dt * float(Mixer::kRate);
    const size_t n = size_t(std::max(0.f, left_));
    left_ -= float(n);
    scratch_.resize(n * 2);
    mix_.mix(scratch_.data(), n);
    for (float v : scratch_) peak = std::max(peak, std::abs(v));
}
} // namespace rf
