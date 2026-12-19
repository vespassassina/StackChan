#include "behaviour_store.h"
#include <stackchan/modifiers/behaviour_codec.h>
#include <stackchan/sensors/light_state.h>
#include <stackchan/events/wake.h>
#include <stackchan/tracking/face_tracking_service.h>
#include <stackchan/motion/motion_modes.h>
#include <esp_log.h>
#include <nvs.h>

static const char* TAG = "behaviour";
static const char* NS  = "behaviour";

namespace behaviour_store {

void load()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;  // first boot: defaults
    char buf[160];
    size_t len = sizeof buf;
    bool migrated_mic = false;
    if (nvs_get_str(h, "v", buf, &len) == ESP_OK) {
        auto b = stackchan::decodeBehaviour(buf);
        uint8_t m33 = 0;
        if (nvs_get_u8(h, "m33", &m33) != ESP_OK && b.micSilentDb < 33) {
            b.micSilentDb = 33;
            migrated_mic  = true;
        }
        stackchan::setIdleParams(b.idle);
        stackchan::sensors::autoDimEnabled.store(b.autoDim);
        stackchan::sensors::nightDimEnabled.store(b.nightDim);
        stackchan::events::setQuietSecs(b.quietSecs);
        stackchan::events::setQuietEnabled(b.quiet);
        stackchan::events::setBargeGapMs(b.bargeGapMs);
        stackchan::events::setBargeIn(b.bargeIn);
        stackchan::events::setAec(b.aec);
        stackchan::events::setMicGains(b.micSpeakDb, b.micSilentDb);
        stackchan::tracking::setFaceTrackingEnabled(b.faceTracking);
        stackchan::tracking::setFaceTrackingHzTenths(b.faceHzTenths);
        stackchan::events::setWaveInteract(b.waveInteract);
        stackchan::events::setIdleSnapshot(b.idleSnapshot);
        stackchan::events::setGlanceKeep(b.glanceKeep);
        for (int i = 0; i < stackchan::motion::kModeCount; ++i)
            stackchan::motion::setLimit(static_cast<stackchan::motion::Mode>(i), b.limits[i]);
        ESP_LOGI(TAG, "loaded: standby=%d pace=%.2f autoDim=%d", b.idle.enabled, b.idle.pace, b.autoDim);
    }
    nvs_close(h);
    if (migrated_mic) {
        save();
        if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u8(h, "m33", 1);
            nvs_commit(h);
            nvs_close(h);
        }
    }
}

void save()
{
    stackchan::Behaviour b;
    b.idle    = stackchan::idleParams();
    b.autoDim  = stackchan::sensors::autoDimEnabled.load();
    b.nightDim = stackchan::sensors::nightDimEnabled.load();
    b.quiet    = stackchan::events::quietEnabled();
    b.quietSecs  = stackchan::events::quietSecs();
    b.bargeIn    = stackchan::events::bargeIn();
    b.bargeGapMs = stackchan::events::bargeGapMs();
    b.faceTracking = stackchan::tracking::faceTrackingEnabled();
    b.faceHzTenths = stackchan::tracking::faceTrackingHzTenths();
    b.waveInteract = stackchan::events::waveInteract();
    b.idleSnapshot = stackchan::events::idleSnapshot();
    b.glanceKeep   = stackchan::events::glanceKeep();
    b.aec          = stackchan::events::aec();
    b.micSpeakDb   = stackchan::events::micSpeakDb();
    b.micSilentDb  = stackchan::events::micSilentDb();
    for (int i = 0; i < stackchan::motion::kModeCount; ++i)
        b.limits[i] = stackchan::motion::limitOf(static_cast<stackchan::motion::Mode>(i));
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "cannot open NVS; settings last until reboot");
        return;
    }
    nvs_set_str(h, "v", stackchan::encodeBehaviour(b).c_str());
    nvs_commit(h);
    nvs_close(h);
}

}  // namespace behaviour_store
