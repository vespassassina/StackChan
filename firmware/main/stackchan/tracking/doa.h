#pragma once
#include <cstddef>

namespace stackchan::tracking {

// Direction of a sound from the arrival-time difference of two microphones (U6).
// delaySeconds > 0: the right mic heard it later, so the source is on the left (positive angle).
// Returns degrees in -90..90, 0 for a bad spacing. Impossible delays clamp to +-90.
float doaDegrees(float delaySeconds, float micSpacingMeters);

// Lag in samples (-maxLag..maxLag) where b best matches a; positive: b lags a.
int bestLagSamples(const float* a, const float* b, size_t n, int maxLag);

}  // namespace stackchan::tracking
