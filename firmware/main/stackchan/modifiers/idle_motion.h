/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../modifiable.h"
#include "../utils/random.h"
#include "gesture.h"
#include "../tracking/face_tracking_service.h"
#include "idle_params.h"
#include "../sensors/light_state.h"
#include <smooth_ui_toolkit.hpp>
// #include <mooncake_log.h>
#include <hal/hal.h>
#include <cstdint>

namespace stackchan {

/**
 * @brief
 *
 */
class IdleMotionModifier : public Modifier {
public:
    /** Set by the display: plays a gesture (kept out of here to avoid a header cycle). */
    static inline void (*gestureHook)(motion::Gesture) = nullptr;

public:
    IdleMotionModifier(uint32_t interval_min = 12000, uint32_t interval_max = 25000)
        : _interval_min(interval_min), _interval_max(interval_max)
    {
        _next_tick = GetHAL().millis() + 1000;  // 启动 1 秒后开始第一次动作
    }

    void pause()
    {
        _paused = true;
    }
    void resume()
    {
        if (_paused) {
            _paused    = false;
            _next_tick = GetHAL().millis() + 500;
        }
    }

    void _update(Modifiable& stackchan) override
    {
        if (_paused || !stackchan.hasAvatar() || !idleParams().enabled) return;
        if (!stackchan::sensors::botMode.load() || stackchan::sensors::inSettings.load()) return;  // no idle moves while the user is in Setup

        uint32_t now = GetHAL().millis();

        // 如果时间没到，直接跳过
        // A face pulled for a moment goes back to neutral.
        if (_revert_face_at && now >= _revert_face_at) {
            _revert_face_at = 0;
            stackchan.avatar().setEmotion(avatar::Emotion::Neutral);
        }
        if (tracking::headAnchored()) {  // D-121: a commanded pose is not wandered away from
            _has_pending = false;
            return;
        }

        // Eyes-lead-head: execute the queued servo move 200 ms after the gaze shifted.
        if (_has_pending && now >= _pending_at) {
            _has_pending = false;
            if (!stackchan.motion().isModifyLocked()) {
                stackchan.motion().moveWithSpeed(_pending_yaw, _pending_pitch, _pending_speed);
            }
            if (!stackchan.avatar().isModifyLocked()) {
                stackchan.avatar().leftEye().setPosition({0, 0});
                stackchan.avatar().rightEye().setPosition({0, 0});
            }
        }

        if (now < _next_tick) {
            return;
        }

        // 如果上次动作还没做完，就把下一次尝试推迟 500ms，避免指令堆积
        if (stackchan.motion().isMoving()) {
            _next_tick = now + 500;
            return;
        }

        // 执行动作
        perform_idle_motion(stackchan);

        // 算下一次的时间间隔
        uint32_t delay = scaledInterval(Random::getInstance().getInt(_interval_min, _interval_max), idleParams().pace);
        _next_tick     = now + delay;
        // mclog::info("next idle motion in {} ms", delay);
    }

private:
    void perform_idle_motion(Modifiable& stackchan)
    {
        auto& motion = stackchan.motion();
        if (motion.isModifyLocked()) {
            return;
        }

        auto& r = Random::getInstance();
        const auto act = pickIdleAction(idleParams(), r.getFloat(0.0f, 0.9999f));

        if (act == IdleAction::LookAround || act == IdleAction::Gesture || act == IdleAction::Face) {
            // Little signs of life: a slow look around, a nod, a think, a face.
            if (act == IdleAction::LookAround) {
                int yaw = r.getInt(-450, 450);
                queue_lead_move(stackchan, yaw, r.getInt(300, 450), r.getInt(25, 40));  // slow
            } else if (act == IdleAction::Gesture) {
                const int k = r.getInt(0, 100);
                const motion::Gesture g =
                    k < 50 ? motion::Gesture::Nod : (k < 80 ? motion::Gesture::Think : motion::Gesture::Meh);
                if (gestureHook) gestureHook(g);
            } else {
                static const avatar::Emotion kIdleFaces[] = {
                    avatar::Emotion::Happy,      avatar::Emotion::Doubt,   avatar::Emotion::Inquisitive,
                    avatar::Emotion::Thinking,   avatar::Emotion::Cool,    avatar::Emotion::Nerdy,
                };
                stackchan.avatar().setEmotion(kIdleFaces[r.getInt(0, 5)]);
                _revert_face_at = GetHAL().millis() + r.getInt(2200, 3800);
            }
            return;
        }

        if (act == IdleAction::Look) {
            // 【动作 1：随意环视】使用归一化坐标 (-1.0 ~ 1.0)
            float target_x = Random::getInstance().getFloat(-0.2f, 0.2f);   // 左右看
            float target_y = Random::getInstance().getFloat(-0.3f, 0.1f);  // 上下看
            int speed      = Random::getInstance().getInt(50, 110);

            // mclog::info("action 1: look at normalized ({}, {}) in speed {}", target_x, target_y, speed);
            motion.lookAtNormalized(target_x, target_y, speed);
        } else if (act == IdleAction::Drift) {
            // 【动作 2：微小的观察动作】基于当前位置的小偏移
            auto current = motion.getCurrentAngles();  // Vector2i(yaw, pitch)

            int diff_yaw   = Random::getInstance().getInt(-60, 60);
            int diff_pitch = Random::getInstance().getInt(-30, 30);

            int target_yaw   = uitk::clamp(current.x + diff_yaw, -800, 800);
            int target_pitch = uitk::clamp(current.y + diff_pitch, 0, 450);
            int speed        = Random::getInstance().getInt(40, 90);

            queue_lead_move(stackchan, target_yaw, target_pitch, speed);
        } else if (act == IdleAction::Glance) {
            // 【动作 3：快速撇一眼】速度快，跨度中等
            int target_yaw   = Random::getInstance().getInt(-200, 200);
            int target_pitch = Random::getInstance().getInt(150, 300);
            int speed        = Random::getInstance().getInt(100, 170);

            queue_lead_move(stackchan, target_yaw, target_pitch, speed);
        } else {
            // 【动作 4：yaw 回正】
            int target_pitch = Random::getInstance().getInt(150, 300);
            int speed        = Random::getInstance().getInt(50, 110);

            queue_lead_move(stackchan, 0, target_pitch, speed);
        }
    }

    void queue_lead_move(Modifiable& stackchan, int yaw, int pitch, int speed)
    {
        auto cur = stackchan.motion().getCurrentAngles();
        int gx   = uitk::clamp((yaw - cur.x) / 10, -24, 24);
        int gy   = uitk::clamp((cur.y - pitch) / 10, -16, 16);
        if (!stackchan.avatar().isModifyLocked()) {
            stackchan.avatar().leftEye().setPosition({gx, gy});
            stackchan.avatar().rightEye().setPosition({gx, gy});
        }
        _pending_yaw   = yaw;
        _pending_pitch = pitch;
        _pending_speed = speed;
        _pending_at    = GetHAL().millis() + 200;
        _has_pending   = true;
    }

    uint32_t _interval_min;
    uint32_t _interval_max;
    uint32_t _next_tick = 0;
    uint32_t _revert_face_at = 0;
    bool _has_pending   = false;
    int _pending_yaw    = 0;
    int _pending_pitch  = 0;
    int _pending_speed  = 50;
    uint32_t _pending_at = 0;
    bool _paused        = false;
};

}  // namespace stackchan
