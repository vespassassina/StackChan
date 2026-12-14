/*
 * SPDX-License-Identifier: MIT
 */
#include "night_mode.h"

namespace stackchan::motion {

bool isNight(int hour, int minute, int startMinute, int endMinute)
{
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    if (startMinute == endMinute) return false;
    const int m = hour * 60 + minute;
    if (startMinute < endMinute) return m >= startMinute && m < endMinute;
    return m >= startMinute || m < endMinute;
}

uint8_t nightBrightness(uint8_t current)
{
    return current < kNightBrightness ? current : kNightBrightness;
}

bool clockLooksSet(int year)
{
    return year >= 2024;
}

}  // namespace stackchan::motion
