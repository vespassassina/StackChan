// Standby ("looks alive") tuning, adjustable at run time (the agent can change it over MCP).
// Pure and header-only so the host tests cover it.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace stackchan {

enum class IdleAction : uint8_t { Look, Drift, Glance, Home, LookAround, Gesture, Face };

struct IdleParams {
    bool enabled = true;
    float pace   = 1.0f;  // interval multiplier inverse: 2 = twice as often, 0.5 = half as often
    // Relative weights, 0 switches that action off. Defaults reproduce the shipped mix.
    int look = 34, drift = 18, glance = 8, home = 6, lookAround = 12, gesture = 12, face = 10;
};

constexpr float kPaceMin = 0.25f, kPaceMax = 4.0f;

inline float clampPace(float p) { return std::clamp(p, kPaceMin, kPaceMax); }
inline int clampWeight(int w) { return std::clamp(w, 0, 100); }

// "on"/"true" enables, "off"/"false" disables, anything else (empty) leaves it. A call that only changes the
// pace must not switch standby back on.
inline void applyEnabledArg(IdleParams& p, const std::string& v)
{
    if (v == "on" || v == "true") p.enabled = true;
    else if (v == "off" || v == "false") p.enabled = false;
}

// roll in [0, 1): picks an action by weight. All weights zero: Look (always safe).
inline IdleAction pickIdleAction(const IdleParams& p, float roll)
{
    const int w[] = {p.look, p.drift, p.glance, p.home, p.lookAround, p.gesture, p.face};
    int total     = 0;
    for (int v : w) total += std::max(0, v);
    if (total <= 0) return IdleAction::Look;
    float x = roll * total;
    for (int i = 0; i < 7; ++i) {
        const int v = std::max(0, w[i]);
        if (x < v) return static_cast<IdleAction>(i);
        x -= v;
    }
    return IdleAction::Face;
}

// Interval after applying the pace; never below 2 s so it cannot fidget.
inline uint32_t scaledInterval(uint32_t base_ms, float pace)
{
    const float ms = static_cast<float>(base_ms) / clampPace(pace);
    return static_cast<uint32_t>(std::max(2000.0f, ms));
}

// Shared by the modifier (reads) and the MCP tool (writes). Copies under a mutex.
namespace detail {
inline std::mutex& idleMutex() { static std::mutex m; return m; }
inline IdleParams& idleStore() { static IdleParams p; return p; }
}  // namespace detail
inline IdleParams idleParams()
{
    std::lock_guard<std::mutex> l(detail::idleMutex());
    return detail::idleStore();
}
inline void setIdleParams(const IdleParams& p)
{
    std::lock_guard<std::mutex> l(detail::idleMutex());
    detail::idleStore() = p;
}

}  // namespace stackchan
