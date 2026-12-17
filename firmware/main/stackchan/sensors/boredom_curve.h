// Boredom / sleepiness curve for prolonged quiet idle (daytime).
// Pure logic, host-testable.
#pragma once
#include <cstdint>

namespace stackchan::sensors {

constexpr uint32_t kBoredMellowMs = 3U * 60U * 1000U;  // 3 min -> mellow
constexpr uint32_t kBoredDrowsyMs = 8U * 60U * 1000U;  // 8 min -> drowsy

enum class BoredomLevel : uint8_t { Alert, Mellow, Drowsy };

struct BoredomState {
    BoredomLevel level;
    uint32_t     blinkIntervalMs;
    int          eyeWeight;  // 100 = wide open, 60 = half-lidded
};

inline BoredomState boredomAt(uint32_t nowMs, uint32_t lastInterestingMs)
{
    const uint32_t elapsed = nowMs >= lastInterestingMs ? (nowMs - lastInterestingMs) : 0;
    if (elapsed >= kBoredDrowsyMs) return {BoredomLevel::Drowsy, 11000, 60};
    if (elapsed >= kBoredMellowMs) return {BoredomLevel::Mellow, 8000, 82};
    return {BoredomLevel::Alert, 5200, 100};
}

}  // namespace stackchan::sensors
