#include "detection_filter.h"
#include <algorithm>
#include <cmath>

namespace stackchan::tracking {

static float dist(float ax, float ay, float bx, float by) { return std::hypot(ax - bx, ay - by); }

Filtered DetectionFilter::update(const Detection& d)
{
    const bool partial = _locked || d.edge;
    const bool accept  = d.present && d.score >= (partial ? kMinScorePartial : kMinScore) &&
                         d.size >= (partial ? kMinSizePartial : kMinSize);
    if (!accept) {
        _candN = 0;
        return miss();
    }
    const bool agrees = _candN > 0 && dist(_cx, _cy, d.x, d.y) < kNearDist;
    _candN = agrees ? _candN + 1 : 1;
    _cx = d.x;
    _cy = d.y;

    if (_locked && dist(_sx, _sy, d.x, d.y) < kLockDist) {
        _misses = 0;
        _sx += kSmoothing * (d.x - _sx);
        _sy += kSmoothing * (d.y - _sy);
        return {true, _sx, _sy};
    }
    const int need = (d.score >= kHighScore && d.size >= kMinSize) ? 1 : kAcquire;
    if (_candN >= need) {
        _locked = true;
        _misses = 0;
        _sx = d.x;
        _sy = d.y;
        return {true, _sx, _sy};
    }
    return miss();
}

Filtered DetectionFilter::miss()
{
    if (!_locked) return {};
    if (++_misses > kMaxMisses) { _locked = false; return {}; }
    if (std::fabs(_sx) < kCoastEdge && std::fabs(_sy) < kCoastEdge) return {};
    Filtered f;
    f.coast = true;
    f.x = std::clamp(_sx * kCoastGain, -1.0f, 1.0f);
    f.y = std::clamp(_sy * kCoastGain, -1.0f, 1.0f);
    return f;
}

}  // namespace stackchan::tracking
