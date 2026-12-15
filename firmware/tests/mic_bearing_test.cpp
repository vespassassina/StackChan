#include <stackchan/tracking/mic_bearing.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace stackchan::tracking;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

// Deterministic noise; ch1 = ch0 delayed by `delay` samples (delay>0: ch1 hears it later).
static std::vector<int16_t> stereo(int frames, int delay, int amp, bool ch1Silent = false)
{
    std::vector<int> n(frames + 16);
    unsigned s = 12345;
    for (auto& v : n) { s = s * 1664525u + 1013904223u; v = (int)((s >> 16) % (2 * amp)) - amp; }
    std::vector<int16_t> out(frames * 2);
    for (int i = 0; i < frames; ++i) {
        out[2 * i]     = (int16_t)n[i + 8];
        out[2 * i + 1] = ch1Silent ? 0 : (int16_t)n[i + 8 - delay];
    }
    return out;
}

int main()
{
    const float d = 0.06f;
    {   // ch1 later by 2 samples at 24 kHz: source on the ch0 side -> positive angle
        auto x = stereo(1024, 2, 4000);
        auto w = analyzeMicWindow(x.data(), 1024, 2, 24000, d);
        CHECK(w.valid);
        CHECK(w.lagSamples == 2);
        CHECK(w.angleDeg > 5.0f && w.angleDeg < 60.0f);
    }
    {   // mirrored
        auto x = stereo(1024, -2, 4000);
        auto w = analyzeMicWindow(x.data(), 1024, 2, 24000, d);
        CHECK(w.valid && w.lagSamples == -2 && w.angleDeg < -5.0f);
    }
    {   // no delay: straight ahead
        auto x = stereo(1024, 0, 4000);
        auto w = analyzeMicWindow(x.data(), 1024, 2, 24000, d);
        CHECK(w.valid && std::fabs(w.angleDeg) < 0.01f);
    }
    {   // quiet room: nothing to say
        auto x = stereo(1024, 2, 20);
        CHECK(!analyzeMicWindow(x.data(), 1024, 2, 24000, d).valid);
    }
    {   // second channel silent (it is a speaker reference, not a mic): never valid
        auto x = stereo(1024, 2, 4000, true);
        CHECK(!analyzeMicWindow(x.data(), 1024, 2, 24000, d).valid);
    }
    {   // uncorrelated channels (noise in each): invalid
        auto a = stereo(1024, 0, 4000);
        auto b = stereo(1024, 0, 4000);
        for (int i = 0; i < 1024; ++i) a[2 * i + 1] = (int16_t)(b[2 * i] / 2 + (i * 7919 % 2000) - 1000);
        // channel 1 built from different content
        std::vector<int16_t> c(2048);
        unsigned s = 99;
        for (int i = 0; i < 1024; ++i) {
            s = s * 1664525u + 1013904223u; c[2 * i] = (int16_t)((int)((s >> 16) % 8000) - 4000);
            s = s * 1664525u + 1013904223u; c[2 * i + 1] = (int16_t)((int)((s >> 16) % 8000) - 4000);
        }
        CHECK(!analyzeMicWindow(c.data(), 1024, 2, 24000, d).valid);
    }
    {   // mono input: invalid, no crash
        std::vector<int16_t> m(1024, 5000);
        CHECK(!analyzeMicWindow(m.data(), 1024, 1, 24000, d).valid);
        CHECK(!analyzeMicWindow(nullptr, 0, 2, 24000, d).valid);
    }
    {   // accumulator: median of recent valid angles, needs 3, forgets old ones
        BearingAccumulator acc;
        float a;
        CHECK(!acc.recent(1000, 600, a));
        MicWindow w{}; w.valid = true;
        w.angleDeg = 10; acc.push(w, 100);
        w.angleDeg = 50; acc.push(w, 200);
        CHECK(!acc.recent(300, 600, a));          // only 2
        w.angleDeg = 12; acc.push(w, 300);
        CHECK(acc.recent(400, 600, a) && std::fabs(a - 12.0f) < 0.01f);  // median, outlier ignored
        CHECK(!acc.recent(5000, 600, a));         // stale
        w.valid = false; w.angleDeg = -80;
        for (int i = 0; i < 10; ++i) acc.push(w, 6000 + i);
        CHECK(!acc.recent(6100, 600, a));         // invalid windows never count
    }
    std::puts("mic_bearing ok");
    return 0;
}
