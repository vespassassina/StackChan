// Shared flags between the night-mode code and the light sensor task.
#pragma once
#include <atomic>

namespace stackchan::sensors {
extern std::atomic<bool> nightActive;  // set by night mode in hal.cpp
extern std::atomic<float> roomLux;     // smoothed room light, for tools and logs
extern std::atomic<bool> autoDimEnabled;
}  // namespace stackchan::sensors
