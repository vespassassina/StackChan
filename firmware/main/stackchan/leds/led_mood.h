// Pure LED mood renderer: (phase, mood, time) -> 12 RGB values.
// Left strip is 0..5, right strip 6..11; both show the same frame (mirrored).
#pragma once
#include <cstdint>

namespace stackchan::leds {

constexpr int kLedCount     = 12;
constexpr int kStripCount   = 6;
constexpr uint8_t kMaxLevel = 90;  // eyes are close to these; keep them soft

enum class Phase : uint8_t { Idle, Listening, Thinking, Speaking, Count };
enum class Mood : uint8_t { Neutral, Happy, Angry, Sad, Doubt, Sleepy, Count };

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

struct Frame {
    Rgb led[kLedCount];
};

struct State {
    Phase phase = Phase::Idle;
    Mood mood   = Mood::Neutral;
};

Frame render(const State& s, uint32_t t_ms);

}  // namespace stackchan::leds
