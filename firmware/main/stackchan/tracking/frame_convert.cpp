#include "frame_convert.h"
#include <algorithm>

namespace stackchan::tracking {

static uint8_t clamp8(int v)
{
    return static_cast<uint8_t>(std::min(255, std::max(0, v)));
}

void downscaleToRgb888(const uint8_t* src, int sw, int sh, SrcFormat fmt, uint8_t* dst, int dw, int dh)
{
    if (!src || !dst || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    for (int y = 0; y < dh; y++) {
        const int sy = y * sh / dh;
        for (int x = 0; x < dw; x++) {
            const int sx = x * sw / dw;
            uint8_t* out = dst + (y * dw + x) * 3;
            if (fmt == SrcFormat::Rgb565) {
                const uint8_t* p = src + (sy * sw + sx) * 2;
                const uint16_t v = static_cast<uint16_t>(p[0] | (p[1] << 8));
                const int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
                out[0] = static_cast<uint8_t>((r << 3) | (r >> 2));
                out[1] = static_cast<uint8_t>((g << 2) | (g >> 4));
                out[2] = static_cast<uint8_t>((b << 3) | (b >> 2));
            } else {
                const uint8_t* row = src + sy * sw * 2;
                const int pair     = (sx / 2) * 4;
                const bool uyvy    = fmt == SrcFormat::Uyvy;
                const int yy       = row[pair + (uyvy ? 1 : 0) + (sx & 1) * 2];
                const int u        = row[pair + (uyvy ? 0 : 1)] - 128;
                const int v        = row[pair + (uyvy ? 2 : 3)] - 128;
                out[0]             = clamp8(yy + ((359 * v) >> 8));
                out[1]             = clamp8(yy - ((88 * u + 183 * v) >> 8));
                out[2]             = clamp8(yy + ((454 * u) >> 8));
            }
        }
    }
}

FaceOffset boxOffset(int left, int top, int right, int bottom, int width, int height)
{
    FaceOffset o;
    if (width <= 0 || height <= 0) return o;
    const float cx = (left + right) * 0.5f, cy = (top + bottom) * 0.5f;
    o.x            = std::clamp((cx - width * 0.5f) / (width * 0.5f), -1.0f, 1.0f);
    o.y            = std::clamp((cy - height * 0.5f) / (height * 0.5f), -1.0f, 1.0f);
    return o;
}

}  // namespace stackchan::tracking
