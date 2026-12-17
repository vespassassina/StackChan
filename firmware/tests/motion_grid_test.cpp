#include "stackchan/tracking/motion_grid.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace stackchan::tracking;

static void fill(uint8_t g[kGridN], uint8_t v) { std::memset(g, v, kGridN); }
static void patch(uint8_t g[kGridN], int x0, int y0, int x1, int y1, uint8_t v)
{
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) g[y * kGridW + x] = v;
}

int main()
{
    constexpr int64_t S = 1000000LL;
    uint8_t a[kGridN], b[kGridN];

    // 1. Detects motion centroid on the right when head is still; ignores global light jump.
    {
        MotionGrid m;
        fill(a, 50);
        assert(!m.updateGrid(a, 0, 400, 1 * S, false, 0, 0).active);  // baseline
        fill(b, 50);
        patch(b, 12, 4, 15, 7, 150);  // right side motion (16 cells)
        auto r = m.updateGrid(b, 0, 400, 2 * S, false, 0, 0);
        assert(r.active && r.x > 0.5f && std::fabs(r.y) < 0.3f);

        // Global light jump (all 192 cells change) is rejected.
        fill(a, 200);
        assert(!m.updateGrid(a, 0, 400, 3 * S, false, 0, 0).active);
    }

    // 2. Self-motion gate: head moving > 1.5 deg suppresses diff and refreshes baseline.
    {
        MotionGrid m;
        fill(a, 50);
        m.updateGrid(a, 0, 400, 1 * S, false, 0, 0);
        fill(b, 50);
        patch(b, 12, 4, 15, 7, 150);
        assert(!m.updateGrid(b, 40, 400, 2 * S, false, 0, 0).active);  // moved 4 deg
    }

    // 3. Hand-wave steal over locked face, then returnToFace after 2.5 s quiet.
    {
        MotionGrid m;
        fill(a, 50);
        m.updateGrid(a, 0, 400, 1 * S, true, 0.0f, 0.0f);
        // Motion inside the face centre (0, 0) is masked and ignored.
        fill(b, 50);
        patch(b, 7, 5, 8, 6, 150);
        assert(!m.updateGrid(b, 0, 400, 2 * S, true, 0.0f, 0.0f).active);
        // Distinct wave on the far left steals focus.
        fill(a, 50);
        patch(a, 0, 3, 2, 6, 180);  // 12 cells on left
        auto r = m.updateGrid(a, 0, 400, 3 * S, true, 0.0f, 0.0f);
        assert(r.active && r.steal && r.x < -0.5f);
        // Quiet for 1 s: still holding steal
        r = m.updateGrid(a, 0, 400, 4 * S, false, 0, 0);
        assert(!r.active && r.steal && !r.returnToFace);
        // Quiet for 3 s (> 2.5 s): releases steal and requests returnToFace
        r = m.updateGrid(a, 0, 400, 6 * S, false, 0, 0);
        assert(!r.steal && r.returnToFace);
    }

    // 4. Continuous motion hits 8 s chase cap and enters cooldown.
    {
        MotionGrid m;
        fill(a, 50);
        m.updateGrid(a, 0, 400, 1 * S, false, 0, 0);
        bool capped = false;
        for (int t = 2; t <= 12; t++) {
            fill(b, 50);
            patch(b, 12, 4, 15, 7, (t % 2) ? 180 : 50);
            auto r = m.updateGrid(b, 0, 400, t * S, false, 0, 0);
            if (t >= 10 && !r.active) capped = true;
        }
        assert(capped);
    }

    puts("motion_grid_test ok");
    return 0;
}
