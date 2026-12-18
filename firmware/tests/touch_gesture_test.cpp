// Host tests for the head-touch gesture recognizer.
#include "stackchan/touch/gesture_recognizer.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace stackchan::touch;

struct Rig {
    Recognizer r;
    uint32_t t = 1000;
    std::vector<Gesture> log;
    void feed(int left, int mid, int right, uint32_t dt = 50)
    {
        t += dt;
        uint8_t in[3] = {(uint8_t)left, (uint8_t)mid, (uint8_t)right};
        Gesture out[kMaxEvents];
        int n = r.update(in, t, out);
        for (int i = 0; i < n; i++) log.push_back(out[i]);
    }
    void hold(int pos, uint32_t ms)  // pos: -1 left, 0 mid, 1 right
    {
        for (uint32_t e = 0; e < ms; e += 50) feed(pos < 0 ? 5 : 0, pos == 0 ? 5 : 0, pos > 0 ? 5 : 0);
    }
    void lift(uint32_t ms)
    {
        for (uint32_t e = 0; e < ms; e += 50) feed(0, 0, 0);
    }
    void stroke(int dir)  // left->right when dir>0
    {
        hold(dir > 0 ? -1 : 1, 100);
        hold(0, 50);
        hold(dir > 0 ? 1 : -1, 100);
    }
    int count(Gesture g)
    {
        int n = 0;
        for (auto x : log) n += x == g;
        return n;
    }
    void clear() { log.clear(); }
};

int main()
{
    {  // a hand hovering over the head reads weak (1): no gesture at all
        Rig g;
        for (int i = 0; i < 20; i++) g.feed(1, 1, 0);
        for (int i = 0; i < 20; i++) g.feed(0, 1, 1);
        g.lift(100);
        assert(g.log.empty());
    }
    {  // a weak reading (1) that lingers is hover/drift, not a touch
        Rig g;
        for (int i = 0; i < 40; i++) g.feed(1, 0, 0);
        g.lift(100);
        assert(g.log.empty());
    }
    {  // a short 25 ms blip at full strength (noise spike) is no touch either
        Rig g;
        g.feed(3, 3, 0, 25);
        g.feed(3, 3, 0, 25);
        g.lift(200);
        g.feed(0, 3, 0, 25);
        g.lift(200);
        assert(g.log.empty());
    }
    {  // one pad at full strength for 200 ms is a short ghost: no touch
        Rig g;
        g.hold(0, 200);
        g.lift(200);
        g.hold(1, 200);
        g.lift(200);
        assert(g.log.empty());
    }
    {  // two pads at full strength is a hand: it counts fast, at 100 ms
        Rig g;
        for (int i = 0; i < 3; i++) g.feed(3, 3, 0);
        assert(g.count(Gesture::Press) == 1);
        g.lift(100);
    }
    {  // plain tap
        Rig g;
        g.hold(0, 400);
        g.lift(100);
        assert(g.count(Gesture::Press) == 1);
        assert(g.count(Gesture::Release) == 1);
        assert(g.count(Gesture::Tap) == 1);
        assert(g.count(Gesture::DoubleTap) == 0);
        assert(g.count(Gesture::LongPress) == 0);
    }
    {  // quick 2-pad double tap (~150 ms each, 200 ms gap)
        Rig g;
        for (int i = 0; i < 3; i++) g.feed(3, 3, 0);
        g.lift(200);
        for (int i = 0; i < 3; i++) g.feed(3, 3, 0);
        g.lift(100);
        assert(g.count(Gesture::Tap) == 2);
        assert(g.count(Gesture::DoubleTap) == 1);
    }
    {  // two taps too far apart are two taps, not a double
        Rig g;
        g.hold(0, 400);
        g.lift(900);
        g.hold(0, 400);
        g.lift(100);
        assert(g.count(Gesture::Tap) == 2);
        assert(g.count(Gesture::DoubleTap) == 0);
    }
    {  // three quick taps: one double, the third starts over
        Rig g;
        for (int i = 0; i < 3; i++) {
            g.hold(0, 400);
            g.lift(100);
        }
        assert(g.count(Gesture::Tap) == 3);
        assert(g.count(Gesture::DoubleTap) == 1);
    }
    {  // long press fires once while held, and is not a tap
        Rig g;
        g.hold(0, 1500);
        assert(g.count(Gesture::LongPress) == 1);
        g.lift(100);
        assert(g.count(Gesture::Tap) == 0);
        assert(g.count(Gesture::Release) == 1);
    }
    {  // swipe forward is not a tap
        Rig g;
        g.stroke(+1);
        g.lift(100);
        assert(g.count(Gesture::SwipeForward) == 1);
        assert(g.count(Gesture::SwipeBackward) == 0);
        assert(g.count(Gesture::Tap) == 0);
    }
    {  // swipe backward
        Rig g;
        g.stroke(-1);
        g.lift(100);
        assert(g.count(Gesture::SwipeBackward) == 1);
    }
    {  // double swipe, same direction, quick
        Rig g;
        g.stroke(+1);
        g.lift(150);
        g.stroke(+1);
        g.lift(100);
        assert(g.count(Gesture::SwipeForward) == 2);
        assert(g.count(Gesture::DoubleSwipeForward) == 1);
        assert(g.count(Gesture::DoubleSwipeBackward) == 0);
    }
    {  // forward then backward is not a double swipe
        Rig g;
        g.stroke(+1);
        g.lift(150);
        g.stroke(-1);
        g.lift(100);
        assert(g.count(Gesture::DoubleSwipeForward) == 0);
        assert(g.count(Gesture::DoubleSwipeBackward) == 0);
    }
    {  // swipes far apart are not a double swipe
        Rig g;
        g.stroke(-1);
        g.lift(1500);
        g.stroke(-1);
        g.lift(100);
        assert(g.count(Gesture::DoubleSwipeBackward) == 0);
    }
    {  // a swipe between taps breaks the double tap
        Rig g;
        g.hold(0, 350);
        g.lift(100);
        g.stroke(+1);
        g.lift(100);
        assert(g.count(Gesture::DoubleTap) == 0);
    }
    {  // a long hold after a tap is not a double tap
        Rig g;
        g.hold(0, 350);
        g.lift(100);
        g.hold(0, 1200);
        g.lift(100);
        assert(g.count(Gesture::DoubleTap) == 0);
        assert(g.count(Gesture::LongPress) == 1);
    }
    {  // realistic fast 200 ms pet across head (left -> left+mid -> mid -> mid+right) fires SwipeForward (D-080)
        Rig g;
        g.feed(2, 0, 0);
        g.feed(2, 2, 0);
        g.feed(0, 2, 0);
        g.feed(0, 2, 2);
        g.lift(100);
        assert(g.count(Gesture::SwipeForward) == 1);
    }
    {  // 1 drifted middle pad + 1 adjacent blip (delta 50 < 60) must NOT fire a fake swipe/pet (D-078, D-080)
        Rig g;
        g.hold(0, 400);
        g.feed(3, 3, 0);
        g.feed(3, 3, 0);
        g.lift(100);
        assert(g.count(Gesture::SwipeForward) == 0);
        assert(g.count(Gesture::SwipeBackward) == 0);
    }
    {  // idle and noise: nothing
        Rig g;
        g.lift(1000);
        assert(g.log.empty());
    }
    // Gate: servo lockout, re-arm, stuck pads (D-049)
    {  // pads stuck on through a head move: one press, not a press after every move
        Recognizer r; Gate gate; uint32_t t = 1000; int presses = 0;
        auto step = [&](bool quiet) {
            t += 50;
            uint8_t in[3] = {3, 3, 0}, f[3]; Gesture out[kMaxEvents];
            gate.filter(in, quiet, t, f);
            int n = r.update(f, t, out);
            for (int i = 0; i < n; i++) presses += out[i] == Gesture::Press;
        };
        for (int i = 0; i < 10; i++) step(true);   // stuck on: first press
        for (int i = 0; i < 20; i++) step(false);  // head moves
        for (int i = 0; i < 40; i++) step(true);   // quiet, still stuck
        assert(presses == 1);
    }
    {  // after a move, a clear read re-arms: a real touch counts
        Recognizer r; Gate gate; uint32_t t = 1000; int presses = 0;
        auto step = [&](int v, bool quiet) {
            t += 50;
            uint8_t in[3] = {0, (uint8_t)v, 0}, f[3]; Gesture out[kMaxEvents];
            gate.filter(in, quiet, t, f);
            int n = r.update(f, t, out);
            for (int i = 0; i < n; i++) presses += out[i] == Gesture::Press;
        };
        for (int i = 0; i < 10; i++) step(0, false);
        for (int i = 0; i < 5; i++) step(0, true);  // 250 ms continuous clear to re-arm (D-078)
        for (int i = 0; i < 10; i++) step(3, true);
        assert(presses == 1);
    }
    {  // a pad on for 4 s asks for recalibration, once
        Gate gate; uint32_t t = 1000; int recal = 0;
        for (int i = 0; i < 90; i++) {  // 4.5 s
            t += 50;
            uint8_t in[3] = {3, 0, 0}, f[3];
            gate.filter(in, true, t, f);
            recal += gate.takeRecalibrate();
        }
        assert(recal == 1);
    }
    std::puts("touch_gesture_test passed");
    return 0;
}
