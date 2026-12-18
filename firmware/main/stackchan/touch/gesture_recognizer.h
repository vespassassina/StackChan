// Pure head-touch gesture recognizer. Three zones in, gestures out.
// Press, Release and Swipe* fire at once (as before). Tap, DoubleTap,
// LongPress and DoubleSwipe* are new: a double tap emits Tap, Tap, DoubleTap.
#pragma once
#include <cstdint>

namespace stackchan::touch {

enum class Gesture : uint8_t {
    None,
    Press,
    Release,
    SwipeForward,
    SwipeBackward,
    Tap,
    DoubleTap,
    LongPress,
    DoubleSwipeForward,
    DoubleSwipeBackward,
};

struct Config {
    int min_intensity        = 2;    // 1 is hover/drift; 2-3 (confirmed across 2 polls in HAL) is a real touch (D-080)
    uint32_t min_press_ms    = 50;   // 2+ pads or moving stroke: catches natural 150-200 ms pets on first pass (D-081)
    uint32_t min_single_ms   = 250;  // 1 pad: rejects short blips while staying responsive (D-080)
    int swipe_threshold      = 55;   // position delta, -100..100: rejects drifted pad + blip (50), catches real strokes (D-081)
    uint32_t tap_max_ms      = 600;  // longer than this is a hold, not a tap
    uint32_t double_gap_ms   = 750;  // max release-to-second-touch gap for a double tap
    uint32_t long_press_ms   = 800;
    uint32_t double_swipe_ms = 900;  // max swipe-to-swipe gap
};

constexpr int kMaxEvents = 4;

class Recognizer {
public:
    explicit Recognizer(const Config& cfg = Config()) : _cfg(cfg) {}

    // One sample per poll. Writes up to kMaxEvents gestures into out; returns count.
    int update(const uint8_t intensity[3], uint32_t now_ms, Gesture out[kMaxEvents]);

private:
    enum class State : uint8_t { Idle, Touched, Swiping };
    Config _cfg;
    State _state            = State::Idle;
    bool _candidate         = false;  // touched, not yet long enough to count
    uint32_t _candidate_ms  = 0;
    int _candidate_pos      = 0;
    bool _candidate_multi   = false;  // 2+ pads, or the touch moved: a hand, not a ghost
    int _start_pos          = 0;
    uint32_t _press_ms      = 0;
    bool _long_fired        = false;
    bool _have_tap          = false;  // a tap is waiting for a second one
    bool _second_tap        = false;
    uint32_t _last_tap_ms   = 0;
    int _last_swipe_dir     = 0;  // +1 forward, -1 backward
    uint32_t _last_swipe_ms = 0;
    bool _have_swipe        = false;
};

// Sits before the recognizer (D-049). While the head moves (quiet == false)
// the pads read as no touch. After a move a touch counts only once the pads
// have read clear: a drifted, stuck-on pad cannot press again after every move.
// A pad on for stuck_ms asks once for a sensor recalibration.
class Gate {
public:
    explicit Gate(uint32_t stuck_ms = 4000) : _stuck_ms(stuck_ms) {}
    void filter(const uint8_t in[3], bool quiet, uint32_t now_ms, uint8_t out[3]);
    bool takeRecalibrate();  // true once per stuck episode

private:
    static constexpr int kClearPolls = 5;  // 250 ms continuous clear before re-arming (D-078)
    uint32_t _stuck_ms;
    bool _armed      = true;
    int _clear_count = 0;
    bool _on         = false;
    uint32_t _on_ms  = 0;
    bool _recal      = false;
};

}  // namespace stackchan::touch
