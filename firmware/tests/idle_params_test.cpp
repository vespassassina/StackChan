#include <cstdlib>
#include <iostream>
#include <stackchan/modifiers/idle_params.h>

using namespace stackchan;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    IdleParams p;
    expect(pickIdleAction(p, 0.0f) == IdleAction::Look, "first bucket is look");
    expect(pickIdleAction(p, 0.999f) == IdleAction::Face, "last bucket is face");
    p.look = p.drift = p.glance = p.home = p.lookAround = p.face = 0;
    p.gesture = 5;
    for (float r : {0.0f, 0.5f, 0.99f}) expect(pickIdleAction(p, r) == IdleAction::Gesture, "only gesture left");
    p.gesture = 0;
    expect(pickIdleAction(p, 0.5f) == IdleAction::Look, "all zero falls back to look");
    p = IdleParams{};
    p.face = 0;  // faces off: top of range must not give Face
    expect(pickIdleAction(p, 0.999f) == IdleAction::Gesture, "face off never picked");
    expect(clampPace(100) == kPaceMax && clampPace(0) == kPaceMin, "pace clamped");
    expect(clampWeight(-5) == 0 && clampWeight(500) == 100, "weight clamped");
    expect(scaledInterval(20000, 2.0f) == 10000, "pace 2 halves the wait");
    expect(scaledInterval(3000, 4.0f) == 2000, "floor 2 s");
    IdleParams q;
    q.enabled = false;
    applyEnabledArg(q, "");
    expect(!q.enabled, "empty arg leaves standby off");
    applyEnabledArg(q, "on");
    expect(q.enabled, "on enables");
    applyEnabledArg(q, "off");
    expect(!q.enabled, "off disables");
    applyEnabledArg(q, "true");
    applyEnabledArg(q, "nonsense");
    expect(q.enabled, "unknown value changes nothing");
    std::cout << "ok\n";
}
