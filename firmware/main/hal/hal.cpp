/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "stackchan/events/trace.h"
#include <mutex>
#include <stackchan/events/quiet.h>
#include <stackchan/modifiers/behaviour_codec.h>
#include <stackchan/modifiers/idle_snapshot.h>
#include <stackchan/events/alarm.h>
#include <stackchan/events/double_talk.h>
#include <stackchan/events/notify_queue.h>
#include <stackchan/events/wake.h>
#include "hal.h"
#include <stackchan/tracking/face_tracking_service.h>
#include <stackchan/tracking/face_lock_gesture.h>
#include <stackchan/leds/led_driver.h>
#include <stackchan/modifiers/timed.h>
#include <stackchan/modifiers/wink.h>
#include <stackchan/sensors/boredom_curve.h>
#include <stackchan/sensors/light_reaction.h>
#include <stackchan/sensors/light_state.h>
#include <stackchan/sensors/prox_curiosity.h>
#include <stackchan/sensors/sound_reaction.h>
#include <memory>
#include <mooncake_log.h>
#include <nvs_flash.h>
#include "net_config.h"

static std::unique_ptr<Hal> _hal_instance;
static const std::string_view _tag = "HAL";

Hal& GetHAL()
{
    if (!_hal_instance) {
        mclog::tagInfo(_tag, "creating hal instance");
        _hal_instance = std::make_unique<Hal>();
    }
    return *_hal_instance.get();
}

void Hal::init()
{
    mclog::tagInfo(_tag, "init");

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    net_config::install();  // fixed IP, if the user set one; DHCP otherwise
    xiaozhi_board_init();
    xiaozhi_mcp_init();
    head_touch_init();
    io_expander_init();
    rtc_init();
    imu_init();
    light_init();
    servo_init();
    lvgl_init();
}

/* -------------------------------------------------------------------------- */
/*                                   System                                   */
/* -------------------------------------------------------------------------- */
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <system_info.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_mac.h>

void Hal::delay(std::uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

std::uint32_t Hal::millis()
{
    return esp_timer_get_time() / 1000;
}

void Hal::feedTheDog()
{
    vTaskDelay(1);
}

std::array<uint8_t, 6> Hal::getFactoryMac()
{
    std::array<uint8_t, 6> mac;
    esp_efuse_mac_get_default(mac.data());
    return mac;
}

std::string Hal::getFactoryMacString(std::string divider)
{
    auto mac = getFactoryMac();
    return fmt::format("{:02X}{}{:02X}{}{:02X}{}{:02X}{}{:02X}{}{:02X}", mac[0], divider, mac[1], divider, mac[2],
                       divider, mac[3], divider, mac[4], divider, mac[5]);
}

void Hal::reboot()
{
    esp_restart();
}

static void _confirm_ota_image_if_stable()
{
    constexpr uint32_t ota_confirm_delay_ms = 20000;
    static bool ota_confirm_checked         = false;
    if (ota_confirm_checked || GetHAL().millis() < ota_confirm_delay_ms) {
        return;
    }
    ota_confirm_checked = true;

    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running == nullptr) {
        mclog::tagError(_tag, "failed to get running partition for ota confirmation");
        return;
    }

    esp_ota_img_states_t ota_state;
    if (esp_ota_get_state_partition(running, &ota_state) != ESP_OK) {
        mclog::tagError(_tag, "failed to get ota state for partition: {}", running->label);
        return;
    }

    mclog::tagInfo(_tag, "ota confirm check: partition={}, state={}", running->label, static_cast<int>(ota_state));
    if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
        mclog::tagInfo(_tag, "ota image is stable, marking current app valid");
        esp_ota_mark_app_valid_cancel_rollback();
    }
}

void Hal::updateHeapStatusLog()
{
    _confirm_ota_image_if_stable();

    static uint32_t last_log_tick = 0;
    if (millis() - last_log_tick < 60000) {
        return;
    }
    last_log_tick = millis();
    SystemInfo::PrintHeapStats();
}

/* -------------------------------------------------------------------------- */
/*                                   Xiaozhi                                  */
/* -------------------------------------------------------------------------- */
#include "board/hal_bridge.h"
#include <stackchan/stackchan.h>
#include <stackchan/motion/imu_pose.h>
#include <stackchan/motion/night_mode.h>
#include <stackchan/cards/pomodoro_service.h>
#include <ctime>
#include <apps/common/common.h>
#include <assets/assets.h>

void Hal::xiaozhi_board_init()
{
    mclog::tagInfo(_tag, "xiaozhi board init");

    hal_bridge::xiaozhi_board_init();
}

// Night mode: sleepy face and a dim screen between 21:00 and 07:00 local time.
// Checked every 30 s. The user's own brightness is restored at dawn.
static void _update_night_mode()
{
    static uint32_t last_check_ms = 0;
    static bool in_night          = false;
    static uint8_t saved_level    = 0;
    static bool    dimmed         = false;  // restore at dawn only what we dimmed

    const uint32_t now = GetHAL().millis();
    if (last_check_ms != 0 && now - last_check_ms < 30000) return;
    last_check_ms = now;

    time_t t = time(nullptr);
    struct tm tm_local;
    localtime_r(&t, &tm_local);
    if (!stackchan::motion::clockLooksSet(tm_local.tm_year + 1900)) return;

    const bool night = stackchan::motion::isNight(tm_local.tm_hour, tm_local.tm_min);
    if (night == in_night) return;
    in_night = night;
    stackchan::sensors::nightActive.store(night);

    if (night) {
        saved_level = GetHAL().getBackLightBrightness();
        dimmed      = stackchan::sensors::nightDimEnabled.load();
        if (dimmed) GetHAL().setBackLightBrightness(stackchan::motion::nightBrightness(saved_level), false);
        GetStackChan().avatar().setEmotion(stackchan::avatar::Emotion::Sleepy);
        mclog::tagInfo(_tag, "night mode on");
    } else {
        if (dimmed) GetHAL().setBackLightBrightness(saved_level, false);  // only undo a dim we applied
        dimmed = false;
        GetStackChan().avatar().setEmotion(stackchan::avatar::Emotion::Neutral);
        mclog::tagInfo(_tag, "night mode off");
    }
}

namespace stackchan::events {

static Alarm g_alarm;
static Cooldown g_greet(60000);
static QuietClock g_quiet;
static uint32_t g_lastInteraction = 0;  // D-067: ends a silent listen even with no-talking mode off
static Trace g_trace;
static std::mutex g_trace_mx;

void trace(const char* src, const char* detail)
{
    const uint32_t ms = GetHAL().millis();
    {
        std::lock_guard<std::mutex> lk(g_trace_mx);
        g_trace.add(ms, src, detail);
    }
    mclog::tagInfo("EVT", "{} {}", src, detail);
}

std::string traceJson()
{
    std::lock_guard<std::mutex> lk(g_trace_mx);
    return g_trace.json();
}

void setQuietEnabled(bool on) { g_quiet.setEnabled(on, GetHAL().millis()); }
bool quietEnabled() { return g_quiet.enabled(); }
bool quiet() { return g_quiet.quiet(GetHAL().millis()); }
void interaction()
{
    g_lastInteraction = GetHAL().millis();
    g_quiet.poke(g_lastInteraction);
    stackchan::tracking::noteActivity();  // wakes the face tracker if it was unloaded
}

// D-050: only real conversation keeps no-talking mode away; an open but silent listen does not.
// D-112: a session a touch opened closes after 20 s if the user never speaks.
static uint32_t g_touchStartMs = 0;
static int64_t  g_touchSpeech  = 0;
static void armTouchTimeout()
{
    g_touchStartMs = GetHAL().millis() | 1;
    g_touchSpeech  = hal_bridge::app_last_user_speech_us();
}
static NotifyQueue g_notifyQueue;
static std::mutex  g_notifyMutex;

static void notifyOrQueue(const char* tag, const char* text)
{
    const uint32_t now = GetHAL().millis();
    if (!hal_bridge::is_xiaozhi_idle() && hal_bridge::app_listening() && !hal_bridge::audio_output_active()) {
        trace("notify", tag);
        hal_bridge::app_notify_agent(text);
        return;
    }
    {
        std::lock_guard<std::mutex> l(g_notifyMutex);
        g_notifyQueue.enqueue(text, now);
    }
    trace("notify-q", tag);
}

void conversationTick()
{
    static bool wasIdle = true;
    static int64_t seenSpeech = 0;
    const bool idle = hal_bridge::is_xiaozhi_idle();
    if (wasIdle && !idle) interaction();  // a session just started (WakeWordInvoke plays upward swoop OGG_POPUP)
    wasIdle = idle;
    if (!idle && hal_bridge::audio_output_active()) interaction();  // the robot is talking (not the end chime)
    const int64_t spoke = hal_bridge::app_last_user_speech_us();
    if (spoke != seenSpeech) {
        seenSpeech = spoke;
        interaction();  // the user said something
    }
    // Flush any buffered non-interrupting notification once Listening is ready.
    const bool canSend = !idle && hal_bridge::app_listening() && !hal_bridge::audio_output_active();
    std::string pending;
    {
        std::lock_guard<std::mutex> l(g_notifyMutex);
        pending = g_notifyQueue.poll(GetHAL().millis(), canSend);
    }
    if (!pending.empty()) {
        trace("notify-flush", pending.c_str());
        hal_bridge::app_notify_agent(pending);
    }
    if (g_touchStartMs) {
        // The 20 s count the user's silence, not the robot's own reply: restart while it talks.
        if (!idle && hal_bridge::audio_output_active()) g_touchStartMs = GetHAL().millis() | 1;
        const uint32_t age = GetHAL().millis() - g_touchStartMs;
        if (spoke != g_touchSpeech) g_touchStartMs = 0;  // the user answered
        else if (age > 30000 && idle) g_touchStartMs = 0;  // never opened
        else if (!idle && age >= 20000 && hal_bridge::app_listening() && !hal_bridge::audio_output_active()) {
            trace("touch", "no reply in 20 s, back to idle");
            hal_bridge::app_end_listening();
            g_touchStartMs = 0;
        }
    }
    const uint32_t silentMs = GetHAL().millis() - g_lastInteraction;
    if (shouldEndListen(quiet(), silentMs, hal_bridge::app_listening())) {
        static Cooldown once(2000);  // the close is asynchronous; don't queue a pile of them
        if (once.allow(GetHAL().millis())) {
            trace("quiet", quiet() ? "end listening" : "silent listen ended");
            hal_bridge::app_end_listening();
        }
    }
}
static int g_quietSecs = 120, g_bargeGap = 2000;
static bool g_bargeIn = false;
void setQuietSecs(int s)
{
    g_quietSecs = clampInt(s, kQuietSecsMin, kQuietSecsMax);
    g_quiet.setTimeout((uint32_t)g_quietSecs * 1000u);
}
int quietSecs() { return g_quietSecs; }
void setBargeIn(bool on)
{
    g_bargeIn = on;
    hal_bridge::app_set_barge_in(g_bargeIn, (uint32_t)g_bargeGap);
}
bool bargeIn() { return g_bargeIn; }
void setBargeGapMs(int ms)
{
    g_bargeGap = clampInt(ms, 0, kBargeGapMax);
    hal_bridge::app_set_barge_in(g_bargeIn, (uint32_t)g_bargeGap);
}
int bargeGapMs() { return g_bargeGap; }
static bool g_aec = true;
static int g_micSpeak = 14, g_micSilent = 33;
void setAec(bool on)
{
    g_aec = on;
    hal_bridge::app_set_aec(on);
}
bool aec() { return g_aec; }
void setMicGains(int speakingDb, int silentDb)
{
    g_micSpeak  = clampInt(speakingDb, 0, kMicGainMax);
    g_micSilent = clampInt(silentDb, 0, kMicGainMax);
    hal_bridge::app_set_mic_gains(g_micSpeak, g_micSilent);
}
int micSpeakDb() { return g_micSpeak; }
int micSilentDb() { return g_micSilent; }

void startAlarm()
{
    g_alarm.start(GetHAL().millis());
    stackchan::leds::setAlarm(true);
}

void stopAlarm()
{
    g_alarm.stop();
    stackchan::leds::setAlarm(false);
}

static void greet()
{
    if (!hal_bridge::is_xiaozhi_idle()) { trace("greet", "skip: busy"); return; }
    if (!g_greet.allow(GetHAL().millis())) { trace("greet", "skip: cooldown"); return; }
    trace("greet", "wake");
    stackchan::leds::playRainbow();
    hal_bridge::app_wake();  // starts listening; plays the wake-word "wowoop" itself
}

void onTouch()
{
    trace("touch", "head press");
    interaction();  // a deliberate touch ends no-talking mode
    if (g_alarm.ringing(GetHAL().millis())) {
        stopAlarm();
        return;
    }
    stackchan::leds::playCue(stackchan::leds::Cue::Touch);
    if (!hal_bridge::is_xiaozhi_ready()) return;
    if (!hal_bridge::is_xiaozhi_idle()) {
        // Mid-conversation: non-interrupting notification (buffers while speaking, D-074).
        static Cooldown touchOnce(3000);
        if (touchOnce.allow(GetHAL().millis()))
            notifyOrQueue("touched", "The user just touched you.");
        return;
    }
    if (startsTalk(WakeSource::HeadPress)) { armTouchTimeout(); greet(); }
    else trace("greet", "skip: touch does not wake (D-058)");
}

void onPet()
{
    trace("pet", "swipe or long press");
    if (!hal_bridge::is_xiaozhi_ready()) return;
    static Cooldown once(3000);
    if (!g_alarm.ringing(GetHAL().millis()) && once.allow(GetHAL().millis()))
    {
        stackchan::leds::playRainbow(stackchan::leds::kPetRainbowMs);  // 2x rainbow LEDs on pet (D-076, D-082)
        if (!hal_bridge::is_xiaozhi_idle()) {
            notifyOrQueue("cuddling", "The user is gently petting your head right now. React briefly and warmly.");
        } else if (!quiet()) {
            // Option A (D-074): cuddling in idle opens a session and queues the cuddle note.
            interaction();
            notifyOrQueue("cuddling", "The user is gently petting your head right now. React briefly and warmly.");
            armTouchTimeout();
            greet();
        }
    }
}

void onDoubleTap()
{
    trace("touch", "double tap");
    // Opening from idle is a touch session: no word from the user in 20 s closes it (D-112, D-113).
    if (hal_bridge::is_xiaozhi_ready() && hal_bridge::is_xiaozhi_idle()) {
        interaction();
        armTouchTimeout();
    }
    hal_bridge::toggle_xiaozhi_chat_state();
}

void requestAttention(bool urgent)
{
    static Cooldown once(4000);
    if (!once.allow(GetHAL().millis())) return;
    stackchan::leds::playCue(stackchan::leds::Cue::Interact);
    if (!quiet()) hal_bridge::app_play_sound(OGG_NEW_NOTIFICATION);
    stackchan::tracking::setFaceTracking(true);
    stackchan::tracking::requestFaceSearch();  // turn toward whoever is around
    if (urgent) {
        LvglLockGuard lock;
        if (GestureModifier::tryBegin())
            GetStackChan().addModifier(std::make_unique<GestureModifier>(motion::Gesture::Surprise));
    }
}

static std::atomic<bool> g_idleSnapshot{false};
void setIdleSnapshot(bool on) { g_idleSnapshot.store(on, std::memory_order_relaxed); }
bool idleSnapshot() { return g_idleSnapshot.load(std::memory_order_relaxed); }

static std::atomic<bool> g_glanceKeep{true};
static std::atomic<uint32_t> g_glanceUntil{0};
void setGlanceKeep(bool on) { g_glanceKeep.store(on, std::memory_order_relaxed); }
bool glanceKeep() { return g_glanceKeep.load(std::memory_order_relaxed); }
bool glanceTrackingActive()
{
    const uint32_t until = g_glanceUntil.load(std::memory_order_relaxed);
    return g_glanceKeep.load(std::memory_order_relaxed) && until != 0 && (int32_t)(until - GetHAL().millis()) > 0;
}

static std::atomic<bool> g_waveInteract{false};
void setWaveInteract(bool on) { g_waveInteract.store(on, std::memory_order_relaxed); }
bool waveInteract() { return g_waveInteract.load(std::memory_order_relaxed); }

void onHandNear()
{
    trace("hand", "near");
    stackchan::sensors::lastInterestingMs.store(GetHAL().millis(), std::memory_order_relaxed);
    if (g_alarm.ringing(GetHAL().millis())) {
        stopAlarm();
        return;
    }
    if (!g_waveInteract.load(std::memory_order_relaxed)) return;  // off: motion tracking + close curiosity handle it
    interaction();  // a wave ends no-talking mode
    if (!hal_bridge::is_xiaozhi_idle()) {
        // Mid-conversation: acknowledge and let the agent react.
        static Cooldown waveOnce(8000);
        if (waveOnce.allow(GetHAL().millis())) {
            stackchan::leds::playCue(stackchan::leds::Cue::Wave);
            notifyOrQueue("waved", "The user just waved at you.");
        }
        return;
    }
    if (startsTalk(WakeSource::HandNear)) greet();
    else { stackchan::leds::playCue(stackchan::leds::Cue::Wave); trace("greet", "skip: wave does not wake (D-058)"); }
}

// Idle snapshot (D-087): a one-shot task takes the photo and asks the brain; the update task decides what to do with the answer.
static IdleSnapshot       g_snap;
static std::mutex         g_snapMx;
static std::string        g_snapText;
static std::atomic<bool>  g_snapReady{false};

static void snapshotTask(void*)
{
    std::string remark;
    float fmean = 0;
    int fspread = 0;
    auto camera = hal_bridge::board_get_camera();
    if (!camera) {
        trace("glance", "no camera");
    } else if (!camera->CaptureSilent()) {
        trace("glance", "capture failed");
    } else if (!camera->FrameUsable(&fmean, &fspread)) {
        char b[64];
        snprintf(b, sizeof b, "dark or flat frame, not sent (mean %.0f, spread %d)", fmean, fspread);
        trace("glance", b);
    } else {
        auto r = camera->Explain(
            "Idle glance from a small desk robot. If a person is in view or something clearly notable is visible, "
            "answer with one short factual sentence about it. Otherwise answer exactly NOTHING.");
        if (r) remark = classifyGlanceReply(*r);
        else trace("glance", r.error().c_str());  // e.g. no explain URL until the first conversation after boot
    }
    {
        std::lock_guard<std::mutex> l(g_snapMx);
        g_snapText = remark;
    }
    g_snapReady.store(true, std::memory_order_release);
    vTaskDelete(nullptr);
}

static void idleSnapshotTick(bool idle, uint32_t nowMs)
{
    if (g_snapReady.exchange(false, std::memory_order_acquire)) {
        std::string remark;
        {
            std::lock_guard<std::mutex> l(g_snapMx);
            remark.swap(g_snapText);
        }
        const bool wanted = g_snap.replyWanted(nowMs);
        g_snap.finish();
        if (remark.empty()) {
            trace("glance", "nothing to say");
        } else if (!wanted) {
            trace("glance", "reply too late");
        } else if (!idle || !hal_bridge::is_xiaozhi_idle()) {
            trace("glance", "no longer idle");
        } else {
            trace("glance", "remark");
            g_glanceUntil.store(nowMs + kGlanceKeepMs, std::memory_order_relaxed);
            notifyOrQueue("glance", ("You just glanced at the room and saw: " + remark + " Say a short, natural remark about it.").c_str());
            greet();
        }
    }
    if (g_snap.tick(g_idleSnapshot.load(std::memory_order_relaxed), idle, nowMs)) {
        trace("glance", "snap");
        if (xTaskCreate(snapshotTask, "snap", 12288, nullptr, 3, nullptr) != pdPASS) {
            trace("glance", "task failed");
            g_snap.finish();
        }
    }
}

// Organic idle reactions: runs at 50 Hz inside _stackchan_update_task under LvglLockGuard.
static void organicIdleTick()
{
    using namespace stackchan::sensors;
    using namespace stackchan::tracking;
    const uint32_t nowMs = GetHAL().millis();
    const bool idle      = hal_bridge::is_xiaozhi_idle() && botMode.load() && !inSettings.load() && !asleep.load();
    if (!idle) lastInterestingMs.store(nowMs, std::memory_order_relaxed);
    idleSnapshotTick(idle && !quiet() && !roomDark.load(), nowMs);
    auto& sc = GetStackChan();
    if (!sc.hasAvatar()) return;
    auto& av = sc.avatar();
    auto& mo = sc.motion();

    // 1. Face-lock subtle micro-gestures (smile, wink, tiny 2.5 deg nod)
    if (const uint8_t rawCue = pendingLockCue.exchange(0, std::memory_order_relaxed); rawCue != 0 && idle) {
        const auto cue = static_cast<LockCue>(rawCue);
        if (cue == LockCue::Smile) {
            sc.addModifier(std::make_unique<TimedEmotionModifier>(stackchan::avatar::Emotion::Happy, 1800));
        } else if (cue == LockCue::WinkLeft || cue == LockCue::WinkRight) {
            sc.addModifier(std::make_unique<WinkModifier>(cue == LockCue::WinkLeft, 280));
        } else if (cue == LockCue::MicroNod) {
            const int y = mo.getCurrentYawAngle();
            const int p = std::max(30, mo.getCurrentPitchAngle() - 25);  // subtle 2.5 deg dip
            mo.moveWithSpeed(y, p, 200);
        }
    }

    // 2. Eyes-lead-head gaze shift from face_track (200 ms hold, then re-centre)
    static uint32_t leadClearAt = 0;
    const int lx = leadEyeX.exchange(0, std::memory_order_relaxed);
    const int ly = leadEyeY.exchange(0, std::memory_order_relaxed);
    if ((lx != 0 || ly != 0) && !av.isModifyLocked()) {
        av.leftEye().setPosition({lx, ly});
        av.rightEye().setPosition({lx, ly});
        leadClearAt = nowMs + 220;
    } else if (leadClearAt && nowMs >= leadClearAt) {
        leadClearAt = 0;
        if (!av.isModifyLocked()) {
            av.leftEye().setPosition({0, 0});
            av.rightEye().setPosition({0, 0});
        }
    }

    // 3. LTR-553 close-object curiosity (converging eyes + inspect tilt) & too-close recoil
    static ProxCuriosity proxCur;
    const auto pr = proxCur.step(nowMs, idle, proxNear.load(), proxRaw.load());
    if (pr == ProxReaction::InspectStart) {
        lastInterestingMs.store(nowMs, std::memory_order_relaxed);
        if (!av.isModifyLocked()) {
            av.leftEye().setPosition({28, 8});
            av.rightEye().setPosition({-28, 8});
            av.setEmotion(stackchan::avatar::Emotion::Happy);  // Inquisitive (one brow down) read as angry up close
        }
    } else if (pr == ProxReaction::InspectEnd) {
        if (!av.isModifyLocked()) {
            av.leftEye().setPosition({0, 0});
            av.rightEye().setPosition({0, 0});
            av.setEmotion(stackchan::avatar::Emotion::Neutral);
        }
    } else if (pr == ProxReaction::Recoil) {
        lastInterestingMs.store(nowMs, std::memory_order_relaxed);
        stackchan::tracking::holdOff(1200);
        mo.moveWithSpeed(mo.getCurrentYawAngle(), std::min(870, mo.getCurrentPitchAngle() + 90), 450);
        sc.addModifier(std::make_unique<TimedEmotionModifier>(stackchan::avatar::Emotion::Scared, 700));
        sc.addModifier(std::make_unique<WinkModifier>(true, 180));
        sc.addModifier(std::make_unique<WinkModifier>(false, 180));
    }

    // 4. Room light-change reaction (every ~100 ms)
    static uint32_t lastSensorStep = 0;
    static LightReaction lightReact;
    static SoundReaction soundReact;
    if (nowMs - lastSensorStep >= 100) {
        lastSensorStep = nowMs;
        if (const auto lc = lightReact.step(nowMs, idle && !nightActive.load(), roomLux.load());
            lc != LightCue::None) {
            lastInterestingMs.store(nowMs, std::memory_order_relaxed);
            sc.addModifier(std::make_unique<WinkModifier>(true, 200));
            sc.addModifier(std::make_unique<WinkModifier>(false, 200));
            if (lc == LightCue::DarkDrop) {
                sc.addModifier(std::make_unique<TimedEmotionModifier>(stackchan::avatar::Emotion::Inquisitive, 1500));
            }
        }
        // 5. Idle ambient sound reaction (read-only mic energy, never wakes voice)
        if (soundReact.step(nowMs, idle, stackchan::events::DoubleTalk::lastMicEnergy().load(std::memory_order_relaxed))) {
            lastInterestingMs.store(nowMs, std::memory_order_relaxed);
            sc.addModifier(std::make_unique<TimedEmotionModifier>(stackchan::avatar::Emotion::Inquisitive, 1200));
            if (!av.isModifyLocked()) {
                av.leftEye().setPosition({16, -6});
                av.rightEye().setPosition({16, -6});
                leadClearAt = nowMs + 600;
            }
        }
        // 5b. A brain emotion (doubt, angry...) must not outlive the conversation: back to Neutral after 3 s of idle.
        {
            static uint32_t idleSince = 0;
            if (!idle) idleSince = 0;
            else if (idleSince == 0) idleSince = nowMs ? nowMs : 1;
            const auto emo = av.getEmotion();
            if (idleSince && nowMs - idleSince >= 3000 && !av.isModifyLocked() && !nightActive.load() &&
                !proxCur.inspecting() && emo != stackchan::avatar::Emotion::Neutral &&
                emo != stackchan::avatar::Emotion::Sleepy) {
                av.setEmotion(stackchan::avatar::Emotion::Neutral);
                trace("emotion", "idle reset to neutral");
            }
        }
        // 6. Daytime boredom / sleepiness curve
        static BoredomLevel prevBored = BoredomLevel::Alert;
        if (idle && !nightActive.load() && !proxCur.inspecting()) {
            const auto bs = boredomAt(nowMs, lastInterestingMs.load(std::memory_order_relaxed));
            if (bs.level != prevBored) {
                prevBored = bs.level;
                if (!av.isModifyLocked()) {
                    av.leftEye().setWeight(bs.eyeWeight);
                    av.rightEye().setWeight(bs.eyeWeight);
                    av.setEmotion(bs.level == BoredomLevel::Drowsy ? stackchan::avatar::Emotion::Sleepy
                                                                   : stackchan::avatar::Emotion::Neutral);
                }
            }
        } else if (prevBored != BoredomLevel::Alert) {
            prevBored = BoredomLevel::Alert;
            if (!av.isModifyLocked()) {
                av.leftEye().setWeight(100);
                av.rightEye().setWeight(100);
                if (av.getEmotion() == stackchan::avatar::Emotion::Sleepy && !nightActive.load())
                    av.setEmotion(stackchan::avatar::Emotion::Neutral);
            }
        }
    }
}

// Called from the update loop: repeat the sound, clear the LEDs at timeout.
static void alarmTick()
{
    const uint32_t now = GetHAL().millis();
    if (g_alarm.chime(now)) hal_bridge::app_play_sound(OGG_NEW_NOTIFICATION);
    if (!g_alarm.ringing(now)) stackchan::leds::setAlarm(false);
}

}  // namespace stackchan::events

static void _stackchan_update_task(void* param)
{
    bool is_setup_done = false;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(20));

        tools::update_reminders();

        // Slow down in conversation, but never sleep while holding the LVGL lock.
        if (!hal_bridge::is_xiaozhi_idle()) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }

        LvglLockGuard lock;

        GetStackChan().update();
        stackchan::leds::tick();
        stackchan::events::alarmTick();
        stackchan::events::conversationTick();
        stackchan::events::organicIdleTick();
        {
            static uint32_t lastIdleTick = 0;
            const uint32_t nowMs = GetHAL().millis();
            if (nowMs - lastIdleTick >= 1000) {
                lastIdleTick = nowMs;
                stackchan::tracking::idleTick(!hal_bridge::is_xiaozhi_idle());
            }
        }
        stackchan::cards::pomodoroTick();

        // The way out to the launcher must not wait for the server: xiaozhi only reports
        // "ready" after it has reached the brain, which may be down for hours.
        if (!view::is_home_indicator_created() && GetStackChan().hasAvatar()) {
            // Swipe up from the bottom edge opens the home menu (a warm reboot into the launcher).
            view::create_home_indicator([]() { GetHAL().requestWarmReboot(0); }, 0x81DBBD, 0x134233);
        }
        view::update_home_indicator();

        if (!hal_bridge::is_xiaozhi_ready()) {
            continue;
        }

        if (!is_setup_done) {
            // Setup when xiaozhi ready
            GetHAL().startSntp();
            view::create_status_bar(0x81DBBD, 0x134233);
            is_setup_done = true;
            // Ready: rainbow, no spoken hello.
            stackchan::leds::playRainbow();
        }
        view::update_status_bar();
        _update_night_mode();
    }
}

void Hal::startXiaozhi()
{
    mclog::tagInfo(_tag, "start xiaozhi");

    auto& motion = GetStackChan().motion();
    motion.setAutoAngleSyncEnabled(true);
    motion.setAutoTorqueReleaseEnabled(true);

    // Face tracking is on by default; the MCP tool self.robot.track_face stops it.
    stackchan::tracking::setFaceTracking(true);

    // Setup reminder handler
    tools::on_reminder_triggered().clear();
    tools::on_reminder_triggered().connect([](int id, std::string_view msg) {
        mclog::tagInfo(_tag, "reminder triggered: id: {}, msg: {}", id, msg);
        {
            LvglLockGuard lock;
            auto& avatar = GetStackChan().avatar();
            avatar.addDecorator(std::make_unique<view::ReminderView>(lv_screen_active(), msg));
        }
        stackchan::events::startAlarm();
    });

    // IMU reactions: pick-up, tilt and shake (see stackchan/motion/imu_pose.h)
    onImuMotionEvent.connect([](ImuMotionEvent event) {
        stackchan::motion::ImuEvent e = stackchan::motion::ImuEvent::None;
        switch (event) {
            case ImuMotionEvent::Shake:  e = stackchan::motion::ImuEvent::Shake;  break;
            case ImuMotionEvent::PickUp: e = stackchan::motion::ImuEvent::PickUp; break;
            case ImuMotionEvent::Tilt:   e = stackchan::motion::ImuEvent::Tilt;   break;
            default: return;
        }
        auto reaction = stackchan::motion::reactionFor(e);
        if (reaction.cancelReminders) {
            for (auto& r : tools::get_active_reminders()) {
                mclog::tagInfo(_tag, "shake cancels reminder {}", r.id);
                stackchan::events::stopAlarm();
                tools::stop_reminder(r.id);
            }
        }
        if (reaction.hasGesture) {
            LvglLockGuard lock;
            if (stackchan::GestureModifier::tryBegin()) {
                GetStackChan().addModifier(std::make_unique<stackchan::GestureModifier>(reaction.gesture));
            }
        }
    });

    // Start stackchan update task
    xTaskCreatePinnedToCore(_stackchan_update_task, "stackchan", 4096, NULL, 3, NULL, 1);

    hal_bridge::start_xiaozhi_app();
}

XiaozhiConfig_t Hal::getXiaozhiConfig()
{
    auto bridge_config = hal_bridge::get_xiaozhi_config();
    return XiaozhiConfig_t{
        .idleShutdownTimeSeconds   = bridge_config.idleShutdownTimeSeconds,
        .allowShutdownWhenCharging = bridge_config.allowShutdownWhenCharging,
        .idleRandomMovementLevel   = bridge_config.idleRandomMovementLevel,
        .startAiAgentOnBoot        = bridge_config.startAiAgentOnBoot,
    };
}

void Hal::setXiaozhiConfig(XiaozhiConfig_t config)
{
    hal_bridge::set_xiaozhi_config({
        .idleShutdownTimeSeconds   = config.idleShutdownTimeSeconds,
        .allowShutdownWhenCharging = config.allowShutdownWhenCharging,
        .idleRandomMovementLevel   = config.idleRandomMovementLevel,
        .startAiAgentOnBoot        = config.startAiAgentOnBoot,
    });
}

uint8_t Hal::getBatteryLevel()
{
    return hal_bridge::board_get_battery_level();
}

bool Hal::isBatteryCharging()
{
    return hal_bridge::board_is_battery_charging();
}

void Hal::factoryReset()
{
    mclog::tagInfo(_tag, "start factory reset");
    ESP_ERROR_CHECK(nvs_flash_erase());
    reboot();
}

/* -------------------------------------------------------------------------- */
/*                                   Display                                  */
/* -------------------------------------------------------------------------- */
#include "board/hal_bridge.h"

void Hal::lvglLock()
{
    hal_bridge::disply_lvgl_lock();
}

void Hal::lvglUnlock()
{
    hal_bridge::disply_lvgl_unlock();
}

void Hal::setBackLightBrightness(uint8_t brightness, bool permanent)
{
    hal_bridge::board_set_backlight_brightness(brightness, permanent);
}

uint8_t Hal::getBackLightBrightness()
{
    return hal_bridge::board_get_backlight_brightness();
}

void Hal::setSpeakerVolume(uint8_t volume, bool permanent)
{
    hal_bridge::board_set_speaker_volume(volume, permanent);
}

uint8_t Hal::getSpeakerVolume()
{
    return hal_bridge::board_get_speaker_volume();
}

/* -------------------------------------------------------------------------- */
/*                                    Lvgl                                    */
/* -------------------------------------------------------------------------- */
#include "board/hal_bridge.h"
#include <stackchan/stackchan.h>

static void lvgl_read_cb(lv_indev_t* indev, lv_indev_data_t* data)
{
    hal_bridge::lock();
    auto& bridge_data = hal_bridge::get_data();

    // mclog::tagInfo(_tag, "touchpoint: {}, x: {}, y: {}", bridge_data.touchPoint.num, bridge_data.touchPoint.x,
    //                bridge_data.touchPoint.y);

    if (bridge_data.touchPoint.num == 0) {
        data->state = LV_INDEV_STATE_RELEASED;
    } else {
        data->state   = LV_INDEV_STATE_PRESSED;
        data->point.x = bridge_data.touchPoint.x;
        data->point.y = bridge_data.touchPoint.y;
    }

    hal_bridge::unlock();
}

void Hal::lvgl_init()
{
    mclog::tagInfo(_tag, "lvgl init");

    hal_bridge::disply_lvgl_lock();

    mclog::tagInfo(_tag, "create lvgl touchpad indev");
    lvTouchpad = lv_indev_create();
    lv_indev_set_type(lvTouchpad, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(lvTouchpad, lvgl_read_cb);
    lv_indev_set_group(lvTouchpad, lv_group_get_default());
    lv_indev_set_display(lvTouchpad, hal_bridge::display_get_lvgl_display());

    hal_bridge::disply_lvgl_unlock();
}

/* -------------------------------------------------------------------------- */
/*                                 Warm Reboot                                */
/* -------------------------------------------------------------------------- */
#include <settings.h>
#include <string_view>

static std::string_view _warm_boot_nvs_ns  = "warm_boot";
static std::string_view _warm_boot_nvs_key = "app_index";

void Hal::requestWarmReboot(int appIndex)
{
    mclog::tagInfo(_tag, "warm reboot request to app index: {}", appIndex);

    {
        Settings settings(_warm_boot_nvs_ns.data(), true);
        settings.SetInt(_warm_boot_nvs_key.data(), appIndex);
    }

    delay(100);
    esp_restart();
}

int Hal::getWarmRebootTarget()
{
    Settings settings(_warm_boot_nvs_ns.data(), false);
    return settings.GetInt(_warm_boot_nvs_key.data(), -1);
}

void Hal::clearWarmRebootRequest()
{
    mclog::tagInfo(_tag, "clear warm reboot request");

    Settings settings(_warm_boot_nvs_ns.data(), true);
    settings.SetInt(_warm_boot_nvs_key.data(), -1);
}
