// Host tests for the face detection filter.
#include "stackchan/tracking/detection_filter.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace stackchan::tracking;

static Detection face(float x, float y, float size = 0.3f, float score = 0.75f) { return {true, x, y, size, score}; }
static Detection strongFace(float x, float y, float size = 0.3f, float score = 0.95f) { return {true, x, y, size, score}; }
static void lock(DetectionFilter& f, float x = 0, float y = 0)
{
    for (int i = 0; i < kAcquire; i++) f.update(face(x, y));
}
static Detection none() { return {false, 0, 0, 0, 0}; }

int main()
{
    // One moderate frame is not enough: needs kAcquire (2) agreeing frames.
    {
        DetectionFilter f;
        assert(!f.update(face(0.1f, 0.1f)).seen);
        auto r = f.update(face(0.12f, 0.1f));
        assert(r.seen);
        assert(std::fabs(r.x - 0.12f) < 0.1f);
    }
    // Very high score (>= kHighScore) locks on the first frame.
    {
        DetectionFilter f;
        auto r = f.update(strongFace(0.75f, 0.0f));
        assert(r.seen && std::fabs(r.x - 0.75f) < 0.01f);
    }
    // A lone ghost that jumps away never locks.
    {
        DetectionFilter f;
        assert(!f.update(face(-0.8f, 0.0f)).seen);
        assert(!f.update(face(0.8f, 0.0f)).seen);
        assert(!f.update(face(-0.8f, 0.5f)).seen);
    }
    // Weak score and tiny boxes are ignored.
    {
        DetectionFilter f;
        for (int i = 0; i < 5; i++) assert(!f.update(face(0, 0, 0.3f, 0.3f)).seen);
        for (int i = 0; i < 5; i++) assert(!f.update(face(0, 0, 0.03f, 0.95f)).seen);
    }
    // Locked: one or two missed frames keep the lock, the face returns at once.
    {
        DetectionFilter f;
        lock(f);
        assert(!f.update(none()).seen);
        assert(!f.update(none()).seen);
        assert(f.update(face(0.05f, 0)).seen);
    }
    // Lost for good after kMaxMisses: needs confirmation again.
    {
        DetectionFilter f;
        lock(f);
        for (int i = 0; i < kMaxMisses + 1; i++) f.update(none());
        for (int i = 0; i < kAcquire - 1; i++) assert(!f.update(face(0, 0)).seen);
        assert(f.update(face(0, 0)).seen);
    }
    // Smoothing: a jump of a locked face is eased, not followed in one step.
    {
        DetectionFilter f;
        lock(f);
        auto r = f.update(face(0.3f, 0));
        assert(r.seen && r.x > 0.05f && r.x < 0.3f);
    }
    // Locked face that appears far away (a different person) still counts after a hit
    // when it is the best candidate: no stale lock stops tracking.
    {
        DetectionFilter f;
        lock(f, -0.5f);
        for (int i = 0; i < kAcquire - 1; i++) assert(!f.update(face(0.6f, 0)).seen);
        assert(f.update(face(0.6f, 0)).seen);
    }
    // The head turns toward a locked face: the face jumps ~0.5 in the image, lock holds at once.
    {
        DetectionFilter f;
        lock(f, -0.66f, 0.6f);
        auto r = f.update(face(-0.2f, 0.3f));
        assert(r.seen && r.x < 0.0f);
    }
    // Partial face: a box clipped by the frame edge is accepted at a lower score and size.
    {
        DetectionFilter f;
        Detection d = {true, -0.9f, 0.0f, 0.05f, 0.45f};
        d.edge = true;
        for (int i = 0; i < kAcquire - 1; i++) assert(!f.update(d).seen);
        assert(f.update(d).seen);
        // The same weak box inside the frame is still a ghost.
        DetectionFilter g;
        Detection w = {true, 0.0f, 0.0f, 0.05f, 0.45f};
        for (int i = 0; i < 6; i++) assert(!g.update(w).seen);
    }
    // Locked: a weak, small detection near the lock keeps it (face turning away, half hidden).
    {
        DetectionFilter f;
        lock(f, 0.3f, 0.0f);
        for (int i = 0; i < 10; i++) assert(f.update(face(0.32f, 0, 0.12f, 0.45f)).seen);
    }
    // Face leaves at the right edge: the filter coasts toward it instead of freezing.
    {
        DetectionFilter f;
        lock(f, 0.7f, 0.0f);
        auto r = f.update(none());
        assert(!r.seen && r.coast && r.x > 0.7f);
        // Centre-lost faces do not coast: nowhere to turn to.
        DetectionFilter c;
        lock(c, 0.0f, 0.0f);
        assert(!c.update(none()).coast);
    }
    // Coast ends with the lock.
    {
        DetectionFilter f;
        lock(f, -0.8f, 0.0f);
        int coasts = 0;
        for (int i = 0; i < kMaxMisses + 3; i++) coasts += f.update(none()).coast;
        assert(coasts == kMaxMisses);
    }
    puts("detection_filter_test ok");
    return 0;
}
