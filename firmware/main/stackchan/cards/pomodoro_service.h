#pragma once

namespace stackchan::cards {

// Device side of the pomodoro card: a small countdown label on the top layer.
// Call tick() from the LVGL-locked update loop. start/stop need the LVGL lock too.
void pomodoroStart();
void pomodoroStop();
bool pomodoroRunning();
void pomodoroTick();

}  // namespace stackchan::cards
