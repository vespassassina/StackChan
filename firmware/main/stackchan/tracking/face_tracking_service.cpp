#include "face_tracking_service.h"
#include "head_anchor.h"
#include <stackchan/sensors/light_state.h>
#include "face_pid.h"
#include "detection_filter.h"
#include "face_lock_gesture.h"
#include "face_memory.h"
#include "frame_convert.h"
#include "motion_grid.h"
#include "color_follower.h"
#include "velocity_track.h"
#include "debug_overlay.h"
#include "scan_plan.h"
#include "glance_plan.h"
#include <application.h>
#include "../../hal/board/hal_bridge.h"
#include <stackchan/stackchan.h>
#include <stackchan/leds/led_driver.h>
#include <stackchan/events/wake.h>
#include <stackchan/motion/motion_modes.h>
#include <human_face_detect.hpp>
#include <driver/i2c_master.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <mutex>
#include <algorithm>

namespace stackchan::tracking {

static const char* TAG = "face_track";
static std::atomic<bool> g_run{false};
static std::atomic<bool> g_alive{false};
static std::atomic<int64_t> g_holdUntil{0};
static HeadAnchor g_anchor;  // D-121
static std::atomic<bool> g_ownsLock{false};  // D-057: a gesture may play over tracking
static std::atomic<int64_t> g_scanStart{0};    // esp_timer us the scan began; 0 = no scan running

// The scan target moves every 50 ms, independent of the slow camera loop: re-aiming only once
// per frame made the head move in stutters.
static void scanTick(void*)
{
    static int64_t lastStart = 0, lastTick = 0;
    static ScanSmoother yaw, pitch;
    int64_t start = g_scanStart.load();
    if (!start || g_anchor.active(esp_timer_get_time())) { lastStart = 0; return; }
    int64_t now = esp_timer_get_time();
    auto& m     = GetStackChan().motion();
    if (start != lastStart) {  // a new scan: begin from where the head is
        lastStart = start;
        lastTick  = now;
        yaw.reset((float)m.getCurrentYawAngle());
        pitch.reset((float)m.getCurrentPitchAngle());
    }
    float dt = (now - lastTick) / 1e6f;
    lastTick = now;
    if (dt <= 0 || dt > 0.5f) dt = 0.05f;
    ScanPose p;
    if (scanPoseAt((int)((now - start) / 1000), p)) {
        yaw.step((float)p.yaw, dt);
        pitch.step((float)p.pitch, dt);
        m.drive((int)yaw.pos, (int)pitch.pos);
    }
}
// D-106: velocity tracker. The camera loop sets a velocity per frame; this timer keeps the head moving at it between frames.
static VelocityTrack g_vel;
static std::mutex g_velMu;
static void velTick(void*)
{
    if (g_scanStart.load() || g_anchor.active(esp_timer_get_time())) return;  // a scan or a command owns the head
    VelTarget t;
    {
        std::lock_guard<std::mutex> lk(g_velMu);
        t = g_vel.target(esp_timer_get_time());
    }
    if (!t.active) return;
    auto& m = GetStackChan().motion();
    // D-107: moveWithSpeed restarts the spring from rest every call, so a small delta never builds speed
    // (head stood still). drive() sets the limiter target directly; the target is far ahead, the mode
    // limits (accel/speed) give the velocity, and a zero velocity brakes the head.
    constexpr int kAhead = 4;
    const int ty = std::clamp(m.getCurrentYawAngle() + t.dYaw * kAhead, -1280, 1280);
    const int tp = std::clamp(m.getCurrentPitchAngle() + t.dPitch * kAhead, 30, 870);
    static int64_t lastLog = 0;
    const int64_t nowUs = esp_timer_get_time();
    if (nowUs - lastLog > 500000) {
        lastLog = nowUs;
        ESP_LOGI("vel", "cur=%d,%d d=%d,%d -> %d,%d", m.getCurrentYawAngle(), m.getCurrentPitchAngle(), t.dYaw, t.dPitch, ty, tp);
    }
    m.drive(ty, tp);
}
static std::atomic<bool> g_enabled{true};      // the option (Behaviour card, Setup app, MCP)
static std::atomic<int> g_hzTenths{10};        // target analysis rate in 0.1 Hz (5..50 -> 0.5..5.0 Hz; default 1.0 Hz)
static std::atomic<bool> g_search{false};
static std::atomic<bool> g_seen{false};
static std::atomic<bool> g_searching{false};
static std::atomic<float> g_ex{0}, g_ey{0};

constexpr int kW         = 320;
constexpr int kH         = 240;
constexpr int kSeedPs = 40;      // D-107: arm a colour lock from ~8 cm (raw ps; idle noise 5..12, 3 cm ~100)
constexpr int kMinRestMs = 100;  // minimum sleep between frames so Core 1 and PSRAM get breathing room
constexpr int kHzMin     = 5;    // 0.5 Hz
constexpr int kHzMax     = 50;   // 5.0 Hz
constexpr int kYawMin = -1280, kYawMax = 1280, kPitchMin = 30, kPitchMax = 870;
constexpr int kSpeed     = 450;  // D-055: was 700, the fastest move on the robot
constexpr bool kDumpFrames = false;  // debug: raw green-channel dump over serial

constexpr uint8_t kAecTargetReg = 0xd3, kAecTarget = 0xc0;
constexpr uint8_t kContrastReg = 0xb3, kContrast = 0x58;

// The esp_cam_sensor GC0308 driver exposes no exposure control and leaves the
// frame ~3x too dark for the detector. Write the AEC luma target and contrast
// straight to the sensor once streaming (page 0, SCCB address 0x21).
static void tuneGc0308()
{
    auto bus = hal_bridge::board_get_i2c_bus();
    if (!bus) return;
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address  = 0x21;
    cfg.scl_speed_hz    = 100000;
    i2c_master_dev_handle_t dev = nullptr;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) {
        ESP_LOGW(TAG, "gc0308 tune: cannot add device");
        return;
    }
    const uint8_t regs[][2] = {{0xfe, 0x00}, {kAecTargetReg, kAecTarget}, {kContrastReg, kContrast}};
    for (auto& r : regs) {
        if (i2c_master_transmit(dev, r, 2, 50) != ESP_OK) ESP_LOGW(TAG, "gc0308 tune: write 0x%02x failed", r[0]);
    }
    i2c_master_bus_rm_device(dev);
    ESP_LOGI(TAG, "gc0308 tuned: aec target 0x%02x contrast 0x%02x", kAecTarget, kContrast);
}

// D-107: freeze auto white balance while a colour lock is held, so the seeded hue cannot drift as the
// object fills the frame. GC0308 reg 0x22 (page 0) bit 1 = AWB enable; read-modify-write keeps AEC/AGC.
static void setGc0308Awb(bool on)
{
    auto bus = hal_bridge::board_get_i2c_bus();
    if (!bus) return;
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address  = 0x21;
    cfg.scl_speed_hz    = 100000;
    i2c_master_dev_handle_t dev = nullptr;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) { ESP_LOGW(TAG, "awb: cannot add device"); return; }
    const uint8_t page[2] = {0xfe, 0x00};
    const uint8_t reg = 0x22;
    uint8_t v = 0;
    if (i2c_master_transmit(dev, page, 2, 50) == ESP_OK && i2c_master_transmit_receive(dev, &reg, 1, &v, 1, 50) == ESP_OK) {
        const uint8_t nv = on ? (v | 0x02) : (v & ~0x02);
        const uint8_t w[2] = {reg, nv};
        const bool ok = i2c_master_transmit(dev, w, 2, 50) == ESP_OK;
        ESP_LOGI(TAG, "awb %s: reg22 0x%02x -> 0x%02x%s", on ? "on" : "locked", v, nv, ok ? "" : " WRITE FAILED");
    } else {
        ESP_LOGW(TAG, "awb: reg22 read failed");
    }
    i2c_master_bus_rm_device(dev);
}

static void task(void*)
{
    g_alive = true;
    ESP_LOGI(TAG, "task started");
    while (!GetStackChan().hasMotion()) vTaskDelay(pdMS_TO_TICKS(50));  // MCP init starts us before servo_init
    auto* buf = (uint8_t*)heap_caps_malloc(kW * kH * 3, MALLOC_CAP_SPIRAM);
    if (!buf) {
        ESP_LOGE(TAG, "no PSRAM for frame buffer; tracking off");
        g_run   = false;
        g_alive = false;
        vTaskDelete(nullptr);
        return;
    }
    esp_timer_handle_t scanTimer = nullptr;
    esp_timer_handle_t velTimer  = nullptr;  // stopped at exit, or every restart leaks a 40 ms timer
    {
        esp_timer_create_args_t ta = {};
        ta.callback = scanTick;
        ta.name     = "scan_move";
        if (esp_timer_create(&ta, &scanTimer) == ESP_OK) esp_timer_start_periodic(scanTimer, 50000);
        esp_timer_create_args_t tv = {};
        tv.callback = velTick;
        tv.name     = "vel_move";
        if (esp_timer_create(&tv, &velTimer) == ESP_OK) esp_timer_start_periodic(velTimer, 40000);
    }
    {
        HumanFaceDetect detector;
        detector.set_score_thr(0.1f, 0);
        detector.set_score_thr(0.35f, 1);  // low: partial faces score weaker; the filter judges
        FaceTracker tracker;
        FaceTracker motionTracker;
        DetectionFilter filter;
        FaceMemory memory;
        MotionGrid motionGrid;
        ColorFollower colorFollower;
        static uint8_t colorGrid[kCgN * 3];
        bool wasProx = false;
        FaceLockGesture lockGesture;
        GlancePlanner glance;
        bool glancing = false;
        int glanceYaw = 0, glancePitch = 0;
        bool tuned = false;
        int64_t last = esp_timer_get_time();
        int64_t searchStart = last;  // boot: look around for a face first
        bool searching      = true;
        bool wasListening   = false;
        bool wasSeen        = false;
        int64_t lastSeenAt  = 0, lastFlashAt = -10000000;
        bool modifyLocked   = false;
        // Full scan: the nearest face seen on the sweep (largest box) is where the head ends up.
        float bestSize = 0;
        int bestYaw = 0, bestPitch = 0;

        int sleepMs = kMinRestMs;
        int64_t nextCnnAt = 0;
        bool lastSeen = false, lastCoast = false;
        float lastEx = 0, lastEy = 0;
        while (g_run) {
            for (int left = sleepMs; left > 0 && g_run; left -= 100)
                vTaskDelay(pdMS_TO_TICKS(std::min(left, 100)));
            if (!g_run) break;
            if (stackchan::sensors::roomDark.load()) { ESP_LOGI(TAG, "room dark: tracking paused"); g_run = false; break; }
            // Pause CNN inference while speaking so Opus decode + AFE have full Core 1 & PSRAM bandwidth (D-078).
            if (Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking && !stackchan::events::glanceTrackingActive()) {
                sleepMs = 150;
                continue;
            }
            const int64_t frameStart = esp_timer_get_time();
            sleepMs = kMinRestMs;  // fallback if we continue early (no camera or busy frame)
            auto camera = hal_bridge::board_get_camera();
            if (!camera) continue;

            if (!tuned) { tuneGc0308(); tuned = true; }
            bool seen = lastSeen;
            bool coast = lastCoast;
            float ex = lastEx, ey = lastEy;
            const bool runCnn = !colorFollower.locked() && ((frameStart >= nextCnnAt) || searching);  // no CNN while following colour (D-085)
            uint8_t rawGrid[kGridN];
            {
                auto lock = camera->TryLockFrame();
                if (!lock.owns_lock() || !camera->StreamCaptures()) continue;
                SrcFormat fmt;
                const int f = camera->GetFrameFormat();
                if (f == V4L2_PIX_FMT_RGB565) fmt = SrcFormat::Rgb565;
                else if (f == V4L2_PIX_FMT_YUYV) fmt = SrcFormat::Yuyv;
                else if (f == V4L2_PIX_FMT_UYVY) fmt = SrcFormat::Uyvy;
                else {
                    ESP_LOGW(TAG, "unsupported camera format 0x%x", f);
                    continue;
                }
                downscaleToRgb888(camera->GetFrameData(), camera->GetFrameWidth(), camera->GetFrameHeight(), fmt,
                                  buf, kW, kH);
                sampleLumaGrid(buf, kW, kH, rawGrid);  // always sample raw luma before stretchContrast (D-084)
                static int sn = 0;
                ++sn;
                if (kDumpFrames && (sn == 15 || sn == 60)) {
                    printf("FRM %d\n", sn);
                    for (int y = 0; y < kH; y++) {
                        printf("R:");
                        for (int x = 0; x < kW; x++) printf("%02x", buf[(y * kW + x) * 3 + 1]);
                        printf("\n");
                    }
                    printf("FRMEND\n");
                }
                sampleRgbGrid(buf, kW, kH, colorGrid);  // raw colour, before stretchContrast
                if (runCnn) stretchContrast(buf, kW, kH);
            }
            Detection det;
            if (runCnn) {
                seen = false; ex = 0; ey = 0;
                dl::image::img_t img;
                img.data     = buf;
                img.width    = kW;
                img.height   = kH;
                img.pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB888;
                auto& res    = detector.run(img);
                if (!res.empty()) {
                    // Scores saturate near 1.0, so rank by box area (nearest person) among confident faces.
                    auto area = [](const auto& r) {
                        return r.box.size() >= 4 ? (r.box[2] - r.box[0]) * (r.box[3] - r.box[1]) : 0;
                    };
                    auto best = std::max_element(res.begin(), res.end(), [&](const auto& a, const auto& b) {
                        const bool ca = a.score >= kMinScorePartial, cb = b.score >= kMinScorePartial;
                        if (ca != cb) return !ca;
                        return area(a) < area(b);
                    });
                    if (best->box.size() >= 4) {
                        const int l = best->box[0], t = best->box[1], r = best->box[2], b = best->box[3];
                        auto o   = boxOffsetPartial(l, t, r, b, kW, kH);
                        det      = {true, o.x, o.y, (float)(r - l) / kW, best->score, boxTouchesEdge(l, t, r, b, kW, kH)};
                    }
                }
                const Filtered fl = filter.update(det);
                if (fl.seen) { ex = fl.x; ey = fl.y; seen = true; }
                // A hand in front of the lens reads as a face. Near proximity = an object, not a face.
                if (seen && (stackchan::sensors::proxNear.load() || stackchan::sensors::proxRaw.load() >= kSeedPs)) { seen = false; ex = 0; ey = 0; }
                // Face left toward an edge: keep turning that way for a few frames.
                coast = fl.coast;
                if (coast) { ex = fl.x; ey = fl.y; }
                lastSeen = seen; lastCoast = coast; lastEx = ex; lastEy = ey;
                static int n = 0;
                if (++n % 30 == 0)
                    ESP_LOGI(TAG, "frame %dx%d fmt 0x%x faces=%d best=%.2f off=%.2f,%.2f locked=%d", camera->GetFrameWidth(),
                             camera->GetFrameHeight(), camera->GetFrameFormat(), (int)res.size(),
                             res.empty() ? 0.f : std::max_element(res.begin(), res.end(), [](const auto& a, const auto& b) { return a.score < b.score; })->score, ex, ey, (int)filter.locked());
                if (n % 30 == 0)
                    for (auto& r : res)
                        if (r.box.size() >= 4)
                            ESP_LOGI(TAG, "  face box=%d,%d,%d,%d score=%.2f", r.box[0], r.box[1], r.box[2], r.box[3], r.score);
            }
            const int64_t now = esp_timer_get_time();
            const int dt      = (int)((now - last) / 1000);
            last              = now;
            auto out          = tracker.update(ex, ey, seen || coast, dt);
            // Triggers: touch/explicit request, wake word (device turns to listening).
            const bool listening = Application::GetInstance().GetDeviceState() == kDeviceStateListening;
            if (g_search.exchange(false)) {  // explicit request only; speech must not start a scan
                // Already on a face: stay on it (an interaction must not scan away from the user).
                searching   = !seen && !g_anchor.active(now);
                searchStart = now;
                bestSize    = 0;
            }
            if (searching && det.present) {
                bool sweepNow = false;
                ScanPose sp;
                if (scanPoseAt((int)((now - searchStart) / 1000), sp, &sweepNow) && sweepNow && det.size > bestSize) {
                    bestSize  = det.size;  // the nearest person fills the most of the frame
                    bestYaw   = GetStackChan().motion().getCurrentYawAngle() + (int)(det.x * 250);
                    bestPitch = GetStackChan().motion().getCurrentPitchAngle();
                }
            }
            g_seen = seen; g_ex = ex; g_ey = ey; g_searching = searching;
            wasListening = listening;
            if (seen) lastSeenAt = now;
            if (seen && !wasSeen && now - lastFlashAt > 4000000) {  // log without distracting LED flash (D-074)
                lastFlashAt = now;
                ESP_LOGI(TAG, "face found score=%.2f size=%.2f edge=%d off=%.2f,%.2f colLocked=%d", det.score, det.size, (int)det.edge, ex, ey, (int)colorFollower.locked());
            }
            wasSeen = seen;
            stackchan::leds::setSearching(searching);
            // Idle motion would pull the head away from the face or the scan.
            // Hold the head still for a while after the face drops out, and for the whole
            // interaction: no idle drift away from the user.
            const bool interacting = Application::GetInstance().GetDeviceState() != kDeviceStateIdle && !stackchan::events::glanceTrackingActive();  // D-108
            auto& mCur             = GetStackChan().motion();
            const int curYaw       = mCur.getCurrentYawAngle();
            const int curPitch     = mCur.getCurrentPitchAngle();
            const bool anchored    = g_anchor.active(now);
            if (anchored) searching = false;  // a commanded pose ends any scan
            const bool held        = anchored || now < g_holdUntil.load();
            const bool canTrack    = !searching && !held;  // allow MotionGrid even when proxNear so hand-following works (D-083)
            // D-092: objects count only when near (proximity sensor). Far motion never takes the head.
            const bool prox        = stackchan::sensors::proxNear.load();
            const auto mot         = (canTrack && prox) ? motionGrid.updateGrid(rawGrid, curYaw, curPitch, now, seen, ex, ey,
                                                                      stackchan::sensors::proxNear.load())
                                              : MotionResult{};
            // Colour follower (D-085): seed on a proximity edge or a motion hit, release when a conversation starts.
            ColorResult col;
            static int64_t colSince = 0, colBanUntil = 0;  // D-112: an object lock drops after 2 min
            if (colorFollower.locked() && !colSince) colSince = now;
            if (colorFollower.locked() && now - colSince > 120LL * 1000000LL) {
                col = colorFollower.stop(now);
                colBanUntil = now + 15LL * 1000000LL;
                ESP_LOGI(TAG, "colour release (2 min limit)");
            }
            if (!colorFollower.locked()) colSince = 0;
            if (interacting) {
                col = colorFollower.stop(now);
            } else if (canTrack && !colorFollower.locked()) {
                bool ok = false;
                if (now >= colBanUntil && (prox || stackchan::sensors::proxRaw.load() >= kSeedPs)) ok = colorFollower.seed(colorGrid, 0.0f, 0.0f, now, seen);
                if (ok) ESP_LOGI(TAG, "colour lock (stolen=%d)", (int)seen);
            }
            wasProx = prox;
            // D-092: a face in view wins; the colour lock holds only while the object is still near.
            if (colorFollower.locked() && seen && !prox) { col = colorFollower.stop(now); ESP_LOGI(TAG, "colour release (face seen, prox off)"); }
            if (colorFollower.locked()) {
                col = colorFollower.update(colorGrid, now);
                if (!colorFollower.locked()) ESP_LOGI(TAG, "colour release (%s, return=%d)", colorFollower.lastRelease(), (int)col.returnToFace);
            }
            const bool colLocked   = colorFollower.locked();
            {   // D-107: AWB follows the colour lock edge
                static bool awbFrozen = false;
                if (colLocked != awbFrozen) { setGc0308Awb(!colLocked); awbFrozen = colLocked; }
            }
            {   // 2 s timing log: where does the loop time go
                static int64_t lastT = 0; static int nf = 0;
                ++nf;
                if (now - lastT > 2000000) {
                    ESP_LOGI(TAG, "loop fps=%.1f prox=%d seen=%d colLocked=%d", nf * 1e6f / (float)(now - lastT), (int)prox, (int)seen, (int)colLocked);
                    lastT = now; nf = 0;
                }
            }
            {
                static int64_t lastDrawUs = 0;
                const int loopMs = lastDrawUs ? (int)((now - lastDrawUs) / 1000) : 0;
                lastDrawUs = now;
                const bool faceLock = !colLocked && (seen || coast);
                debug_overlay::draw(colorGrid, colLocked, faceLock, colLocked ? col.x : ex, colLocked ? col.y : ey, prox, loopMs);
            }
            if (!colLocked) { std::lock_guard<std::mutex> lk(g_velMu); g_vel.clear(); }
            const bool motControl  = mot.active || mot.steal || colLocked;
            // D-091: LED tracking indicator. Object (colour lock or motion) wins over face.
            // D-106: the LED shows what steers the head. A colour lock (object held near) steers it, so green.
            if (colLocked) stackchan::leds::setTracking(stackchan::leds::Track::Object);
            else if (seen || coast) stackchan::leds::setTracking(stackchan::leds::Track::Face);  // face wins (D-092)
            else if (mot.active) stackchan::leds::setTracking(stackchan::leds::Track::Object);
            if (seen || mot.active) {
                stackchan::sensors::lastInterestingMs.store((uint32_t)(now / 1000), std::memory_order_relaxed);
            }
            if (const auto cue = lockGesture.step(now, !interacting && !searching && !motControl, seen,
                                                  (int)(esp_random() % 100));
                cue != LockCue::None) {
                stackchan::sensors::pendingLockCue.store((uint8_t)cue, std::memory_order_relaxed);
            }
            const auto revisit     = memory.step(now, !interacting && !searching && !motControl && !held, seen || coast);
            // Stick to the face's spot until it has been unseen for > 60 s (gone).
            const bool engaged     = seen || coast || searching || motControl || revisit.dwelling ||
                                 (lastSeenAt && now - lastSeenAt < kRevisitAfterUs);
            if (engaged != modifyLocked) {
                if (engaged && GetStackChan().motion().lockModify(motion::LockOwner::Tracking)) {
                    modifyLocked = true;
                    g_ownsLock   = true;
                } else if (!engaged) {
                    GetStackChan().motion().unlockModify(motion::LockOwner::Tracking);
                    modifyLocked = false;
                    g_ownsLock   = false;
                }
            }
            g_scanStart = (searching && !held) ? searchStart : 0;
            if (held) {
                // the LLM asked for a head pose: leave it alone
            } else if (searching) {
                ScanPose p;
                if (scanPoseAt((int)((now - searchStart) / 1000), p)) {
                    // the scan_move timer aims the head
                } else {
                    g_scanStart = 0;
                    searching = false;
                    if (bestSize > 0) {  // turn to the nearest face; the tracker locks on from here
                        GetStackChan().motion().moveWithSpeed(std::clamp(bestYaw, kYawMin, kYawMax),
                                                              std::clamp(bestPitch, kPitchMin, kPitchMax), kSpeed);
                        ESP_LOGI(TAG, "scan done: nearest face size=%.2f at yaw %d", bestSize, bestYaw);
                    } else {
                        ESP_LOGI(TAG, "scan done: no face");
                    }
                }
            } else if (col.active) {
                // D-106: velocity control. Each camera frame (~8/s, ~150 ms old) sets a head velocity proportional to the
                // offset; velTick keeps the head moving at it between frames. Replaces the per-frame "cur + lead" jump (D-103).
                {
                    std::lock_guard<std::mutex> lk(g_velMu);
                    g_vel.set(col.x, col.y, now);
                }
                stackchan::sensors::leadEyeX.store(std::clamp((int)(col.x * 20.0f), -24, 24), std::memory_order_relaxed);
                stackchan::sensors::leadEyeY.store(std::clamp((int)(col.y * 10.0f), -16, 16), std::memory_order_relaxed);
                motionGrid.notifyMoved();
                ESP_LOGI(TAG, "colour vel off=%.2f,%.2f cur=%d,%d mode=%d", col.x, col.y, curYaw, curPitch, (int)stackchan::motion::g_activeMode.load());
                static int64_t lastColLog = 0, colTicks = 0;
                ++colTicks;
                if (now - lastColLog > 1000000) {  // 1 Hz: tick rate and blob size, to tune range and smoothness
                    ESP_LOGI(TAG, "colour follow ticks/s=%d hits=%d off=%.2f,%.2f", (int)colTicks, col.hits, col.x, col.y);
                    lastColLog = now; colTicks = 0;
                }
            } else if (colLocked) {
                // Colour briefly lost: hold the head (D-104 drops the D-103 edge pursuit).
            } else if (mot.active) {
                // Direct proportional turn toward motion centroid so hand-following tracks smoothly (D-084).
                const int dy = std::clamp((int)(mot.x * 180.0f), -120, 120);  // D-112: smaller steps, less wandering
                const int dp = std::clamp((int)(-mot.y * 110.0f), -70, 70);
                if (std::abs(dy) >= 25 || std::abs(dp) >= 20) {
                    int yaw   = std::clamp(curYaw + dy, kYawMin, kYawMax);
                    int pitch = std::clamp(curPitch + dp, kPitchMin, kPitchMax);
                    stackchan::sensors::leadEyeX.store(std::clamp(dy / 10, -24, 24), std::memory_order_relaxed);
                    stackchan::sensors::leadEyeY.store(std::clamp(-dp / 10, -16, 16), std::memory_order_relaxed);
                    mCur.moveWithSpeed(yaw, pitch, 450);
                    motionGrid.notifyMoved();
                    ESP_LOGI(TAG, "mot follow cells=%d off=%.2f,%.2f -> yaw=%d pitch=%d", mot.cells, mot.x, mot.y, yaw, pitch);
                }
            } else if (false && (col.returnToFace || mot.returnToFace) && memory.count() > 0) {  // D-112: no jump back after a loss
                const auto p = memory.slot(0);
                stackchan::sensors::leadEyeX.store(std::clamp((p.yaw - curYaw) / 10, -24, 24), std::memory_order_relaxed);
                stackchan::sensors::leadEyeY.store(std::clamp((curPitch - p.pitch) / 10, -16, 16), std::memory_order_relaxed);
                mCur.moveWithSpeed(p.yaw, p.pitch, kSpeed);
                motionGrid.notifyMoved();
                ESP_LOGI(TAG, "motion ended: returning to face pose yaw=%d pitch=%d", p.yaw, p.pitch);
            } else if ((seen || coast) && !mot.steal) {
                auto& m   = GetStackChan().motion();
                int yaw   = std::clamp(m.getCurrentYawAngle() + (int)out.yawDelta, kYawMin, kYawMax);
                int pitch = std::clamp(m.getCurrentPitchAngle() + (int)out.pitchDelta, kPitchMin, kPitchMax);
                if (seen) memory.record(yaw, pitch);
                static int64_t lastTrackLog = 0;  // once a second: per-frame lines buried everything else
                if (now - lastTrackLog > 1000000) {
                    lastTrackLog = now;
                    ESP_LOGI(TAG, "track off=%.2f,%.2f cur=%d,%d delta=%d,%d -> %d,%d", ex, ey, m.getCurrentYawAngle(),
                             m.getCurrentPitchAngle(), (int)out.yawDelta, (int)out.pitchDelta, yaw, pitch);
                }
                int gy = 0, gp = 0;
                if (seen && glance.update(now, true, interacting, gy, gp)) {
                    // Offset from the pose at glance start, not from the moving head.
                    if (!glancing) { glancing = true; glanceYaw = m.getCurrentYawAngle(); glancePitch = m.getCurrentPitchAngle(); }
                    yaw   = std::clamp(glanceYaw + gy, kYawMin, kYawMax);
                    pitch = std::clamp(glancePitch + gp, kPitchMin, kPitchMax);
                } else {
                    glancing = false;
                }
                // Deadband 2.0 deg: once centred, stop poking the servos so torque can release without buzzing.
                if (std::abs(yaw - curYaw) >= 20 || std::abs(pitch - curPitch) >= 20) {
                    if (std::abs(yaw - curYaw) > kServoStillUnits || std::abs(pitch - curPitch) > kServoStillUnits)
                        motionGrid.notifyMoved();
                    m.moveWithSpeed(yaw, pitch, kSpeed);
                }
            } else {
                int gy, gp;
                glance.update(now, false, interacting, gy, gp);
                glancing = false;
                if (revisit.move) {
                    stackchan::sensors::leadEyeX.store(std::clamp((revisit.pose.yaw - curYaw) / 10, -24, 24), std::memory_order_relaxed);
                    stackchan::sensors::leadEyeY.store(std::clamp((curPitch - revisit.pose.pitch) / 10, -16, 16), std::memory_order_relaxed);
                    GetStackChan().motion().moveWithSpeed(revisit.pose.yaw, revisit.pose.pitch, kSpeed);
                    motionGrid.notifyMoved();
                    ESP_LOGI(TAG, "idle revisit: checking saved face pose yaw=%d pitch=%d", revisit.pose.yaw, revisit.pose.pitch);
                }
            }
            const int activeTenths = g_hzTenths.load();
            const int idleTenths   = std::min(5, std::max(2, activeTenths / 2));  // slower CNN in idle with no face (e.g. 0.5 Hz at 1.0 Hz)
            const int effTenths    = (interacting || seen || coast || searching || motControl || revisit.dwelling) ? activeTenths : idleTenths;
            const int cnnPeriodMs  = 10000 / effTenths;
            if (runCnn) nextCnnAt = frameStart + (int64_t)cnnPeriodMs * 1000LL;
            // Run cheap 16x12 MotionGrid luma diff at ~6.5 Hz (150 ms) while actively chasing motion,
            // and ~3 Hz (330 ms) otherwise, with zero extra CNN cost (D-083, D-084).
            const int lumaPeriodMs = colLocked ? 50 : (debug_overlay::enabled() ? 100 : ((motControl || prox) ? 150 : 330));
            const int targetMs     = std::min(cnnPeriodMs, lumaPeriodMs);
            const int spentMs      = (int)((esp_timer_get_time() - frameStart) / 1000);
            sleepMs                = std::max(colLocked ? 30 : kMinRestMs, targetMs - spentMs);
        }
    }
    g_scanStart = 0;
    if (scanTimer) { esp_timer_stop(scanTimer); esp_timer_delete(scanTimer); }
    if (velTimer) { esp_timer_stop(velTimer); esp_timer_delete(velTimer); }
    // Leave nothing behind: a lock kept here blocks idle motion for good, and faceState() must not report a face.
    if (g_ownsLock.exchange(false)) GetStackChan().motion().unlockModify(motion::LockOwner::Tracking);
    g_seen = false;
    g_searching = false;
    heap_caps_free(buf);
    g_alive = false;
    vTaskDelete(nullptr);
}

FaceState faceState()
{
    return {g_run.load(), g_seen.load(), g_ex.load(), g_ey.load(), g_searching.load()};
}

bool setFaceTracking(bool enabled)
{
    if (enabled) {
        if (!g_enabled || !stackchan::sensors::botMode.load() || stackchan::sensors::inSettings.load()) return false;  // no scanning while the user is in Setup
        if (stackchan::sensors::roomDark.load()) return false;  // black frames: nothing to track (D-110)
        if (stackchan::sensors::asleep.load()) return false;    // self.robot.sleep keeps tracking off until wake
        if (g_run) return true;
        if (g_alive) return false;  // still winding down; idleTick() retries
        g_run = true;
        // Stack in PSRAM: internal RAM is nearly full once the wake word runs.
        if (xTaskCreatePinnedToCoreWithCaps(task, "face_track", 16384, nullptr, 1, nullptr, 1,
                                            MALLOC_CAP_SPIRAM) != pdPASS) {
            ESP_LOGE(TAG, "task create failed");
            g_run = false;
        }
    } else {
        g_run = false;
    }
    return g_run;
}

bool isFaceTracking() { return g_run; }

void setFaceTrackingEnabled(bool on)
{
    g_enabled = on;
    if (!on) g_run = false;  // turning on needs no start: the next activity does it (the robot may still be booting)
}
bool faceTrackingEnabled() { return g_enabled; }

void setFaceTrackingHzTenths(int tenths)
{
    g_hzTenths = std::clamp(tenths, kHzMin, kHzMax);
}
int faceTrackingHzTenths() { return g_hzTenths.load(); }

bool holdsMotionLock() { return g_ownsLock; }
void holdOff(int ms) { g_holdUntil = esp_timer_get_time() + (int64_t)ms * 1000; noteActivity(); }

void noteActivity()
{
    if (g_enabled) setFaceTracking(true);
}

void idleTick(bool conversing)
{
    (void)conversing;
    if (!g_enabled) return;
    if (!stackchan::sensors::botMode.load() || stackchan::sensors::inSettings.load()) { g_run = false; return; }
    // Keep loaded in idle (at a slower rate) so the robot turns to a face in view.
    if (!g_run) setFaceTracking(true);
}

void requestFaceSearch() { g_search = true; }

void anchorHead()
{
    g_anchor.set(esp_timer_get_time());
    g_scanStart = 0;  // stop a running scan now, not at the next frame
    noteActivity();
}
void releaseHead() { g_anchor.release(); }
bool headAnchored() { return g_anchor.active(esp_timer_get_time()); }

}  // namespace stackchan::tracking
