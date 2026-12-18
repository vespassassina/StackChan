// 16x12 luma-grid non-face motion tracker with servo self-motion gate and hand-wave steal.
// Pure logic, host-testable.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace stackchan::tracking {

constexpr int     kGridW             = 16;
constexpr int     kGridH             = 12;
constexpr int     kGridN             = kGridW * kGridH;
constexpr int     kCellDiff          = 14;   // per-cell green-channel delta (0..255) (D-084)
constexpr int     kMinCellsIdle      = 3;    // min active cells when no face is locked (D-084)
constexpr int     kMinCellsSteal     = 6;    // higher bar to steal focus from a locked face
constexpr int     kMaxCells          = 150;  // above this = global light/exposure jump, ignore (allows close hand, D-084)
constexpr int     kServoStillUnits   = 15;   // 1.5 deg: head must be still between frames to diff
constexpr float   kFaceMaskRadius    = 0.20f;  // mask subtle face/mouth jitter only, not a hand in front (D-084)
constexpr int64_t kMotionHoldUs      = 2500000LL;  // 2.5 s after motion stops -> return to face
constexpr int64_t kMotionMaxChaseUs  = 8000000LL;  // 8 s max continuous chase (anti-fan/TV)
constexpr int64_t kMotionCooldownUs  = 10000000LL; // 10 s cooldown after hitting max chase

struct MotionResult {
    bool  active       = false;  // motion detected this frame (or holding briefly)
    bool  steal        = false;  // true while motion has stolen focus from a locked face
    bool  returnToFace = false;  // true on the tick motion ends after stealing -> return to FaceMemory[0]
    float x            = 0.0f;   // -1..1
    float y            = 0.0f;   // -1..1
    int   cells        = 0;
};

// Downsample RGB888 (w x h) green channel to kGridW x kGridH luma bytes.
inline void sampleLumaGrid(const uint8_t* rgb, int w, int h, uint8_t out[kGridN])
{
    if (!rgb || w <= 0 || h <= 0) return;
    for (int gy = 0; gy < kGridH; gy++) {
        const int sy = (gy * h + h / 2) / kGridH;
        for (int gx = 0; gx < kGridW; gx++) {
            const int sx = (gx * w + w / 2) / kGridW;
            out[gy * kGridW + gx] = rgb[(sy * w + sx) * 3 + 1];
        }
    }
}

class MotionGrid {
public:
    // Call when a servo move was just commanded so the next frame refreshes the baseline instead of diffing.
    void notifyMoved() { _skipNext = true; }

    MotionResult updateGrid(const uint8_t grid[kGridN], int curYaw, int curPitch, int64_t nowUs,
                            bool faceLocked, float faceX, float faceY, bool bypassMask = false)
    {
        MotionResult r;
        const bool headMoved = !_hasPrev || _skipNext ||
                               std::abs(curYaw - _prevYaw) > kServoStillUnits ||
                               std::abs(curPitch - _prevPitch) > kServoStillUnits;
        _prevYaw   = curYaw;
        _prevPitch = curPitch;
        _skipNext  = false;

        if (headMoved) {
            std::copy(grid, grid + kGridN, _prev);
            _hasPrev = true;
            // Preserve existing hold/steal state without falsely triggering new motion.
            return holdState(nowUs);
        }

        // Compute cell diffs against previous frame, then update baseline.
        int totalCells = 0, maskedCells = 0;
        float sumX = 0, sumY = 0;
        for (int gy = 0; gy < kGridH; gy++) {
            const float ny = ((gy + 0.5f) / kGridH) * 2.0f - 1.0f;
            for (int gx = 0; gx < kGridW; gx++) {
                const int idx = gy * kGridW + gx;
                const int d   = std::abs((int)grid[idx] - (int)_prev[idx]);
                _prev[idx]    = grid[idx];
                if (d <= kCellDiff) continue;
                totalCells++;
                const float nx = ((gx + 0.5f) / kGridW) * 2.0f - 1.0f;
                if (faceLocked && !_stealing && !bypassMask && std::hypot(nx - faceX, ny - faceY) < kFaceMaskRadius) continue;
                maskedCells++;
                sumX += nx;
                sumY += ny;
            }
        }

        const bool inCooldown = _cooldownUntil > 0 && nowUs < _cooldownUntil;
        const int  needCells  = (faceLocked && !_stealing) ? kMinCellsSteal : kMinCellsIdle;
        const bool hit        = !inCooldown && totalCells <= kMaxCells && maskedCells >= needCells;

        if (hit) {
            if (_chaseStartUs == 0) _chaseStartUs = nowUs;
            if (nowUs - _chaseStartUs >= kMotionMaxChaseUs) {
                // Continuous motion (fan/TV): abort chase and enter cooldown.
                const bool wasSteal = _stealing;
                _stealing      = false;
                _chaseStartUs  = 0;
                _lastMotionUs  = 0;
                _cooldownUntil = nowUs + kMotionCooldownUs;
                r.returnToFace = wasSteal;
                return r;
            }
            if (faceLocked) _stealing = true;
            _lastMotionUs = nowUs;
            _lastX        = sumX / maskedCells;
            _lastY        = sumY / maskedCells;
            r.active      = true;
            r.steal       = _stealing;
            r.x           = _lastX;
            r.y           = _lastY;
            r.cells       = maskedCells;
            return r;
        }
        return holdState(nowUs);
    }

    MotionResult updateRgb(const uint8_t* rgb, int w, int h, int curYaw, int curPitch, int64_t nowUs,
                           bool faceLocked, float faceX, float faceY)
    {
        uint8_t grid[kGridN];
        sampleLumaGrid(rgb, w, h, grid);
        return updateGrid(grid, curYaw, curPitch, nowUs, faceLocked, faceX, faceY);
    }

    bool stealing() const { return _stealing; }

private:
    MotionResult holdState(int64_t nowUs)
    {
        MotionResult r;
        if (_lastMotionUs > 0 && nowUs - _lastMotionUs < kMotionHoldUs) {
            r.active = false;  // don't re-command servo while holding, just keep steal flag alive
            r.steal  = _stealing;
            r.x      = _lastX;
            r.y      = _lastY;
            return r;
        }
        if (_lastMotionUs > 0) {
            const bool wasSteal = _stealing;
            _stealing     = false;
            _chaseStartUs = 0;
            _lastMotionUs = 0;
            r.returnToFace = wasSteal;
        }
        return r;
    }

    uint8_t _prev[kGridN]  = {};
    bool    _hasPrev       = false;
    bool    _skipNext      = false;
    int     _prevYaw       = 0;
    int     _prevPitch     = 0;
    bool    _stealing      = false;
    int64_t _chaseStartUs  = 0;
    int64_t _lastMotionUs  = 0;
    int64_t _cooldownUntil = 0;
    float   _lastX         = 0.0f;
    float   _lastY         = 0.0f;
};

}  // namespace stackchan::tracking
