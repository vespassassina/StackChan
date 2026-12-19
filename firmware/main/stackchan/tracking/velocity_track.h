// Velocity tracker (D-106): the camera gives one offset per ~150 ms-old frame at ~8 fps. Instead of one
// "cur + lead" jump per frame, each frame sets a head velocity; a fast timer keeps the head moving at it
// between frames and fades it out when frames stop. Pure logic, host-testable.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace stackchan::tracking {

constexpr float   kVelDeadZone   = 0.06f;      // offset below this (of half the view) = on target
constexpr float   kVelYawGain    = 1000.0f;    // 0.1 deg/s per unit offset
constexpr float   kVelPitchGain  = 600.0f;
constexpr float   kVelMax        = 1200.0f;    // matches the object-mode speed limit (120 deg/s)
constexpr float   kVelLookahead  = 0.20f;      // s: how far ahead of the head the target sits
constexpr int64_t kVelFadeUs     = 250000LL;   // velocity fades to zero this long after the last frame
constexpr float   kVelMinFactor  = 0.05f;

struct VelTarget {
    bool active = false;
    int  dYaw   = 0;   // 0.1 deg ahead of the current pose
    int  dPitch = 0;
};

class VelocityTrack {
public:
    // offX, offY: blob offset -1..1 (y positive = below centre). Pitch sign: head pitch rises as the target goes up.
    void set(float offX, float offY, int64_t nowUs)
    {
        _vy = std::fabs(offX) < kVelDeadZone ? 0.0f : std::clamp(offX * kVelYawGain, -kVelMax, kVelMax);
        _vp = std::fabs(offY) < kVelDeadZone ? 0.0f : std::clamp(-offY * kVelPitchGain, -kVelMax, kVelMax);
        _at = nowUs;
        _on = true;
    }
    void clear() { _on = false; _vy = _vp = 0.0f; }

    VelTarget target(int64_t nowUs) const
    {
        VelTarget t;
        if (!_on) return t;
        const float f = 1.0f - (float)(nowUs - _at) / (float)kVelFadeUs;
        if (f < kVelMinFactor) return t;
        if (_vy == 0.0f && _vp == 0.0f) return t;
        t.active = true;
        t.dYaw   = (int)std::lround(_vy * f * kVelLookahead);
        t.dPitch = (int)std::lround(_vp * f * kVelLookahead);
        return t;
    }

private:
    float   _vy = 0.0f, _vp = 0.0f;
    int64_t _at = 0;
    bool    _on = false;
};

}  // namespace stackchan::tracking
