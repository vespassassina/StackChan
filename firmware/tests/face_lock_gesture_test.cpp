#include "stackchan/tracking/face_lock_gesture.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::tracking;

int main()
{
    constexpr int64_t S = 1000000LL;

    // First lock in idle fires a subtle greeting (smile or nod); rapid re-lock respects 20 s cooldown.
    {
        FaceLockGesture g;
        auto c = g.step(10 * S, true, true, 20);
        assert(c == LockCue::Smile);
        // Drop and re-lock 5 s later: cooldown suppresses greeting
        assert(g.step(12 * S, true, false, 0) == LockCue::None);
        assert(g.step(15 * S, true, true, 80) == LockCue::None);
        // Drop and re-lock after 20 s cooldown: fires nod
        assert(g.step(30 * S, true, false, 0) == LockCue::None);
        assert(g.step(31 * S, true, true, 80) == LockCue::MicroNod);
    }

    // Periodic cue fires after 25..50 s while staying locked in idle.
    {
        FaceLockGesture g;
        assert(g.step(1 * S, true, true, 0) == LockCue::Smile);  // schedules next at 1 + 25 = 26 s
        assert(g.step(25 * S, true, true, 10) == LockCue::None);
        assert(g.step(26 * S, true, true, 10) == LockCue::WinkLeft);
        // Next scheduled at 26 + 25 + 25*10/100 = 53.5 s
        assert(g.step(53 * S, true, true, 25) == LockCue::None);
        assert(g.step(54 * S, true, true, 25) == LockCue::WinkRight);
    }

    // Never fires when not idle.
    {
        FaceLockGesture g;
        assert(g.step(10 * S, false, true, 10) == LockCue::None);
        assert(g.step(100 * S, false, true, 10) == LockCue::None);
    }

    puts("face_lock_gesture_test ok");
    return 0;
}
