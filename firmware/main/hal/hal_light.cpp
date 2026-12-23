/*
 * LTR-553 ambient light and proximity sensor (CoreS3, internal I2C, 0x23).
 * Light: smoothed lux scales the screen (see sensors/ambient.h). Proximity:
 * a hand or face coming close makes the robot look for it.
 */
#include <stackchan/events/wake.h>
#include "hal.h"
#include "board/hal_bridge.h"
#include <stackchan/sensors/ambient.h>
#include <stackchan/sensors/light_state.h>
#include <stackchan/tracking/face_tracking_service.h>
#include <mooncake_log.h>
#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstdlib>
#include <esp_timer.h>
#include "stackchan/sensors/dark_room.h"

namespace stackchan::sensors {
std::atomic<bool> nightActive{false};
std::atomic<float> roomLux{0.0f};
std::atomic<bool> roomDark{false};
std::atomic<int> proxRaw{0};
std::atomic<bool> proxNear{false};
std::atomic<float> accelX{0.0f}, accelY{0.0f}, accelZ{0.0f};
std::atomic<uint32_t> lastInterestingMs{0};
std::atomic<uint8_t> pendingLockCue{0};
std::atomic<int> leadEyeX{0}, leadEyeY{0};
std::atomic<bool> autoDimEnabled{true};
std::atomic<bool> nightDimEnabled{true};
std::atomic<bool> asleep{false};
std::atomic<bool> inSettings{false};
std::atomic<bool> botMode{true};
}  // namespace stackchan::sensors

static const std::string_view _tag = "HAL-Light";

namespace {
constexpr uint8_t kAddr       = 0x23;
constexpr uint8_t kRegAlsCtrl = 0x80;
constexpr uint8_t kRegPsCtrl  = 0x81;
constexpr uint8_t kRegPsLed   = 0x82;
constexpr uint8_t kRegPsPulse = 0x83;
constexpr uint8_t kRegPsRate  = 0x84;
constexpr uint8_t kRegAlsRate = 0x85;
constexpr uint8_t kRegPartId  = 0x86;
constexpr uint8_t kRegAlsData = 0x88;  // ch1 lo, ch1 hi, ch0 lo, ch0 hi
constexpr uint8_t kRegPsData  = 0x8D;  // lo, hi (3 bits)
constexpr int kAlsGain        = 4;     // ALS_CONTR gain code 2

i2c_master_dev_handle_t g_dev = nullptr;

esp_err_t writeReg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(g_dev, buf, 2, 100);
}

esp_err_t readRegs(uint8_t reg, uint8_t* out, size_t n)
{
    return i2c_master_transmit_receive(g_dev, &reg, 1, out, n, 100);
}

void lightTask(void*)
{
    using namespace stackchan::sensors;
    Smoother smooth(0.15f);
    AutoDim dim;
    ProxDetector prox;
    DarkRoom darkRoom;
    uint32_t last_log = 0;

    vTaskDelay(pdMS_TO_TICKS(1000));
    while (true) {
        uint8_t als[4], ps[2];
        if (readRegs(kRegAlsData, als, 4) == ESP_OK && readRegs(kRegPsData, ps, 2) == ESP_OK) {
            uint16_t ch1 = als[0] | (als[1] << 8);
            uint16_t ch0 = als[2] | (als[3] << 8);
            uint16_t raw = (ps[0] | (ps[1] << 8)) & 0x07FF;

            float lux = smooth.add(luxFromAls(ch0, ch1, kAlsGain));
            roomLux.store(lux);
            {
                const bool wasDark = roomDark.load();
                const bool nowDark = darkRoom.update(lux, (uint32_t)(esp_timer_get_time() / 1000));
                if (nowDark != wasDark) {
                    roomDark.store(nowDark);
                    mclog::tagInfo(_tag, "room {} (lux {:.1f})", nowDark ? "dark: tracking and snapshots paused" : "light: resumed", lux);
                }
            }
            proxRaw.store(raw);

            if (botMode.load() && autoDimEnabled.load() && !asleep.load() && !inSettings.load()) {
                int level = dim.update(lux, GetHAL().getBackLightBrightness(), nightActive.load());
                if (level >= 0) GetHAL().setBackLightBrightness((uint8_t)level, false);
            }

            ProxEvent ev = prox.update(raw);
            proxNear.store(prox.isNear());
            if (!botMode.load()) {
                // Home and Setup: the sensor is off, a wave does nothing
            } else if (ev == ProxEvent::Near) {
                mclog::tagInfo(_tag, "near (ps {})", raw);
                { char d[32]; snprintf(d, sizeof d, "near ps=%d", (int)raw); stackchan::events::trace("prox", d); }
                stackchan::events::onHandNear();
                if (stackchan::events::waveInteract()) stackchan::tracking::requestFaceSearch();
            } else if (ev == ProxEvent::Far) {
                mclog::tagInfo(_tag, "far (ps {})", raw);
                { char d[32]; snprintf(d, sizeof d, "far ps=%d", (int)raw); stackchan::events::trace("prox", d); }
            }

            uint32_t now = GetHAL().millis();
            if (now - last_log > 60000) {
                last_log = now;
                mclog::tagInfo(_tag, "lux {:.1f} (ch0 {} ch1 {}) ps {}", lux, ch0, ch1, raw);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
}  // namespace

void Hal::light_init()
{
    mclog::tagInfo(_tag, "init");

    i2c_device_config_t cfg = {};
    cfg.dev_addr_length     = I2C_ADDR_BIT_LEN_7;
    cfg.device_address      = kAddr;
    cfg.scl_speed_hz        = 100000;
    if (i2c_master_bus_add_device(hal_bridge::board_get_i2c_bus(), &cfg, &g_dev) != ESP_OK) {
        mclog::tagError(_tag, "no device at 0x23");
        return;
    }

    uint8_t id = 0;
    if (readRegs(kRegPartId, &id, 1) != ESP_OK || id != 0x92) {
        mclog::tagError(_tag, "unexpected part id 0x{:02x}, light sensor off", id);
        return;
    }

    writeReg(kRegAlsRate, 0x02);  // 100 ms integration, 200 ms repeat
    writeReg(kRegAlsCtrl, 0x09);  // active, gain 4x
    writeReg(kRegPsLed, 0x7F);    // 60 kHz, full duty, 100 mA
    writeReg(kRegPsPulse, 0x08);
    writeReg(kRegPsRate, 0x02);   // 100 ms
    writeReg(kRegPsCtrl, 0x03);   // active

    xTaskCreatePinnedToCoreWithCaps(lightTask, "light", 1024 * 4, nullptr, 1, nullptr, 1, MALLOC_CAP_SPIRAM);
}
