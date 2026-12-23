// Dark-room detector with hysteresis (D-110). Pure logic, host-testable.
// The camera sees nothing below about 1 lux, so tracking and snapshots pause there.
#pragma once
#include <cstdint>

namespace stackchan::sensors {

class DarkRoom {
public:
    static constexpr float kDarkBelowLux  = 1.0f;
    static constexpr float kLightAboveLux = 3.0f;
    static constexpr uint32_t kDarkHoldMs = 5000;  // dark must last this long before we pause

    // Feed every sensor sample. Returns true while the room counts as dark.
    bool update(float lux, uint32_t nowMs)
    {
        if (dark_) {
            if (lux > kLightAboveLux) { dark_ = false; belowSince_ = 0; }
        } else if (lux < kDarkBelowLux) {
            if (belowSince_ == 0) belowSince_ = nowMs ? nowMs : 1;
            if (nowMs - belowSince_ >= kDarkHoldMs) dark_ = true;
        } else {
            belowSince_ = 0;
        }
        return dark_;
    }
    bool dark() const { return dark_; }

private:
    bool dark_            = false;
    uint32_t belowSince_ = 0;
};

}  // namespace stackchan::sensors
