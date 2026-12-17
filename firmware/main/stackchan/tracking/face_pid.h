#pragma once

namespace stackchan::tracking {

// Face tracking controller (U7). Input: face offset from image centre, -1..1
// (x positive = face right of centre, y positive = below centre). Output: servo
// steps in 0.1 degree units to add to the current angle. The sign convention
// must be checked on the device; flip kYawSign / kPitchSign if the head runs away.

constexpr float kYawSign       = 1.0f;
constexpr float kPitchSign     = -1.0f;
constexpr float kMaxStepUnits  = 200.0f;  // per update (20 deg); global servo limiter keeps motion smooth
constexpr float kBorderZone    = 0.55f;   // near the frame border: stronger turn to pull the face to centre
constexpr float kDeadZone      = 0.12f;   // box jitter is ~0.1: inside this the head stays still
constexpr int kLostAfterMs     = 1500;

struct TrackOutput {
    float yawDelta   = 0.0f;
    float pitchDelta = 0.0f;
    bool lost        = false;  // no face for kLostAfterMs: caller returns to idle motion
};

class FaceTracker {
public:
    TrackOutput update(float errX, float errY, bool faceSeen, int dtMs);

private:
    float step(float err, float sign, float& integral, float& prev, int dtMs);
    float _ix = 0, _iy = 0, _px = 0, _py = 0;
    int _unseenMs = 0;
};

}  // namespace stackchan::tracking
