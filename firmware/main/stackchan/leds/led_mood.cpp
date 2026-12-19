#include "led_mood.h"
#include <algorithm>
#include <cmath>

namespace stackchan::leds {

namespace {

constexpr float kPi = 3.14159265f;

// Base colour per mood, 0..255 each; scaled to kMaxLevel at the end.
Rgb baseColor(Mood m)
{
    switch (m) {
        case Mood::Happy:     return {255, 175, 20};   // warm golden amber
        case Mood::Angry:     return {255, 10, 0};     // crimson red
        case Mood::Sad:       return {25, 45, 230};    // deep indigo-blue
        case Mood::Doubt:     return {165, 38, 255};   // curious violet
        case Mood::Sleepy:    return {65, 45, 180};    // dim twilight lavender
        case Mood::Love:      return {255, 35, 115};   // warm pink (embarrassed / in love)
        case Mood::Nerdy:     return {15, 255, 65};    // bright matrix green
        case Mood::Cool:      return {0, 215, 255};    // sleek ice cyan
        case Mood::Stressed:  return {255, 90, 0};     // tense amber-orange
        case Mood::Surprised: return {50, 255, 215};   // electric turquoise
        default:              return {0, 50, 255};     // calm interaction blue
    }
}

float wave(uint32_t t_ms, float period_ms, float phase = 0.f)
{
    return 0.5f + 0.5f * std::sin(2.f * kPi * (static_cast<float>(t_ms) / period_ms) + phase);
}

// Brightness 0..1 for one LED, from phase, mood, strip position and time.
float intensity(const State& s, int pos, uint32_t t)
{
    switch (s.phase) {
        case Phase::Idle:
            return 0.f;
        case Phase::Listening:
            // Soft breathing; the mood tints it.
            return 0.25f + 0.75f * wave(t, s.mood == Mood::Sleepy ? 3200.f : 1400.f);
        case Phase::Thinking: {
            // A bright spot chases around the strip with a short tail.
            float head = std::fmod(static_cast<float>(t) / 120.f, static_cast<float>(kStripCount));
            float d    = head - static_cast<float>(pos);
            if (d < 0) d += kStripCount;
            return d < 3.f ? 1.f - d / 3.f * 0.85f : 0.08f;
        }
        default:
            break;
    }
    // Speaking: each mood has its own motion.
    switch (s.mood) {
        case Mood::Happy:
            // Bouncy: a fast pulse that ripples along the strip.
            return 0.3f + 0.7f * wave(t, 420.f, -static_cast<float>(pos) * 0.6f);
        case Mood::Angry:
            // Hard flicker.
            return ((t / 70 + static_cast<uint32_t>(pos)) % 3 == 0) ? 0.35f : 1.f;
        case Mood::Sad:
            return 0.15f + 0.45f * wave(t, 2600.f);
        case Mood::Doubt:
            // Alternating pairs.
            return (((t / 350) + static_cast<uint32_t>(pos)) % 2 == 0) ? 1.f : 0.2f;
        case Mood::Sleepy:
            return 0.1f + 0.35f * wave(t, 3600.f);
        default:
            return 0.3f + 0.7f * wave(t, 700.f);
    }
}

uint8_t scale(uint8_t base, float k)
{
    float v = static_cast<float>(base) / 255.f * static_cast<float>(kMaxLevel) * k;
    if (v < 0.f) v = 0.f;
    if (v > kMaxLevel) v = kMaxLevel;
    return static_cast<uint8_t>(v + 0.5f);
}

}  // namespace

Frame render(const State& s, uint32_t t_ms)
{
    Frame f;
    Rgb c = baseColor(s.mood);
    for (int i = 0; i < kStripCount; i++) {
        float k = intensity(s, i, t_ms);
        Rgb out{scale(c.r, k), scale(c.g, k), scale(c.b, k)};
        f.led[i]               = out;
        f.led[i + kStripCount] = out;
    }
    return f;
}

Frame renderBattery(const Battery& b, uint32_t since_change_ms, uint32_t t_ms)
{
    constexpr uint8_t kLowPct  = 15;
    Frame f;
    auto fill = [&](uint8_t r, uint8_t g, uint8_t bl) {
        for (auto& c : f.led) c = Rgb{r, g, bl};
    };
    if (b.charging) return f;  // charging is silent: LEDs are strictly off when idle
    if (b.level <= kLowPct) {
        // Quick orange triple blink every 20 s.
        const uint32_t p = t_ms % 20000;
        if (p < cueDurationMs(Cue::LowBattery)) return renderCue(Cue::LowBattery, p);
    }
    return f;
}

bool idleAllows(Cue c, bool night)
{
    return c == Cue::Error || c == Cue::LowBattery || (c == Cue::Interact && !night);
}

bool idleAlarmAllowed(bool night)
{
    return !night;
}

Frame renderRainbow(uint32_t t_ms, uint32_t duration_ms)
{
    Frame f;
    if (duration_ms == 0 || t_ms >= duration_ms) return f;
    // Fade in and out so it starts and ends soft.
    float env = 1.0f;
    if (t_ms < 200) env = t_ms / 200.0f;
    else if (t_ms > duration_ms - 400) env = (duration_ms - t_ms) / 400.0f;
    for (int i = 0; i < kLedCount; i++) {
        const int pos = i % kStripCount;  // mirrored strips
        float h = std::fmod(pos / (float)kStripCount + t_ms / 900.0f, 1.0f) * 6.0f;
        const int sec = (int)h;
        const float x = h - sec;
        float r = 0, g = 0, b = 0;
        switch (sec % 6) {
            case 0: r = 1; g = x; break;
            case 1: r = 1 - x; g = 1; break;
            case 2: g = 1; b = x; break;
            case 3: g = 1 - x; b = 1; break;
            case 4: r = x; b = 1; break;
            default: r = 1; b = 1 - x; break;
        }
        const float k = env * kMaxLevel;
        f.led[i] = {(uint8_t)(r * k), (uint8_t)(g * k), (uint8_t)(b * k)};
    }
    return f;
}

static Frame fillFrame(uint8_t r, uint8_t g, uint8_t b)
{
    Frame f;
    for (auto& c : f.led) c = Rgb{r, g, b};
    return f;
}

static Frame tinted(float w, float r, float g, float b)
{
    if (w < 0) w = 0;
    if (w > 1) w = 1;
    return fillFrame(uint8_t(kMaxLevel * w * r), uint8_t(kMaxLevel * w * g), uint8_t(kMaxLevel * w * b));
}

static Frame yellow(float w) { return tinted(w, 1.0f, 0.7f, 0.0f); }

// n bursts of burst_ms with equal gaps; a soft sine inside each burst.
static float bursts(uint32_t t, uint32_t burst_ms, int n)
{
    if (t >= 2 * burst_ms * n) return 0;
    const uint32_t p = t % (2 * burst_ms);
    if (p >= burst_ms) return 0;
    return std::sin(kPi * p / (float)burst_ms);
}

static constexpr uint32_t kCuddleFadeMs = 700, kCuddleHoldMs = 1000;

uint32_t cueDurationMs(Cue c)
{
    switch (c) {
        case Cue::Found:      return 750;
        case Cue::Error:      return 4000;  // short red flashes for 4 s (D-082)
        case Cue::LowBattery: return 720;
        case Cue::Touch:      return 200;
        case Cue::Interact:   return 600;
        case Cue::Wave:       return 600;
        case Cue::SunFlash:   return 320;   // crisp white sun-glint for Cool shades (D-082)
        case Cue::Cuddle:     return kCuddleFadeMs * 2 + kCuddleHoldMs;
    }
    return 0;
}

Frame renderCue(Cue c, uint32_t t)
{
    switch (c) {
        case Cue::Found:      return tinted(bursts(t, 250, 2), 1.0f, 0.7f, 0.0f);
        case Cue::Error:      return tinted(bursts(t, 200, 10), 1.0f, 0.0f, 0.0f);
        case Cue::LowBattery: return tinted(bursts(t, 120, 3), 1.0f, 0.4f, 0.0f);
        case Cue::Interact:   return tinted(bursts(t, 150, 2), 0.0f, 0.2f, 1.0f);
        case Cue::Wave:       return tinted(bursts(t, 150, 2), 1.0f, 1.0f, 1.0f);
        case Cue::Touch:      return tinted(0.6f * bursts(t, 200, 1), 1.0f, 1.0f, 1.0f);
        case Cue::SunFlash: {  // fast sharp peak at 60 ms, smooth glint decay to 320 ms
            if (t >= 320) return Frame{};
            float w = (t < 60) ? (t / 60.0f) : (1.0f - (t - 60) / 260.0f);
            w = w * w;  // crisp glint curve
            return tinted(w, 1.0f, 1.0f, 1.0f);
        }
        case Cue::Cuddle: {  // dark pink: fade in, hold, fade out
            float w = 0;
            if (t < kCuddleFadeMs) w = t / (float)kCuddleFadeMs;
            else if (t < kCuddleFadeMs + kCuddleHoldMs) w = 1;
            else if (t < cueDurationMs(Cue::Cuddle)) w = (cueDurationMs(Cue::Cuddle) - t) / (float)kCuddleFadeMs;
            return tinted(w, 1.0f, 0.04f, 0.22f);
        }
    }
    return Frame{};
}

Frame renderSweep(uint32_t t_ms)
{
    // Comet position bounces 0..5 and back; a short tail behind it. Same spot on both sides.
    const int n    = kLedCount / 2;
    const float ph = (t_ms % kSweepPeriodMs) / (float)kSweepPeriodMs;
    const float x  = (ph < 0.5f ? ph * 2 : 2 - ph * 2) * (n - 1);
    Frame f{};
    for (int i = 0; i < n; i++) {
        float w = 1.0f - std::fabs(i - x) / 1.6f;
        if (w <= 0) continue;
        Frame one = tinted(w, 1.0f, 1.0f, 1.0f);
        f.led[i]     = one.led[0];
        f.led[i + n] = one.led[0];
    }
    return f;
}

Frame renderFlash(uint32_t t_ms) { return renderCue(Cue::Found, t_ms); }

Frame renderAlarm(uint32_t t_ms)
{
    return tinted(bursts(t_ms % kAlarmPeriodMs, 200, 2), 1.0f, 1.0f, 1.0f);
}

Frame renderInteract(Mood mood, uint32_t t_ms)
{
    uint32_t period = 4000;  // 15 slow breaths/min default
    switch (mood) {
        case Mood::Angry:     period = 1800; break;
        case Mood::Stressed:  period = 1600; break;
        case Mood::Surprised: period = 2200; break;
        case Mood::Sad:       period = 5000; break;
        case Mood::Sleepy:    period = 5500; break;
        default:              period = 4000; break;
    }
    const float w = 0.5f - 0.5f * std::cos(2.0f * kPi * (t_ms % period) / (float)period);
    const float s = w * w * (3.0f - 2.0f * w);  // smoothstep easing
    const Rgb c   = baseColor(mood);
    return tinted(0.10f + 0.90f * s, c.r / 255.0f, c.g / 255.0f, c.b / 255.0f);
}

Frame renderInteract(uint32_t t_ms)
{
    return renderInteract(Mood::Neutral, t_ms);
}

Frame renderSearch(uint32_t t_ms)
{
    const float w = 0.5f - 0.5f * std::cos(2.0f * kPi * (t_ms % 1400) / 1400.0f);
    return yellow(0.05f + 0.75f * w);
}

Frame renderStandby(uint32_t t_ms)
{
    const float w = 0.5f - 0.5f * std::cos(2.0f * kPi * (t_ms % kStandbyPeriodMs) / (float)kStandbyPeriodMs);
    return fillFrame(0, 0, uint8_t(2 + 28 * w));
}

Frame renderTrack(Track k)
{
    constexpr uint8_t kTrackLevel = 51;  // 20% of 255
    if (k == Track::Object) return fillFrame(0, kTrackLevel, 0);
    if (k == Track::Face) return fillFrame(kTrackLevel, kTrackLevel, kTrackLevel);
    return Frame{};
}

Frame capFrame(Frame f, uint8_t ceiling)
{
    uint8_t peak = 0;
    for (const auto& c : f.led) peak = std::max({peak, c.r, c.g, c.b});
    if (peak <= ceiling) return f;
    for (auto& c : f.led) {
        c.r = uint8_t(c.r * ceiling / peak);
        c.g = uint8_t(c.g * ceiling / peak);
        c.b = uint8_t(c.b * ceiling / peak);
    }
    return f;
}

}  // namespace stackchan::leds
