#include <cassert>
#include <cstdio>
#include <stackchan/events/alarm.h>

using namespace stackchan::events;

int main()
{
    Alarm a;
    assert(!a.ringing(0) && !a.chime(0));
    a.start(1000);
    assert(a.ringing(1000));
    assert(a.chime(1000));            // chimes at once
    assert(!a.chime(2000));
    assert(!a.chime(5999));
    assert(a.chime(6000));            // and every 5 s
    assert(!a.chime(6100));
    a.stop();                         // touch or motion stops it
    assert(!a.ringing(7000) && !a.chime(11000));
    a.start(20000);                   // restart works
    assert(a.chime(20000));
    assert(a.ringing(79999));
    assert(!a.ringing(80000));        // gives up after 60 s
    assert(!a.chime(85000));

    Cooldown c(60000);
    assert(c.allow(5));
    assert(!c.allow(30000));
    assert(c.allow(60005));
    assert(!c.allow(60006));
    std::puts("alarm_test ok");
    return 0;
}
