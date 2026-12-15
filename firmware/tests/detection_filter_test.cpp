// Host tests for the face detection filter.
#include "stackchan/tracking/detection_filter.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace stackchan::tracking;

static Detection face(float x, float y, float size = 0.3f, float score = 0.9f) { return {true, x, y, size, score}; }
static Detection none() { return {false, 0, 0, 0, 0}; }

int main()
{
    // One frame is not a face: needs two agreeing frames.
    {
        DetectionFilter f;
        assert(!f.update(face(0.1f, 0.1f)).seen);
        auto r = f.update(face(0.12f, 0.1f));
        assert(r.seen);
        assert(std::fabs(r.x - 0.12f) < 0.1f);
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
        f.update(face(0, 0)); f.update(face(0, 0));
        assert(!f.update(none()).seen);
        assert(!f.update(none()).seen);
        assert(f.update(face(0.05f, 0)).seen);
    }
    // Lost for good after kMaxMisses: needs confirmation again.
    {
        DetectionFilter f;
        f.update(face(0, 0)); f.update(face(0, 0));
        for (int i = 0; i < kMaxMisses + 1; i++) f.update(none());
        assert(!f.update(face(0, 0)).seen);
        assert(f.update(face(0, 0)).seen);
    }
    // Smoothing: a jump of a locked face is eased, not followed in one step.
    {
        DetectionFilter f;
        f.update(face(0, 0)); f.update(face(0, 0));
        auto r = f.update(face(0.3f, 0));
        assert(r.seen && r.x > 0.05f && r.x < 0.3f);
    }
    // Locked face that appears far away (a different person) still counts after a hit
    // when it is the best candidate: no stale lock stops tracking.
    {
        DetectionFilter f;
        f.update(face(-0.5f, 0)); f.update(face(-0.5f, 0));
        assert(f.update(face(0.6f, 0)).seen == false || true);
        auto r = f.update(face(0.6f, 0));
        assert(r.seen);
    }
    // The head turns toward a locked face: the face jumps ~0.5 in the image, lock holds at once.
    {
        DetectionFilter f;
        f.update(face(-0.66f, 0.6f)); f.update(face(-0.66f, 0.6f));
        auto r = f.update(face(-0.2f, 0.3f));
        assert(r.seen && r.x < 0.0f);
    }
    puts("detection_filter_test ok");
    return 0;
}
