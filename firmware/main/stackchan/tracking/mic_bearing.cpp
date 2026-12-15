#include "mic_bearing.h"
#include "doa.h"
#include <algorithm>
#include <cmath>

namespace stackchan::tracking {

namespace {
constexpr float kMinRms  = 300.0f;  // of 32768; a voice at arm's length is well above
constexpr float kMinCorr = 0.35f;
constexpr int   kMaxFrames = 2048;
}  // namespace

MicWindow analyzeMicWindow(const int16_t* x, size_t frames, int channels, int sampleRate, float spacing)
{
    MicWindow w{};
    if (!x || channels < 2 || frames < 64 || sampleRate <= 0 || spacing <= 0.0f) return w;
    const size_t n = std::min<size_t>(frames, kMaxFrames);

    // No heap: this runs on the audio task and internal RAM is nearly full.
    double ma = 0, mb = 0, ea = 0, eb = 0;
    for (size_t i = 0; i < n; ++i) { ma += x[i * channels]; mb += x[i * channels + 1]; }
    ma /= n; mb /= n;  // remove DC
    for (size_t i = 0; i < n; ++i) {
        const double a = x[i * channels] - ma, b = x[i * channels + 1] - mb;
        ea += a * a;
        eb += b * b;
    }
    w.rms0 = (float)std::sqrt(ea / n);
    w.rms1 = (float)std::sqrt(eb / n);
    if (w.rms0 < kMinRms || w.rms1 < kMinRms) return w;

    // Only physically possible lags: spacing / c * rate, plus one for rounding.
    const int maxLag = std::max(1, (int)std::ceil(spacing / 343.0f * sampleRate) + 1);
    double best = -1e300;
    for (int lag = -maxLag; lag <= maxLag; ++lag) {
        double dot = 0;
        for (int i = 0; i < (int)n; ++i) {
            const int j = i + lag;
            if (j >= 0 && j < (int)n) dot += (x[i * channels] - ma) * (x[j * channels + 1] - mb);
        }
        if (dot > best) { best = dot; w.lagSamples = lag; }
    }
    w.corr     = (float)(best / std::sqrt(ea * eb));
    w.angleDeg = doaDegrees((float)w.lagSamples / (float)sampleRate, spacing);
    w.valid    = w.corr >= kMinCorr;
    return w;
}

void BearingAccumulator::push(const MicWindow& w, int64_t nowMs)
{
    angle_[head_] = w.angleDeg;
    at_[head_]    = nowMs;
    ok_[head_]    = w.valid;
    head_         = (head_ + 1) % kN;
}

bool BearingAccumulator::recent(int64_t nowMs, int64_t spanMs, float& out) const
{
    float v[kN];
    int   c = 0;
    for (int i = 0; i < kN; ++i)
        if (ok_[i] && nowMs - at_[i] <= spanMs && nowMs >= at_[i]) v[c++] = angle_[i];
    if (c < 3) return false;
    std::sort(v, v + c);
    out = v[c / 2];
    return true;
}

}  // namespace stackchan::tracking
