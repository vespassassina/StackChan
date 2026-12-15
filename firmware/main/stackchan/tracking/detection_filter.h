#pragma once

namespace stackchan::tracking {

// Turns raw per-frame detector output into a steady face. One frame is not
// trusted: a face must show up in kAcquire agreeing frames before the head follows it.
// Once locked, a few missed frames are bridged and the offset is smoothed.

constexpr float kMinScore   = 0.6f;   // final-stage score
constexpr float kMinSize    = 0.08f;  // box width / frame width
constexpr float kNearDist   = 0.35f;  // offsets closer than this are the same face
// A locked face moves in the image when the head turns toward it (a 12 deg step shifts it
// ~0.4), so the lock follows hits within this wider radius.
constexpr float kLockDist   = 0.8f;
constexpr float kSmoothing  = 0.6f;   // weight of the new sample when locked
constexpr int   kAcquire    = 3;      // agreeing frames before a new face locks
constexpr int   kMaxMisses  = 3;      // frames without a face before the lock drops

struct Detection {
    bool  present = false;
    float x = 0, y = 0;   // offset from centre, -1..1
    float size = 0;       // box width as a fraction of frame width
    float score = 0;
};

struct Filtered {
    bool  seen = false;
    float x = 0, y = 0;
};

class DetectionFilter {
public:
    Filtered update(const Detection& d);
    bool locked() const { return _locked; }

private:
    bool  _locked = false;
    int   _misses = 0;
    int   _candN = 0;
    float _cx = 0, _cy = 0;   // last accepted raw detection
    float _sx = 0, _sy = 0;   // smoothed lock position
};

}  // namespace stackchan::tracking
