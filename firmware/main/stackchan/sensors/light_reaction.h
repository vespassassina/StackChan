// Sudden room-light change detector (lights switched on/off, shadow passing).
// Pure logic, host-testable.
#pragma once
#include <cmath>
#include <cstdint>

namespace stackchan::sensors {

constexpr float    kLightMinDelta    = 15.0f;   // ignore dim-room noise
constexpr float    kLightBrightRatio = 3.0f;    // >= 3x brighter
constexpr float    kLightDarkRatio   = 0.35f;   // <= 0.35x darker
constexpr uint32_t kLightCooldownMs  = 15000;

enum class LightCue : uint8_t { None, BrightJump, DarkDrop };

class LightReaction {
public:
    LightCue step(uint32_t nowMs, bool idle, float lux)
    {
        if (lux < 0.0f) lux = 0.0f;
        if (!_init) {
            _fast = _slow = lux;
            _init = true;
            return LightCue::None;
        }
        _fast += 0.35f * (lux - _fast);
        _slow += 0.04f * (lux - _slow);
        if (!idle) return LightCue::None;
        if (_lastCueMs > 0 && nowMs - _lastCueMs < kLightCooldownMs) return LightCue::None;
        const float diff = std::fabs(_fast - _slow);
        if (diff < kLightMinDelta) return LightCue::None;
        const float base = _slow < 1.0f ? 1.0f : _slow;
        if (_fast >= base * kLightBrightRatio) {
            _lastCueMs = nowMs;
            _slow      = _fast;
            return LightCue::BrightJump;
        }
        if (_fast <= base * kLightDarkRatio) {
            _lastCueMs = nowMs;
            _slow      = _fast;
            return LightCue::DarkDrop;
        }
        return LightCue::None;
    }

private:
    bool     _init      = false;
    float    _fast      = 0.0f;
    float    _slow      = 0.0f;
    uint32_t _lastCueMs = 0;
};

}  // namespace stackchan::sensors
