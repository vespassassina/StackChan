#pragma once

namespace stackchan::tracking {

// Starts or stops the camera face-tracking task (U7). Safe to call repeatedly.
// Returns the new running state. Off by default: the detector costs RAM and CPU.
bool setFaceTracking(bool enabled);
bool isFaceTracking();

// The option: when off, setFaceTracking(true) does nothing and the tracker never runs.
void setFaceTrackingEnabled(bool on);
bool faceTrackingEnabled();

// Target analysis rate in tenths of Hz (5..50 -> 0.5..5.0 Hz; default 10 = 1.0 Hz).
void setFaceTrackingHzTenths(int tenths);
int faceTrackingHzTenths();

// Something is happening (touch, wave, wake, a chat). Starts the tracker if the option is on;
// the tracker unloads itself after kIdleUnloadMs without one.
void noteActivity();
// The tracker leaves the head alone for this long (an explicit head command).
void holdOff(int ms);
// True while tracking holds the motion modify lock (a face is in play).
bool holdsMotionLock();
// Call about once a second with whether a conversation is going on.
void idleTick(bool conversing);

// Ask the tracker to sweep the room for a face (also runs at boot and on wake word).
void requestFaceSearch();

// D-121: keep the head where a command put it, until released (look at me, search, track) or 10 minutes.
void anchorHead();
void releaseHead();
bool headAnchored();

struct FaceState {
    bool  tracking;
    bool  seen;       // a face in the last frame
    float offsetX;    // -1..1, positive: right of centre
    float offsetY;    // -1..1, positive: below centre
    bool  searching;
};
FaceState faceState();

}  // namespace stackchan::tracking
