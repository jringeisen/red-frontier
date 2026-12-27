// macOS: ask the system whether the current power comes from the battery or the wall.
#include "app/power.h"
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#include <CoreFoundation/CoreFoundation.h>

bool rf::onBatteryPower() {
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (!info) return false; // cannot tell: assume plugged in, cap nothing
    CFStringRef source = IOPSGetProvidingPowerSourceType(info); // not owned: do not release
    const bool battery = source && CFStringCompare(source, CFSTR(kIOPSBatteryPowerValue), 0) == kCFCompareEqualTo;
    CFRelease(info);
    return battery;
}
