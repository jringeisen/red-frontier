// Whether the laptop is running on its battery, so the game can ease up to save it.
#pragma once

namespace rf {
// True when the machine is on battery power. Builds without power sensing (everything but Mac)
// always report false, i.e. treated as plugged in, so nothing is capped.
bool onBatteryPower();
} // namespace rf
