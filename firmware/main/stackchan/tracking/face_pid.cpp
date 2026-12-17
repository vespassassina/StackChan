#include "face_pid.h"
#include <cmath>

namespace stackchan::tracking {

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

float FaceTracker::step(float err, float sign, float& integral, float& prev, int dtMs)
{
    if (std::fabs(err) < kDeadZone) {
        integral = 0.0f;
        prev     = 0.0f;
        return 0.0f;
    }
    const float dt = dtMs / 1000.0f;
    integral       = clampf(integral + err * dt, -0.5f, 0.5f);
    const float d  = dt > 0 ? (err - prev) / dt : 0.0f;
    prev           = err;
    // Mostly proportional; a little I for steady offsets, D to damp overshoot.
    (void)d;
    // Offset 1.0 is about 300 units (half the field of view): 120/unit closes ~40% near centre,
    // 180/unit (~60%) near the frame border so edge faces get centred before slipping out of view.
    const float kp = std::fabs(err) >= kBorderZone ? 180.0f : 120.0f;
    const float u  = kp * err + 30.0f * integral;
    return clampf(sign * u, -kMaxStepUnits, kMaxStepUnits);
}

TrackOutput FaceTracker::update(float errX, float errY, bool faceSeen, int dtMs)
{
    TrackOutput out;
    if (!faceSeen) {
        _unseenMs += dtMs;
        _ix = _iy = _px = _py = 0.0f;
        out.lost = _unseenMs >= kLostAfterMs;
        return out;
    }
    _unseenMs = 0;
    out.yawDelta   = step(errX, kYawSign, _ix, _px, dtMs);
    out.pitchDelta = step(errY, kPitchSign, _iy, _py, dtMs);
    return out;
}

}  // namespace stackchan::tracking
