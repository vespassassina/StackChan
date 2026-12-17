// Double-talk gate (D-054). The speaker sits centimetres from the mic: the AEC leaves enough echo
// for the VAD to fire while the robot talks. Measured echo (2026-12-16, D-061): mic energy typically
// 0.3 of the reference, worst 1.6 in loud passages. At +6 dB a user had to scream; +3 dB lets a
// normal voice through and still clears the worst echo.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace stackchan::events {

class DoubleTalk {
public:
    static constexpr float kRatio = 2.0f;       // energy, +3 dB over the reference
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
        lastMicEnergy().store(mic_, std::memory_order_relaxed);
        refActive().store(ref_ >= kRefFloor, std::memory_order_relaxed);
        ratio_.store(ref_ > 0 ? mic_ / ref_ : 0.0f);
        over_.store(ref_ < kRefFloor || mic_ > kRatio * ref_);
    }

    // Latest smoothed mic energy for read-only ambient sound reaction in idle.
    static std::atomic<float>& lastMicEnergy()
    {
        static std::atomic<float> e{0.0f};
        return e;
    }

    // True while speaker reference energy is above kRefFloor (used for 250 ms AEC bypass).
    static std::atomic<bool>& refActive()
    {
        static std::atomic<bool> a{false};
        return a;
    }

    // True when the mic holds more than the robot's own echo: the user, or no echo at all.
    bool userOverEcho() const { return over_.load(); }
    // Smoothed mic over reference energy, for the log: how close a skipped barge-in came.
    float ratio() const { return ratio_.load(); }

private:
    float mic_ = 0, ref_ = 0;
    std::atomic<bool> over_{true};
    std::atomic<float> ratio_{0.0f};
};

}  // namespace stackchan::events
