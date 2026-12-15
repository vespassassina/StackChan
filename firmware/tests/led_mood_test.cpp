#include <cassert>
#include <cstdio>
#include <stackchan/leds/led_mood.h>

using namespace stackchan::leds;

static int brightness(const Rgb& c) { return c.r + c.g + c.b; }

static int total(const Frame& f)
{
    int s = 0;
    for (auto& c : f.led) s += brightness(c);
    return s;
}

int main()
{
    // Idle is dark: LEDs are only on during an interaction.
    for (uint32_t t = 0; t < 5000; t += 37) {
        Frame f = render({Phase::Idle, Mood::Happy}, t);
        assert(total(f) == 0);
    }

    // Both strips (6 + 6) light up while listening, symmetrically.
    {
        Frame f = render({Phase::Listening, Mood::Neutral}, 300);
        for (int i = 0; i < 6; i++) {
            assert(brightness(f.led[i]) > 0);
            assert(f.led[i].r == f.led[i + 6].r && f.led[i].g == f.led[i + 6].g && f.led[i].b == f.led[i + 6].b);
        }
    }

    // Moods have distinct hues.
    {
        auto hue = [](Mood m) { return render({Phase::Speaking, m}, 0); };
        Frame happy = hue(Mood::Happy), angry = hue(Mood::Angry), sad = hue(Mood::Sad);
        // Angry is red dominant, sad is blue dominant, happy is warm (red+green over blue).
        uint32_t t = 0;
        for (; t < 2000; t += 10) {  // find a lit frame for each (pulses can be dim at t=0)
            happy = render({Phase::Speaking, Mood::Happy}, t);
            angry = render({Phase::Speaking, Mood::Angry}, t);
            sad   = render({Phase::Speaking, Mood::Sad}, t);
            if (brightness(happy.led[0]) > 20 && brightness(angry.led[0]) > 20 && brightness(sad.led[0]) > 20) break;
        }
        assert(angry.led[0].r > angry.led[0].g * 3 && angry.led[0].r > angry.led[0].b * 3);
        assert(sad.led[0].b > sad.led[0].r * 2);
        assert(happy.led[0].r > happy.led[0].b && happy.led[0].g > happy.led[0].b);
    }

    // Animation moves: frames differ over time while speaking.
    {
        bool differs = false;
        Frame a = render({Phase::Speaking, Mood::Happy}, 0);
        for (uint32_t t = 40; t < 1000; t += 40) {
            Frame b = render({Phase::Speaking, Mood::Happy}, t);
            if (total(a) != total(b)) differs = true;
        }
        assert(differs);
    }

    // Thinking is a chase: lit LED position changes.
    {
        auto peak = [](const Frame& f) {
            int best = 0;
            for (int i = 1; i < 6; i++) if (brightness(f.led[i]) > brightness(f.led[best])) best = i;
            return best;
        };
        int first = peak(render({Phase::Thinking, Mood::Neutral}, 0));
        bool moved = false;
        for (uint32_t t = 50; t < 1500; t += 50)
            if (peak(render({Phase::Thinking, Mood::Neutral}, t)) != first) moved = true;
        assert(moved);
    }

    // Safety: never brighter than the cap, any phase, mood, time.
    for (int p = 0; p < (int)Phase::Count; p++)
        for (int m = 0; m < (int)Mood::Count; m++)
            for (uint32_t t = 0; t < 6000; t += 23) {
                Frame f = render({(Phase)p, (Mood)m}, t);
                for (auto& c : f.led) assert(c.r <= kMaxLevel && c.g <= kMaxLevel && c.b <= kMaxLevel);
            }

    std::puts("led_mood_test ok");
    return 0;
}
