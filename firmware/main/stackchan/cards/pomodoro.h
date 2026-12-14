#pragma once
#include <cstddef>
#include <cstdint>

namespace stackchan::cards {

// Pure pomodoro state machine. No hardware, no clock: the caller passes millis().
// 25 min focus, 5 min break, 15 min long break after every 4th focus block.

enum class PomodoroPhase { Work, ShortBreak, LongBreak };
enum class PomodoroEvent { None, BreakStarted, WorkStarted };

constexpr uint32_t kWorkSeconds       = 25 * 60;
constexpr uint32_t kShortBreakSeconds = 5 * 60;
constexpr uint32_t kLongBreakSeconds  = 15 * 60;
constexpr int kBlocksBeforeLongBreak  = 4;

class Pomodoro {
public:
    void start(uint32_t nowMs);
    void stop();
    bool running() const { return _running; }
    PomodoroPhase phase() const { return _phase; }
    int completed() const { return _completed; }
    uint32_t remainingSeconds(uint32_t nowMs) const;
    // Moves at most one phase per call, so a late tick never skips a break.
    PomodoroEvent update(uint32_t nowMs);

private:
    uint32_t phaseSeconds() const;
    bool _running = false;
    PomodoroPhase _phase = PomodoroPhase::Work;
    uint32_t _phaseStartMs = 0;
    int _completed = 0;
};

const char* phaseName(PomodoroPhase phase);
void formatMinSec(uint32_t seconds, char* out, size_t size);

}  // namespace stackchan::cards
