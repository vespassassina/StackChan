#include "stackchan/events/trace.h"
#include <cassert>
#include <cstdio>
using stackchan::events::Trace;
int main()
{
    Trace t;
    assert(t.json() == "[]");
    t.add(5, "touch", "press");
    assert(t.json() == "[{\"ms\":5,\"src\":\"touch\",\"d\":\"press\"}]");
    for (int i = 0; i < 100; i++) t.add(i, "x", "y");
    assert(t.count() == Trace::kCap);
    assert(t.json().find("\"ms\":99") != std::string::npos);   // newest kept
    assert(t.json().find("touch") == std::string::npos);       // oldest dropped
    printf("trace_test ok\n");
}
