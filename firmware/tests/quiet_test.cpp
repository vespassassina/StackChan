#include "stackchan/events/quiet.h"
#include <cassert>
#include <cstdio>
using stackchan::events::QuietClock;
using stackchan::events::isEventEcho;
using stackchan::events::shouldEndSession;
using stackchan::events::shouldEndListen;
using stackchan::events::WakeSource;
using stackchan::events::startsTalk;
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
    // The server echoes our own event text back as speech: not the user.
    assert(isEventEcho("The user just waved at you", "The user just waved at you."));
    assert(isEventEcho("the user just touched you.", "The user just touched you."));
    assert(!isEventEcho("hello there", "The user just waved at you."));
    assert(!isEventEcho("The user just waved", "The user just waved at you."));
    assert(!isEventEcho("anything", ""));  // no event sent yet: it is the user
    // Quiet ends a listening session; never a speaking one, never when not quiet.
    assert(shouldEndSession(true, true));
    assert(!shouldEndSession(true, false));
    assert(!shouldEndSession(false, true));
    // D-067: a silent listen ends after 2 minutes even with no-talking mode off. The local
    // server keeps a silent session open for a day, so the robot listened for hours.
    assert(shouldEndListen(false, 3600000, true));   // an hour of silence: standby
    assert(shouldEndListen(false, 120000, true));    // at 2 minutes
    assert(!shouldEndListen(false, 119999, true));   // just under
    assert(shouldEndListen(true, 0, true));          // no-talking mode still ends it at once
    assert(!shouldEndListen(false, 3600000, false)); // a reply in progress finishes
    assert(!shouldEndListen(true, 3600000, false));
    // D-058: only deliberate acts start a conversation. A single head press or a hand near the
    // sensor fire by accident (phantom pads, leaning in), so they never wake the agent.
    assert(startsTalk(WakeSource::WakeWord));
    assert(startsTalk(WakeSource::DoubleTap));
    assert(startsTalk(WakeSource::ScreenTap));
    assert(!startsTalk(WakeSource::HeadPress));
    assert(!startsTalk(WakeSource::HandNear));
    printf("quiet_test ok\n");
}
