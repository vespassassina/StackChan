// Feeds led_mood frames to the 12 RGB LEDs. Thread-safe setters, tick() from the update task.
#pragma once
#include "led_mood.h"

namespace stackchan::leds {

void setPhase(Phase p);
void setMood(Mood m);
void playRainbow();  // boot greeting, overrides everything for kRainbowMs
void tick();  // call often; renders at ~25 Hz and only writes when the frame changed

}  // namespace stackchan::leds
