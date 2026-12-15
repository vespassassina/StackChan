#pragma once

namespace stackchan::cards {

// Device side of the pomodoro card: a small countdown label on the top layer.
// Call tick() from the LVGL-locked update loop. start/stop need the LVGL lock too.
void pomodoroStart();
void pomodoroStop();
bool pomodoroRunning();
void pomodoroTick();
// Phase name ("Focus"/"Break"/...), seconds left in it and finished focus blocks. Empty name when stopped.
struct PomodoroStatus { const char* phase; unsigned remainingSeconds; int completed; };
PomodoroStatus pomodoroStatus();

}  // namespace stackchan::cards
