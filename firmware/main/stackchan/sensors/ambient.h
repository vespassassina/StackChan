// Pure helpers for the LTR-553 light and proximity sensor.
#pragma once
#include <cstdint>

namespace stackchan::sensors {

// Datasheet lux formula. gain is the real multiplier (1, 2, 4, 8, 48, 96).
float luxFromAls(uint16_t ch0, uint16_t ch1, int gain);

// 0.25 in the dark up to 1.0 in a bright room, smooth on a log scale.
float brightnessFactor(float lux);

// Auto-dim: owns the "what the user chose" level, scales it by room light.
// It never fights the user and never touches the screen at night.
class AutoDim {
public:
    // lux: smoothed room light. current: backlight level right now. night: night mode is on.
    // Returns the level to set, or -1 to leave the screen alone.
    int update(float lux, int current, bool night);

private:
    int _base      = -1;  // the user's own level
    int _last_set  = -1;  // what we wrote last
    bool _was_night = false;
};

// Exponential smoothing; first sample seeds it.
class Smoother {
public:
    explicit Smoother(float alpha = 0.15f) : _alpha(alpha) {}
    float add(float v)
    {
        _v = _seeded ? _v + _alpha * (v - _v) : v;
        _seeded = true;
        return _v;
    }

private:
    float _alpha;
    float _v     = 0;
    bool _seeded = false;
};

enum class ProxEvent : uint8_t { None, Near, Far };

// Proximity with an adaptive baseline, hysteresis; one sample is enough (measured: a hand waved 2-3 cm away reads ~100 for one 200 ms sample, idle noise is 5..12).
class ProxDetector {
public:
    ProxEvent update(uint16_t raw);
    bool isNear() const { return _near; }

private:
    float _base   = -1;
    bool _near    = false;
    int _streak   = 0;
};

}  // namespace stackchan::sensors
