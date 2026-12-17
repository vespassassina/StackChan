// Sudden ambient sound spike detector for idle curiosity (read-only mic energy, never wakes voice).
// Pure logic, host-testable.
#pragma once
#include <cstdint>

namespace stackchan::sensors {

constexpr float    kSoundFloorMin    = 2500.0f;   // RMS ~50 baseline
constexpr float    kSoundAbsMin      = 40000.0f;  // RMS ~200 minimum spike
constexpr float    kSoundSpikeRatio  = 16.0f;     // 4x RMS = 16x energy
constexpr uint32_t kSoundHoldMs      = 100;       // must persist >= 100 ms
constexpr uint32_t kSoundCooldownMs  = 10000;

class SoundReaction {
public:
    bool step(uint32_t nowMs, bool idle, float energy)
    {
        if (energy < 0.0f) energy = 0.0f;
        if (!_init) {
            _floor = energy > kSoundFloorMin ? energy : kSoundFloorMin;
            _init  = true;
            return false;
        }
        if (!idle) {
            _spikeSince = 0;
            return false;
        }
        const float base  = _floor > kSoundFloorMin ? _floor : kSoundFloorMin;
        const bool  spike = energy >= kSoundAbsMin && energy >= base * kSoundSpikeRatio;
        if (!spike) {
            _floor += 0.03f * (energy - _floor);
            if (_floor < kSoundFloorMin) _floor = kSoundFloorMin;
            _spikeSince = 0;
            return false;
        }
        if (_lastCueMs > 0 && nowMs - _lastCueMs < kSoundCooldownMs) return false;
        if (_spikeSince == 0) _spikeSince = nowMs;
        if (nowMs - _spikeSince >= kSoundHoldMs) {
            _lastCueMs  = nowMs;
            _spikeSince = 0;
            return true;
        }
        return false;
    }

private:
    bool     _init       = false;
    float    _floor      = kSoundFloorMin;
    uint32_t _spikeSince = 0;
    uint32_t _lastCueMs  = 0;
};

}  // namespace stackchan::sensors
