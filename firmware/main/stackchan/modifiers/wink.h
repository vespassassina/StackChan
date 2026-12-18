// One-eye wink modifier: drops left or right eye weight briefly, then restores it.
#pragma once
#include "../modifiable.h"
#include <hal/hal.h>
#include <cstdint>

namespace stackchan {

class WinkModifier : public Modifier {
public:
    WinkModifier(bool leftEye, uint32_t durationMs = 280)
        : _left(leftEye), _end_at(GetHAL().millis() + durationMs) {}

    void _update(Modifiable& stackchan) override
    {
        if (!stackchan.hasAvatar()) { requestDestroy(); return; }
        auto& eye = _left ? stackchan.avatar().leftEye() : stackchan.avatar().rightEye();
        if (!_started) {
            if (stackchan.avatar().isModifyLocked()) { requestDestroy(); return; }
            _started     = true;
            _prev_weight = eye.getWeight();
            // D-095: a blink may have the eye closed (25) right now. Saving that would leave it stuck half shut.
            if (_prev_weight <= 25) _prev_weight = 100;
            eye.setWeight(25);
            return;
        }
        if (GetHAL().millis() >= _end_at) {
            eye.setWeight(_prev_weight);
            requestDestroy();
        }
    }

private:
    bool     _left        = true;
    bool     _started     = false;
    int      _prev_weight = 100;
    uint32_t _end_at      = 0;
};

}  // namespace stackchan
