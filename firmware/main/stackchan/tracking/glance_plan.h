#pragma once
#include <cstdlib>

namespace stackchan::tracking {

// While a face stays in view the head is locked to it, so idle motion never runs.
// This adds a small look-away every so often: a short offset from the tracked pose,
// held briefly, then tracking takes the head back. Servo units are 0.1 degree.
// Pure: time and state in, offset out.

constexpr int kGlanceFirstMs = 6000;   // face steady this long before the first glance
constexpr int kGlanceMinMs   = 8000;   // gap between glances: kGlanceMinMs..+kGlanceSpanMs
constexpr int kGlanceSpanMs  = 7000;
constexpr int kGlanceHoldMs  = 1200;
constexpr int kGlanceYaw     = 150;    // +-15 deg
constexpr int kGlancePitch   = 60;     // +-6 deg

class GlancePlanner {
public:
    // Returns true while a glance is active; dyaw/dpitch is the offset to add to the tracked pose.
    bool update(long long nowUs, bool faceSeen, bool interacting, int& dyaw, int& dpitch)
    {
        if (!faceSeen || interacting) {
            _nextAt = 0;
            _until  = 0;
            return false;
        }
        if (_nextAt == 0) _nextAt = nowUs + kGlanceFirstMs * 1000LL;
        if (_until && nowUs < _until) {
            dyaw = _dy; dpitch = _dp;
            return true;
        }
        if (_until && nowUs >= _until) {
            _until  = 0;
            _nextAt = nowUs + (kGlanceMinMs + std::rand() % kGlanceSpanMs) * 1000LL;
            return false;
        }
        if (nowUs >= _nextAt) {
            _dy = (std::rand() % 2 ? 1 : -1) * (kGlanceYaw / 2 + std::rand() % (kGlanceYaw / 2 + 1));
            _dp = (std::rand() % (2 * kGlancePitch + 1)) - kGlancePitch;
            if (_dy == 0 && _dp == 0) _dp = kGlancePitch;
            _until = nowUs + kGlanceHoldMs * 1000LL;
            dyaw = _dy; dpitch = _dp;
            return true;
        }
        return false;
    }

private:
    long long _nextAt = 0, _until = 0;
    int _dy = 0, _dp = 0;
};

}  // namespace stackchan::tracking
