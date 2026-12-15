#include <cstdlib>
#include <iostream>
#include <stackchan/modifiers/sleep_memo.h>

using namespace stackchan;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    SleepMemo<int> m;
    expect(!m.asleep(), "awake at start");
    expect(!m.wake().has_value(), "wake while awake gives nothing");

    expect(m.sleep(7), "first sleep stores the state");
    expect(m.asleep(), "asleep after sleep");
    expect(!m.sleep(99), "second sleep is ignored");
    auto r = m.wake();
    expect(r.has_value() && *r == 7, "wake returns the first state, not the sleeping one");
    expect(!m.asleep(), "awake again");
    expect(!m.wake().has_value(), "second wake gives nothing");
    std::cout << "ok\n";
}
