#pragma once
#include "stackchan/motion/motion_limits.h"

namespace stackchan::tracking {

// Look-around pattern used when no face is in view (boot, touch, wake word).
// Pure: elapsed time in, target pose out. Servo units are 0.1 degree.

struct ScanPose {
    int yaw;
    int pitch;
};

// D-109: people usually sit 45 deg to the left or right of the robot, a bit above it. The search
// visits those two spots, left then right, and looks for a face at each. No face: the caller
// ends the search and idle motion takes over. Faces count only in the last kScanLookMs of a stop,
// when the head has arrived.
struct ScanStop {
    int yaw;
    int pitch;
};
constexpr ScanStop kScanStops[] = {{-450, 450}, {450, 450}};
constexpr int kScanStopCount    = sizeof(kScanStops) / sizeof(kScanStops[0]);
constexpr int kScanStopMs       = 4500;  // travel at the search speed (35 deg/s) plus the look
constexpr int kScanLookMs       = 1000;  // the look at the end of each stop
constexpr int kScanSpeed        = 200;   // servo speed for the other moves (tracking uses 300)

// Returns false once the scan is over. sweeping: true while the head is at a stop and looking.
inline bool scanPoseAt(int elapsedMs, ScanPose& out, bool* sweeping = nullptr)
{
    if (elapsedMs < 0) return false;
    const int stop = elapsedMs / kScanStopMs;
    if (stop >= kScanStopCount) return false;
    const int t = elapsedMs % kScanStopMs;
    out.yaw     = kScanStops[stop].yaw;
    out.pitch   = kScanStops[stop].pitch;
    if (sweeping) *sweeping = t >= kScanStopMs - kScanLookMs;
    return true;
}

// Smooth follower for one axis: velocity chases the target and may change only by a bounded
// step per tick, so speed ramps up and down instead of switching on and off. Units/s, seconds.
struct ScanSmoother {
    float pos = 0, vel = 0;
    static constexpr float kMaxVel  = motion::kServoMaxSpeed;  // global limits (D-056)
    static constexpr float kMaxAcc  = motion::kServoMaxAccel;
    static constexpr float kGain    = 6.f;
    void reset(float p) { pos = p; vel = 0; }
    void step(float target, float dt)
    {
        float want = kGain * (target - pos);
        want       = want > kMaxVel ? kMaxVel : (want < -kMaxVel ? -kMaxVel : want);
        float dv   = want - vel, lim = kMaxAcc * dt;
        vel += dv > lim ? lim : (dv < -lim ? -lim : dv);
        pos += vel * dt;
    }
};

}  // namespace stackchan::tracking
