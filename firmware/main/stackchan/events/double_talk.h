// Double-talk gate (D-054). The speaker sits centimetres from the mic: the AEC leaves enough echo
// for the VAD to fire while the robot talks. Measured raw echo: mic RMS 0.85 to 1.1 times the
// speaker reference. So a barge-in counts only when the raw mic is clearly louder than the reference.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace stackchan::events {

class DoubleTalk {
public:
    static constexpr float kRatio = 4.0f;       // energy, +6 dB over the reference
    static constexpr float kAlpha = 0.07f;      // ~140 ms smoothing at 10 ms frames, same for both
    static constexpr float kRefFloor = 900.0f;  // reference RMS under 30: the robot is not playing

    // Interleaved frame: channel 0 mic, channel 1 speaker reference.
    void feed(const int16_t* d, size_t n, int channels = 2) {
        if (channels < 2 || n < 2) { over_.store(true); return; }
        double m = 0, r = 0;
        const size_t frames = n / channels;
        for (size_t i = 0; i < frames; i++) {
            const double a = d[i * channels], b = d[i * channels + 1];
            m += a * a; r += b * b;
        }
        mic_ += kAlpha * (float(m / frames) - mic_);
        ref_ += kAlpha * (float(r / frames) - ref_);
        over_.store(ref_ < kRefFloor || mic_ > kRatio * ref_);
    }

    // True when the mic holds more than the robot's own echo: the user, or no echo at all.
    bool userOverEcho() const { return over_.load(); }

private:
    float mic_ = 0, ref_ = 0;
    std::atomic<bool> over_{true};
};

}  // namespace stackchan::events
