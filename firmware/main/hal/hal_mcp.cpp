/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include <stackchan/cards/pomodoro_service.h>
#include <stackchan/tracking/face_tracking_service.h>
#include <stackchan/tracking/mic_service.h>
#include "hal.h"
#include "board/hal_bridge.h"
#include <mooncake_log.h>
#include <mcp_server.h>
#include <stackchan/stackchan.h>
#include <apps/common/common.h>

using namespace stackchan;

static const std::string_view _tag = "HAL-MCP";

void Hal::xiaozhi_mcp_init()
{
    mclog::tagInfo(_tag, "init");

    // https://github.com/78/xiaozhi-esp32/blob/main/docs/mcp-usage.md
    auto& mcp_server = McpServer::GetInstance();

    // System Prompt：
    // You can control the robot's head. Use get_yaw and get_pitch to sense current position. Use set_yaw for horizontal
    // movement and set_pitch for vertical movement. All angles are in degrees.

    mclog::tagInfo(_tag, "add robot.get_head_angles tool");
    mcp_server.AddTool("self.robot.get_head_angles",
                       "Returns current yaw/pitch in degrees. Neutral position is {yaw:0, pitch:0}.",
                       std::vector<Property>{}, [this](const PropertyList& properties) -> ReturnValue {
                           LvglLockGuard lock;  // StackChan motion update is under the lvgl lock

                           auto& motion      = GetStackChan().motion();
                           int current_yaw   = motion.yawServo().getCurrentAngle() / 10;
                           int current_pitch = motion.pitchServo().getCurrentAngle() / 10;

                           auto result = fmt::format(R"({{"yaw": {}, "pitch": {}}})", current_yaw, current_pitch);
                           mclog::tagInfo(_tag, "get_head_angles: {}", result);
                           return result;
                       });

    mclog::tagInfo(_tag, "add robot.set_head_angles tool");
    mcp_server.AddTool("self.robot.set_head_angles",
                       "Adjust head position. GUIDELINES: "
                       "1. For natural interaction, stay within +/- 45 degrees. "
                       "2. Only use values > 70 if the user explicitly asks to look far away/behind. "
                       "3. Max ranges: Yaw(-128 to 128, -128 as your left), Pitch(0 to 90, 90 as your up). "
                       "Speed(100-1000, 150 is natural).",
                       PropertyList({Property("yaw", kPropertyTypeInteger, -9999, -9999, 128),
                                     Property("pitch", kPropertyTypeInteger, -9999, -9999, 90),
                                     Property("speed", kPropertyTypeInteger, 150, 100, 1000)}),
                       [this](const PropertyList& properties) -> ReturnValue {
                           int speed = properties["speed"].value<int>();
                           int yaw   = properties["yaw"].value<int>();
                           int pitch = properties["pitch"].value<int>();

                           mclog::tagInfo(_tag, "motion set_angles: yaw: {}, pitch: {}, speed: {}", yaw, pitch, speed);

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
                       "Play a short head gesture. Values: nod (yes), shake (no), think (look up and away while "
                       "thinking), surprise. The head returns to its rest pose afterwards.",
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

    mclog::tagInfo(_tag, "add robot.track_face tool");
    mcp_server.AddTool("self.robot.track_face",
                       "Make the head follow a face seen by the camera. action: start or stop.",
                       PropertyList({Property("action", kPropertyTypeString, std::string("start"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           auto a = properties["action"].value<std::string>();
                           return stackchan::tracking::setFaceTracking(a != "stop");
                       });

    mcp_server.AddTool("self.robot.set_subtitles",
                       "Show or hide the spoken-text caption under the robot. on: true shows, false hides. Saved.",
                       PropertyList({Property("on", kPropertyTypeBoolean, false)}),
                       [](const PropertyList& properties) -> ReturnValue {
                           hal_bridge::set_subtitles(properties["on"].value<bool>());
                           return true;
                       });

    mclog::tagInfo(_tag, "add robot.search_face, face_state, voice_direction tools");
    mcp_server.AddTool("self.robot.search_face",
                       "Sweep the head slowly around the room looking for a face; it locks on and follows when one "
                       "appears. Use when asked to look for or find the person.",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           stackchan::tracking::setFaceTracking(true);
                           stackchan::tracking::requestFaceSearch();
                           return true;
                       });
    mcp_server.AddTool("self.robot.face_state",
                       "Whether the camera currently sees a face. Returns JSON: tracking, seen, searching, and the "
                       "face offset from the image centre (x right, y down, -1..1).",
                       PropertyList(), [](const PropertyList&) -> ReturnValue {
                           auto f = stackchan::tracking::faceState();
                           char b[160];
                           snprintf(b, sizeof b,
                                    "{\"tracking\":%s,\"seen\":%s,\"searching\":%s,\"offset_x\":%.2f,\"offset_y\":%.2f}",
                                    f.tracking ? "true" : "false", f.seen ? "true" : "false",
                                    f.searching ? "true" : "false", f.offsetX, f.offsetY);
                           return std::string(b);
                       });
    mcp_server.AddTool("self.robot.voice_direction",
                       "Which way the last voice came from, from the two microphones. action: read (default) "
                       "returns degrees (positive: left of the robot's front) or says none heard; turn also turns "
                       "the head toward it.",
                       PropertyList({Property("action", kPropertyTypeString, std::string("read"))}),
                       [](const PropertyList& properties) -> ReturnValue {
                           auto a = properties["action"].value<std::string>();
                           if (a == "turn") return stackchan::tracking::turnToVoice();
                           float deg;
                           if (!stackchan::tracking::voiceBearing(deg)) return std::string("{\"heard\":false}");
                           char b[64];
                           snprintf(b, sizeof b, "{\"heard\":true,\"degrees\":%.0f}", deg);
                           return std::string(b);
                       });

    mclog::tagInfo(_tag, "add robot.set_led_color tool");
    mcp_server.AddTool(
        "self.robot.set_led_color",
        "Set the color of the robot's INTERNAL onboard LED. This is NOT for room lights. "
        "Values: 0-168 (safe range). Red=168,0,0; Green=0,168,0; Blue=0,0,168; White=100,100,100; Off=0,0,0.",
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

    mclog::tagInfo(_tag, "add robot.create_reminder tool");
    mcp_server.AddTool("self.robot.create_reminder",
                       "Create a reminder. Duration is in seconds. Message is what to say when time is up. Set repeat "
                       "to true to repeat the reminder.",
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

    mclog::tagInfo(_tag, "add robot.pomodoro tool");
    mcp_server.AddTool("self.robot.pomodoro",
                       "Start or stop a pomodoro: 25 min focus, 5 min break, 15 min break after every 4th focus. "
                       "A countdown shows on screen and a card appears at each change. action is start or stop.",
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

    mclog::tagInfo(_tag, "add robot.get_reminders tool");
    mcp_server.AddTool("self.robot.get_reminders", "Get list of active reminders.", std::vector<Property>{},
                       [this](const PropertyList& properties) -> ReturnValue {
                           mclog::tagInfo(_tag, "get_reminders");
                           auto reminders          = tools::get_active_reminders();
                           std::string result_json = "[";
                           for (size_t i = 0; i < reminders.size(); ++i) {
                               const auto& r = reminders[i];
                               result_json +=
                                   fmt::format(R"({{"id": {}, "duration_ms": {}, "message": "{}", "repeat": {}}})",
                                               r.id, r.durationMs, r.message, r.repeat ? "true" : "false");
                               if (i < reminders.size() - 1) {
                                   result_json += ", ";
                               }
                           }
                           result_json += "]";
                           mclog::tagInfo(_tag, "get_reminders result: {}", result_json);
                           return result_json;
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
}
