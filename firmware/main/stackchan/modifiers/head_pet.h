/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../modifiable.h"
#include "../avatar/decorators/decorators.h"
#include "../events/wake.h"
#include "../tracking/face_tracking_service.h"
#include "../utils/random.h"
#include <assets/assets.h>
#include <hal/board/hal_bridge.h>
#include <smooth_ui_toolkit.hpp>
#include <hal/hal.h>
#include <cstdint>
#include <memory>

namespace stackchan {

/**
 * @brief
 *
 */
class HeadPetModifier : public Modifier {
public:
    HeadPetModifier(uint32_t restoreDelayMs = 2500) : _restore_delay_ms(restoreDelayMs)
    {
        // Bind head-pet signals: stroke forward/backward or gentle long hold.
        _signal_connection = GetHAL().onHeadPetGesture.connect([this](HeadPetGesture gesture) {
            if (gesture == HeadPetGesture::SwipeForward) {
                _swipe_dir   = 1;
                _event_swipe = true;
            } else if (gesture == HeadPetGesture::SwipeBackward) {
                _swipe_dir   = -1;
                _event_swipe = true;
            } else if (gesture == HeadPetGesture::LongPress) {
                _swipe_dir   = 0;
                _event_swipe = true;
            } else if (gesture == HeadPetGesture::Release) {
                _event_release = true;
            }
        });
    }

    ~HeadPetModifier()
    {
        GetHAL().onHeadPetGesture.disconnect(_signal_connection);
    }

    void _update(Modifiable& stackchan) override
    {
        uint32_t now = GetHAL().millis();

        // 处理“被抚摸中”事件
        if (_event_swipe) {
            _event_swipe = false;
            handle_swipe(stackchan);
            // 只要在摸，就推迟恢复时间
            _is_waiting_restore = false;
        }

        // 处理“手松开”事件
        if (_event_release) {
            _event_release = false;
            if (_in_happy_state) {
                _is_waiting_restore = true;
                _restore_tick       = now + _restore_delay_ms;
            }
        }

        // 处理恢复逻辑
        if (_is_waiting_restore && now >= _restore_tick) {
            _is_waiting_restore = false;
            restore_original_state(stackchan);
        }
    }

private:
    void handle_swipe(Modifiable& stackchan)
    {
        auto& avatar = stackchan.avatar();

        // First pet: save current emotion, eye weights, and head pose.
        if (!_in_happy_state) {
            _in_happy_state = true;
            _prev_emotion   = avatar.getEmotion();
            _prev_left_w    = avatar.leftEye().getWeight();
            _prev_right_w   = avatar.rightEye().getWeight();
            auto angles     = stackchan.motion().getCurrentAngles();
            _prev_yaw       = angles.x;
            _prev_pitch     = angles.y;
        }

        // Visual feedback: happy face + eyes closing into happy arcs + hearts + blush.
        avatar.setEmotion(avatar::Emotion::Happy);
        avatar.leftEye().setWeight(30);
        avatar.rightEye().setWeight(30);

        // Gentle purr/chime (4 s cooldown, silent in quiet mode).
        const uint32_t now = GetHAL().millis();
        if (!stackchan::events::quiet() && (_last_chime_ms == 0 || now - _last_chime_ms >= 4000)) {
            _last_chime_ms = now;
            hal_bridge::app_play_sound(OGG_POPDOWN);
        }

        int duration = Random::getInstance().getInt(1600, 2400);
        avatar.removeDecorator(_heart_decorator_id);
        avatar.removeDecorator(_shy_decorator_id);
        _heart_decorator_id =
            avatar.addDecorator(std::make_unique<avatar::HeartDecorator>(lv_screen_active(), duration, 500));
        _shy_decorator_id = avatar.addDecorator(std::make_unique<avatar::ShyDecorator>(lv_screen_active(), duration));

        // Subtle lean into the hand; ask face tracking to yield briefly.
        stackchan::tracking::holdOff(2500);
        perform_pet_motion(stackchan);
    }

    void restore_original_state(Modifiable& stackchan)
    {
        if (!_in_happy_state) {
            return;
        }

        auto& avatar = stackchan.avatar();
        avatar.leftEye().setWeight(_prev_left_w);
        avatar.rightEye().setWeight(_prev_right_w);
        avatar.setEmotion(_prev_emotion);
        stackchan.motion().moveWithSpeed(_prev_yaw, _prev_pitch, 180);

        _in_happy_state = false;
    }

    void perform_pet_motion(Modifiable& stackchan)
    {
        auto& motion = stackchan.motion();
        // Gentle lean into the hand (+4 deg pitch, +/-3 deg yaw toward the stroke).
        int32_t target_pitch = uitk::clamp(_prev_pitch + 40, 30, 870);
        int32_t target_yaw   = uitk::clamp(_prev_yaw + _swipe_dir * 30, -1200, 1200);
        motion.moveWithSpeed(target_yaw, target_pitch, 180);
    }

    // Signals
    int _signal_connection;
    volatile bool _event_swipe   = false;
    volatile bool _event_release = false;
    volatile int  _swipe_dir     = 0;

    // State
    bool _in_happy_state     = false;
    bool _is_waiting_restore = false;
    uint32_t _restore_tick   = 0;
    uint32_t _last_chime_ms  = 0;
    uint32_t _restore_delay_ms;
    int _heart_decorator_id = -1;
    int _shy_decorator_id   = -1;

    // Saved state
    avatar::Emotion _prev_emotion = avatar::Emotion::Neutral;
    int _prev_left_w              = 100;
    int _prev_right_w             = 100;
    int32_t _prev_yaw             = 0;
    int32_t _prev_pitch           = 0;
};

}  // namespace stackchan
