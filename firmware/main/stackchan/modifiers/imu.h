/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../modifiable.h"
#include "../tracking/face_tracking_service.h"
#include <hal/hal.h>
#include <algorithm>
#include <cstdint>

namespace stackchan {

/**
 * @brief
 *
 */
class ImuEventModifier : public Modifier {
public:
    ImuEventModifier(uint32_t reactionDurationMs = 4000) : _reaction_duration_ms(reactionDurationMs)
    {
        _signal_connection = GetHAL().onImuMotionEvent.connect([this](ImuMotionEvent event) {
            if (event == ImuMotionEvent::Shake) {
                _event_shake = true;
            } else if (event == ImuMotionEvent::PickUp) {
                _event_pickup = true;
            } else if (event == ImuMotionEvent::Tilt) {
                _event_tilt = true;
            }
        });
    }

    ~ImuEventModifier()
    {
        GetHAL().onImuMotionEvent.disconnect(_signal_connection);
    }

    void _update(Modifiable& stackchan) override
    {
        uint32_t now = GetHAL().millis();

        if (_event_shake) {
            _event_shake = false;
            handle_shake_start(stackchan, now);
        } else if (_event_pickup) {
            _event_pickup = false;
            handle_pickup(stackchan, now);
        } else if (_event_tilt) {
            _event_tilt = false;
            handle_tilt(stackchan, now);
        }

        if (_pose_restore_at && now >= _pose_restore_at) {
            _pose_restore_at = 0;
            if (!_is_reacting && stackchan.hasAvatar()) {
                auto& av = stackchan.avatar();
                av.leftEye().setSize(0);
                av.rightEye().setSize(0);
                av.setEmotion(_prev_pose_emotion);
            }
        }

        // 如果处于晃动反应状态
        if (_is_reacting) {
            if (now >= _next_toggle_tick) {
                _next_toggle_tick = now + 600;

                _toggle_phase      = !_toggle_phase;
                int mouth_rotation = _toggle_phase ? -25 : 25;

                auto& avatar = stackchan.avatar();
                avatar.mouth().setRotation(mouth_rotation);
                avatar.mouth().setWeight(65);
            }

            //  Lock motion modify and move home
            auto& motion = stackchan.motion();
            if (!motion.isModifyLocked() && motion.lockModify(::stackchan::motion::LockOwner::Imu)) {
                motion.goHome(300);
            }

            // 检查是否结束反应
            if (now >= _restore_at) {
                restore_state(stackchan);
            }
        }
    }

private:
    void handle_shake_start(Modifiable& stackchan, uint32_t now)
    {
        if (!_is_reacting) {
            // 首次触发时，记录状态以便恢复
            _is_reacting = true;

            auto& avatar = stackchan.avatar();

            avatar.setModifyLock(true);
            avatar.leftEye().setVisible(false);
            avatar.rightEye().setVisible(false);

            stackchan.avatar().removeDecorator(_dizzy_decorator_id);
            stackchan.avatar().removeDecorator(_shy_decorator_id);
            _dizzy_decorator_id =
                stackchan.avatar().addDecorator(std::make_unique<avatar::DizzyDecorator>(lv_screen_active(), 0, 300));
            _shy_decorator_id =
                stackchan.avatar().addDecorator(std::make_unique<avatar::ShyDecorator>(lv_screen_active(), 0));
        }

        // Refresh restore time and ask face tracking to yield while dizzy.
        stackchan::tracking::holdOff((int)_reaction_duration_ms);
        _restore_at = now + _reaction_duration_ms;
        if (_next_toggle_tick <= now) {
            _next_toggle_tick = now;
        }
    }

    void handle_pickup(Modifiable& stackchan, uint32_t now)
    {
        if (_is_reacting || !stackchan.hasAvatar()) return;
        auto& av = stackchan.avatar();
        if (_pose_restore_at == 0) _prev_pose_emotion = av.getEmotion();
        av.setEmotion(avatar::Emotion::Scared);
        av.leftEye().setSize(25);
        av.rightEye().setSize(25);
        stackchan::tracking::holdOff(2500);
        auto& mo = stackchan.motion();
        mo.moveWithSpeed(mo.getCurrentYawAngle(), std::min(870, mo.getCurrentPitchAngle() + 60), 300);
        _pose_restore_at = now + 2500;
    }

    void handle_tilt(Modifiable& stackchan, uint32_t now)
    {
        if (_is_reacting || !stackchan.hasAvatar()) return;
        auto& av = stackchan.avatar();
        if (_pose_restore_at == 0) _prev_pose_emotion = av.getEmotion();
        av.setEmotion(avatar::Emotion::Worried);
        _pose_restore_at = now + 2000;
    }

    void restore_state(Modifiable& stackchan)
    {
        if (!_is_reacting) {
            return;
        }

        auto& avatar = stackchan.avatar();
        avatar.setModifyLock(false);
        avatar.leftEye().setVisible(true);
        avatar.rightEye().setVisible(true);
        avatar.mouth().setWeight(0);
        avatar.mouth().setRotation(0);

        stackchan.avatar().removeDecorator(_dizzy_decorator_id);
        stackchan.avatar().removeDecorator(_shy_decorator_id);
        _dizzy_decorator_id = -1;
        _shy_decorator_id   = -1;

        auto& motion = stackchan.motion();
        motion.unlockModify(::stackchan::motion::LockOwner::Imu);  // only if the shake took it (D-114)

        _is_reacting = false;
    }

    // Signals
    int _signal_connection;
    volatile bool _event_shake  = false;
    volatile bool _event_pickup = false;
    volatile bool _event_tilt   = false;

    // State
    bool _is_reacting                 = false;
    bool _toggle_phase                = false;
    uint32_t _restore_at              = 0;
    uint32_t _pose_restore_at         = 0;
    avatar::Emotion _prev_pose_emotion = avatar::Emotion::Neutral;
    uint32_t _next_toggle_tick        = 0;
    uint32_t _reaction_duration_ms;

    int _dizzy_decorator_id = -1;
    int _shy_decorator_id   = -1;
};

}  // namespace stackchan
