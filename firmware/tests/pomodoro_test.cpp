#include <stackchan/cards/pomodoro.h>
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace stackchan::cards;

#define CHECK(c) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

int main()
{
    Pomodoro p;
    CHECK(!p.running());
    CHECK(p.update(1000) == PomodoroEvent::None);

    p.start(1000);
    CHECK(p.running());
    CHECK(p.phase() == PomodoroPhase::Work);
    CHECK(p.remainingSeconds(1000) == 25 * 60);
    CHECK(p.remainingSeconds(1000 + 61000) == 25 * 60 - 61);
    CHECK(p.update(1000 + 25 * 60 * 1000 - 1) == PomodoroEvent::None);

    // work ends -> short break
    CHECK(p.update(1000 + 25 * 60 * 1000) == PomodoroEvent::BreakStarted);
    CHECK(p.phase() == PomodoroPhase::ShortBreak);
    CHECK(p.completed() == 1);
    CHECK(p.remainingSeconds(1000 + 25 * 60 * 1000) == 5 * 60);

    // break ends -> work again
    uint32_t t = 1000 + 30 * 60 * 1000;
    CHECK(p.update(t) == PomodoroEvent::WorkStarted);
    CHECK(p.phase() == PomodoroPhase::Work);

    // 4th work block ends -> long break
    for (int i = 0; i < 2; ++i) {
        t += 25 * 60 * 1000;
        CHECK(p.update(t) == PomodoroEvent::BreakStarted);
        t += (p.phase() == PomodoroPhase::ShortBreak ? 5 : 15) * 60 * 1000;
        CHECK(p.update(t) == PomodoroEvent::WorkStarted);
    }
    t += 25 * 60 * 1000;
    CHECK(p.update(t) == PomodoroEvent::BreakStarted);
    CHECK(p.phase() == PomodoroPhase::LongBreak);
    CHECK(p.completed() == 4);

    // late tick (device was busy) advances one phase only
    CHECK(p.update(t + 100 * 60 * 1000) == PomodoroEvent::WorkStarted);
    CHECK(p.update(t + 100 * 60 * 1000) == PomodoroEvent::None);

    p.stop();
    CHECK(!p.running());
    CHECK(p.update(t + 999999999u) == PomodoroEvent::None);

    // millis wraparound
    Pomodoro w;
    w.start(0xFFFFFFFFu - 1000);
    CHECK(w.update(0xFFFFFFFFu) == PomodoroEvent::None);
    CHECK(w.remainingSeconds(500) == 25 * 60 - 1);

    // formatting
    char buf[8];
    formatMinSec(25 * 60, buf, sizeof buf);
    CHECK(std::strcmp(buf, "25:00") == 0);
    formatMinSec(61, buf, sizeof buf);
    CHECK(std::strcmp(buf, "01:01") == 0);
    formatMinSec(0, buf, sizeof buf);
    CHECK(std::strcmp(buf, "00:00") == 0);

    CHECK(std::strcmp(phaseName(PomodoroPhase::Work), "Focus") == 0);
    CHECK(std::strcmp(phaseName(PomodoroPhase::ShortBreak), "Break") == 0);
    CHECK(std::strcmp(phaseName(PomodoroPhase::LongBreak), "Long break") == 0);

    std::puts("pomodoro_test ok");
    return 0;
}
