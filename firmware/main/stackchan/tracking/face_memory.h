// Remembers the last 3 distinct good face positions (yaw, pitch in 0.1 deg units).
// In idle, after a face has been gone for 60 s, revisits them in turn and dwells
// briefly so the detector can spot a face there. Pure logic, host-testable.
#pragma once
#include <cstdint>
#include <cstdlib>

namespace stackchan::tracking {

constexpr int     kFaceMemSlots      = 3;
constexpr int     kFaceMemMergeYaw   = 150;  // 15 deg: closer updates the same spot instead of taking another slot
constexpr int     kFaceMemMergePitch = 100;  // 10 deg
constexpr int64_t kRevisitAfterUs    = 60LL * 1000000LL;  // face is "gone" after 60 s unseen; then start revisiting
constexpr int64_t kRevisitGapUs      = 30LL * 1000000LL;  // wait 30 s between idle revisits
constexpr int64_t kRevisitDwellUs    = 6LL * 1000000LL;   // hold at the saved pose for 6 s while scanning

struct FacePose {
    int yaw   = 0;
    int pitch = 0;
};

struct RevisitAction {
    bool     move     = false;  // true on the tick we should command the head to pose
    bool     dwelling = false;  // true while holding at a saved pose to scan for a face
    FacePose pose;
};

class FaceMemory {
public:
    void record(int yaw, int pitch)
    {
        for (int i = 0; i < _count; i++) {
            if (std::abs(_slots[i].yaw - yaw) <= kFaceMemMergeYaw &&
                std::abs(_slots[i].pitch - pitch) <= kFaceMemMergePitch) {
                for (int j = i; j > 0; j--) _slots[j] = _slots[j - 1];
                _slots[0] = {yaw, pitch};
                return;
            }
        }
        const int limit = _count < kFaceMemSlots ? _count : kFaceMemSlots - 1;
        for (int j = limit; j > 0; j--) _slots[j] = _slots[j - 1];
        if (_count < kFaceMemSlots) _count++;
        _slots[0] = {yaw, pitch};
    }

    int count() const { return _count; }
    FacePose slot(int i) const { return _slots[i]; }

    RevisitAction step(int64_t nowUs, bool idle, bool faceActive)
    {
        if (faceActive) {
            _lastFaceUs    = nowUs;
            _dwelling      = false;
            _nextIdx       = 0;
            _lastRevisitUs = 0;
            return {};
        }
        if (!idle || _count == 0 || _lastFaceUs == 0) {
            _dwelling = false;
            return {};
        }
        if (_dwelling) {
            if (nowUs - _dwellStartUs < kRevisitDwellUs) return {false, true, _dwellPose};
            _dwelling      = false;
            _lastRevisitUs = nowUs;
            return {};
        }
        const int64_t waitUs = _lastRevisitUs == 0 ? kRevisitAfterUs : kRevisitGapUs;
        const int64_t refUs  = _lastRevisitUs == 0 ? _lastFaceUs : _lastRevisitUs;
        if (nowUs - refUs >= waitUs) {
            _dwellPose    = _slots[_nextIdx % _count];
            _nextIdx      = (_nextIdx + 1) % _count;
            _dwelling     = true;
            _dwellStartUs = nowUs;
            return {true, true, _dwellPose};
        }
        return {};
    }

private:
    FacePose _slots[kFaceMemSlots];
    int      _count         = 0;
    int      _nextIdx       = 0;
    bool     _dwelling      = false;
    FacePose _dwellPose;
    int64_t  _lastFaceUs    = 0;
    int64_t  _dwellStartUs  = 0;
    int64_t  _lastRevisitUs = 0;
};

}  // namespace stackchan::tracking
