#pragma once

namespace stackchan::tracking {

// Look-around pattern used when no face is in view (boot, touch, wake word).
// Pure: elapsed time in, target pose out. Servo units are 0.1 degree.

struct ScanPose {
    int yaw;
    int pitch;
};

// Two full passes, left to right: first at eye height, then lower. Each pass: swing to the
// left stop, then sweep to the right stop at a steady rate. The tracker notes every face seen
// on the sweep and, at the end, turns to the nearest (largest) one.
constexpr int kScanLeft      = -600;
constexpr int kScanRight     = 600;
constexpr int kScanPitches[] = {450, 300};
constexpr int kScanPasses    = sizeof(kScanPitches) / sizeof(kScanPitches[0]);
constexpr int kScanRepoMs    = 1600;  // swing back to the left stop
constexpr int kScanSweepMs   = 3500;  // the left to right sweep (about 34 deg/s)
constexpr int kScanPassMs    = kScanRepoMs + kScanSweepMs;
constexpr int kScanSpeed     = 200;   // servo speed for the other moves (tracking uses 300)

// Returns false once the scan is over. sweeping: faces count only while the head moves left to right.
inline bool scanPoseAt(int elapsedMs, ScanPose& out, bool* sweeping = nullptr)
{
    if (elapsedMs < 0) return false;
    const int pass = elapsedMs / kScanPassMs;
    if (pass >= kScanPasses) return false;
    const int t = elapsedMs % kScanPassMs;
    out.pitch   = kScanPitches[pass];
    if (t < kScanRepoMs) {
        out.yaw = kScanLeft;
        if (sweeping) *sweeping = false;
    } else {
        out.yaw = kScanLeft + (kScanRight - kScanLeft) * (t - kScanRepoMs) / kScanSweepMs;
        if (sweeping) *sweeping = true;
    }
    return true;
}

// Smooth follower for one axis: velocity chases the target and may change only by a bounded
// step per tick, so speed ramps up and down instead of switching on and off. Units/s, seconds.
struct ScanSmoother {
    float pos = 0, vel = 0;
    static constexpr float kMaxVel  = 500.f;   // 50 deg/s
    static constexpr float kMaxAcc  = 600.f;   // reaches full speed in under a second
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
