// Global servo limits (D-056): every move path goes through one RateLimiter.
#include "stackchan/motion/motion_limits.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace stackchan::motion;

static void run(float from, float to, float& maxV, float& maxDv, float& overshoot, int& steps)
{
    RateLimiter r;
    r.reset(from);
    maxV = maxDv = overshoot = 0;
    float prevV = 0;
    for (steps = 0; steps < 2000 && !r.settled(to); steps++) {
        r.step(to, 0.02f);
        maxV  = std::fmax(maxV, std::fabs(r.vel));
        maxDv = std::fmax(maxDv, std::fabs(r.vel - prevV));
        prevV = r.vel;
        float past = (to > from) ? r.pos - to : to - r.pos;
        overshoot = std::fmax(overshoot, past);
    }
}

int main()
{
    // the globals are gentle: at most 35 deg/s, about a second to reach it
    assert(kServoMaxSpeed <= 350.f);
    assert(kServoMaxSpeed / kServoMaxAccel >= 0.9f);

    float maxV, maxDv, over;
    int steps;
    // long move: hits top speed, never above, never jerks, lands exactly
    run(0, 1200, maxV, maxDv, over, steps);
    assert(maxV <= kServoMaxSpeed + 0.01f);
    assert(maxV >= kServoMaxSpeed * 0.95f);
    assert(maxDv <= kServoMaxAccel * 0.02f + 0.01f);
    assert(over <= 0.5f);
    assert(steps < 2000);
    // short move the other way: same limits, settles
    run(300, 170, maxV, maxDv, over, steps);
    assert(maxV <= kServoMaxSpeed + 0.01f && maxDv <= kServoMaxAccel * 0.02f + 0.01f && over <= 0.5f && steps < 2000);

    // target jumps mid move (the spring or a scan teleports): still no jerk
    {
        RateLimiter r;
        r.reset(0);
        float prevV = 0, md = 0;
        for (int i = 0; i < 400; i++) {
            r.step(i < 60 ? 900.f : -900.f, 0.02f);
            md    = std::fmax(md, std::fabs(r.vel - prevV));
            prevV = r.vel;
            assert(std::fabs(r.vel) <= kServoMaxSpeed + 0.01f);
        }
        assert(md <= kServoMaxAccel * 0.02f + 0.01f);
    }
    // D-113: the mode drops from object (fast, hard brake) to idle (gentle) mid-move, near the
    // angle limit. The plain step overshoots; stepWithin never leaves the limits and still settles.
    {
        RateLimiter plain, safe;
        plain.reset(0);
        safe.reset(0);
        float maxPlain = 0, maxSafe = 0;
        for (int i = 0; i < 3000; i++) {
            const bool fast = safe.pos < 900.f && i < 200;
            const float v = fast ? 1200.f : 350.f, a = fast ? 6000.f : 350.f;
            plain.step(1250.f, 0.02f, v, a);
            safe.stepWithin(1250.f, 0.02f, v, a, -1280.f, 1280.f);
            maxPlain = std::fmax(maxPlain, plain.pos);
            maxSafe  = std::fmax(maxSafe, safe.pos);
        }
        assert(maxPlain > 1280.f);   // the bug this guards against
        assert(maxSafe <= 1280.f);
        assert(safe.settled(1250.f));
    }
    // inside the limits stepWithin is the plain step
    {
        RateLimiter a, b;
        a.reset(0);
        b.reset(0);
        for (int i = 0; i < 400; i++) {
            a.step(600.f, 0.02f);
            b.stepWithin(600.f, 0.02f, kServoMaxSpeed, kServoMaxAccel, -1280.f, 1280.f);
            assert(a.pos == b.pos && a.vel == b.vel);
        }
    }
    // at rest it stays at rest
    {
        RateLimiter r;
        r.reset(42);
        assert(r.settled(42));
        r.step(42, 0.02f);
        assert(r.pos == 42 && r.vel == 0);
    }
    std::puts("motion_limits_test ok");
    return 0;
}
