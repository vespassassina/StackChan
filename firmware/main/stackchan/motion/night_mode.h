/*
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>

namespace stackchan::motion {

constexpr int kNightStartMinute    = 21 * 60;  // 21:00
constexpr int kNightEndMinute      = 7 * 60;   // 07:00
constexpr uint8_t kNightBrightness = 10;       // percent

/// True when the local time lies in [start, end). The window may wrap midnight.
/// Invalid clock values return false.
bool isNight(int hour, int minute, int startMinute = kNightStartMinute, int endMinute = kNightEndMinute);

/// Backlight at night: dim only, never brighten.
uint8_t nightBrightness(uint8_t current);

/// An unset RTC reads 2000 or 1970; do not schedule from it.
bool clockLooksSet(int year);

}  // namespace stackchan::motion
