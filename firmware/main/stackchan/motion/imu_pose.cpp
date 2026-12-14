/*
 * SPDX-License-Identifier: MIT
 */
#include "imu_pose.h"
#include <cmath>

namespace stackchan::motion {

namespace {
constexpr float kG              = 9.80665f;
constexpr float kBumpDelta      = 0.4f * kG;  // |a| off 1 g by this much is a bump
constexpr uint32_t kCalmMs      = 1000;
constexpr uint32_t kPickupWinMs = 600;
constexpr int kMaxLiftBumps     = 2;
constexpr float kTiltOnDeg      = 30.0f;
constexpr float kTiltOffDeg     = 15.0f;
constexpr float kLearnDeg       = 10.0f;
constexpr uint32_t kTiltDwellMs = 600;
constexpr float kRestAlpha      = 0.02f;
constexpr float kRadToDeg       = 57.29578f;
}  // namespace

PoseEvent PoseClassifier::update(float ax, float ay, float az, uint32_t now)
{
    const float mag = std::sqrt(ax * ax + ay * ay + az * az);
    if (mag < 1.0f) return PoseEvent::None;  // free fall or bad sample

    const float ux = ax / mag, uy = ay / mag, uz = az / mag;
    if (!_have_rest) {
        _rx = ux; _ry = uy; _rz = uz;
        _have_rest      = true;
        _last_active_ms = now;
        return PoseEvent::None;
    }

    const bool bump = std::fabs(mag - kG) > kBumpDelta;

    // --- pick-up ---
    PoseEvent out = PoseEvent::None;
    if (bump) {
        if (_pending) {
            _bumps++;
        } else if (now - _last_active_ms >= kCalmMs) {
            _pending    = true;
            _pending_ms = now;
            _bumps      = 1;
        }
        _last_active_ms = now;
    }
    if (_pending && now - _pending_ms >= kPickupWinMs) {
        if (_bumps <= kMaxLiftBumps) out = PoseEvent::PickUp;
        _pending = false;
    }

    // --- tilt ---
    float dot = ux * _rx + uy * _ry + uz * _rz;
    if (dot > 1.0f) dot = 1.0f;
    if (dot < -1.0f) dot = -1.0f;
    const float deg = std::acos(dot) * kRadToDeg;

    if (!bump && deg < kLearnDeg) {  // slow drift of the resting pose
        _rx += kRestAlpha * (ux - _rx);
        _ry += kRestAlpha * (uy - _ry);
        _rz += kRestAlpha * (uz - _rz);
        const float n = std::sqrt(_rx * _rx + _ry * _ry + _rz * _rz);
        _rx /= n; _ry /= n; _rz /= n;
    }

    if (deg < kTiltOffDeg) {
        _tilt_latched = false;
        _tilting      = false;
    } else if (deg > kTiltOnDeg && !bump && !_tilt_latched) {
        if (!_tilting) {
            _tilting       = true;
            _tilt_since_ms = now;
        } else if (now - _tilt_since_ms >= kTiltDwellMs) {
            _tilt_latched = true;
            _tilting      = false;
            if (out == PoseEvent::None) out = PoseEvent::Tilt;
        }
    } else if (deg <= kTiltOnDeg) {
        _tilting = false;
    }
    return out;
}

Reaction reactionFor(ImuEvent event)
{
    Reaction r;
    switch (event) {
        case ImuEvent::PickUp:
            r.hasGesture = true;
            r.gesture    = Gesture::Surprise;
            break;
        case ImuEvent::Tilt:
            r.hasGesture = true;
            r.gesture    = Gesture::Think;
            break;
        case ImuEvent::Shake:
            r.cancelReminders = true;
            break;
        default:
            break;
    }
    return r;
}

}  // namespace stackchan::motion
