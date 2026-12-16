// Double-talk gate: a barge-in counts only when the mic is clearly louder than the robot's own echo.
#include <stackchan/events/double_talk.h>
#include <cmath>
#include <cstdio>
#include <vector>

using stackchan::events::DoubleTalk;

static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s\n", m); fails++; } } while (0)

// One 10 ms stereo frame (mic, ref interleaved), sine-ish amplitudes.
static std::vector<int16_t> frame(int micAmp, int refAmp) {
    std::vector<int16_t> d;
    for (int i = 0; i < 160; i++) {
        const double s = std::sin(i * 0.3);
        d.push_back((int16_t)(micAmp * s));
        d.push_back((int16_t)(refAmp * s));
    }
    return d;
}

static void feed(DoubleTalk& g, int micAmp, int refAmp, int frames) {
    for (int i = 0; i < frames; i++) { auto f = frame(micAmp, refAmp); g.feed(f.data(), f.size()); }
}

int main() {
    {   // Echo alone: mic about as loud as the reference (measured 0.85 to 1.1).
        DoubleTalk g; feed(g, 1100, 1000, 50);
        CHECK(!g.userOverEcho(), "echo alone is not the user");
    }
    {   DoubleTalk g; feed(g, 1500, 1000, 50);
        CHECK(!g.userOverEcho(), "echo 3.5 dB hot is not the user");
    }
    {   // User talking over the robot: mic well above the reference.
        DoubleTalk g; feed(g, 3000, 1000, 50);
        CHECK(g.userOverEcho(), "mic 9.5 dB over ref is the user");
    }
    {   // Robot silent, user talks: no reference at all.
        DoubleTalk g; feed(g, 2000, 0, 50);
        CHECK(g.userOverEcho(), "voice with no reference is the user");
    }
    {   // Echo tail: ref stops, mic decays with it on the same smoothing.
        DoubleTalk g; feed(g, 1000, 1000, 50); feed(g, 0, 0, 5);
        CHECK(!g.userOverEcho(), "echo tail is not the user");
    }
    {   // Mono input: no reference channel, the gate stays open (old behaviour).
        DoubleTalk g; std::vector<int16_t> m(160, 500); g.feed(m.data(), m.size(), 1);
        CHECK(g.userOverEcho(), "mono input leaves the gate open");
    }
    {   // A short spike of the user's voice is smoothed, not instant.
        DoubleTalk g; feed(g, 1000, 1000, 50); feed(g, 4000, 1000, 1);
        CHECK(!g.userOverEcho(), "one 10 ms spike is not enough");
    }
    if (fails) return 1;
    std::printf("double_talk_test passed\n");
    return 0;
}
