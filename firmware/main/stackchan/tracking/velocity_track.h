// Velocity tracker (D-106): the camera gives one offset per ~150 ms-old frame at ~8 fps. Instead of one
// "cur + lead" jump per frame, each frame sets a head velocity; a fast timer keeps the head moving at it
// between frames and fades it out when frames stop. Pure logic, host-testable.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace stackchan::tracking {

constexpr float   kVelDeadZone   = 0.06f;      // offset below this (of half the view) = on target
constexpr float   kVelYawGain = 500.0f;    // 0.1 deg/s per unit offset
constexpr float   kVelPitchGain = 350.0f;
constexpr float   kVelMax        = 1200.0f;    // matches the object-mode speed limit (120 deg/s)
constexpr int64_t kVelTickUs     = 40000LL;    // step() is called this often
constexpr int64_t kVelFadeUs     = 250000LL;   // velocity fades to zero this long after the last frame
constexpr float   kVelMinFactor  = 0.05f;

struct VelStep {
    bool active = false;
    int  yaw    = 0;  // where the head should be now, 0.1 deg
    int  pitch  = 0;
};

// The velocity is turned into a setpoint that creeps at that speed. A target far ahead of the head (D-107)
// made the servo limiter rush there at several times the speed; with a late picture the head bounced for ever.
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
    void clear() { _on = _moving = false; _vy = _vp = 0.0f; }

    // curYaw, curPitch: head pose, used to start the setpoint. Inactive: the head stops at the last setpoint.
    VelStep step(int64_t nowUs, int curYaw, int curPitch)
    {
        VelStep t;
        const float f = 1.0f - (float)(nowUs - _at) / (float)kVelFadeUs;
        if (!_on || f < kVelMinFactor || (_vy == 0.0f && _vp == 0.0f)) {
            _moving = false;
            return t;
        }
        if (!_moving || nowUs - _stepped > 3 * kVelTickUs) {
            _sy     = (float)curYaw;
            _sp     = (float)curPitch;
            _moving = true;
        }
        _stepped       = nowUs;
        const float dt = (float)kVelTickUs / 1e6f;
        _sy            = std::clamp(_sy + _vy * f * dt, -1280.0f, 1280.0f);
        _sp            = std::clamp(_sp + _vp * f * dt, 30.0f, 870.0f);
        t.active       = true;
        t.yaw          = (int)std::lround(_sy);
        t.pitch        = (int)std::lround(_sp);
        return t;
    }

private:
    float   _vy = 0.0f, _vp = 0.0f;
    int64_t _at = 0, _stepped = 0;
    bool    _on = false;
    float   _sy = 0.0f, _sp = 0.0f;  // setpoint while moving
    bool    _moving = false;
};

}  // namespace stackchan::tracking
