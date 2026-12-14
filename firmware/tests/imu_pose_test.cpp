// Host tests for the IMU pose classifier and the event -> reaction map.
#include "stackchan/motion/imu_pose.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::motion;

static const float G = 9.80665f;

// Feed `ms` of steady gravity along one axis at 100 ms steps. Returns last event.
static PoseEvent feed(PoseClassifier& c, uint32_t& t, uint32_t ms, float x, float y, float z)
{
    PoseEvent last = PoseEvent::None;
    for (uint32_t e = 0; e < ms; e += 100) {
        t += 100;
        PoseEvent ev = c.update(x, y, z, t);
        if (ev != PoseEvent::None) last = ev;
    }
    return last;
}

int main()
{
    // Resting robot raises nothing.
    {
        PoseClassifier c;
        uint32_t t = 0;
        assert(feed(c, t, 10000, 0, G, 0) == PoseEvent::None);
    }
    // One lift after calm: pick-up, once.
    {
        PoseClassifier c;
        uint32_t t = 0;
        feed(c, t, 3000, 0, G, 0);
        t += 100;
        c.update(0, G * 1.6f, 0, t);  // lift bump
        PoseEvent ev = feed(c, t, 1000, 0, G, 0);
        assert(ev == PoseEvent::PickUp);
        // no second event while calm
        assert(feed(c, t, 5000, 0, G, 0) == PoseEvent::None);
    }
    // Shaking (many bumps) is not a pick-up.
    {
        PoseClassifier c;
        uint32_t t = 0;
        feed(c, t, 3000, 0, G, 0);
        int pickups = 0;
        for (int i = 0; i < 12; i++) {
            t += 100;
            float s = (i % 2) ? 1.8f : 0.2f;
            if (c.update(0, G * s, 0, t) == PoseEvent::PickUp) pickups++;
        }
        if (feed(c, t, 1500, 0, G, 0) == PoseEvent::PickUp) pickups++;
        assert(pickups == 0);
    }
    // Sustained tilt away from the resting pose: Tilt, once.
    {
        PoseClassifier c;
        uint32_t t = 0;
        feed(c, t, 5000, 0, G, 0);  // learn rest
        // 45 degrees
        float s = 0.7071f * G;
        assert(feed(c, t, 1500, s, s, 0) == PoseEvent::Tilt);
        assert(feed(c, t, 3000, s, s, 0) == PoseEvent::None);
    }
    // A brief tilt (< dwell) is ignored.
    {
        PoseClassifier c;
        uint32_t t = 0;
        feed(c, t, 5000, 0, G, 0);
        float s = 0.7071f * G;
        assert(feed(c, t, 300, s, s, 0) == PoseEvent::None);
        assert(feed(c, t, 3000, 0, G, 0) == PoseEvent::None);
    }
    // Small tilt (10 deg) is ignored.
    {
        PoseClassifier c;
        uint32_t t = 0;
        feed(c, t, 5000, 0, G, 0);
        assert(feed(c, t, 5000, 0.17f * G, 0.985f * G, 0) == PoseEvent::None);
    }
    // Reaction map.
    {
        Reaction r = reactionFor(ImuEvent::PickUp);
        assert(r.hasGesture && r.gesture == Gesture::Surprise && !r.cancelReminders);
        r = reactionFor(ImuEvent::Tilt);
        assert(r.hasGesture && r.gesture == Gesture::Think && !r.cancelReminders);
        r = reactionFor(ImuEvent::Shake);
        assert(r.cancelReminders);
        r = reactionFor(ImuEvent::None);
        assert(!r.hasGesture && !r.cancelReminders);
    }
    std::puts("imu_pose_test passed");
    return 0;
}
