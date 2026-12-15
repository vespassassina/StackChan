#include "detection_filter.h"
#include <cmath>

namespace stackchan::tracking {

static float dist(float ax, float ay, float bx, float by) { return std::hypot(ax - bx, ay - by); }

Filtered DetectionFilter::update(const Detection& d)
{
    const bool accept = d.present && d.score >= kMinScore && d.size >= kMinSize;
    if (!accept) {
        _candN = 0;
        if (_locked && ++_misses > kMaxMisses) _locked = false;
        return {};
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
    if (_candN >= kAcquire) {
        _locked = true;
        _misses = 0;
        _sx = d.x;
        _sy = d.y;
        return {true, _sx, _sy};
    }
    if (_locked && ++_misses > kMaxMisses) _locked = false;
    return {};
}

}  // namespace stackchan::tracking
