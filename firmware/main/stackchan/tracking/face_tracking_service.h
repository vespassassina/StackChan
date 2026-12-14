#pragma once

namespace stackchan::tracking {

// Starts or stops the camera face-tracking task (U7). Safe to call repeatedly.
// Returns the new running state. Off by default: the detector costs RAM and CPU.
bool setFaceTracking(bool enabled);
bool isFaceTracking();

}  // namespace stackchan::tracking
