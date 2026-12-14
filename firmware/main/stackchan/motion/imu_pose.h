/*
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "gesture_steps.h"
#include <cstdint>

namespace stackchan::motion {

enum class PoseEvent { None, PickUp, Tilt };
enum class ImuEvent { None, Shake, PickUp, Tilt };

/**
 * Turns raw accelerometer samples (m/s^2) into pick-up and tilt events.
 * Pure: time comes in as an argument, so it runs on the host.
 *
 * PickUp: one or two bumps in |a| after at least 1 s of calm. More bumps
 *         inside 600 ms is a shake, which is reported elsewhere.
 * Tilt:   gravity leaves the learned resting pose by more than 30 degrees
 *         and stays there 600 ms. Fires once; re-arms below 15 degrees.
 */
class PoseClassifier {
public:
    PoseEvent update(float ax, float ay, float az, uint32_t nowMs);

private:
    bool _have_rest = false;
    float _rx = 0, _ry = 0, _rz = 0;  // resting gravity direction (unit)

    uint32_t _last_active_ms = 0;
    bool _pending            = false;
    uint32_t _pending_ms     = 0;
    int _bumps               = 0;

    uint32_t _tilt_since_ms = 0;
    bool _tilting           = false;
    bool _tilt_latched      = false;
};

struct Reaction {
    bool hasGesture      = false;
    Gesture gesture      = Gesture::Nod;
    bool cancelReminders = false;
};

/// What the robot does for an IMU event.
Reaction reactionFor(ImuEvent event);

}  // namespace stackchan::motion
