#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstring>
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

    // Battery overlay (shown only while idle).
    {
        auto lit = [](const Frame& f) { int n = 0; for (auto& c : f.led) n += brightness(c) > 0; return n; };
        // Healthy and unplugged: dark.
        assert(lit(renderBattery({80, false}, 60000, 1000)) == 0);
        // Charging never lights the LEDs: strictly off unless low battery or error.
        for (uint32_t since : {0u, 1000u, 20000u})
            for (uint8_t lv : {5, 50, 100}) assert(lit(renderBattery({lv, true}, since, 700)) == 0);
        // Low and unplugged: red pulse that comes and goes.
        bool on = false, off = false;
        for (uint32_t t = 0; t < 12000; t += 50) {
            Frame f = renderBattery({10, false}, 60000, t);
            if (lit(f) > 0) {
                on = true;
                for (auto& x : f.led) assert(x.r >= x.g && x.r >= x.b);
            } else {
                off = true;
            }
        }
        assert(on && off);
        // Low but charging is not an alarm.
        for (uint32_t t = 0; t < 12000; t += 50) {
            Frame f = renderBattery({10, true}, 60000, t);
            for (auto& x : f.led) assert(x.r <= x.g);
        }
        // Brightness cap holds everywhere.
        for (int lv = 0; lv <= 100; lv += 5)
            for (int ch = 0; ch < 2; ch++)
                for (uint32_t since = 0; since < 30000; since += 997)
                    for (uint32_t t = 0; t < 12000; t += 101) {
                        Frame f = renderBattery({(uint8_t)lv, (bool)ch}, since, t);
                        for (auto& x : f.led) assert(x.r <= kMaxLevel && x.g <= kMaxLevel && x.b <= kMaxLevel);
                    }
    }

    // When not interacting only low battery and error may light the LEDs.
    {
        for (bool night : {false, true}) assert(idleAllows(Cue::Error, night) && idleAllows(Cue::LowBattery, night));
        for (bool night : {false, true})
            for (Cue c : {Cue::Found, Cue::Touch, Cue::Cuddle, Cue::Wave}) assert(!idleAllows(c, night));
        // Attention / notification (Interact) and timer alarms: daytime only.
        assert(idleAllows(Cue::Interact, false) && !idleAllows(Cue::Interact, true));
        assert(idleAlarmAllowed(false) && !idleAlarmAllowed(true));
    }

    // Rainbow greeting: colours differ along the strip, move over time, stay capped, end dark.
    {
        Frame a = renderRainbow(400), b = renderRainbow(700);
        bool differs = false, moved = false;
        for (int i = 1; i < kStripCount; i++)
            if (a.led[i].r != a.led[0].r || a.led[i].g != a.led[0].g || a.led[i].b != a.led[0].b) differs = true;
        for (int i = 0; i < kLedCount; i++)
            if (a.led[i].r != b.led[i].r || a.led[i].g != b.led[i].g || a.led[i].b != b.led[i].b) moved = true;
        assert(differs && moved);
        for (uint32_t t = 0; t < kRainbowMs; t += 37) {
            Frame f = renderRainbow(t);
            for (auto& x : f.led) assert(x.r <= kMaxLevel && x.g <= kMaxLevel && x.b <= kMaxLevel);
        }
        Frame e = renderRainbow(kRainbowMs + 10);
        for (auto& x : e.led) assert(x.r == 0 && x.g == 0 && x.b == 0);
    }

    // Face cues: yellow double flash, yellow search pulse, slow blue standby pulse.
    {
        auto lit = [](const Frame& f) { int m = 0; for (auto& x : f.led) m = std::max<int>(m, std::max({x.r, x.g, x.b})); return m; };
        // Flash: two bursts with a dark gap, then dark; yellow (r~g, no blue); capped.
        assert(lit(renderFlash(100)) > 20);
        assert(lit(renderFlash(kFlashMs / 2)) == 0);
        assert(lit(renderFlash(kFlashMs - 100)) > 20);
        assert(lit(renderFlash(kFlashMs + 10)) == 0);
        for (uint32_t t = 0; t < kFlashMs; t += 13) {
            Frame f = renderFlash(t);
            for (auto& x : f.led) assert(x.r <= kMaxLevel && x.g <= kMaxLevel && x.b == 0 && x.g * 10 >= x.r * 6);
        }
        // Search pulse: breathes (varies over its period), yellow, never fully dark at the peak.
        int lo = 255, hi = 0;
        for (uint32_t t = 0; t < 1600; t += 20) {
            Frame f = renderSearch(t);
            int v = lit(f);
            lo = std::min(lo, v); hi = std::max(hi, v);
            assert(f.led[0].b == 0 && f.led[0].r <= kMaxLevel);
        }
        assert(hi > 40 && lo < hi / 3);
        // Standby: blue only, very slow (frame at t and t+100ms nearly equal), soft.
        lo = 255; hi = 0;
        for (uint32_t t = 0; t < kStandbyPeriodMs; t += 50) {
            Frame f = renderStandby(t);
            assert(f.led[0].r == 0 && f.led[0].g == 0);
            int v = f.led[0].b;
            lo = std::min(lo, v); hi = std::max(hi, v);
            assert(v <= 40);
        }
        assert(hi >= 20 && lo <= 4);
        assert(std::abs(renderStandby(1000).led[0].b - renderStandby(1100).led[0].b) <= 2);
    }

    // One-shot cues: error red x2, low-battery orange x3 quick, touch white blink; alarm white repeats.
    {
        auto peak = [](const Frame& f) { Rgb best{}; int m = -1; for (auto& x : f.led) { int v = x.r + x.g + x.b; if (v > m) { m = v; best = x; } } return best; };
        auto bright = [&](Cue c, uint32_t t) { Rgb x = peak(renderCue(c, t)); return x.r + x.g + x.b; };
        for (Cue c : {Cue::Found, Cue::Error, Cue::LowBattery, Cue::Touch, Cue::Cuddle, Cue::Interact, Cue::Wave, Cue::SunFlash}) {
            assert(cueDurationMs(c) > 0);
            assert(bright(c, cueDurationMs(c) + 5) == 0);          // ends dark
            bool any = false;
            for (uint32_t t = 0; t < cueDurationMs(c); t += 7) {
                Frame f = renderCue(c, t);
                for (auto& x : f.led) assert(x.r <= kMaxLevel && x.g <= kMaxLevel && x.b <= kMaxLevel);
                any = any || bright(c, t) > 20;
            }
            assert(any);
        }
        Rgb e = peak(renderCue(Cue::Error, 100));
        assert(e.r > 20 && e.g == 0 && e.b == 0);
        Rgb o = peak(renderCue(Cue::LowBattery, 50));
        assert(o.r > 20 && o.g > 0 && o.g < o.r && o.b == 0);
        Rgb w = peak(renderCue(Cue::Touch, 75));
        assert(w.r > 20 && w.r == w.g && w.g == w.b);
        // Interact: blue only, a pulse that never goes fully dark; Wave: white.
        Rgb bl = peak(renderCue(Cue::Interact, 75));
        assert(bl.b > 20 && bl.r == 0 && bl.b > bl.g);
        Rgb wv = peak(renderCue(Cue::Wave, 75));
        assert(wv.r > 20 && wv.r == wv.g && wv.g == wv.b);
        for (uint32_t t = 0; t < 3200; t += 40) {
            Rgb x = peak(renderInteract(t));
            assert(x.b > 5 && x.r == 0 && x.b >= x.g);
        }
        // Cuddle: dark pink, fades in, holds ~1 s, fades out.
        Rgb p = peak(renderCue(Cue::Cuddle, 900));
        assert(p.r > 20 && p.b > 0 && p.g < p.b && p.b < p.r);
        assert(bright(Cue::Cuddle, 100) < bright(Cue::Cuddle, 900));
        assert(bright(Cue::Cuddle, 900) == bright(Cue::Cuddle, 1500));
        assert(bright(Cue::Cuddle, cueDurationMs(Cue::Cuddle) - 100) < bright(Cue::Cuddle, 1500));
        // Sweep: white on both sides, moves, symmetric.
        {
            Frame a = renderSweep(0), b = renderSweep(kSweepPeriodMs / 2);
            assert(a.led[0].r > 0 && a.led[6].r == a.led[0].r && a.led[0].r == a.led[0].g);
            assert(b.led[5].r > 0 && b.led[11].r == b.led[5].r && b.led[0].r == 0);
        }
        // Low battery cue is quick: three blinks inside the first second.
        int blinks = 0; bool was = false;
        for (uint32_t t = 0; t < cueDurationMs(Cue::LowBattery); t += 10) { bool on = bright(Cue::LowBattery, t) > 20; if (on && !was) blinks++; was = on; }
        assert(blinks == 3 && cueDurationMs(Cue::LowBattery) <= 1000);
        // Alarm: white, repeating, goes dark between blinks, same at t and t+period.
        bool on = false, off = false;
        for (uint32_t t = 0; t < 2400; t += 20) {
            Rgb x = peak(renderAlarm(t));
            assert(x.r == x.g && x.g == x.b);
            (x.r > 20 ? on : off) = true;
        }
        assert(on && off);
        assert(peak(renderAlarm(100)).r == peak(renderAlarm(100 + kAlarmPeriodMs)).r);

        // D-082: 2x pet rainbow (3600 ms), 4 s red error flashes, white SunFlash, emotion-coloured interact pulses.
        assert(kPetRainbowMs == kRainbowMs * 2);
        assert(total(renderRainbow(kRainbowMs + 200, kPetRainbowMs)) > 0);
        assert(total(renderRainbow(kPetRainbowMs + 10, kPetRainbowMs)) == 0);
        assert(cueDurationMs(Cue::Error) == 4000);
        assert(peak(renderCue(Cue::Error, 3700)).r > 20 && peak(renderCue(Cue::Error, 3700)).g == 0);
        Rgb sf = peak(renderCue(Cue::SunFlash, 60));
        assert(sf.r > 40 && sf.r == sf.g && sf.g == sf.b);
        assert(total(renderCue(Cue::SunFlash, 330)) == 0);
        // Emotion interaction pulses: Angry=red, Love=pink, Nerdy=green, Cool=cyan, Stressed=orange.
        Rgb ang = peak(renderInteract(Mood::Angry, 900));
        assert(ang.r > 40 && ang.r > ang.g * 4 && ang.r > ang.b * 4);
        Rgb lov = peak(renderInteract(Mood::Love, 2000));
        assert(lov.r > 40 && lov.b > lov.g && lov.r > lov.b);
        Rgb nrd = peak(renderInteract(Mood::Nerdy, 2000));
        assert(nrd.g > 40 && nrd.g > nrd.r * 3 && nrd.g > nrd.b * 2);
        Rgb col = peak(renderInteract(Mood::Cool, 2000));
        assert(col.b > 40 && col.g > 40 && col.r == 0);
        Rgb str = peak(renderInteract(Mood::Stressed, 800));
        assert(str.r > 40 && str.g > 10 && str.b == 0);
    }

    {
        // D-091: tracking indicator: object = green, face = white, 20% (51), all 12 LEDs; None = dark.
        Frame o = renderTrack(Track::Object), f = renderTrack(Track::Face), n = renderTrack(Track::None);
        for (int i = 0; i < 12; i++) {
            assert(o.led[i].r == 0 && o.led[i].g == 51 && o.led[i].b == 0);
            assert(f.led[i].r == 51 && f.led[i].g == 51 && f.led[i].b == 51);
            assert(n.led[i].r == 0 && n.led[i].g == 0 && n.led[i].b == 0);
        }
    }

    {
        // D-098: idle ceiling 10% (25); keeps colour balance, never raises a dim frame.
        Frame c = capFrame(renderTrack(Track::Face), kIdleLevel);
        for (auto& x : c.led) assert(x.r == 25 && x.g == 25 && x.b == 25);
        Frame y = capFrame(renderCue(Cue::Found, 100), kIdleLevel);
        for (auto& x : y.led) assert(x.r <= 25 && x.g <= 25 && x.b == 0);
        assert(y.led[0].g > 0);
        Frame dim = renderStandby(0);
        Frame dc = capFrame(dim, kIdleLevel);
        assert(std::memcmp(&dc, &dim, sizeof(Frame)) == 0);
    }

    std::puts("led_mood_test ok");
    return 0;
}
