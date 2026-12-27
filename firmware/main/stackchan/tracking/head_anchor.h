// A commanded head pose stays put (D-121): no scan, follow, revisit or idle wander
// until it is released or times out. Pure and host-testable.
#pragma once
#include <atomic>
#include <cstdint>

namespace stackchan::tracking {

constexpr int64_t kAnchorUs = 10LL * 60 * 1000000;  // so a forgotten anchor cannot freeze the robot

class HeadAnchor {
public:
    void set(int64_t nowUs) { _until = nowUs + kAnchorUs; }
    void release() { _until = 0; }
    bool active(int64_t nowUs) const { return nowUs < _until.load(); }

private:
    std::atomic<int64_t> _until{0};
};

struct Pose {
    int yaw;
    int pitch;
};

// Where a gesture must leave an anchored head: the target it found, or one commanded while it played.
class GesturePose {
public:
    void beforeStep(Pose target)
    {
        if (!_stepped || target.yaw != _sent.yaw || target.pitch != _sent.pitch) _home = target;
    }
    void sent(Pose target)
    {
        _sent    = target;
        _stepped = true;
    }
    Pose home() const { return _home; }

private:
    Pose _home{0, 0};
    Pose _sent{0, 0};
    bool _stepped = false;
};

}  // namespace stackchan::tracking
