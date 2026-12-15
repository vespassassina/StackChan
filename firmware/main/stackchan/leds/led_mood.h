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

struct Battery {
    uint8_t level = 100;  // percent
    bool charging = false;
};

// Idle-time battery cue. since_change_ms: time since plug/unplug.
// Plugged in: a green glow for 8 s, then dark (no night light).
// Low and unplugged: a short red pulse every 6 s.
Frame renderBattery(const Battery& b, uint32_t since_change_ms, uint32_t t_ms);

// Boot greeting: a rainbow that runs along both strips for kRainbowMs, then dark.
constexpr uint32_t kRainbowMs = 1800;
Frame renderRainbow(uint32_t t_ms);

}  // namespace stackchan::leds
