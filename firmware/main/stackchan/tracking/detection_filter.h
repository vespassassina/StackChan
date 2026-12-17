#pragma once

namespace stackchan::tracking {

// Turns raw per-frame detector output into a steady face. One frame is not
// trusted: a face must show up in kAcquire agreeing frames before the head follows it.
// Once locked, a few missed frames are bridged and the offset is smoothed.

constexpr float kMinScore   = 0.6f;   // final-stage score
constexpr float kMinSize    = 0.08f;  // box width / frame width
// Partial faces (box cut by the frame edge, or a lock already held) are weaker evidence
// than a whole face, but good enough to keep following.
constexpr float kMinScorePartial = 0.4f;
constexpr float kMinSizePartial  = 0.04f;
constexpr float kCoastEdge  = 0.55f;  // a lost face last seen beyond this is leaving the frame
constexpr float kCoastGain  = 1.25f;  // coast offset: last position pushed outward
constexpr float kNearDist   = 0.35f;  // offsets closer than this are the same face
// A locked face moves in the image when the head turns toward it (a 12 deg step shifts it
// ~0.4), so the lock follows hits within this wider radius.
constexpr float kLockDist   = 0.8f;
constexpr float kSmoothing  = 0.6f;   // weight of the new sample when locked
constexpr int   kAcquire    = 2;      // agreeing frames before a new face locks
constexpr float kHighScore  = 0.90f;  // very confident face locks on the first frame
constexpr int   kMaxMisses  = 3;      // frames without a face before the lock drops

struct Detection {
    bool  present = false;
    float x = 0, y = 0;   // offset from centre, -1..1
    float size = 0;       // box width as a fraction of frame width
    float score = 0;
    bool  edge = false;   // box touches the frame edge: partial face
};

struct Filtered {
    bool  seen = false;
    float x = 0, y = 0;
    bool  coast = false;  // not seen, but it left toward x,y: keep turning that way
};

class DetectionFilter {
public:
    Filtered update(const Detection& d);
    bool locked() const { return _locked; }

private:
    Filtered miss();
    bool  _locked = false;
    int   _misses = 0;
    int   _candN = 0;
    float _cx = 0, _cy = 0;   // last accepted raw detection
    float _sx = 0, _sy = 0;   // smoothed lock position
};

}  // namespace stackchan::tracking
