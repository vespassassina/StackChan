// Feeds led_mood frames to the 12 RGB LEDs. Thread-safe setters, tick() from the update task.
#pragma once
#include "led_mood.h"

namespace stackchan::leds {

void setPhase(Phase p);
void setMood(Mood m);
void playRainbow();  // boot greeting, overrides everything for kRainbowMs
void playCue(Cue c);          // one-shot: found, error, low battery, touch
void flashFound();            // face found: yellow double flash
void setSweep(bool on);       // firmware update: white comet both sides
void setAlarm(bool on);       // timer done: white blinks until cleared
void setSearching(bool on);   // looking for a face: yellow pulse
void setSleeping(bool on);    // sleepy: idle LEDs fully off
void tick();  // call often; renders at ~25 Hz and only writes when the frame changed

}  // namespace stackchan::leds
