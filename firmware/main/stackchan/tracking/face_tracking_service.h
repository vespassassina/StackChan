#pragma once

namespace stackchan::tracking {

// Starts or stops the camera face-tracking task (U7). Safe to call repeatedly.
// Returns the new running state. Off by default: the detector costs RAM and CPU.
bool setFaceTracking(bool enabled);
bool isFaceTracking();

// Ask the tracker to sweep the room for a face (also runs at boot and on wake word).
void requestFaceSearch();

struct FaceState {
    bool  tracking;
    bool  seen;       // a face in the last frame
    float offsetX;    // -1..1, positive: right of centre
    float offsetY;    // -1..1, positive: below centre
    bool  searching;
};
FaceState faceState();

}  // namespace stackchan::tracking
