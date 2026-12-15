#pragma once
#include <cstddef>
#include <cstdint>

namespace stackchan::tracking {

// U6: bearing of a voice from two microphones. Pure; the codec tap feeds it.
// Positive angle: source on the channel-0 side (ch1 heard it later). Sign vs the
// robot's yaw is fixed where it is used (kMicYawSign), not here.

struct MicWindow {
    float rms0;
    float rms1;
    float corr;       // normalised correlation at the best lag, -1..1
    int   lagSamples;
    float angleDeg;
    bool  valid;      // loud enough on both channels and the channels agree
};

// Interleaved int16. Invalid unless channels >= 2, both channels loud, and
// the best-lag correlation is high. That last gate rejects a speaker
// reference on channel 1 and diffuse noise, so a wrong wiring turns nothing.
MicWindow analyzeMicWindow(const int16_t* interleaved, size_t frames, int channels, int sampleRate,
                           float micSpacingMeters);

// Median of the valid angles seen recently. Needs at least 3.
class BearingAccumulator {
public:
    void push(const MicWindow& w, int64_t nowMs);
    bool recent(int64_t nowMs, int64_t spanMs, float& angleDeg) const;

private:
    static constexpr int kN = 32;
    float   angle_[kN]{};
    int64_t at_[kN]{};
    bool    ok_[kN]{};
    int     head_ = 0;
};

}  // namespace stackchan::tracking
