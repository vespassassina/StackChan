// Host tests for the "look at me" wait: search, lock on, centre, report.
#include "stackchan/tracking/look_at_me.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::tracking;

int main()
{
    {
        LookAtMe w;
        assert(w.step(true, 0.02f, 0.0f, 0) == LookAtMe::Waiting);
        assert(w.step(true, 0.03f, 0.01f, 200) == LookAtMe::Waiting);
        assert(w.step(true, 0.02f, 0.0f, kLookSettleMs) == LookAtMe::Done);
        auto r = w.result();
        assert(r.found && r.centered);
    }
    {
        LookAtMe w;
        w.step(true, 0.0f, 0.0f, 0);
        w.step(true, 0.5f, 0.0f, 300);
        assert(w.step(true, 0.0f, 0.0f, 600) == LookAtMe::Waiting);
        assert(w.step(true, 0.0f, 0.0f, 600 + kLookSettleMs) == LookAtMe::Done);
    }
    {
        LookAtMe w;
        w.step(true, 0.0f, 0.0f, 0);
        w.step(false, 0, 0, 200);
        assert(w.step(true, 0.0f, 0.0f, 300) == LookAtMe::Waiting);
    }
    {
        LookAtMe w;
        assert(w.step(false, 0, 0, 0) == LookAtMe::Waiting);
        assert(w.step(false, 0, 0, kLookTimeoutMs - 1) == LookAtMe::Waiting);
        assert(w.step(false, 0, 0, kLookTimeoutMs) == LookAtMe::TimedOut);
        auto r = w.result();
        assert(!r.found && !r.centered);
    }
    {
        LookAtMe w;
        w.step(true, 0.4f, -0.3f, 0);
        assert(w.step(true, 0.4f, -0.3f, kLookTimeoutMs) == LookAtMe::TimedOut);
        auto r = w.result();
        assert(r.found && !r.centered && r.x > 0.39f && r.y < -0.29f);
    }
    std::puts("look_at_me_test ok");
    return 0;
}
