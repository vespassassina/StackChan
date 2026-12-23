/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include <stackchan/tracking/face_tracking_service.h>
#include <stackchan/touch/gesture_recognizer.h>
#include "hal.h"
#include <stackchan/stackchan.h>
#include <stackchan/events/wake.h>
#include <stackchan/sensors/light_state.h>
#include "drivers/Si12T/Si12T.h"
#include "board/hal_bridge.h"
#include <mooncake_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const std::string_view _tag = "HAL-HeadTouch";

static HeadPetGesture _to_hal(stackchan::touch::Gesture g)
{
    using G = stackchan::touch::Gesture;
    switch (g) {
        case G::Press: return HeadPetGesture::Press;
        case G::Release: return HeadPetGesture::Release;
        case G::SwipeForward: return HeadPetGesture::SwipeForward;
        case G::SwipeBackward: return HeadPetGesture::SwipeBackward;
        case G::Tap: return HeadPetGesture::Tap;
        case G::DoubleTap: return HeadPetGesture::DoubleTap;
        case G::LongPress: return HeadPetGesture::LongPress;
        case G::DoubleSwipeForward: return HeadPetGesture::DoubleSwipeForward;
        case G::DoubleSwipeBackward: return HeadPetGesture::DoubleSwipeBackward;
        default: return HeadPetGesture::None;
    }
}

static void _head_touch_update_task(void* param)
{
    mclog::tagInfo(_tag, "start update task");

    si12t_handle_t si12t = (si12t_handle_t)param;
    uint8_t touch_result = 0;
    uint8_t intensity[3] = {0, 0, 0};

    stackchan::touch::Recognizer recognizer;
    stackchan::touch::Gesture events[stackchan::touch::kMaxEvents];

    vTaskDelay(pdMS_TO_TICKS(200));
    bool boot_recal_done = false, boot_recal2_done = false;
    uint32_t boot_recal_ms = 0;

    while (1) {
        // Ignore head touches during boot (starting/activating) while Wi-Fi/servos/camera power up;
        // once ready, recalibrate Si12T once so its baseline reflects the settled power rails (D-079).
        if (!stackchan::sensors::botMode.load() || !hal_bridge::is_xiaozhi_ready()) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (!boot_recal_done) {
            boot_recal_done = true;
            vTaskDelay(pdMS_TO_TICKS(500));
            mclog::tagInfo(_tag, "post-boot recalibrating Si12T");
            boot_recal_ms = GetHAL().millis();
            si12t_setup(si12t, SI12T_TYPE_LOW, SI12T_SENSITIVITY_LEVEL_2);
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }
        // D-048: phantom blips (intensity 1, or a single read) are noise. A pad counts only at >= 2 on two reads in a row.
        static uint8_t prev_ok[3] = {0, 0, 0};
        if (si12t_read_touch_result(si12t, &touch_result) != ESP_OK) {
            prev_ok[0] = prev_ok[1] = prev_ok[2] = 0;
            vTaskDelay(pdMS_TO_TICKS(25));
            continue;
        }
        si12t_parse_touch_result_to(touch_result, intensity);

        // Servo swings couple noise into the capacitive pads, but tiny 1-tick holding buzz keeps isMoving()
        // true permanently. Gate only on real angular motion (> 0.4 deg per 25 ms = > 16 deg/s) + 500 ms settle (D-073, D-081).
        static uint32_t last_move_ms = 0;
        static int prev_yaw = 0, prev_pitch = 0;
        static bool have_prev = false;
        bool fast_move = false;
        if (GetStackChan().hasMotion()) {
            auto a = GetStackChan().motion().getCurrentAngles();
            if (have_prev) {
                fast_move = std::abs(a.x - prev_yaw) > 4 || std::abs(a.y - prev_pitch) > 4;
            }
            prev_yaw   = a.x;
            prev_pitch = a.y;
            have_prev  = true;
        }
        if (fast_move) last_move_ms = GetHAL().millis();
        bool quiet = (GetHAL().millis() - last_move_ms) > 500 || last_move_ms == 0;
        uint8_t filtered[3];
        for (int k = 0; k < 3; k++) {
            bool ok = intensity[k] >= 2;
            filtered[k] = (ok && prev_ok[k]) ? intensity[k] : 0;
            prev_ok[k] = ok;
        }
        // D-049/D-078: after a move, a touch counts only once pads read clear for 250 ms; stuck pad recalibrates at 4 s.
        static stackchan::touch::Gate gate;
        uint8_t gated[3];
        gate.filter(filtered, quiet, GetHAL().millis(), gated);
        bool need_recal = gate.takeRecalibrate();
        {
            // D-111 calibration log: peak raw intensity per pad for each touch episode (raw, before the filters).
            static uint8_t peak[3] = {0, 0, 0};
            static uint32_t ep_start = 0, ep_last = 0;
            const uint32_t t = GetHAL().millis();
            const bool any = intensity[0] || intensity[1] || intensity[2];
            if (any) {
                if (!ep_start) ep_start = t;
                ep_last = t;
                for (int k = 0; k < 3; k++) if (intensity[k] > peak[k]) peak[k] = intensity[k];
            } else if (ep_start && t - ep_last > 200) {
                mclog::tagInfo(_tag, "episode peak l={} m={} r={} dur={} ms quiet={}", peak[0], peak[1], peak[2], (int)(ep_last - ep_start), (int)quiet);
                ep_start = 0; peak[0] = peak[1] = peak[2] = 0;
            }
        }
        int n = recognizer.update(gated, GetHAL().millis(), events);
        // D-094: the first baseline drifts a few seconds after boot. Recalibrate again at +8 s (pads clear),
        // and ignore gestures for the first 10 s so a settling pad never starts a conversation.
        const uint32_t since_boot = GetHAL().millis() - boot_recal_ms;
        if (!boot_recal2_done && since_boot >= 8000) {
            boot_recal2_done = true;
            mclog::tagInfo(_tag, "second post-boot recalibration");
            si12t_setup(si12t, SI12T_TYPE_LOW, SI12T_SENSITIVITY_LEVEL_2);
            prev_ok[0] = prev_ok[1] = prev_ok[2] = 0;
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }
        if (since_boot < 10000) n = 0;
        // Auto-recalibrate if a drifting pad triggers >= 3 single-pad presses in 10 s without a real swipe/double-tap (D-078).
        static uint32_t burst_win_ms = 0;
        static int burst_presses     = 0;
        const uint32_t now_ms        = GetHAL().millis();
        for (int i = 0; i < n; i++) {
            using G = stackchan::touch::Gesture;
            HeadPetGesture gesture = _to_hal(events[i]);
            if (gesture == HeadPetGesture::None) continue;
            mclog::tagInfo(_tag, "gesture {}", (int)events[i]);
            if (events[i] == G::Press) {
                mclog::tagInfo(_tag, "press l={} m={} r={}", intensity[0], intensity[1], intensity[2]);
                { char d[48]; snprintf(d, sizeof d, "press l=%d m=%d r=%d", intensity[0], intensity[1], intensity[2]);
                  stackchan::events::trace("headtouch", d); }
                if (now_ms - burst_win_ms > 10000) {
                    burst_win_ms  = now_ms;
                    burst_presses = 0;
                }
                if (++burst_presses >= 3) {
                    need_recal    = true;
                    burst_presses = 0;
                }
            }
            // Fire onTouch() on completed Tap (not raw Press) so stuck/drifting pads never wake servos or loop (D-078).
            if (events[i] == G::Tap) {
                stackchan::events::onTouch();
                stackchan::tracking::requestFaceSearch();
            }
            // Only real full-head swipes trigger onPet() (a stationary drifting pad can never swipe, D-077, D-078).
            if (events[i] == G::SwipeForward || events[i] == G::SwipeBackward) {
                burst_presses = 0;
                stackchan::events::onPet();
            }
            // Two quick taps on the head: talk without the wake word.
            if (events[i] == G::DoubleTap) {
                burst_presses = 0;
                stackchan::events::onDoubleTap();
            }
            GetHAL().onHeadPetGesture.emit(gesture);
        }
        if (need_recal) {
            mclog::tagWarn(_tag, "pad drift/stuck, recalibrating l={} m={} r={}", intensity[0], intensity[1], intensity[2]);
            si12t_setup(si12t, SI12T_TYPE_LOW, SI12T_SENSITIVITY_LEVEL_2);
            prev_ok[0] = prev_ok[1] = prev_ok[2] = 0;
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }

        vTaskDelay(pdMS_TO_TICKS(25));
    }
}

void Hal::head_touch_init()
{
    mclog::tagInfo(_tag, "init");

    auto i2c_bus = hal_bridge::board_get_i2c_bus();

    si12t_config_t si12t_cfg = {
        .i2c_bus  = i2c_bus,
        .dev_addr = SI12T_GND_ADDRESS,
    };
    static si12t_handle_t si12t;
    si12t_init(&si12t_cfg, &si12t);
    si12t_setup(si12t, SI12T_TYPE_LOW, SI12T_SENSITIVITY_LEVEL_2);  // LEVEL_2 + post-boot recal (D-079, D-081)

    // xTaskCreateWithCaps(_head_touch_update_task, "headtouch", 1024 * 6, si12t, 2, NULL, MALLOC_CAP_SPIRAM);
    xTaskCreatePinnedToCoreWithCaps(_head_touch_update_task, "headtouch", 1024 * 6, si12t, 2, NULL, 1,
                                    MALLOC_CAP_SPIRAM);
}
