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

struct FaceOffset {
    float x = 0;  // positive: face right of centre
    float y = 0;  // positive: face below centre
};

FaceOffset boxOffset(int left, int top, int right, int bottom, int width, int height);

}  // namespace stackchan::tracking
