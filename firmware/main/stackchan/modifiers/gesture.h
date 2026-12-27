/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../modifiable.h"
#include "../motion/gesture_steps.h"
#include <hal/hal.h>
#include "stackchan/tracking/face_tracking_service.h"
#include "stackchan/tracking/head_anchor.h"
#include <cstdint>
#include <vector>

namespace stackchan {

/**
 * @brief Plays one head gesture (nod, shake, think, surprise), then returns the head to rest,
 * or to the pose it was commanded to hold (D-121).
 *
 * It locks motion modifiers (idle look-around) while it plays and unlocks at the end.
 * Only one gesture runs at a time; check tryBegin() before adding one.
 */
class GestureModifier : public Modifier {
public:
    /** Reserve the single gesture slot. False if a gesture is already playing or motion is locked. */
    static bool tryBegin()
    {
        if (_active) return false;
        _active = true;
        return true;
    }

    /** Call tryBegin() first; the modifier releases the slot when it finishes. */
    explicit GestureModifier(motion::Gesture gesture) : _steps(motion::gestureSteps(gesture))
    {
    }

    /** Removed before it finished: free the slot and the lock, or no gesture plays again (D-114). */
    ~GestureModifier() override
    {
        if (_finished) return;
        if (_lockedMotion) _lockedMotion->unlockModify(::stackchan::motion::LockOwner::Gesture);
        _active = false;
    }

    void _update(Modifiable& stackchan) override
    {
        auto& motion = stackchan.motion();
        uint32_t now = GetHAL().millis();

        if (!_started) {
            if (_steps.empty()) { finish(stackchan, false); return; }
            if (motion.lockModify(::stackchan::motion::LockOwner::Gesture)) {
                _ownLock      = true;
                _lockedMotion = &motion;
            } else {
                // D-057: face tracking holds the lock for the whole chat; the gesture wins, tracking waits.
                // Any other holder (being picked up) keeps the head.
                if (!tracking::holdsMotionLock()) { finish(stackchan, false); return; }
                uint32_t total = 0;
                for (auto& s : _steps) total += s.holdMs;
                tracking::holdOff(total + 1500);
                _ownLock = false;
            }
            _started = true;
            _step_until = now;  // play the first step at once
        }

        if (now < _step_until) return;

        const auto target = motion.getTargetAngles();
        _pose.beforeStep({target.x, target.y});

        if (_next < _steps.size()) {
            auto& s = _steps[_next++];
            motion.moveWithSpeed(s.yaw, s.pitch, s.speed);
            const auto sent = motion.getTargetAngles();
            _pose.sent({sent.x, sent.y});
            _step_until = now + s.holdMs;
        } else {
            const auto back = tracking::headAnchored() ? _pose.home()
                                                       : tracking::Pose{motion::kRestYaw, motion::kRestPitch};
            motion.moveWithSpeed(back.yaw, back.pitch, 160);
            finish(stackchan, _ownLock);
        }
    }

private:
    void finish(Modifiable& stackchan, bool unlock)
    {
        if (unlock) stackchan.motion().unlockModify(::stackchan::motion::LockOwner::Gesture);
        _lockedMotion = nullptr;
        _finished     = true;
        _active       = false;
        requestDestroy();
    }

    inline static bool _active = false;
    std::vector<motion::GestureStep> _steps;
    tracking::GesturePose _pose;
    size_t _next         = 0;
    bool _started        = false;
    bool _ownLock        = false;
    bool _finished       = false;
    ::stackchan::motion::Motion* _lockedMotion = nullptr;
    uint32_t _step_until = 0;
};

}  // namespace stackchan
