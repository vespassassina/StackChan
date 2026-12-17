#include "stackchan/tracking/face_memory.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::tracking;

int main()
{
    constexpr int64_t S = 1000000LL;

    // Keeps at most 3 distinct positions (yaw + pitch); nearby updates merge and promote to slot 0.
    {
        FaceMemory m;
        assert(m.count() == 0);
        m.record(200, 400);
        assert(m.count() == 1 && m.slot(0).yaw == 200);
        m.record(250, 420);  // within merge window: updates slot 0, still 1 slot
        assert(m.count() == 1 && m.slot(0).yaw == 250 && m.slot(0).pitch == 420);
        m.record(-400, 350);  // 2nd distinct
        assert(m.count() == 2 && m.slot(0).yaw == -400 && m.slot(1).yaw == 250);
        m.record(800, 300);   // 3rd distinct
        assert(m.count() == 3 && m.slot(0).yaw == 800 && m.slot(1).yaw == -400 && m.slot(2).yaw == 250);
        m.record(260, 410);   // matches slot 2: promotes to slot 0
        assert(m.count() == 3 && m.slot(0).yaw == 260 && m.slot(1).yaw == 800 && m.slot(2).yaw == -400);
        m.record(-900, 500);  // 4th distinct drops oldest (-400)
        assert(m.count() == 3 && m.slot(0).yaw == -900 && m.slot(1).yaw == 260 && m.slot(2).yaw == 800);
    }

    // Idle revisit: waits kRevisitAfterUs (60 s "gone"), dwells 6 s, then cycles through all 3 slots every 30 s.
    {
        FaceMemory m;
        m.record(-300, 400);
        m.record(500, 350);
        m.record(100, 520);
        // Active face at t = 10 s
        auto a = m.step(10 * S, true, true);
        assert(!a.move && !a.dwelling);
        // Not yet 60 s after losing face
        a = m.step(69 * S, true, false);
        assert(!a.move && !a.dwelling);
        // At t = 70 s: revisit slot 0 (100, 520)
        a = m.step(70 * S, true, false);
        assert(a.move && a.dwelling && a.pose.yaw == 100 && a.pose.pitch == 520);
        // Mid-dwell: holds without re-issuing move
        a = m.step(73 * S, true, false);
        assert(!a.move && a.dwelling);
        // End of dwell at t = 76 s
        a = m.step(76 * S, true, false);
        assert(!a.move && !a.dwelling);
        // Wait kRevisitGapUs (30 s): at t = 106 s, revisit slot 1 (500, 350)
        a = m.step(105 * S, true, false);
        assert(!a.move && !a.dwelling);
        a = m.step(106 * S, true, false);
        assert(a.move && a.dwelling && a.pose.yaw == 500 && a.pose.pitch == 350);
        // Dwell ends at 112 s, next revisit at 142 s checks slot 2 (-300, 400)
        m.step(112 * S, true, false);
        a = m.step(142 * S, true, false);
        assert(a.move && a.dwelling && a.pose.yaw == -300 && a.pose.pitch == 400);
        // Finding a face cancels dwell immediately
        a = m.step(143 * S, true, true);
        assert(!a.move && !a.dwelling);
    }

    // Never revisits while not idle.
    {
        FaceMemory m;
        m.record(100, 400);
        m.step(1 * S, false, true);
        auto a = m.step(200 * S, false, false);
        assert(!a.move && !a.dwelling);
    }

    puts("face_memory_test ok");
    return 0;
}
