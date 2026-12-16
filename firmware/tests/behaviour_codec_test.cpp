#include <cstdlib>
#include <iostream>
#include <stackchan/modifiers/behaviour_codec.h>

using namespace stackchan;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    Behaviour b;
    b.idle.enabled = false;
    b.idle.pace    = 2.5f;
    b.idle.look    = 7;
    b.idle.face    = 0;
    b.autoDim      = false;
    b.nightDim     = false;
    auto r = decodeBehaviour(encodeBehaviour(b));
    expect(!r.idle.enabled && r.idle.pace == 2.5f && r.idle.look == 7 && r.idle.face == 0 && !r.autoDim && !r.nightDim, "round trip");
    expect(r.idle.drift == b.idle.drift && r.idle.lookAround == b.idle.lookAround, "untouched weights survive");

    for (const char* bad : {"", "garbage", "2;1;100;1;1;1;1;1;1;1;1", "1;1;100;1;1;1", "1;1;100;1;1;1;1;1;1;1;1;extra"}) {
        auto d = decodeBehaviour(bad);
        expect(d.idle.enabled && d.idle.pace == 1.0f && d.autoDim && d.idle.look == 34, "bad string gives defaults");
    }
    auto c = decodeBehaviour("1;1;99999;500;-4;1;1;1;1;1;1");
    expect(c.idle.pace == kPaceMax && c.idle.look == 100 && c.idle.drift == 0, "out-of-range values clamp");
    // A string saved before the night option existed still loads, night dim on.
    auto o = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;0");
    expect(!o.autoDim && o.nightDim, "old 11-field string keeps night dim on");
    expect(decodeBehaviour(encodeBehaviour(Behaviour{})).nightDim, "default night dim on");
    // The quiet option round-trips; strings from before it existed load with it off.
    b.quiet = true;
    expect(decodeBehaviour(encodeBehaviour(b)).quiet, "quiet round trip");
    expect(!decodeBehaviour(encodeBehaviour(Behaviour{})).quiet, "quiet off by default");
    auto q12 = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;0");
    expect(!q12.quiet && !q12.nightDim, "12-field string: quiet off");
    std::cout << "ok\n";
}
