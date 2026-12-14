#include "face_tracking_service.h"
#include "face_pid.h"
#include "frame_convert.h"
#include "../../hal/board/hal_bridge.h"
#include <stackchan/stackchan.h>
#include <human_face_detect.hpp>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <algorithm>

namespace stackchan::tracking {

static const char* TAG = "face_track";
static std::atomic<bool> g_run{false};
static std::atomic<bool> g_alive{false};

constexpr int kW         = 160;
constexpr int kH         = 120;
constexpr int kPeriodMs  = 200;  // ~5 Hz
constexpr int kYawMin = -1280, kYawMax = 1280, kPitchMin = 30, kPitchMax = 870;
constexpr int kSpeed     = 300;

static void task(void*)
{
    g_alive = true;
    ESP_LOGI(TAG, "task started");
    auto* buf = (uint8_t*)heap_caps_malloc(kW * kH * 3, MALLOC_CAP_SPIRAM);
    if (!buf) {
        ESP_LOGE(TAG, "no PSRAM for frame buffer; tracking off");
        g_run   = false;
        g_alive = false;
        vTaskDelete(nullptr);
        return;
    }
    {
        HumanFaceDetect detector;
        FaceTracker tracker;
        int64_t last = esp_timer_get_time();

        while (g_run) {
            vTaskDelay(pdMS_TO_TICKS(kPeriodMs));
            auto camera = hal_bridge::board_get_camera();
            if (!camera) continue;

            bool seen = false;
            float ex = 0, ey = 0;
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
            }
            dl::image::img_t img;
            img.data     = buf;
            img.width    = kW;
            img.height   = kH;
            img.pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB888;
            auto& res    = detector.run(img);
            if (!res.empty()) {
                auto best = std::max_element(res.begin(), res.end(),
                                             [](const auto& a, const auto& b) { return a.score < b.score; });
                if (best->box.size() >= 4) {
                    auto o = boxOffset(best->box[0], best->box[1], best->box[2], best->box[3], kW, kH);
                    ex = o.x; ey = o.y; seen = true;
                }
            }
            static int n = 0;
            if (++n % 10 == 0)
                ESP_LOGI(TAG, "frame %dx%d fmt 0x%x faces=%d off=%.2f,%.2f", camera->GetFrameWidth(),
                         camera->GetFrameHeight(), camera->GetFrameFormat(), (int)res.size(), ex, ey);
            const int64_t now = esp_timer_get_time();
            const int dt      = (int)((now - last) / 1000);
            last              = now;
            auto out          = tracker.update(ex, ey, seen, dt);
            if (seen) {
                auto& m   = GetStackChan().motion();
                int yaw   = std::clamp(m.getCurrentYawAngle() + (int)out.yawDelta, kYawMin, kYawMax);
                int pitch = std::clamp(m.getCurrentPitchAngle() + (int)out.pitchDelta, kPitchMin, kPitchMax);
                m.moveWithSpeed(yaw, pitch, kSpeed);
            }
        }
    }
    heap_caps_free(buf);
    g_alive = false;
    vTaskDelete(nullptr);
}

bool setFaceTracking(bool enabled)
{
    if (enabled) {
        if (g_run || g_alive) return true;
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

}  // namespace stackchan::tracking
