// "Look at me": wait until a face is seen and held near the image centre.
// Pure logic, fed one sample per tick, so it is host-testable.
#pragma once
#include <cmath>
#include <cstdint>

namespace stackchan::tracking {

constexpr uint32_t kLookTimeoutMs = 12000;  // search sweep plus lock-on
constexpr uint32_t kLookSettleMs  = 500;    // centred this long counts as "looking at you"
constexpr float    kLookCentre    = 0.12f;  // same as the tracker dead zone

struct LookAtMeResult {
    bool  found    = false;
    bool  centered = false;
    float x        = 0;
    float y        = 0;
};

class LookAtMe {
public:
    enum Status { Waiting, Done, TimedOut };

    // nowMs: milliseconds since the wait began.
    Status step(bool seen, float x, float y, uint32_t nowMs)
    {
        if (seen) {
            _r.found = true;
            _r.x = x;
            _r.y = y;
            const bool centred = std::fabs(x) < kLookCentre && std::fabs(y) < kLookCentre;
            if (centred) {
                if (!_inCentre) { _inCentre = true; _centreSince = nowMs; }
                if (nowMs - _centreSince >= kLookSettleMs) {
                    _r.centered = true;
                    return Done;
                }
            } else {
                _inCentre = false;
            }
        } else {
            _inCentre = false;
            _r.x = _r.y = 0;
        }
        return nowMs >= kLookTimeoutMs ? TimedOut : Waiting;
    }

    LookAtMeResult result() const { return _r; }

private:
    LookAtMeResult _r;
    bool     _inCentre    = false;
    uint32_t _centreSince = 0;
};

}  // namespace stackchan::tracking
