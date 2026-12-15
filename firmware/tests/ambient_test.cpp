// Host tests for the LTR-553 helpers.
#include "stackchan/sensors/ambient.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace stackchan::sensors;

int main()
{
    // Lux: dark is dark, more light reads brighter, gain divides.
    assert(luxFromAls(0, 0, 1) == 0.0f);
    assert(luxFromAls(1000, 100, 1) > luxFromAls(100, 10, 1));
    assert(std::fabs(luxFromAls(1000, 100, 1) - luxFromAls(1000, 100, 2) * 2.0f) < 0.01f);
    // Mostly-IR light (ratio >= 0.85) is not room light.
    assert(luxFromAls(10, 1000, 1) == 0.0f);
    assert(luxFromAls(100, 10, 0) == 0.0f);  // bad gain, no divide by zero

    // Brightness factor: bounded, monotonic.
    assert(std::fabs(brightnessFactor(0) - 0.25f) < 0.001f);
    assert(std::fabs(brightnessFactor(100000) - 1.0f) < 0.001f);
    float prev = 0;
    for (float l = 0; l < 2000; l += 5) {
        float f = brightnessFactor(l);
        assert(f >= 0.25f && f <= 1.0f);
        assert(f >= prev);
        prev = f;
    }

    // AutoDim: first call adopts the user's level and sets nothing.
    {
        AutoDim d;
        assert(d.update(500, 80, false) == -1);   // bright: stays at 80
        int dark = d.update(0, 80, false);        // dark: dims
        assert(dark > 0 && dark < 80);
        assert(dark >= 10);
        // Small wobble does not rewrite the screen.
        assert(d.update(1, dark, false) == -1);
        // Back to bright restores the user's level.
        assert(d.update(500, dark, false) == 80);
    }
    // The user changes brightness by hand: we adopt it as the new base.
    {
        AutoDim d;
        d.update(500, 80, false);
        int dark = d.update(0, 80, false);
        assert(dark < 80);
        // user moves slider to 40 (differs from what we set)
        assert(d.update(500, 40, false) == -1);
        int dim2 = d.update(0, 40, false);
        assert(dim2 < 40 && dim2 >= 10);
    }
    // Night mode: hands off, and the base is not polluted by the night level.
    {
        AutoDim d;
        d.update(500, 80, false);
        assert(d.update(0, 20, true) == -1);
        assert(d.update(500, 20, true) == -1);
        // Dawn: the night code restores 80; we then carry on from 80.
        assert(d.update(500, 80, false) == -1);
    }
    // Never drops below the floor, never rises above the user's level.
    {
        AutoDim d;
        d.update(500, 12, false);
        int v = d.update(0, 12, false);
        assert(v == -1 || (v >= 10 && v <= 12));
    }

    // Smoother seeds then converges.
    {
        Smoother s(0.5f);
        assert(s.add(100) == 100);
        assert(std::fabs(s.add(0) - 50) < 0.001f);
    }

    // Proximity: baseline adapts, hysteresis, debounce.
    {
        ProxDetector p;
        for (int i = 0; i < 10; i++) assert(p.update(20) == ProxEvent::None);
        assert(p.update(400) == ProxEvent::None);  // one sample is noise
        assert(p.update(400) == ProxEvent::Near);
        assert(p.isNear());
        assert(p.update(400) == ProxEvent::None);  // no repeat
        assert(p.update(130) == ProxEvent::None);  // between thresholds: stays near
        assert(p.isNear());
        assert(p.update(25) == ProxEvent::None);
        assert(p.update(25) == ProxEvent::Far);
        assert(!p.isNear());
    }
    // A single spike never triggers.
    {
        ProxDetector p;
        for (int i = 0; i < 10; i++) p.update(20);
        assert(p.update(900) == ProxEvent::None);
        assert(p.update(20) == ProxEvent::None);
        assert(!p.isNear());
    }
    std::puts("ambient_test passed");
    return 0;
}
