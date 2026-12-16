#include "stackchan/events/quiet.h"
#include <cassert>
#include <cstdio>
using stackchan::events::QuietClock;
int main()
{
    QuietClock q;
    assert(!q.quiet(10000000));            // off by default: never quiet
    q.setEnabled(true, 1000);
    assert(!q.quiet(1000 + 119999));       // just under 2 minutes
    assert(q.quiet(1000 + 120000));        // at 2 minutes
    q.poke(200000);
    assert(!q.quiet(200000 + 119999));     // interaction resets the clock
    assert(q.quiet(200000 + 120000));
    q.setEnabled(false, 300000);
    assert(!q.quiet(900000));              // switching off ends it
    q.setEnabled(true, 0xFFFFFF00u);
    assert(q.quiet(0xFFFFFF00u + 120000u));  // millis wrap-around
    printf("quiet_test ok\n");
}
