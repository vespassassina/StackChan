#include "gesture_recognizer.h"

namespace stackchan::touch {

namespace {
int position(const uint8_t in[3], int& max_out)
{
    int total = in[0] + in[1] + in[2];
    max_out   = in[0] > in[1] ? in[0] : in[1];
    if (in[2] > max_out) max_out = in[2];
    if (total == 0) return 0;
    return (in[0] * -100 + in[2] * 100) / total;
}
}  // namespace

int Recognizer::update(const uint8_t intensity[3], uint32_t now_ms, Gesture out[kMaxEvents])
{
    int n = 0;
    int mx;
    int pos       = position(intensity, mx);
    bool touched  = mx >= _cfg.min_intensity;
    int pads      = (intensity[0] >= _cfg.min_intensity) + (intensity[1] >= _cfg.min_intensity) +
               (intensity[2] >= _cfg.min_intensity);
    auto emit     = [&](Gesture g) {
        if (n < kMaxEvents) out[n++] = g;
    };

    switch (_state) {
        case State::Idle:
            if (!touched) {
                _candidate = false;
            } else if (!_candidate) {
                _candidate       = true;
                _candidate_ms    = now_ms;
                _candidate_pos   = pos;
                _candidate_multi = false;
            } else {
                int moved = pos - _candidate_pos;
                if (pads >= 2 || moved > _cfg.swipe_threshold || moved < -_cfg.swipe_threshold) _candidate_multi = true;
                uint32_t need = _candidate_multi ? _cfg.min_press_ms : _cfg.min_single_ms;
                if (now_ms - _candidate_ms < need) break;
                _candidate  = false;
                _state      = State::Touched;
                _start_pos  = _candidate_pos;  // measure swipe from where the finger landed, not mid-stroke (D-080)
                _press_ms   = _candidate_ms;
                _long_fired = false;
                // Decide at press time whether this touch can finish a double tap (gap measured from touch-down).
                _second_tap = _have_tap && (_candidate_ms - _last_tap_ms) <= _cfg.double_gap_ms;
                emit(Gesture::Press);
                // If the finger already swept past swipe_threshold during debounce, emit Swipe immediately.
                int delta = pos - _start_pos;
                if (delta > _cfg.swipe_threshold || delta < -_cfg.swipe_threshold) {
                    int dir   = delta > 0 ? 1 : -1;
                    _state    = State::Swiping;
                    _have_tap = false;
                    emit(dir > 0 ? Gesture::SwipeForward : Gesture::SwipeBackward);
                    if (_have_swipe && dir == _last_swipe_dir && (now_ms - _last_swipe_ms) <= _cfg.double_swipe_ms) {
                        emit(dir > 0 ? Gesture::DoubleSwipeForward : Gesture::DoubleSwipeBackward);
                        _have_swipe = false;
                    } else {
                        _have_swipe     = true;
                        _last_swipe_dir = dir;
                        _last_swipe_ms  = now_ms;
                    }
                }
            }
            break;

        case State::Touched:
            if (!touched) {
                _state = State::Idle;
                emit(Gesture::Release);
                if (!_long_fired && (now_ms - _press_ms) <= _cfg.tap_max_ms) {
                    emit(Gesture::Tap);
                    if (_second_tap) {
                        emit(Gesture::DoubleTap);
                        _have_tap = false;
                    } else {
                        _have_tap    = true;
                        _last_tap_ms = now_ms;
                    }
                } else {
                    _have_tap = false;
                }
            } else {
                int delta = pos - _start_pos;
                if (delta > _cfg.swipe_threshold || delta < -_cfg.swipe_threshold) {
                    int dir   = delta > 0 ? 1 : -1;
                    _state    = State::Swiping;
                    _have_tap = false;
                    emit(dir > 0 ? Gesture::SwipeForward : Gesture::SwipeBackward);
                    if (_have_swipe && dir == _last_swipe_dir && (now_ms - _last_swipe_ms) <= _cfg.double_swipe_ms) {
                        emit(dir > 0 ? Gesture::DoubleSwipeForward : Gesture::DoubleSwipeBackward);
                        _have_swipe = false;
                    } else {
                        _have_swipe     = true;
                        _last_swipe_dir = dir;
                        _last_swipe_ms  = now_ms;
                    }
                } else if (!_long_fired && (now_ms - _press_ms) >= _cfg.long_press_ms) {
                    _long_fired = true;
                    _have_tap   = false;
                    emit(Gesture::LongPress);
                }
            }
            break;

        case State::Swiping:
            if (!touched) {
                _state = State::Idle;
                emit(Gesture::Release);
                _last_swipe_ms = now_ms;  // gap counts from lift-off
            }
            break;
    }
    return n;
}

void Gate::filter(const uint8_t in[3], bool quiet, uint32_t now_ms, uint8_t out[3])
{
    bool any = in[0] || in[1] || in[2];
    if (!any) {
        _on = false;
    } else if (!_on) {
        _on = true;
        _on_ms = now_ms;
    } else if (now_ms - _on_ms >= _stuck_ms) {
        _recal = true;
        _on_ms = now_ms;  // ask again only after another stuck_ms
    }

    if (!quiet) {
        _armed       = false;
        _clear_count = 0;
    } else if (!any) {
        if (++_clear_count >= kClearPolls) _armed = true;
    } else {
        _clear_count = 0;
    }

    bool pass = quiet && _armed;
    for (int k = 0; k < 3; k++) out[k] = pass ? in[k] : 0;
}

bool Gate::takeRecalibrate()
{
    bool r = _recal;
    _recal = false;
    return r;
}

}  // namespace stackchan::touch
