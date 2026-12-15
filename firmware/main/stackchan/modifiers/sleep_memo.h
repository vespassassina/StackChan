// Remembers what the robot was doing before it went to sleep, so wake can restore it.
// A second sleep must not overwrite the memory with the sleeping state.
#pragma once
#include <optional>
#include <utility>

namespace stackchan {

template <typename State>
class SleepMemo {
public:
    bool asleep() const { return _saved.has_value(); }

    // True if this call put it to sleep; false if it already was.
    bool sleep(State current)
    {
        if (_saved) return false;
        _saved = std::move(current);
        return true;
    }

    // The state to restore, or nothing if it was awake.
    std::optional<State> wake()
    {
        auto s = std::move(_saved);
        _saved.reset();
        return s;
    }

private:
    std::optional<State> _saved;
};

}  // namespace stackchan
