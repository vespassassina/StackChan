// No-talking mode: after a quiet spell with no interaction the robot stops starting talk on its own.
// Pure clock, so host tests cover it. Interaction = a conversation, a wake word, a screen tap.
#pragma once
#include <cstdint>

namespace stackchan::events {

class QuietClock {
public:
    static constexpr uint32_t kDefaultMs = 120000;  // 2 minutes

    void setEnabled(bool on, uint32_t now)
    {
        enabled_ = on;
        last_    = now;
    }
    bool enabled() const { return enabled_; }
    void poke(uint32_t now) { last_ = now; }  // any real interaction: leaves quiet mode
    bool quiet(uint32_t now) const { return enabled_ && (uint32_t)(now - last_) >= timeout_; }
    void setTimeout(uint32_t ms) { timeout_ = ms; }

private:
    bool enabled_     = false;
    uint32_t last_    = 0;
    uint32_t timeout_ = kDefaultMs;
};

}  // namespace stackchan::events
