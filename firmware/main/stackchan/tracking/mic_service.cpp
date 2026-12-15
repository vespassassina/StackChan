#include "mic_service.h"
#include "mic_bearing.h"
#include <stackchan/stackchan.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <algorithm>
#include <mutex>

namespace stackchan::tracking {

static const char* TAG = "mic_doa";
static std::mutex g_mu;
static BearingAccumulator g_acc;

// Unverified on hardware: spacing of the two mics and which way is positive.
constexpr float kMicSpacing = 0.05f;
constexpr float kMicYawSign = 1.0f;
constexpr int   kSpanMs     = 1500;

void micTapFeed(const int16_t* x, size_t frames, int channels, int rate)
{
    const MicWindow w = analyzeMicWindow(x, frames, channels, rate, kMicSpacing);
    static int64_t lastLog = 0;
    const int64_t now = esp_timer_get_time() / 1000;
    if (w.rms0 > 300.0f && now - lastLog > 1000) {  // diagnostics: tells us if ch1 is a mic
        lastLog = now;
        ESP_LOGI(TAG, "rms0=%.0f rms1=%.0f corr=%.2f lag=%d angle=%.0f valid=%d", w.rms0, w.rms1, w.corr,
                 w.lagSamples, w.angleDeg, (int)w.valid);
    }
    std::lock_guard<std::mutex> lk(g_mu);
    g_acc.push(w, now);
}

bool voiceBearing(float& yawDegrees)
{
    float a;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!g_acc.recent(esp_timer_get_time() / 1000, kSpanMs, a)) return false;
    }
    yawDegrees = kMicYawSign * a;
    return true;
}

bool turnToVoice()
{
    float deg;
    if (!voiceBearing(deg)) return false;
    auto& m   = GetStackChan().motion();
    int yaw   = std::clamp(m.getCurrentYawAngle() + (int)(deg * 10.0f), -1280, 1280);
    m.moveWithSpeed(yaw, m.getCurrentPitchAngle(), 200);
    ESP_LOGI(TAG, "turn to voice %.0f deg", deg);
    return true;
}

}  // namespace stackchan::tracking
