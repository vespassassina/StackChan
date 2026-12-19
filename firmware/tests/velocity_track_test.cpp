#include "stackchan/tracking/velocity_track.h"
#include <cstdio>

using namespace stackchan::tracking;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main()
{
    VelocityTrack v;
    CHECK(!v.target(0).active);  // nothing set: idle

    v.set(0.5f, 0.0f, 1000000);
    auto t = v.target(1000000);
    CHECK(t.active && t.dYaw > 0 && t.dPitch == 0);  // blob right of centre: yaw ahead to the right

    // between frames the head keeps being led, shrinking as the data ages
    auto mid = v.target(1000000 + 100000);
    CHECK(mid.active && mid.dYaw > 0 && mid.dYaw < t.dYaw);
    // no new frame: the lead fades out completely
    CHECK(!v.target(1000000 + kVelFadeUs).active);
    CHECK(!v.target(1000000 + 2 * kVelFadeUs).active);

    // dead zone: a centred blob gives no motion
    v.set(0.02f, -0.03f, 2000000);
    CHECK(!v.target(2000000).active);

    // sign: blob below centre (y > 0) pitches the head down (negative), blob left yaws negative
    v.set(-0.4f, 0.5f, 3000000);
    t = v.target(3000000);
    CHECK(t.active && t.dYaw < 0 && t.dPitch < 0);

    // clamp: a huge offset never exceeds the speed limit times the lookahead
    v.set(5.0f, -5.0f, 4000000);
    t = v.target(4000000);
    CHECK(t.dYaw <= (int)(kVelMax * kVelLookahead) + 1 && t.dPitch <= (int)(kVelMax * kVelLookahead) + 1);

    // a new frame replaces the old velocity
    v.set(-0.5f, 0.0f, 5000000);
    CHECK(v.target(5000000).dYaw < 0);

    // clear stops it at once
    v.clear();
    CHECK(!v.target(5000000).active);

    if (fails == 0) printf("velocity_track_test: all passed\n");
    return fails ? 1 : 0;
}
