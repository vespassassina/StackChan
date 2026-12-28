#include "stackchan/motion/motion_limits.h"
#include "stackchan/tracking/velocity_track.h"
#include <cmath>
#include <cstdio>

using namespace stackchan::tracking;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

// Whole follow loop: camera frame every 125 ms showing the world `lagMs` ago, velTick every 40 ms,
// servo limiter every 20 ms with the object-mode limits. halfView: head units from centre to picture edge.
struct Run { float overshoot, lateError; int reachedMs; };
static Run follow(bool pitchAxis, float halfView, int lagMs)
{
    VelocityTrack v;
    stackchan::motion::RateLimiter head;
    head.reset(400);
    const float goal = 500;
    float hist[6000], setpoint = 400;
    Run r{0, 0, -1};
    for (int ms = 0; ms < 6000; ms++) {
        const int64_t us = 1000000 + ms * 1000LL;
        hist[ms]         = head.pos;
        if (ms % 125 == 0) {
            const float off = (goal - hist[ms >= lagMs ? ms - lagMs : 0]) / halfView;
            v.set(pitchAxis ? 0.f : off, pitchAxis ? -off : 0.f, us);
        }
        if (ms % (kVelTickUs / 1000) == 0) {
            const int cur = (int)std::lround(head.pos);
            auto s        = v.step(us, cur, cur);
            if (s.active) setpoint = (float)(pitchAxis ? s.pitch : s.yaw);
        }
        if (ms % 20 == 0) head.step(setpoint, 0.02f, 1500.f, 6000.f);
        r.overshoot = std::fmax(r.overshoot, head.pos - goal);
        if (r.reachedMs < 0 && head.pos > goal - 0.15f * halfView) r.reachedMs = ms;
        if (ms > 4000) r.lateError = std::fmax(r.lateError, std::fabs(head.pos - goal));
    }
    return r;
}

int main()
{
    VelocityTrack v;
    CHECK(!v.step(0, 0, 400).active);  // nothing set: idle

    v.set(0.5f, 0.0f, 1000000);
    auto s = v.step(1000000, 100, 400);
    CHECK(s.active && s.yaw > 100 && s.pitch == 400);  // blob right of centre: yaw moves right
    CHECK(s.yaw <= 100 + (int)(0.5f * kVelYawGain * kVelTickUs / 1e6f) + 1);  // one tick of travel, not a jump ahead

    // the setpoint builds up on itself, not on the lagging head pose
    auto s2 = v.step(1000000 + kVelTickUs, 100, 400);
    CHECK(s2.yaw > s.yaw);
    // no new frame: it fades out, and the next frame starts again from where the head is
    CHECK(!v.step(1000000 + kVelFadeUs, 100, 400).active);
    v.set(0.5f, 0.0f, 3000000);
    CHECK(v.step(3000000, -200, 400).yaw < -150);

    // step() was not called for a while (a command held the head): start again from the head, no jump back
    v.set(0.5f, 0.0f, 3500000);
    CHECK(v.step(3500000, 600, 400).yaw > 600);

    // dead zone: a centred blob gives no motion
    v.set(0.02f, -0.03f, 4000000);
    CHECK(!v.step(4000000, 0, 400).active);

    // sign: blob below centre (y > 0) pitches the head down, blob left yaws negative
    v.set(-0.4f, 0.5f, 5000000);
    s = v.step(5000000, 0, 400);
    CHECK(s.active && s.yaw < 0 && s.pitch < 400);

    // clamp: a huge offset never exceeds the speed limit
    v.set(50.0f, -50.0f, 6000000);
    s = v.step(6000000, 0, 400);
    CHECK(s.yaw <= (int)(kVelMax * kVelTickUs / 1e6f) + 1 && s.pitch - 400 <= (int)(kVelMax * kVelTickUs / 1e6f) + 1);

    // head travel limits hold
    v.set(1.0f, -1.0f, 7000000);
    s = v.step(7000000, 1279, 869);
    CHECK(s.yaw <= 1280 && s.pitch <= 870);

    // clear stops it at once
    v.clear();
    CHECK(!v.step(7000000, 0, 400).active);

    // Follow bug 2026-12-28: with a late camera picture the head bounced past the target for ever.
    for (int lagMs : {150, 300, 400}) {
        for (bool pitch : {true, false}) {
            const float half = pitch ? 200.f : 300.f;
            const Run r      = follow(pitch, half, lagMs);
            printf("%s lag %d: overshoot %.0f, late error %.0f, reached %d ms\n", pitch ? "pitch" : "yaw", lagMs,
                   r.overshoot, r.lateError, r.reachedMs);
            CHECK(r.overshoot < 25);                  // under 2.5 deg past
            CHECK(r.lateError <= 0.07f * half);       // at rest, inside the dead zone
            CHECK(r.reachedMs >= 0 && r.reachedMs < 1500);
        }
    }

    if (fails == 0) printf("velocity_track_test: all passed\n");
    return fails ? 1 : 0;
}
