#include "ambient.h"
#include <cmath>
#include <cstdlib>

namespace stackchan::sensors {

float luxFromAls(uint16_t ch0, uint16_t ch1, int gain)
{
    if (gain <= 0) return 0.0f;
    float sum = float(ch0) + float(ch1);
    if (sum <= 0.0f) return 0.0f;
    float ratio = float(ch1) / sum;
    float lux;
    if (ratio < 0.45f)
        lux = 1.7743f * ch0 + 1.1059f * ch1;
    else if (ratio < 0.64f)
        lux = 4.2785f * ch0 - 1.9548f * ch1;
    else if (ratio < 0.85f)
        lux = 0.5926f * ch0 + 0.1185f * ch1;
    else
        return 0.0f;
    lux /= float(gain);
    return lux < 0.0f ? 0.0f : lux;
}

float brightnessFactor(float lux)
{
    constexpr float kFloor = 0.25f;
    constexpr float kFull  = 300.0f;  // a lit room
    if (lux <= 1.0f) return kFloor;
    if (lux >= kFull) return 1.0f;
    return kFloor + (1.0f - kFloor) * std::log10(lux) / std::log10(kFull);
}

int AutoDim::update(float lux, int current, bool night)
{
    constexpr int kMinLevel = 10;
    constexpr int kDeadband = 4;  // do not rewrite the screen for tiny moves

    if (night) {
        _was_night = true;
        return -1;
    }
    if (_was_night) {  // dawn: night mode restored the user's level
        _was_night = false;
        _base      = current;
        _last_set  = current;
    } else if (_base < 0 || current != _last_set) {  // first run, or the user moved the slider
        _base     = current;
        _last_set = current;
    }

    int target = int(std::lround(_base * brightnessFactor(lux)));
    if (target < kMinLevel) target = kMinLevel;
    if (target > _base) target = _base;
    if (std::abs(target - current) < kDeadband) return -1;
    _last_set = target;
    return target;
}

ProxEvent ProxDetector::update(uint16_t raw)
{
    constexpr float kNearMargin = 150.0f;
    constexpr float kFarMargin  = 60.0f;
    constexpr int kDebounce     = 2;

    if (_base < 0) _base = raw;
    float v = float(raw);

    if (!_near) {
        if (v > _base + kNearMargin) {
            if (++_streak >= kDebounce) {
                _near   = true;
                _streak = 0;
                return ProxEvent::Near;
            }
            return ProxEvent::None;
        }
        _streak = 0;
        if (v < _base + kFarMargin) _base += 0.1f * (v - _base);  // follow slow drift
        return ProxEvent::None;
    }
    if (v < _base + kFarMargin) {
        if (++_streak >= kDebounce) {
            _near   = false;
            _streak = 0;
            return ProxEvent::Far;
        }
        return ProxEvent::None;
    }
    _streak = 0;
    return ProxEvent::None;
}

}  // namespace stackchan::sensors
