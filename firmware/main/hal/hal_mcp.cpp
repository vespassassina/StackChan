/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include <stackchan/events/wake.h>
#include <stackchan/leds/led_driver.h>
#include <stackchan/cards/pomodoro_service.h>
#include <stackchan/tracking/face_tracking_service.h>
#include <stackchan/tracking/look_at_me.h>
#include <chrono>
#include <thread>
#include <stackchan/modifiers/idle_params.h>
#include <stackchan/json/json_escape.h>
#include <stackchan/sensors/light_state.h>
#include <stackchan/modifiers/sleep_memo.h>
#include <mutex>
#include <cmath>
#include "local_api/local_api.h"
#include "behaviour_store.h"
#include <assets/assets.h>
#include "hal.h"
#include "board/hal_bridge.h"
#include <mooncake_log.h>
#include <algorithm>
#include <mcp_server.h>
#include <stackchan/stackchan.h>
#include <apps/common/common.h>

static std::string optionsJson()
{
    char b[384];
    snprintf(b, sizeof b,
             "{\"quiet\":%s,\"quiet_seconds\":%d,\"quiet_now\":%s,\"barge_in\":%s,\"barge_gap_ms\":%d,"
             "\"auto_dim\":%s,\"night_dim\":%s,\"subtitles\":%s,\"face_tracking\":%s,\"face_tracking_hz\":%.1f,\"wave_interact\":%s,\"idle_snapshot\":%s}",
             stackchan::events::quietEnabled() ? "true" : "false", stackchan::events::quietSecs(),
             stackchan::events::quiet() ? "true" : "false", stackchan::events::bargeIn() ? "true" : "false",
             stackchan::events::bargeGapMs(), stackchan::sensors::autoDimEnabled.load() ? "true" : "false",
             stackchan::sensors::nightDimEnabled.load() ? "true" : "false",
             hal_bridge::subtitles_enabled() ? "true" : "false",
             stackchan::tracking::faceTrackingEnabled() ? "true" : "false",
             stackchan::tracking::faceTrackingHzTenths() / 10.0,
             stackchan::events::waveInteract() ? "true" : "false", stackchan::events::idleSnapshot() ? "true" : "false");
    return b;
}


using namespace stackchan;

static const std::string_view _tag = "HAL-MCP";

void Hal::xiaozhi_mcp_init()
{
    mclog::tagInfo(_tag, "init");
    behaviour_store::load();

    // https://github.com/78/xiaozhi-esp32/blob/main/docs/mcp-usage.md
    auto& mcp_server = McpServer::GetInstance();

    // System Prompt：
    // You can control the robot's head. Use get_yaw and get_pitch to sense current position. Use set_yaw for horizontal
    // movement and set_pitch for vertical movement. All angles are in degrees.

    local_api::startIfEnabled();

    mclog::tagInfo(_tag, "add robot.set_emotion, look_at, play_sound, set_auto_dim, get_status tools");
    mcp_server.AddTool("self.robot.set_emotion",
                       "Set face emotion: neutral, happy, angry, sad, doubt, sleepy, worried, thinking, scared, cool, nerdy, inquisitive, unsatisfied, stressed, straining.",
                       PropertyList({Property("emotion", kPropertyTypeString, std::string("neutral"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           using stackchan::avatar::Emotion;
                           auto name = properties["emotion"].value<std::string>();
                           Emotion e;
                           if (name == "neutral") e = Emotion::Neutral;
                           else if (name == "happy") e = Emotion::Happy;
                           else if (name == "angry") e = Emotion::Angry;
                           else if (name == "sad") e = Emotion::Sad;
                           else if (name == "doubt") e = Emotion::Doubt;
                           else if (name == "sleepy") e = Emotion::Sleepy;
                           else if (name == "worried") e = Emotion::Worried;
                           else if (name == "thinking") e = Emotion::Thinking;
                           else if (name == "scared") e = Emotion::Scared;
                           else if (name == "cool") e = Emotion::Cool;
                           else if (name == "nerdy") e = Emotion::Nerdy;
                           else if (name == "inquisitive") e = Emotion::Inquisitive;
                           else if (name == "unsatisfied") e = Emotion::Unsatisfied;
                           else if (name == "stressed") e = Emotion::Stressed;
                           else if (name == "straining" || name == "pushing_hard") e = Emotion::Straining;
                           else return std::string("{\"ok\":false,\"error\":\"unknown emotion; use neutral, happy, angry, sad, doubt, sleepy, worried, thinking, scared, cool, nerdy, inquisitive, unsatisfied, stressed, straining\"}");
                           using stackchan::leds::Mood;
                           Mood m = Mood::Neutral;
                           if (name == "happy" || name == "laughing") m = Mood::Happy;
                           else if (name == "angry") m = Mood::Angry;
                           else if (name == "sad" || name == "unsatisfied") m = Mood::Sad;
                           else if (name == "doubt" || name == "thinking" || name == "inquisitive") m = Mood::Doubt;
                           else if (name == "sleepy") m = Mood::Sleepy;
                           else if (name == "worried" || name == "scared" || name == "stressed" || name == "straining" || name == "pushing_hard") m = Mood::Stressed;
                           else if (name == "cool") { m = Mood::Cool; stackchan::leds::playCue(stackchan::leds::Cue::SunFlash); }
                           else if (name == "nerdy") m = Mood::Nerdy;
                           stackchan::leds::setMood(m);
                           LvglLockGuard lock;
                           GetStackChan().avatar().setEmotion(e);
                           return std::string("{\"ok\":true}");
                       });

    mclog::tagInfo(_tag, "add robot.move_head tool");
    mcp_server.AddTool("self.robot.move_head",
                       "Step head in direction (left, right, up, down, center) by amount deg (5..90, default 30).",
                       PropertyList({Property("direction", kPropertyTypeString, std::string("center")),
                                     Property("amount", kPropertyTypeInteger, 30, 5, 90)}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           auto dir   = properties["direction"].value<std::string>();
                           int amount = properties["amount"].value<int>();
                           if (dir == "center") stackchan::tracking::releaseHead();  // back to normal
                           else stackchan::tracking::anchorHead();
                           stackchan::tracking::holdOff(8000);
                           LvglLockGuard lock;
                           auto& motion = GetStackChan().motion();
                           int yaw      = motion.yawServo().getCurrentAngle();
                           int pitch    = motion.pitchServo().getCurrentAngle();
                           if (dir == "left")       yaw -= amount * 10;
                           else if (dir == "right") yaw += amount * 10;
                           else if (dir == "up")    pitch += amount * 10;
                           else if (dir == "down")  pitch -= amount * 10;
                           else if (dir == "center") { yaw = 0; pitch = 300; }
                           else return false;
                           yaw   = std::clamp(yaw, -1280, 1280);
                           pitch = std::clamp(pitch, 0, 900);
                           mclog::tagInfo(_tag, "move_head {} {} -> {},{}", dir, amount, yaw, pitch);
                           motion.yawServo().moveWithSpeed(yaw, 1000);
                           motion.pitchServo().moveWithSpeed(pitch, 1000);
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.set_head_angles tool");
    mcp_server.AddTool("self.robot.set_head_angles",
                       "Move head: yaw -128..128 (-left), pitch 0..90 (+up), speed 100..1000 (1000 default).",
                       PropertyList({Property("yaw", kPropertyTypeInteger, -9999, -9999, 128),
                                     Property("pitch", kPropertyTypeInteger, -9999, -9999, 90),
                                     Property("speed", kPropertyTypeInteger, 1000, 100, 1000)}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           int speed = properties["speed"].value<int>();
                           int yaw   = properties["yaw"].value<int>();
                           int pitch = properties["pitch"].value<int>();

                           mclog::tagInfo(_tag, "motion set_angles: yaw: {}, pitch: {}, speed: {}", yaw, pitch, speed);

                           stackchan::tracking::anchorHead();
                           LvglLockGuard lock;

                           auto& motion = GetStackChan().motion();
                           if (pitch != -9999) {
                               motion.pitchServo().moveWithSpeed(pitch * 10, speed);
                           }
                           if (yaw != -9999) {
                               motion.yawServo().moveWithSpeed(yaw * 10, speed);
                           }

                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.play_gesture tool");
    mcp_server.AddTool("self.robot.play_gesture",
                       "Play head gesture: nod, shake, think, surprise, meh.",
                       PropertyList({Property("gesture", kPropertyTypeString, std::string("nod"))}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           auto name = properties["gesture"].value<std::string>();
                           motion::Gesture gesture;
                           if (!motion::parseGesture(name, gesture)) {
                               mclog::tagWarn(_tag, "play_gesture: unknown gesture '{}'", name);
                               return false;
                           }

                           LvglLockGuard lock;

                           if (!GestureModifier::tryBegin()) {
                               return false;  // another gesture is playing
                           }
                           GetStackChan().addModifier(std::make_unique<GestureModifier>(gesture));
                           return true;
                       });

    mcp_server.AddTool("self.robot.look_at",
                       "Look at camera point x,y (-100..100, 0,0=center), speed 50..1000.",
                       PropertyList({Property("x", kPropertyTypeInteger, 0, -100, 100),
                                     Property("y", kPropertyTypeInteger, 0, -100, 100),
                                     Property("speed", kPropertyTypeInteger, 400, 50, 1000)}),
                       [](const PropertyList& properties) -> ReturnValue {
                           float x = properties["x"].value<int>() / 100.0f;
                           float y = properties["y"].value<int>() / 100.0f;
                           int sp  = properties["speed"].value<int>();
                           stackchan::tracking::anchorHead();
                           LvglLockGuard lock;
                           GetStackChan().motion().lookAtNormalized(x, y, sp);
                           return true;
                       });

    mcp_server.AddTool("self.robot.look_at_me",
                       "Find and center on user's face (up to 12 s); returns found/centered/offset JSON.",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           using namespace stackchan::tracking;
                           releaseHead();
                           setFaceTracking(true);
                           requestFaceSearch();
                           LookAtMe wait;
                           const auto t0 = std::chrono::steady_clock::now();
                           for (;;) {
                               const auto ms = (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                                                   std::chrono::steady_clock::now() - t0).count();
                               auto f = faceState();
                               if (wait.step(f.seen, f.offsetX, f.offsetY, ms) != LookAtMe::Waiting) break;
                               std::this_thread::sleep_for(std::chrono::milliseconds(100));
                           }
                           auto r = wait.result();
                           char b[128];
                           snprintf(b, sizeof b, "{\"found\":%s,\"centered\":%s,\"offset_x\":%.2f,\"offset_y\":%.2f}",
                                    r.found ? "true" : "false", r.centered ? "true" : "false", r.x, r.y);
                           return std::string(b);
                       });

    mclog::tagInfo(_tag, "add robot.track_face tool");
    mcp_server.AddTool("self.robot.track_face",
                       "Face tracking: action = start or stop.",
                       PropertyList({Property("action", kPropertyTypeString, std::string("start"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           auto a = properties["action"].value<std::string>();
                           if (a != "stop") stackchan::tracking::releaseHead();
                           return stackchan::tracking::setFaceTracking(a != "stop");
                       });

    mcp_server.AddTool("self.robot.play_sound",
                       "Play sound: notification, hello, camera, popdown.",
                       PropertyList({Property("name", kPropertyTypeString, std::string("notification"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           auto name = properties["name"].value<std::string>();
                           if (name == "notification") hal_bridge::app_play_sound(OGG_NEW_NOTIFICATION);
                           else if (name == "hello") hal_bridge::app_play_sound(OGG_HI);
                           else if (name == "camera") hal_bridge::app_play_sound(OGG_CAMERA_SHUTTER);
                           else if (name == "popdown") hal_bridge::app_play_sound(OGG_POPDOWN);
                           else return std::string("{\"ok\":false,\"error\":\"unknown sound; use notification, hello, camera, popdown\"}");
                           return std::string("{\"ok\":true}");
                       });

    mcp_server.AddTool("self.robot.sleep",
                       "Sleep (on: true) or wake (on: false) screen, LEDs, and tracking.",
                       PropertyList({Property("on", kPropertyTypeBoolean, true)}),
                       [](const PropertyList& properties) -> ReturnValue {
                           struct Before { IdleParams idle; uint8_t backlight; bool tracking; };
                           static SleepMemo<Before> memo;
                           static std::mutex mu;
                           std::lock_guard<std::mutex> lock(mu);
                           if (properties["on"].value<bool>()) {
                               Before b{idleParams(), GetHAL().getBackLightBrightness(),
                                        stackchan::tracking::faceState().tracking};
                               if (!memo.sleep(b)) return true;  // already asleep
                               IdleParams off = b.idle;
                               off.enabled    = false;
                               setIdleParams(off);
                               stackchan::tracking::setFaceTracking(false);
                               stackchan::sensors::asleep.store(true);
                               GetHAL().setBackLightBrightness(0, false);
                               LvglLockGuard g;
                               GetStackChan().leftNeonLight().setColor(0, 0, 0);
                               GetStackChan().rightNeonLight().setColor(0, 0, 0);
                               return true;
                           }
                           auto b = memo.wake();
                           if (!b) return true;  // already awake
                           stackchan::sensors::asleep.store(false);
                           setIdleParams(b->idle);
                           GetHAL().setBackLightBrightness(b->backlight, false);
                           if (b->tracking) stackchan::tracking::setFaceTracking(true);
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.request_attention tool");
    mcp_server.AddTool("self.robot.request_attention",
                       "Chime, flash LEDs, and turn to face (urgent: true also jolts head).",
                       PropertyList({Property("urgent", kPropertyTypeBoolean, false)}),
                       [](const PropertyList& pr) -> ReturnValue {
                           stackchan::events::requestAttention(pr["urgent"].value<bool>());
                           return true;
                       });

    mcp_server.AddTool("self.robot.get_status",
                       "Status JSON: wifi (0..3), battery, charging, standby, auto_dim, quiet, barge_in.",
                       std::vector<Property>{}, [this](const PropertyList&) -> ReturnValue {
                           auto ip = idleParams();
                           char b[256];
                           snprintf(b, sizeof(b),
                                    "{\"wifi\":%d,\"battery\":%d,\"charging\":%s,\"standby\":%s,"
                                    "\"standby_pace\":%.2f,\"auto_dim\":%s,\"quiet_after_idle\":%s,\"quiet_now\":%s,\"barge_in\":%s}",
                                    (int)getWifiStatus(), hal_bridge::board_get_battery_level(),
                                    hal_bridge::board_is_battery_charging() ? "true" : "false",
                                    ip.enabled ? "true" : "false", (double)ip.pace,
                                    stackchan::sensors::autoDimEnabled.load() ? "true" : "false",
                                    stackchan::events::quietEnabled() ? "true" : "false",
                                    stackchan::events::quiet() ? "true" : "false",
                                    stackchan::events::bargeIn() ? "true" : "false");
                           return std::string(b);
                       });

    mclog::tagInfo(_tag, "add robot.create_reminder tool");
    mcp_server.AddTool("self.robot.create_reminder",
                       "Create reminder: duration_seconds (1..86400), message, repeat.",
                       PropertyList({Property("duration_seconds", kPropertyTypeInteger, 60, 1, 86400),
                                     Property("message", kPropertyTypeString, std::string("Time's up!")),
                                     Property("repeat", kPropertyTypeBoolean, false)}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           int duration_seconds = properties["duration_seconds"].value<int>();
                           std::string message  = properties["message"].value<std::string>();
                           bool repeat          = properties["repeat"].value<bool>();

                           // Default message
                           if (message.empty()) {
                               message = "Time's up!";
                           }

                           mclog::tagInfo(_tag, "create_reminder: duration={}s, message={}, repeat={}",
                                          duration_seconds, message, repeat);

                           int id = tools::create_reminder(duration_seconds * 1000, message, repeat);

                           return id;
                       });

    mcp_server.AddTool("self.robot.show_message",
                       "Show screen banner: text (<=120 chars), seconds (1..30).",
                       PropertyList({Property("text", kPropertyTypeString),
                                     Property("seconds", kPropertyTypeInteger, 4, 1, 30)}),
                       [](const PropertyList& pr) -> ReturnValue {
                           auto text = pr["text"].value<std::string>();
                           if (text.size() > 120) text.resize(120);
                           stackchan::leds::playCue(stackchan::leds::Cue::Interact);  // notification (day only while idle)
                           LvglLockGuard lock;
                           view::pop_a_toast(text, view::ToastType::Info, pr["seconds"].value<int>() * 1000u);
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.pomodoro tool");
    mcp_server.AddTool("self.robot.pomodoro",
                       "Pomodoro 25/5/15 min timer: action = start or stop.",
                       PropertyList({Property("action", kPropertyTypeString, std::string("start"))}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           std::string action = properties["action"].value<std::string>();
                           LvglLockGuard lock;
                           if (action == "start") {
                               stackchan::cards::pomodoroStart();
                               return true;
                           }
                           if (action == "stop") {
                               stackchan::cards::pomodoroStop();
                               return true;
                           }
                           return false;
                       });

    mcp_server.AddTool("self.robot.stop_alarm",
                       "Stop active timer/reminder alarm.",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           stackchan::events::stopAlarm();
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.stop_reminder tool");
    mcp_server.AddTool("self.robot.stop_reminder", "Stop a reminder by ID.",
                       PropertyList({Property("id", kPropertyTypeInteger, -1)}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           int id = properties["id"].value<int>();
                           mclog::tagInfo(_tag, "stop_reminder: id={}", id);
                           tools::stop_reminder(id);
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.get_reminders tool");
    mcp_server.AddTool("self.robot.get_reminders", "Get list of active reminders.", std::vector<Property>{},
                       [this](const PropertyList& properties) -> ReturnValue {
                           mclog::tagInfo(_tag, "get_reminders");
                           auto reminders          = tools::get_active_reminders();
                           std::string result_json = "[";
                           for (size_t i = 0; i < reminders.size(); ++i) {
                               const auto& r = reminders[i];
                               result_json += fmt::format(R"({{"id": {}, "duration_ms": {}, "message": "{}", "repeat": {}}})", r.id,
                                                          r.durationMs, stackchan::jsonEscape(r.message),
                                                          r.repeat ? "true" : "false");
                               result_json.insert(result_json.size() - 1,
                                                  fmt::format(R"(, "remaining_s": {})", (r.remainingMs + 999) / 1000));
                               if (i < reminders.size() - 1) {
                                   result_json += ", ";
                               }
                           }
                           result_json += "]";
                           mclog::tagInfo(_tag, "get_reminders result: {}", result_json);
                           return result_json;
                       });

    mclog::tagInfo(_tag, "add robot.get_pomodoro, show_message tools");
    mcp_server.AddTool("self.robot.get_pomodoro",
                       "Pomodoro JSON: running, phase, remaining_s, completed.",
                       std::vector<Property>{}, [](const PropertyList&) -> ReturnValue {
                           LvglLockGuard lock;
                           auto st = stackchan::cards::pomodoroStatus();
                           char b[120];
                           snprintf(b, sizeof b, "{\"running\":%s,\"phase\":\"%s\",\"remaining_s\":%u,\"completed\":%d}",
                                    st.phase[0] ? "true" : "false", st.phase, st.remainingSeconds, st.completed);
                           return std::string(b);
                       });

    mclog::tagInfo(_tag, "add robot.search_face, face_state tools");
    mcp_server.AddTool("self.robot.search_face",
                       "Sweep room to find and track a face.",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           stackchan::tracking::releaseHead();
                           stackchan::tracking::setFaceTracking(true);
                           stackchan::tracking::requestFaceSearch();
                           return true;
                       });

    mcp_server.AddTool("self.robot.face_state",
                       "Face tracker JSON: tracking, seen, searching, offset_x, offset_y (-1..1).",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           auto f = stackchan::tracking::faceState();
                           char b[160];
                           snprintf(b, sizeof b,
                                    "{\"tracking\":%s,\"seen\":%s,\"searching\":%s,\"offset_x\":%.2f,\"offset_y\":%.2f}",
                                    f.tracking ? "true" : "false", f.seen ? "true" : "false",
                                    f.searching ? "true" : "false", f.offsetX, f.offsetY);
                           return std::string(b);
                       });

    mclog::tagInfo(_tag, "add robot.get_head_angles tool");
    mcp_server.AddTool("self.robot.get_head_angles",
                       "Current head yaw/pitch in degrees (0,0 = neutral).",
                       std::vector<Property>{}, [this](const PropertyList& properties) -> ReturnValue {
                           LvglLockGuard lock;  // StackChan motion update is under the lvgl lock

                           auto& motion      = GetStackChan().motion();
                           int current_yaw   = motion.yawServo().getCurrentAngle() / 10;
                           int current_pitch = motion.pitchServo().getCurrentAngle() / 10;

                           auto result = fmt::format(R"({{"yaw": {}, "pitch": {}}})", current_yaw, current_pitch);
                           mclog::tagInfo(_tag, "get_head_angles: {}", result);
                           return result;
                       });

    mcp_server.AddTool("self.robot.set_subtitles",
                       "Show/hide on-screen speech captions (saved).",
                       PropertyList({Property("on", kPropertyTypeBoolean, false)}),
                       [](const PropertyList& properties) -> ReturnValue {
                           hal_bridge::set_subtitles(properties["on"].value<bool>());
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.set_led_color tool");
    mcp_server.AddTool(
        "self.robot.set_led_color",
        "Set robot's onboard LED RGB (0..168; not room lights).",
        PropertyList({Property("red", kPropertyTypeInteger, 0, 0, 168),
                      Property("green", kPropertyTypeInteger, 0, 0, 168),
                      Property("blue", kPropertyTypeInteger, 0, 0, 168)}),
        [this](const PropertyList& properties) -> ReturnValue {
            int r = properties["red"].value<int>();
            int g = properties["green"].value<int>();
            int b = properties["blue"].value<int>();

            mclog::tagInfo(_tag, "set_led_color: r={}, g={}, b={}", r, g, b);

            LvglLockGuard lock;

            GetStackChan().leftNeonLight().setColor(r, g, b);
            GetStackChan().rightNeonLight().setColor(r, g, b);

            return true;
        });

    mcp_server.AddTool("self.robot.set_theme",
                       "Set avatar colour theme (saved): default, midnight, mint, amber, paper, rose, cyber, or next.",
                       PropertyList({Property("theme", kPropertyTypeString, std::string("next"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           auto name = properties["theme"].value<std::string>();
                           if (!hal_bridge::set_avatar_theme(name.c_str()))
                               return std::string("{\"ok\":false,\"error\":\"unknown theme\"}");
                           return std::string("{\"ok\":true,\"theme\":\"") + hal_bridge::avatar_theme() + "\"}";
                       });

    mcp_server.AddTool("self.robot.set_auto_dim",
                       "Toggle auto screen dimming by room light.",
                       PropertyList({Property("enabled", kPropertyTypeBoolean, true)}),
                       [](const PropertyList& properties) -> ReturnValue {
                           stackchan::sensors::autoDimEnabled.store(properties["enabled"].value<bool>());
                           behaviour_store::save();
                           return true;
                       });

    mcp_server.AddTool(
        "self.robot.listen_environment",
        "Room noise JSON: level_db, peak_db (dBFS), label, mic_active.",
        PropertyList(), [](const PropertyList&) -> ReturnValue {
            float rms, peak;
            uint32_t age;
            hal_bridge::audio_level(rms, peak, age);
            auto db = [](float v) { return v < 1e-4f ? -90.0f : 20.0f * std::log10(v); };
            const float d = db(rms);
            const char* label = d < -65 ? "silent" : d < -50 ? "quiet" : d < -32 ? "talking" : "loud";
            char b[160];
            snprintf(b, sizeof b, "{\"level_db\":%.0f,\"peak_db\":%.0f,\"label\":\"%s\",\"mic_active\":%s}", d,
                     db(peak), label, age < 1500 ? "true" : "false");
            return std::string(b);
        });

    mcp_server.AddTool(
        "self.robot.get_sensors",
        "Sensors JSON: lux, dark, proximity, near, battery, charging, tilt_deg, face_seen, yaw, pitch.",
        PropertyList(), [this](const PropertyList&) -> ReturnValue {
            using namespace stackchan::sensors;
            const float ax = accelX.load(), ay = accelY.load(), az = accelZ.load();
            const float mag = std::sqrt(ax * ax + ay * ay + az * az);
            const float tilt = mag > 0.2f ? std::acos(std::fmax(-1.0f, std::fmin(1.0f, az / mag))) * 57.2958f : 0.0f;
            auto f = stackchan::tracking::faceState();
            auto ang = [] { LvglLockGuard lock; return GetStackChan().motion().getCurrentAngles(); }();
            const float lux = roomLux.load();
            char b[300];
            snprintf(b, sizeof b,
                     "{\"lux\":%.1f,\"dark\":%s,\"proximity\":%d,\"near\":%s,\"battery\":%d,\"charging\":%s,"
                     "\"tilt_deg\":%.0f,\"face_seen\":%s,\"yaw\":%.1f,\"pitch\":%.1f}",
                     lux, (nightActive.load() || lux < 3.0f) ? "true" : "false", proxRaw.load(),
                     proxNear.load() ? "true" : "false", hal_bridge::board_get_battery_level(),
                     hal_bridge::board_is_battery_charging() ? "true" : "false", tilt, f.seen ? "true" : "false",
                     ang.x / 10.0f, ang.y / 10.0f);
            return std::string(b);
        });

    mclog::tagInfo(_tag, "add robot.get_sensors, listen_environment tools");
    mcp_server.AddTool(
        "self.robot.get_event_log",
        "Last 60 wake/touch/prox/notify events as JSON [{ms,src,d}].",
        PropertyList(), [](const PropertyList&) -> ReturnValue { return stackchan::events::traceJson(); });

    // Settings that are on/off or a time. Same ones the web page and the Setup app change.
    mcp_server.AddTool("self.robot.get_options",
                       "Current robot options as JSON.",
                       std::vector<Property>{}, [](const PropertyList&) -> ReturnValue { return optionsJson(); });

    mclog::tagInfo(_tag, "add robot.set_standby_behavior tool");
    mcp_server.AddTool(
        "self.robot.set_standby_behavior",
        "Idle motion settings (omit to keep): enabled true/false, pace 0.25..4, weights 0..100 (look, drift, glance, home, look_around, gestures, faces).",
        PropertyList({Property("enabled", kPropertyTypeString, std::string("")), Property("pace", kPropertyTypeString, std::string("")),
                      Property("look", kPropertyTypeInteger, -1, -1, 100),
                      Property("drift", kPropertyTypeInteger, -1, -1, 100),
                      Property("glance", kPropertyTypeInteger, -1, -1, 100),
                      Property("home", kPropertyTypeInteger, -1, -1, 100),
                      Property("look_around", kPropertyTypeInteger, -1, -1, 100),
                      Property("gestures", kPropertyTypeInteger, -1, -1, 100),
                      Property("faces", kPropertyTypeInteger, -1, -1, 100)}),
        [](const PropertyList& pr) -> ReturnValue {
            auto p = idleParams();
            auto has = [&](const char* k) { return pr[k].value<int>() >= 0; };
            applyEnabledArg(p, pr["enabled"].value<std::string>());
            auto pace = pr["pace"].value<std::string>();
            if (!pace.empty()) p.pace = clampPace(static_cast<float>(atof(pace.c_str())));
            if (has("look")) p.look = clampWeight(pr["look"].value<int>());
            if (has("drift")) p.drift = clampWeight(pr["drift"].value<int>());
            if (has("glance")) p.glance = clampWeight(pr["glance"].value<int>());
            if (has("home")) p.home = clampWeight(pr["home"].value<int>());
            if (has("look_around")) p.lookAround = clampWeight(pr["look_around"].value<int>());
            if (has("gestures")) p.gesture = clampWeight(pr["gestures"].value<int>());
            if (has("faces")) p.face = clampWeight(pr["faces"].value<int>());
            setIdleParams(p);
            behaviour_store::save();
            char b[200];
            snprintf(b, sizeof b,
                     "{\"enabled\":%s,\"pace\":%.2f,\"look\":%d,\"drift\":%d,\"glance\":%d,\"home\":%d,"
                     "\"look_around\":%d,\"gestures\":%d,\"faces\":%d}",
                     p.enabled ? "true" : "false", p.pace, p.look, p.drift, p.glance, p.home, p.lookAround, p.gesture,
                     p.face);
            return std::string(b);
        });

    mcp_server.AddTool(
        "self.robot.set_options",
        "Update options (empty/-1 keeps): quiet, barge_in, auto_dim, night_dim, subtitles, face_tracking, wave_interact, idle_snapshot, glance_keep (true/false), "
        "quiet_seconds 10..3600, barge_gap_ms 0..10000, face_tracking_hz 0.5..5.0.",
        PropertyList({Property("quiet", kPropertyTypeString, std::string("")),
                      Property("quiet_seconds", kPropertyTypeInteger, -1, -1, 3600),
                      Property("barge_in", kPropertyTypeString, std::string("")),
                      Property("barge_gap_ms", kPropertyTypeInteger, -1, -1, 10000),
                      Property("auto_dim", kPropertyTypeString, std::string("")),
                      Property("night_dim", kPropertyTypeString, std::string("")),
                      Property("subtitles", kPropertyTypeString, std::string("")),
                      Property("face_tracking", kPropertyTypeString, std::string("")),
                      Property("face_tracking_hz", kPropertyTypeString, std::string("")),
                      Property("wave_interact", kPropertyTypeString, std::string("")),
                      Property("idle_snapshot", kPropertyTypeString, std::string("")),
                      Property("glance_keep", kPropertyTypeString, std::string(""))}),
        [](const PropertyList& pr) -> ReturnValue {
            auto flag = [&](const char* k, auto&& apply) {
                auto v = pr[k].template value<std::string>();
                if (v == "true" || v == "1" || v == "on") apply(true);
                else if (v == "false" || v == "0" || v == "off") apply(false);
            };
            using namespace stackchan::events;
            flag("quiet", [](bool on) { setQuietEnabled(on); });
            flag("barge_in", [](bool on) { setBargeIn(on); });
            flag("auto_dim", [](bool on) { stackchan::sensors::autoDimEnabled.store(on); });
            flag("night_dim", [](bool on) { stackchan::sensors::nightDimEnabled.store(on); });
            flag("subtitles", [](bool on) { hal_bridge::set_subtitles(on); });
            flag("face_tracking", [](bool on) { stackchan::tracking::setFaceTrackingEnabled(on); });
            flag("wave_interact", [](bool on) { setWaveInteract(on); });
            flag("idle_snapshot", [](bool on) { setIdleSnapshot(on); });
            flag("glance_keep", [](bool on) { setGlanceKeep(on); });
            int qs = pr["quiet_seconds"].value<int>();
            if (qs >= 0) setQuietSecs(qs);
            int bg = pr["barge_gap_ms"].value<int>();
            if (bg >= 0) setBargeGapMs(bg);
            auto fhz = pr["face_tracking_hz"].value<std::string>();
            if (!fhz.empty()) {
                char* end = nullptr;
                double v  = strtod(fhz.c_str(), &end);
                if (end && *end == '\0' && v >= 0.5 && v <= 5.0)
                    stackchan::tracking::setFaceTrackingHzTenths((int)(v * 10.0 + 0.5));
            }
            behaviour_store::save();
            return optionsJson();
        });
}
