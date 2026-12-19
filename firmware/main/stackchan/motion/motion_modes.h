// Per-mode servo limits (D-105). One table, read by every servo each tick, edited from the web setup.
// Units for callers: deg/s and deg/s^2. The limiter wants 0.1 deg, so limitFor() multiplies by 10.
#pragma once
#include <atomic>
#include <cstdint>

namespace stackchan::motion {

enum class Mode : uint8_t { Idle, Talk, Face, Object, Search, Count };
inline constexpr int kModeCount = static_cast<int>(Mode::Count);

struct ModeLimit {
    int speed;  // deg/s
    int accel;  // deg/s^2
};

inline constexpr int kSpeedMin = 10, kSpeedMax = 300, kAccelMin = 10, kAccelMax = 2000;

// Idle, talk and search keep the D-056 values (35/35): the head touch pads hear the servos.
inline constexpr ModeLimit kDefaultLimits[kModeCount] = {{35, 35}, {35, 35}, {70, 300}, {120, 600}, {35, 35}};

inline int clampLimit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Priority: a tracking lock beats talk (the head follows you while you speak); search beats idle.
inline Mode deriveMode(bool objectTrack, bool faceTrack, bool talking, bool searching)
{
    if (objectTrack) return Mode::Object;
    if (faceTrack) return Mode::Face;
    if (talking) return Mode::Talk;
    if (searching) return Mode::Search;
    return Mode::Idle;
}

namespace detail {
inline std::atomic<int> g_speed[kModeCount] = {35, 35, 70, 120, 35};
inline std::atomic<int> g_accel[kModeCount] = {35, 35, 300, 600, 35};
}  // namespace detail

inline ModeLimit limitOf(Mode m)
{
    int i = static_cast<int>(m);
    return {detail::g_speed[i].load(std::memory_order_relaxed), detail::g_accel[i].load(std::memory_order_relaxed)};
}

inline void setLimit(Mode m, ModeLimit l)
{
    int i = static_cast<int>(m);
    detail::g_speed[i].store(clampLimit(l.speed, kSpeedMin, kSpeedMax), std::memory_order_relaxed);
    detail::g_accel[i].store(clampLimit(l.accel, kAccelMin, kAccelMax), std::memory_order_relaxed);
}

inline std::atomic<uint8_t> g_activeMode{0};  // set by Servo each tick; read by the web setup for display

}  // namespace stackchan::motion
