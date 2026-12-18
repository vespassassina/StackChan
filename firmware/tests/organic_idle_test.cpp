#include "stackchan/sensors/boredom_curve.h"
#include "stackchan/sensors/light_reaction.h"
#include "stackchan/sensors/prox_curiosity.h"
#include "stackchan/sensors/sound_reaction.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::sensors;

int main()
{
    // --- ProxCuriosity ---
    {
        ProxCuriosity p;
        // Brief wave (< 300 ms) does not start inspect
        assert(p.step(100, true, true, 120) == ProxReaction::None);
        assert(p.step(300, true, true, 120) == ProxReaction::None);
        assert(p.step(350, true, false, 10) == ProxReaction::None);
        // Sustained near (>= 300 ms) starts inspect
        assert(p.step(1000, true, true, 120) == ProxReaction::None);
        assert(p.step(1300, true, true, 120) == ProxReaction::InspectStart);
        assert(p.inspecting());
        // Too-close spike (>= 350 raw) triggers recoil with 4 s cooldown
        assert(p.step(2000, true, true, 400) == ProxReaction::Recoil);
        assert(p.step(3000, true, true, 400) == ProxReaction::None);
        assert(p.step(6100, true, true, 400) == ProxReaction::Recoil);
        // Far for 400 ms ends inspect
        assert(p.step(8000, true, false, 10) == ProxReaction::None);
        assert(p.step(8400, true, false, 10) == ProxReaction::InspectEnd);
        assert(!p.inspecting());
    }

    // --- LightReaction ---
    {
        LightReaction l;
        assert(l.step(100, true, 10.0f) == LightCue::None);
        assert(l.step(200, true, 12.0f) == LightCue::None);  // small change ignored
        // Lights flipped on (10 -> 150 lux)
        LightCue c = LightCue::None;
        for (int t = 300; t <= 800; t += 100) {
            auto r = l.step(t, true, 150.0f);
            if (r != LightCue::None) c = r;
        }
        assert(c == LightCue::BrightJump);
        // Cooldown prevents immediate retrigger
        assert(l.step(1000, true, 5.0f) == LightCue::None);
        // After 15 s cooldown, sudden dark drop fires
        LightCue d = LightCue::None;
        for (int t = 16000; t <= 16800; t += 100) {
            auto r = l.step(t, true, 5.0f);
            if (r != LightCue::None) d = r;
        }
        assert(d == LightCue::DarkDrop);
    }

    // --- SoundReaction ---
    {
        SoundReaction s;
        assert(!s.step(100, true, 1000.0f));
        assert(!s.step(200, true, 1200.0f));
        // Loud spike held >= 100 ms fires
        assert(!s.step(300, true, 90000.0f));
        assert(s.step(420, true, 90000.0f));
        // Cooldown blocks for 10 s
        assert(!s.step(1000, true, 90000.0f));
        assert(!s.step(1200, true, 90000.0f));
        // Never fires when not idle
        assert(!s.step(12000, false, 90000.0f));
        assert(!s.step(12200, false, 90000.0f));
    }

    // --- BoredomCurve ---
    {
        auto b0 = boredomAt(60000, 0);
        assert(b0.level == BoredomLevel::Alert && b0.eyeWeight == 100);
        auto b1 = boredomAt(4 * 60000, 0);
        assert(b1.level == BoredomLevel::Mellow && b1.eyeWeight < 100 && b1.blinkIntervalMs > b0.blinkIntervalMs);
        auto b2 = boredomAt(9 * 60000, 0);
        assert(b2.level == BoredomLevel::Drowsy && b2.eyeWeight < b1.eyeWeight && b2.blinkIntervalMs > b1.blinkIntervalMs);
    }

    puts("organic_idle_test ok");
    return 0;
}
