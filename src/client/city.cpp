#include "client/city.h"
#include <algorithm>

namespace rf {
static u32 mixed(u32 v) { v = (v ^ (v >> 16)) * 0x45d9f3bu; v = (v ^ (v >> 16)) * 0x45d9f3bu; return v ^ (v >> 16); }

bool City::look(i32 air, u32 tick) {
    const bool first = !known_;
    known_ = true;
    if (open_ || air < kBreathable) return false;
    open_ = true; done_ = first; since_ = tick;
    return !first;
}
City::Stand City::stand(u32 id, double tick) const {
    if (!open_) return {1, 0};
    if (done_) return {0, 1};
    const double t = (tick - double(since_)) / kTicksPerSecond - double(mixed(id) % u32(kSpread * 10)) / 10;
    if (t < kDown) return {float(std::clamp(1 - t / kDown, 0.001, 1.0)), 0};
    return {0, float(std::clamp((t - kDown) / kUp, 0.0, 1.0))};
}
float City::buried(double tick) const { return !open_ ? 0 : done_ ? 1 : float(std::clamp((tick - double(since_)) / kTicksPerSecond / kUp, 0.0, 1.0)); }
int City::style(Vec2i at) { return int(mixed(u32(at.x / kMetre) * 73856093u ^ u32(at.y / kMetre) * 19349663u) % u32(kStyles)); }
} // namespace rf
