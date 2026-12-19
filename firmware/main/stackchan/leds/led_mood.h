// Pure LED mood renderer: (phase, mood, time) -> 12 RGB values.
// Left strip is 0..5, right strip 6..11; both show the same frame (mirrored).
#pragma once
#include <cstdint>

namespace stackchan::leds {

constexpr int kLedCount     = 12;
constexpr int kStripCount   = 6;
constexpr uint8_t kIdleLevel = 25;  // 10% of 255: ceiling for anything lit while idle (D-098)
constexpr uint8_t kMaxLevel = 90;  // eyes are close to these; keep them soft

enum class Phase : uint8_t { Idle, Listening, Thinking, Speaking, Count };
enum class Mood : uint8_t {
    Neutral,
    Happy,
    Angry,
    Sad,
    Doubt,
    Sleepy,
    Love,
    Nerdy,
    Cool,
    Stressed,
    Surprised,
    Count
};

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
// Petting uses kPetRainbowMs (2x longer, D-082).
constexpr uint32_t kRainbowMs    = 1800;
constexpr uint32_t kPetRainbowMs = 3600;
Frame renderRainbow(uint32_t t_ms, uint32_t duration_ms = kRainbowMs);

// One-shot cues. Found: yellow x2. Error: short red flashes for 4 s. LowBattery: quick orange x3.
// Touch: one white blink. SunFlash: crisp white glint for Cool shades.
enum class Cue : uint8_t { Found, Error, LowBattery, Touch, Cuddle, Interact, Wave, SunFlash };
uint32_t cueDurationMs(Cue c);
// While not interacting (Phase::Idle) only these cues may light the LEDs.
// Error and low battery always; attention/notification (Interact) outside sleep hours.
bool idleAllows(Cue c, bool night);
// Timer / reminder alarm while idle: outside sleep hours only.
bool idleAlarmAllowed(bool night);
Frame renderCue(Cue c, uint32_t t_ms);
constexpr uint32_t kFlashMs = 750;  // Found
Frame renderFlash(uint32_t t_ms);
// Timer / reminder alarm: white double blink, repeats until stopped.
constexpr uint32_t kSweepPeriodMs = 1400;
Frame renderSweep(uint32_t t_ms);  // white comet running back and forth on both sides (firmware update)
constexpr uint32_t kAlarmPeriodMs = 1200;
Frame renderAlarm(uint32_t t_ms);
// Interaction on: smooth mood-tinted pulse (defaults to calm blue for Neutral).
Frame renderInteract(uint32_t t_ms);
// D-091: tracking indicator. Object lock = green, face = white, all LEDs at 20% (51/255).
enum class Track : uint8_t { None, Face, Object };
Frame renderTrack(Track k);

// Scale a frame so its brightest channel is at most `ceiling`; dimmer frames keep their colour balance.
Frame capFrame(Frame f, uint8_t ceiling);
Frame renderInteract(Mood mood, uint32_t t_ms);
// Search: yellow breathing while the robot looks for a face.
Frame renderSearch(uint32_t t_ms);
// Standby: a very slow, soft blue pulse when nothing else is going on.
constexpr uint32_t kStandbyPeriodMs = 8000;
Frame renderStandby(uint32_t t_ms);

}  // namespace stackchan::leds
