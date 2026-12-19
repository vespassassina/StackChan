#pragma once
#include <cstdint>

// D-106: on-screen view of the colour follower, for tuning. Off at every boot; toggled from the web setup.
namespace stackchan::tracking::debug_overlay {

void setEnabled(bool on);
bool enabled();

// rgb: kCgW*kCgH*3 grid the follower sees. Draws it x4 in the top-left with the blob cross and lock frame.
// Call from the tracking task; takes the LVGL lock itself. No-op when disabled (and hides a shown view).
// colour: colour lock (cross at x,y). face: face lock (cross at x,y). Frame green on either, red otherwise.
// A label shows prox, face, colour and the loop period in ms.
void draw(const uint8_t* rgb, bool colour, bool face, float x, float y, bool prox, int loopMs);

}  // namespace stackchan::tracking::debug_overlay
