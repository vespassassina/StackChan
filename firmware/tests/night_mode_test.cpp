// Host tests for the night-mode schedule.
#include "stackchan/motion/night_mode.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::motion;

int main()
{
    // Default window 21:00 to 07:00, wrapping midnight.
    assert(!isNight(12, 0));
    assert(!isNight(20, 59));
    assert(isNight(21, 0));
    assert(isNight(23, 59));
    assert(isNight(0, 0));
    assert(isNight(6, 59));
    assert(!isNight(7, 0));
    // Window that does not wrap.
    assert(!isNight(0, 59, 60, 300));
    assert(isNight(1, 0, 60, 300));
    assert(isNight(4, 59, 60, 300));
    assert(!isNight(5, 0, 60, 300));
    // Empty window (start == end) is never night.
    assert(!isNight(3, 0, 600, 600));
    // Out-of-range clock values are not night (bad RTC read).
    assert(!isNight(25, 0));
    assert(!isNight(10, 61));
    assert(!isNight(-1, 0));
    // Brightness: dim only, never brighten.
    assert(nightBrightness(80) == kNightBrightness);
    assert(kNightBrightness == 40);
    assert(nightBrightness(5) == 5);
    // A usable clock needs a sane year (unset RTC reads 2000 or 1970).
    assert(!clockLooksSet(2000));
    assert(!clockLooksSet(1970));
    assert(clockLooksSet(2026));
    std::puts("night_mode_test passed");
    return 0;
}
