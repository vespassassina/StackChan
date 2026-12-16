#include <cmath>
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

static constexpr int   kEdgeMargin = 2;
static constexpr float kFaceAspect = 0.9f;  // width / height of a face box

bool boxTouchesEdge(int left, int top, int right, int bottom, int width, int height)
{
    return left <= kEdgeMargin || top <= kEdgeMargin || right >= width - kEdgeMargin || bottom >= height - kEdgeMargin;
}

FaceOffset boxOffsetPartial(int left, int top, int right, int bottom, int width, int height)
{
    FaceOffset o;
    if (width <= 0 || height <= 0) return o;
    const float w = right - left, h = bottom - top;
    float cx = (left + right) * 0.5f, cy = (top + bottom) * 0.5f;
    const bool l = left <= kEdgeMargin, r = right >= width - kEdgeMargin;
    const bool t = top <= kEdgeMargin, b = bottom >= height - kEdgeMargin;
    const float wantW = std::max(w, kFaceAspect * h), wantH = std::max(h, w / kFaceAspect);
    if (l != r) cx = l ? right - wantW * 0.5f : left + wantW * 0.5f;
    if (t != b) cy = t ? bottom - wantH * 0.5f : top + wantH * 0.5f;
    o.x = std::clamp((cx - width * 0.5f) / (width * 0.5f), -1.0f, 1.0f);
    o.y = std::clamp((cy - height * 0.5f) / (height * 0.5f), -1.0f, 1.0f);
    return o;
}

void stretchContrast(uint8_t* rgb, int w, int h)
{
    if (!rgb || w <= 0 || h <= 0) return;
    const int n = w * h;
    int hist[256] = {0};
    for (int i = 0; i < n; i++) hist[rgb[i * 3 + 1]]++;
    int lo = 0, hi = 255, acc = 0;
    const int cut = n / 50;
    for (int v = 0; v < 256; v++) { acc += hist[v]; if (acc > cut) { lo = v; break; } }
    acc = 0;
    for (int v = 255; v >= 0; v--) { acc += hist[v]; if (acc > cut) { hi = v; break; } }
    // Shadow lift only for dark frames; a well-exposed one is just stretched.
    long sum = 0;
    for (int v = 0; v < 256; v++) sum += (long)v * hist[v];
    const float mean  = (float)sum / n;
    const float gamma = mean < 50 ? 0.5f : (mean < 80 ? 0.75f : 1.0f);
    uint8_t lut[256];
    const bool stretch = hi - lo >= 8;
    for (int v = 0; v < 256; v++) {
        float x = stretch ? (float)(v - lo) / (hi - lo) : v / 255.0f;
        x = x < 0 ? 0 : x > 1 ? 1 : x;
        lut[v] = (uint8_t)(255.0f * std::pow(x, gamma) + 0.5f);  // gamma 0.5 lifts shadows (backlit faces)
    }
    for (int i = 0; i < n * 3; i++) rgb[i] = lut[rgb[i]];
}

FrameStats frameStats(const uint8_t* rgb, int w, int h)
{
    FrameStats f{};
    if (!rgb || w < 3 || h < 3) return f;
    const int n = w * h;
    int hist[256] = {0};
    double sum = 0;
    for (int i = 0; i < n; i++) { hist[rgb[i * 3 + 1]]++; sum += rgb[i * 3 + 1]; }
    f.mean = (float)(sum / n);
    int acc = 0;
    f.p2 = 0; f.p98 = 255;
    for (int v = 0; v < 256; v++) { acc += hist[v]; if (acc > n / 50) { f.p2 = v; break; } }
    acc = 0;
    for (int v = 255; v >= 0; v--) { acc += hist[v]; if (acc > n / 50) { f.p98 = v; break; } }
    int lo = 0, hi = 0;
    for (int v = 0; v <= 4; v++) lo += hist[v];
    for (int v = 251; v < 256; v++) hi += hist[v];
    f.clippedLow = (float)lo / n;
    f.clippedHigh = (float)hi / n;
    double ls = 0, lq = 0;
    int c = 0;
    for (int y = 1; y < h - 1; y++)
        for (int x = 1; x < w - 1; x++) {
            auto g = [&](int xx, int yy) { return (int)rgb[(yy * w + xx) * 3 + 1]; };
            const double l = 4 * g(x, y) - g(x - 1, y) - g(x + 1, y) - g(x, y - 1) - g(x, y + 1);
            ls += l; lq += l * l; c++;
        }
    f.sharpness = (float)(lq / c - (ls / c) * (ls / c));
    return f;
}

}  // namespace stackchan::tracking
