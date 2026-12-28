#pragma once
#include <algorithm>
#include <cmath>

namespace rf {
// Picks the resolution of the 3D picture so the game holds 60 frames/s. The interface is
// always drawn at full resolution.
class AutoScale {
public:
    static constexpr float kMin = 0.5f, kLow = 0.7f; // kLow: the most with the graphics set to low
    float scale = 1, most = 1;
    void update(float dt) {
        scale = std::min(scale, most);
        since_ += dt;
        if (dt > 0.25f) { sum_ = 0; n_ = 0; return; } // a stall (window moved, laptop asleep), not slowness
        sum_ += dt;
        n_++;
        if (sum_ < 0.75f) return;
        const float ms = 1000 * sum_ / float(n_);
        sum_ = 0;
        n_ = 0;
        if (ms > 18.2f && scale > kMin) {
            if (raised_ && since_ < 4) { // that was too much: go back, and be patient next time
                scale = before_;
                wait_ = std::min(wait_ * 2, 60.f);
            } else scale = std::max(kMin, scale * std::clamp(std::sqrt(16.f / ms), 0.7f, 0.95f));
            raised_ = false;
            since_ = 0;
        } else if (ms < 17.2f && scale < most && since_ > wait_) {
            if (raised_) wait_ = 3; // the last raise held
            before_ = scale;
            scale = std::min(most, scale + 0.1f);
            raised_ = true;
            since_ = 0;
        }
    }
private:
    float sum_ = 0, since_ = 0, wait_ = 3, before_ = 1;
    int n_ = 0;
    bool raised_ = false;
};
} // namespace rf
