#pragma once
#include <cstdint>

namespace stackchan::tracking {

// Pure helpers for face tracking: shrink a camera frame to a small RGB888
// image for the detector, and turn a face box into a -1..1 offset from centre.

enum class SrcFormat { Rgb565, Yuyv, Uyvy };

// Nearest-neighbour downscale. dst needs dw*dh*3 bytes. Rgb565 is native-endian.
void downscaleToRgb888(const uint8_t* src, int sw, int sh, SrcFormat fmt, uint8_t* dst, int dw, int dh);

// Stretch contrast in place: the 2nd and 98th percentile of luma map to 0 and 255,
// then a sqrt curve lifts shadows. Dark or backlit frames otherwise give the detector nothing.
void stretchContrast(uint8_t* rgb, int w, int h);

// What the sensor delivered, measured on the green channel of an RGB888 frame.
struct FrameStats {
    float mean;
    int   p2, p98;            // 2nd and 98th percentile
    float clippedLow;         // fraction of pixels <= 4
    float clippedHigh;        // fraction of pixels >= 251
    float sharpness;          // variance of the 4-neighbour Laplacian; low = blur or flat
};
FrameStats frameStats(const uint8_t* rgb, int w, int h);

// A lens cap, a dark room, a blown-out frame or one big flat blob of a single colour: nothing for the brain
// to look at (D-110). Flat = the 2nd to 98th percentile spread is under 12 of 255.
inline bool frameUnusable(const FrameStats& f)
{
    return f.mean < 10.f || f.mean > 245.f || f.clippedLow > 0.9f || f.clippedHigh > 0.9f || (f.p98 - f.p2) < 12;
}

struct FaceOffset {
    float x = 0;  // positive: face right of centre
    float y = 0;  // positive: face below centre
};

FaceOffset boxOffset(int left, int top, int right, int bottom, int width, int height);

// True when the box touches or leaves the frame: the face is cut off, so it is a partial face.
bool boxTouchesEdge(int left, int top, int right, int bottom, int width, int height);

// Like boxOffset, but a face cut by the frame edge is pushed outward. The visible part alone
// would centre the head too far in; a face is about as wide as 0.9 of its height.
FaceOffset boxOffsetPartial(int left, int top, int right, int bottom, int width, int height);

}  // namespace stackchan::tracking
