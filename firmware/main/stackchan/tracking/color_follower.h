// Colour-blob follower: locks onto the colour of a hand/object and tracks it even while the servos move.
// 64x48 RGB grid, 5x5 box-averaged, chromaticity match (robust to brightness). Pure logic, host-testable. See docs/specs/color-follower.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace stackchan::tracking {

constexpr int     kCgW               = 64;
constexpr int     kCgH               = 48;
constexpr int     kCgN               = kCgW * kCgH;
constexpr int     kColorMinSum       = 24;      // darker pixels have noisy chromaticity
constexpr int     kColorMaxChan      = 245;     // blown-out pixels carry no colour
constexpr float   kChromaTol = 0.17f;   // |drn|+|dgn|
constexpr int     kLumaTol = 90;
constexpr int     kColorMinHits      = 4;
constexpr float   kColorWindow       = 0.45f;   // search radius around the last centroid (normalised -1..1)
constexpr float   kColorFloodFrac    = 0.45f;   // more of the frame matching = background, not a hand
constexpr float   kColorEma          = 0.7f ;
constexpr int     kColorBlobGrow     = 3;  // D-104: hold when hits exceed this multiple of the seed blob
constexpr int64_t kColorLostUs       = 2000000LL;
constexpr int64_t kColorFloodUs      = 800000LL;
constexpr int64_t kColorMaxFollowUs  = 60000000LL;
constexpr int64_t kColorCooldownUs   = 5000000LL;

struct ColorResult {
    bool  active       = false;  // locked and centroid valid this tick
    bool  returnToFace = false;  // true on the tick of release after stealing from a locked face
    float x            = 0.0f;   // -1..1
    float y            = 0.0f;
    int   hits         = 0;
};

// Downsample RGB888 (w x h) to a kCgW x kCgH RGB grid: each cell averages a 3x3 spread of samples
// over its block, so a small or distant object keeps its colour instead of hitting or missing one pixel.
inline void sampleRgbGrid(const uint8_t* rgb, int w, int h, uint8_t out[kCgN * 3])
{
    if (!rgb || w <= 0 || h <= 0) return;
    for (int gy = 0; gy < kCgH; gy++) {
        for (int gx = 0; gx < kCgW; gx++) {
            int r = 0, g = 0, b = 0;
            for (int j = 0; j < 3; j++) {
                const int sy = std::min(h - 1, (gy * h + (2 * j + 1) * h / 6) / kCgH);
                for (int i = 0; i < 3; i++) {
                    const int sx = std::min(w - 1, (gx * w + (2 * i + 1) * w / 6) / kCgW);
                    const uint8_t* s = rgb + (sy * w + sx) * 3;
                    r += s[0]; g += s[1]; b += s[2];
                }
            }
            uint8_t* d = out + (gy * kCgW + gx) * 3;
            d[0] = (uint8_t)(r / 9); d[1] = (uint8_t)(g / 9); d[2] = (uint8_t)(b / 9);
        }
    }
}

class ColorFollower {
public:
    bool locked() const { return _locked; }

    // Lock onto the colour at normalised (sx,sy). stolen = a face was locked and is being left.
    bool seed(const uint8_t grid[kCgN * 3], float sx, float sy, int64_t nowUs, bool stolen)
    {
        if (_locked) return false;
        if (_cooldownUntil > 0 && nowUs < _cooldownUntil) return false;
        const int cx0 = std::clamp((int)((sx + 1.0f) * 0.5f * kCgW), 0, kCgW - 1);
        const int cy0 = std::clamp((int)((sy + 1.0f) * 0.5f * kCgH), 0, kCgH - 1);
        // The motion centroid often sits on the edge of the hand: if the exact spot gives no blob,
        // try a ring of neighbours before giving up (field report: hard to lock on).
        static const int kOff[9][2] = {{0,0},{4,0},{-4,0},{0,4},{0,-4},{4,4},{-4,4},{4,-4},{-4,-4}};
        for (const auto& o : kOff) {
            const int cx = std::clamp(cx0 + o[0], 0, kCgW - 1);
            const int cy = std::clamp(cy0 + o[1], 0, kCgH - 1);
            if (trySeed(grid, cx, cy, nowUs, stolen)) return true;
        }
        return false;
    }

    ColorResult update(const uint8_t grid[kCgN * 3], int64_t nowUs)
    {
        ColorResult r;
        if (!_locked) return r;
        if (nowUs - _startUs >= kColorMaxFollowUs) return release(nowUs, true, "max-follow");

        int allHits = 0;
        float ax, ay;
        scan(grid, -1.0f, 1.0f, -1.0f, 1.0f, allHits, ax, ay);
        if (allHits > (int)(kColorFloodFrac * kCgN)) {
            if (_floodSinceUs == 0) _floodSinceUs = nowUs;
            if (nowUs - _floodSinceUs >= kColorFloodUs) return release(nowUs, false, "flood");
            return r;  // hold, don't chase the background
        }
        _floodSinceUs = 0;

        int hits = 0;
        float mx, my;
        scan(grid, _cx - kColorWindow, _cx + kColorWindow, _cy - kColorWindow, _cy + kColorWindow, hits, mx, my);
        if (hits < kColorMinHits) {  // lost in the window: try the whole frame once
            hits = allHits; mx = ax; my = ay;
        }
        if (hits > std::max(150, kColorBlobGrow * _seedHits)) return r;  // blob suddenly several times its seed size: background match, hold (D-104)
        if (hits >= kColorMinHits) {
            _lastHitUs = nowUs;
            _cx = mx; _cy = my;
            adapt();
            _ex += kColorEma * (mx - _ex);
            _ey += kColorEma * (my - _ey);
            r.active = true; r.x = _ex; r.y = _ey; r.hits = hits;
            return r;
        }
        if (nowUs - _lastHitUs >= kColorLostUs) return release(nowUs, false, "lost");
        return r;  // briefly lost: hold
    }

    // External release (conversation started etc.).
    ColorResult stop(int64_t nowUs) { return _locked ? release(nowUs, false, "stop") : ColorResult{}; }

    const char* lastRelease() const { return _why; }

private:
    const char* _why = "";
    bool trySeed(const uint8_t grid[kCgN * 3], int cx, int cy, int64_t nowUs, bool stolen)
    {
        float sr = 0, sg = 0, sy2 = 0;
        int n = 0;
        for (int y = std::max(0, cy - 1); y <= std::min(kCgH - 1, cy + 1); y++)
            for (int x = std::max(0, cx - 1); x <= std::min(kCgW - 1, cx + 1); x++) {
                float rn, gn; int Y;
                if (!chroma(grid + (y * kCgW + x) * 3, rn, gn, Y)) continue;
                sr += rn; sg += gn; sy2 += Y; n++;
            }
        if (n < 5) return false;
        _rn0 = _rnSeed = sr / n; _gn0 = _gnSeed = sg / n; _Y0 = (int)(sy2 / n);
        int hits = 0;
        float mx, my;
        scan(grid, -1.0f, 1.0f, -1.0f, 1.0f, hits, mx, my);
        if (hits < kColorMinHits || hits > (int)(kColorFloodFrac * kCgN)) return false;
        _seedHits = hits;
        _locked = true; _stolen = stolen;
        _startUs = _lastHitUs = nowUs;
        _floodSinceUs = 0;
        _cx = _ex = mx; _cy = _ey = my;
        return true;
    }

    ColorResult release(int64_t nowUs, bool cooldown, const char* why)
    {
        _why = why;
        ColorResult r;
        r.returnToFace = _stolen;
        _locked = false; _stolen = false;
        if (cooldown) _cooldownUntil = nowUs + kColorCooldownUs;
        return r;
    }

    static bool chroma(const uint8_t* p, float& rn, float& gn, int& Y)
    {
        const int sum = p[0] + p[1] + p[2];
        if (sum < kColorMinSum) return false;
        if (p[0] > kColorMaxChan && p[1] > kColorMaxChan && p[2] > kColorMaxChan) return false;
        rn = (float)p[0] / sum;
        gn = (float)p[1] / sum;
        Y  = (p[0] + 2 * p[1] + p[2]) / 4;
        return true;
    }

    // Follow slow lighting / white-balance drift, but never wander far from the seeded colour.
    void adapt()
    {
        if (_scanN < kColorMinHits) return;
        constexpr float kRate = 0.08f, kMaxDrift = 0.08f;
        _rn0 = std::clamp(_rn0 + kRate * (_scanRn - _rn0), _rnSeed - kMaxDrift, _rnSeed + kMaxDrift);
        _gn0 = std::clamp(_gn0 + kRate * (_scanGn - _gn0), _gnSeed - kMaxDrift, _gnSeed + kMaxDrift);
    }

    bool match(const uint8_t* p) const
    {
        float rn, gn; int Y;
        if (!chroma(p, rn, gn, Y)) return false;
        return std::fabs(rn - _rn0) + std::fabs(gn - _gn0) < kChromaTol && std::abs(Y - _Y0) < kLumaTol;
    }

    // Count matches and centroid inside a normalised window.
    void scan(const uint8_t* grid, float x0, float x1, float y0, float y1, int& hits, float& mx, float& my)
    {
        hits = 0; float sx = 0, sy = 0, sr = 0, sg = 0;
        for (int gy = 0; gy < kCgH; gy++) {
            const float ny = ((gy + 0.5f) / kCgH) * 2.0f - 1.0f;
            if (ny < y0 || ny > y1) continue;
            for (int gx = 0; gx < kCgW; gx++) {
                const float nx = ((gx + 0.5f) / kCgW) * 2.0f - 1.0f;
                if (nx < x0 || nx > x1) continue;
                if (!match(grid + (gy * kCgW + gx) * 3)) continue;
                { float rn, gn; int Y; chroma(grid + (gy * kCgW + gx) * 3, rn, gn, Y); sr += rn; sg += gn; }
                hits++; sx += nx; sy += ny;
            }
        }
        _scanN = hits;
        if (hits) { _scanRn = sr / hits; _scanGn = sg / hits; }
        mx = hits ? sx / hits : 0.0f;
        my = hits ? sy / hits : 0.0f;
    }

    bool    _locked = false, _stolen = false;
    float   _rn0 = 0, _gn0 = 0, _rnSeed = 0, _gnSeed = 0, _scanRn = 0, _scanGn = 0;
    int     _scanN = 0;
    int     _Y0 = 0;
    float   _cx = 0, _cy = 0, _ex = 0, _ey = 0;
    int64_t _startUs = 0, _lastHitUs = 0, _floodSinceUs = 0, _cooldownUntil = 0;
    int     _seedHits = 1000000;
};

}  // namespace stackchan::tracking
