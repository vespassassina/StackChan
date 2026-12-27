// Host test: a commanded head pose stays put until released or timed out.
#include "stackchan/tracking/head_anchor.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::tracking;

int main()
{
    HeadAnchor a;
    assert(!a.active(0));

    // "Left and up": the head is still anchored long after the old 8 s hold.
    a.set(1000);
    assert(a.active(1000));
    assert(a.active(1000 + 60 * 1000000LL));
    assert(a.active(1000 + kAnchorUs - 1));
    // It does not stick forever.
    assert(!a.active(1000 + kAnchorUs));

    // A new command moves the deadline.
    a.set(1000);
    a.set(1000 + kAnchorUs - 1);
    assert(a.active(1000 + kAnchorUs + 5));

    // "Look at me" lets go at once.
    a.release();
    assert(!a.active(1000 + kAnchorUs + 5));

    // A gesture played on an anchored head goes back to where the head was sent.
    GesturePose g;
    g.beforeStep({600, 500});
    assert(g.home().yaw == 600 && g.home().pitch == 500);
    g.sent({0, 250});          // the gesture's own step does not become home
    g.beforeStep({0, 250});
    assert(g.home().yaw == 600 && g.home().pitch == 500);
    // A new command while the gesture plays wins.
    g.sent({0, 150});
    g.beforeStep({-600, 300});
    assert(g.home().yaw == -600 && g.home().pitch == 300);

    puts("head_anchor ok");
    return 0;
}
