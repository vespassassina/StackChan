// Host tests for the glance planner (small idle gestures while a face is present).
#include "stackchan/tracking/glance_plan.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace stackchan::tracking;
constexpr long long S = 1000000;

int main()
{
    // First glance waits kGlanceFirstMs after the face is steady.
    {
        GlancePlanner g;
        int dy, dp;
        assert(!g.update(0, true, false, dy, dp));
        assert(!g.update(kGlanceFirstMs * 1000LL - S, true, false, dy, dp));
        assert(g.update(kGlanceFirstMs * 1000LL + S, true, false, dy, dp));
        assert(std::abs(dy) <= kGlanceYaw && std::abs(dp) <= kGlancePitch && (dy || dp));
    }
    // Holds the offset for kGlanceHoldMs, then lets tracking resume.
    {
        GlancePlanner g;
        int dy, dp, y2, p2;
        g.update(0, true, false, dy, dp);
        long long t = kGlanceFirstMs * 1000LL + S;
        assert(g.update(t, true, false, dy, dp));
        assert(g.update(t + (kGlanceHoldMs - 100) * 1000LL, true, false, y2, p2) && y2 == dy && p2 == dp);
        assert(!g.update(t + (kGlanceHoldMs + 100) * 1000LL, true, false, y2, p2));
        // and the next one is not immediate
        assert(!g.update(t + (kGlanceHoldMs + 2000) * 1000LL, true, false, y2, p2));
    }
    // No glance during an interaction, and losing the face resets the wait.
    {
        GlancePlanner g;
        int dy, dp;
        g.update(0, true, false, dy, dp);
        assert(!g.update(kGlanceFirstMs * 2000LL, true, true, dy, dp));
        g.update(kGlanceFirstMs * 2000LL + S, false, false, dy, dp);
        assert(!g.update(kGlanceFirstMs * 2000LL + 2 * S, true, false, dy, dp));
    }
    puts("glance_plan_test ok");
    return 0;
}
