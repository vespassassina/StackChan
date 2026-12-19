// Feeds led_mood frames to the 12 RGB LEDs. Thread-safe setters, tick() from the update task.
#pragma once
#include "led_mood.h"

namespace stackchan::leds {

void setPhase(Phase p);
void setMood(Mood m);
void playRainbow(uint32_t duration_ms = kRainbowMs);  // rainbow sweep (boot 1.8 s, pet 3.6 s)
void playCue(Cue c);          // one-shot: found, error, low battery, touch
void flashFound();            // face found: yellow double flash
void setSweep(bool on);       // firmware update: white comet both sides
void setAlarm(bool on);       // timer done: white blinks until cleared
void setTracking(Track k);  // D-091: call every frame; shown in idle while fresh (<1.2 s)
void setSearching(bool on);   // looking for a face: yellow pulse
Phase phase();           // current phase (D-105: servo limits follow the mode)
Track freshTrack();      // Face/Object while setTracking is fresh (<1.2 s), else None
bool searching();        // looking for a face
void tick();  // call often; renders at ~25 Hz and only writes when the frame changed

}  // namespace stackchan::leds
