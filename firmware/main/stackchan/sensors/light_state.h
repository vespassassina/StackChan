// Shared flags between the night-mode code and the light sensor task.
#pragma once
#include <atomic>

namespace stackchan::sensors {
extern std::atomic<bool> nightActive;  // set by night mode in hal.cpp
extern std::atomic<float> roomLux;     // smoothed room light, for tools and logs
extern std::atomic<bool> autoDimEnabled;
extern std::atomic<bool> nightDimEnabled;  // night mode may lower the backlight
extern std::atomic<bool> inSettings;   // Setup app open: never auto dim
extern std::atomic<bool> botMode;      // false in Home and Setup: every sensor is ignored, only the screen works (D-045)
extern std::atomic<bool> asleep;       // sleep tool: the dim loop leaves the backlight alone
extern std::atomic<int> proxRaw;       // LTR-553 proximity counts (idle noise 5..12, a hand at 3 cm ~100)
extern std::atomic<bool> proxNear;     // something close to the sensor now
extern std::atomic<float> accelX, accelY, accelZ;  // IMU, g
}  // namespace stackchan::sensors
