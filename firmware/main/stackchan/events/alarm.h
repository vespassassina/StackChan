// Pure timing helpers for the timer alarm and the wake greeting.
#pragma once
#include <cstdint>

namespace stackchan::events {

// Alarm: rings from start() until stop() or kMaxMs. chime() says when to repeat the sound.
class Alarm {
public:
    static constexpr uint32_t kChimeEveryMs = 5000;
    static constexpr uint32_t kMaxMs        = 60000;

    void start(uint32_t now) { _on = true; _start = now; _last = now; _first = true; }
    void stop() { _on = false; }
    bool ringing(uint32_t now)
    {
        if (_on && now - _start >= kMaxMs) _on = false;
        return _on;
    }
    // True once at start, then every kChimeEveryMs while ringing.
    bool chime(uint32_t now)
    {
        if (!ringing(now)) return false;
        if (_first || now - _last >= kChimeEveryMs) {
            _first = false;
            _last  = now;
            return true;
        }
        return false;
    }

private:
    bool _on = false, _first = false;
    uint32_t _start = 0, _last = 0;
};

// Allows an action at most once per period (first call always passes).
class Cooldown {
public:
    explicit Cooldown(uint32_t period_ms) : _period(period_ms) {}
    bool allow(uint32_t now)
    {
        if (_used && now - _at < _period) return false;
        _used = true;
        _at   = now;
        return true;
    }

private:
    uint32_t _period, _at = 0;
    bool _used = false;
};

}  // namespace stackchan::events
