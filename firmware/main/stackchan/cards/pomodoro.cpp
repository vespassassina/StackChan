#include "pomodoro.h"
#include <cstdio>

namespace stackchan::cards {

uint32_t Pomodoro::phaseSeconds() const
{
    switch (_phase) {
        case PomodoroPhase::Work:       return kWorkSeconds;
        case PomodoroPhase::ShortBreak: return kShortBreakSeconds;
        case PomodoroPhase::LongBreak:  return kLongBreakSeconds;
    }
    return kWorkSeconds;
}

void Pomodoro::start(uint32_t nowMs)
{
    _running = true;
    _phase = PomodoroPhase::Work;
    _phaseStartMs = nowMs;
    _completed = 0;
}

void Pomodoro::stop()
{
    _running = false;
}

uint32_t Pomodoro::remainingSeconds(uint32_t nowMs) const
{
    if (!_running) return 0;
    const uint32_t elapsed = (nowMs - _phaseStartMs) / 1000;  // unsigned: survives wraparound
    const uint32_t total = phaseSeconds();
    return elapsed >= total ? 0 : total - elapsed;
}

PomodoroEvent Pomodoro::update(uint32_t nowMs)
{
    if (!_running) return PomodoroEvent::None;
    if (nowMs - _phaseStartMs < phaseSeconds() * 1000u) return PomodoroEvent::None;

    _phaseStartMs = nowMs;
    if (_phase == PomodoroPhase::Work) {
        ++_completed;
        _phase = (_completed % kBlocksBeforeLongBreak == 0) ? PomodoroPhase::LongBreak : PomodoroPhase::ShortBreak;
        return PomodoroEvent::BreakStarted;
    }
    _phase = PomodoroPhase::Work;
    return PomodoroEvent::WorkStarted;
}

const char* phaseName(PomodoroPhase phase)
{
    switch (phase) {
        case PomodoroPhase::Work:       return "Focus";
        case PomodoroPhase::ShortBreak: return "Break";
        case PomodoroPhase::LongBreak:  return "Long break";
    }
    return "";
}

void formatMinSec(uint32_t seconds, char* out, size_t size)
{
    std::snprintf(out, size, "%02u:%02u", static_cast<unsigned>(seconds / 60), static_cast<unsigned>(seconds % 60));
}

}  // namespace stackchan::cards
