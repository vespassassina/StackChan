#include "doa.h"
#include <cmath>

namespace stackchan::tracking {

float doaDegrees(float delaySeconds, float micSpacingMeters)
{
    if (micSpacingMeters <= 0.0f) return 0.0f;
    constexpr float kSpeedOfSound = 343.0f;
    float s = delaySeconds * kSpeedOfSound / micSpacingMeters;
    if (s > 1.0f) s = 1.0f;
    if (s < -1.0f) s = -1.0f;
    return std::asin(s) * 180.0f / 3.14159265f;
}

int bestLagSamples(const float* a, const float* b, size_t n, int maxLag)
{
    int best = 0;
    float bestScore = -1e30f;
    for (int lag = -maxLag; lag <= maxLag; ++lag) {
        float score = 0.0f;
        for (int i = 0; i < static_cast<int>(n); ++i) {
            const int j = i + lag;
            if (j >= 0 && j < static_cast<int>(n)) score += a[i] * b[j];
        }
        if (score > bestScore) {
            bestScore = score;
            best = lag;
        }
    }
    return best;
}

}  // namespace stackchan::tracking
