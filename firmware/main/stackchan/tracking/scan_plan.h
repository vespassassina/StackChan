#pragma once

namespace stackchan::tracking {

// Look-around pattern used when no face is in view (boot, touch, wake word).
// Pure: elapsed time in, target pose out. Servo units are 0.1 degree.

struct ScanPose {
    int yaw;
    int pitch;
};

constexpr ScanPose kScanPoses[] = {
    {0, 450}, {-600, 450}, {600, 450}, {600, 300}, {-600, 300}, {0, 450},
};
constexpr int kScanPoseCount = sizeof(kScanPoses) / sizeof(kScanPoses[0]);
constexpr int kScanHoldMs    = 2000;  // slow, still head: the detector needs a sharp frame
constexpr int kScanSpeed     = 100;   // servo speed while searching (tracking uses 300)

// Returns false once the sweep is over.
inline bool scanPoseAt(int elapsedMs, ScanPose& out)
{
    if (elapsedMs < 0) return false;
    const int i = elapsedMs / kScanHoldMs;
    if (i >= kScanPoseCount) return false;
    out = kScanPoses[i];
    return true;
}

}  // namespace stackchan::tracking
