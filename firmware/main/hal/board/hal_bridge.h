/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "stackchan_camera.h"
#include <cstdint>
#include <lvgl.h>
#include <driver/i2c_master.h>
#include <string_view>

namespace hal_bridge {

struct TouchPoint_t {
    int num = 0;
    int x   = -1;
    int y   = -1;
};

struct Data_t {
    TouchPoint_t touchPoint;
    bool isXiaozhiMode              = false;
    bool isXiaozhiModeToggleEnabled = false;
};

struct XiaozhiConfig_t {
    uint32_t idleShutdownTimeSeconds = 600;
    bool allowShutdownWhenCharging   = false;
    uint8_t idleRandomMovementLevel  = 2;
    bool startAiAgentOnBoot          = true;
};

void lock();
void unlock();
Data_t& get_data();

void set_touch_point(int num, int x, int y);
TouchPoint_t get_touch_point();

bool is_xiaozhi_mode();
void set_xiaozhi_mode(bool mode);
void toggle_xiaozhi_chat_state();

void disply_lvgl_lock();
void disply_lvgl_unlock();
lv_disp_t* display_get_lvgl_display();

void xiaozhi_board_init();
void start_xiaozhi_app();
bool is_xiaozhi_ready();
bool is_xiaozhi_idle();
// Spoken-text caption under the avatar. Off by default; stored in NVS ("display"/"subtitles").
bool subtitles_enabled();
void set_subtitles(bool on);
// Avatar colour theme (U5). Stored in NVS ("display"/"theme").
std::string avatar_theme();
bool set_avatar_theme(const char* name);  // supports "next" to cycle; returns false if unknown
XiaozhiConfig_t get_xiaozhi_config();
void set_xiaozhi_config(const XiaozhiConfig_t& config);

i2c_master_bus_handle_t board_get_i2c_bus();
StackChanCamera* board_get_camera();
int board_get_battery_level();
bool board_is_battery_charging();
void board_set_backlight_brightness(uint8_t brightness, bool permanent = false);
uint8_t board_get_backlight_brightness();
void board_set_speaker_volume(uint8_t volume, bool permanent = false);
uint8_t board_get_speaker_volume();

void app_play_sound(const std::string_view& sound);
// Barge-in: voice detection while the robot speaks; gap_ms = deaf time after a reply starts.
void app_set_barge_in(bool enabled, uint32_t gap_ms);
// Audio settings (D-052): device echo cancel on or off; mic gain while speaking and otherwise, dB.
void app_set_aec(bool on);
void app_set_mic_gains(int speaking_db, int silent_db);
// Tell the agent something happened (sent as user text). Only acts while a conversation is open.
// The wake-word "wowoop" (interaction starts) and its downward twin (interaction ends).
/** True while speech audio is really playing: mouth sync. */
bool audio_output_active();
/** Mic level 0..1 of full scale (rms, peak, smoothed ~1 s) and ms since the mic last delivered samples. */
void audio_level(float& rms, float& peak, uint32_t& age_ms);
void app_wake();  // start an interaction (popup + listening), as the wake word does
void app_play_popup();
void app_play_popdown();
void app_notify_agent(const std::string& text);
bool app_listening();                // listening for the user, not speaking
int64_t app_last_user_speech_us();   // when the user last said something (not our event echo); 0 = never
void app_end_listening();            // close a listening session; a reply in progress is left alone

}  // namespace hal_bridge
