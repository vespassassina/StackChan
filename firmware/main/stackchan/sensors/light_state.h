// Shared flags between the night-mode code and the light sensor task.
#pragma once
#include <atomic>

namespace stackchan::sensors {
extern std::atomic<bool> nightActive;  // set by night mode in hal.cpp
extern std::atomic<float> roomLux;     // smoothed room light, for tools and logs
extern std::atomic<bool> roomDark;     // room too dark for the camera (D-110): tracking and snapshots pause
extern std::atomic<bool> autoDimEnabled;
extern std::atomic<bool> nightDimEnabled;  // night mode may lower the backlight
extern std::atomic<bool> inSettings;   // Setup app open: never auto dim
extern std::atomic<bool> botMode;      // false in Home and Setup: every sensor is ignored, only the screen works (D-045)
extern std::atomic<bool> asleep;       // sleep tool: the dim loop leaves the backlight alone
extern std::atomic<int> proxRaw;       // LTR-553 proximity counts (idle noise 5..12, a hand at 3 cm ~100)
extern std::atomic<bool> proxNear;     // something close to the sensor now
extern std::atomic<float> accelX, accelY, accelZ;  // IMU, g
extern std::atomic<uint32_t> lastInterestingMs;    // resets boredom curve on face, motion, sound, light, touch, talk
extern std::atomic<uint8_t> pendingLockCue;        // LockCue queued by face_track for LVGL loop
extern std::atomic<int> leadEyeX, leadEyeY;        // eyes-lead-head gaze request (0,0 = none)
}  // namespace stackchan::sensors
