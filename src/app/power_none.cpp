// Builds that cannot sense the power source treat the machine as plugged in, so nothing is capped.
#include "app/power.h"
bool rf::onBatteryPower() { return false; }
