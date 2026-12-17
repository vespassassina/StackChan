// Subtle idle gestures when locked on a face: soft smile, one-eye wink, tiny micro-nod.
// Pure logic, host-testable.
#pragma once
#include <cstdint>

namespace stackchan::tracking {

constexpr int64_t kGreetCooldownUs = 20LL * 1000000LL;  // min gap between first-lock greetings
constexpr int64_t kCueMinUs        = 25LL * 1000000LL;  // periodic cue while locked: 25 to 50 s
constexpr int64_t kCueSpanUs       = 25LL * 1000000LL;

enum class LockCue : uint8_t { None, Smile, WinkLeft, WinkRight, MicroNod };

class FaceLockGesture {
public:
    // roll: 0..99 pseudo-random value supplied by caller.
    LockCue step(int64_t nowUs, bool idle, bool faceSeen, int roll)
    {
        if (!idle || !faceSeen) {
            _wasSeen   = false;
            _nextCueUs = 0;
            return LockCue::None;
        }
        const int r = ((roll % 100) + 100) % 100;
        if (!_wasSeen) {
            _wasSeen   = true;
            _nextCueUs = nowUs + kCueMinUs + (kCueSpanUs * r) / 100;
            if (_lastGreetUs == 0 || nowUs - _lastGreetUs >= kGreetCooldownUs) {
                _lastGreetUs = nowUs;
                return r < 50 ? LockCue::Smile : LockCue::MicroNod;
            }
            return LockCue::None;
        }
        if (_nextCueUs > 0 && nowUs >= _nextCueUs) {
            _nextCueUs = nowUs + kCueMinUs + (kCueSpanUs * r) / 100;
            if (r < 18) return LockCue::WinkLeft;
            if (r < 36) return LockCue::WinkRight;
            if (r < 70) return LockCue::Smile;
            return LockCue::MicroNod;
        }
        return LockCue::None;
    }

private:
    bool    _wasSeen     = false;
    int64_t _lastGreetUs = 0;
    int64_t _nextCueUs   = 0;
};

}  // namespace stackchan::tracking
