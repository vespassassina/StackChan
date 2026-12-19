#include "led_driver.h"
#include <hal/hal.h>
#include <stackchan/sensors/light_state.h>
#include <atomic>
#include <cstring>

namespace stackchan::leds {

static std::atomic<uint8_t> g_phase{static_cast<uint8_t>(Phase::Idle)};
static std::atomic<uint8_t> g_mood{static_cast<uint8_t>(Mood::Neutral)};

void setPhase(Phase p)
{
    g_phase = static_cast<uint8_t>(p);
    // A reply ends back at idle; the next interaction starts calm.
    if (p == Phase::Idle) g_mood = static_cast<uint8_t>(Mood::Neutral);
}

void setMood(Mood m)
{
    g_mood = static_cast<uint8_t>(m);
}

static std::atomic<uint32_t> g_rainbow_at{0};  // millis()+1 when started, 0 = never
static std::atomic<uint32_t> g_rainbow_ms{kRainbowMs};

void playRainbow(uint32_t duration_ms)
{
    g_rainbow_ms = duration_ms > 0 ? duration_ms : kRainbowMs;
    g_rainbow_at = GetHAL().millis() + 1;
}

static std::atomic<uint32_t> g_cue_at{0};
static std::atomic<uint8_t> g_cue{0};
static std::atomic<bool> g_searching{false};
static std::atomic<uint8_t> g_track{0};
static std::atomic<uint32_t> g_track_at{0};
static std::atomic<bool> g_alarm{false};
static std::atomic<bool> g_sweep{false};

void playCue(Cue c)
{
    g_cue    = static_cast<uint8_t>(c);
    g_cue_at = GetHAL().millis() + 1;
}

void flashFound()
{
    playCue(Cue::Found);
}

void setSweep(bool on)
{
    g_sweep = on;
}

void setAlarm(bool on)
{
    g_alarm = on;
}

void setTracking(Track k)
{
    g_track    = static_cast<uint8_t>(k);
    g_track_at = GetHAL().millis() + 1;  // 0 means never
}

Phase phase()
{
    return static_cast<Phase>(g_phase.load());
}

Track freshTrack()
{
    const uint32_t ta = g_track_at.load();
    if (ta == 0 || GetHAL().millis() - (ta - 1) >= 1200) return Track::None;
    return static_cast<Track>(g_track.load());
}

bool searching()
{
    return g_searching.load();
}

void setSearching(bool on)
{
    g_searching = on;
}

void tick()
{
    static uint32_t last = 0;
    static Frame prev{};
    static bool prev_valid = false;

    uint32_t now = GetHAL().millis();
    if (now - last < 20) return;  // 50 Hz refresh for smoother fades (D-076)
    last = now;

    State s{static_cast<Phase>(g_phase.load()), static_cast<Mood>(g_mood.load())};
    Frame f;
    if (s.phase == Phase::Idle) {
        // Not interacting: dark, except error, low battery, and (outside sleep hours) alarms and attention cues.
        const uint32_t cu = g_cue_at.load();
        const Cue cue     = static_cast<Cue>(g_cue.load());
        const bool night  = stackchan::sensors::nightActive.load();
        const uint32_t rb    = g_rainbow_at.load();
        const uint32_t rb_ms = g_rainbow_ms.load();
        if (rb != 0 && !night && now - (rb - 1) < rb_ms + 40) {
            f = renderRainbow(now - (rb - 1), rb_ms);
        } else if (g_alarm.load() && idleAlarmAllowed(night)) {
            f = renderAlarm(now);
        } else if (cu != 0 && idleAllows(cue, night) && now - (cu - 1) < cueDurationMs(cue)) {
            f = renderCue(cue, now - (cu - 1));
        } else if (const uint32_t ta = g_track_at.load();
                   g_track.load() != 0 && !night && ta != 0 && now - (ta - 1) < 1200) {
            f = renderTrack(static_cast<Track>(g_track.load()));
        } else {
            static Battery bat;
            static uint32_t last_poll = 0, changed_at = 0;
            if (last_poll == 0 || now - last_poll >= 5000) {
                last_poll = now;
                Battery nb{GetHAL().getBatteryLevel(), GetHAL().isBatteryCharging()};
                if (nb.charging != bat.charging || changed_at == 0) changed_at = now;
                bat = nb;
            }
            f = renderBattery(bat, now - changed_at, now);
        }
        f = capFrame(f, kIdleLevel);  // idle lights stay at 10% (D-098)
    } else {
        const uint32_t rb    = g_rainbow_at.load();
        const uint32_t rb_ms = g_rainbow_ms.load();
        if (rb != 0 && now - (rb - 1) < rb_ms + 40) {
            f = renderRainbow(now - (rb - 1), rb_ms);
        } else if (g_sweep.load()) {
            f = renderSweep(now);
        } else if (g_alarm.load()) {
            f = renderAlarm(now);
        } else if (const uint32_t cu = g_cue_at.load();
                   cu != 0 && now - (cu - 1) < cueDurationMs(static_cast<Cue>(g_cue.load()))) {
            f = renderCue(static_cast<Cue>(g_cue.load()), now - (cu - 1));
        } else {
            f = renderInteract(s.mood, now);  // interaction on: mood-coloured smooth pulse (D-082)
        }
    }
    if (prev_valid && std::memcmp(&f, &prev, sizeof(Frame)) == 0) return;
    prev       = f;
    prev_valid = true;

    auto& hal = GetHAL();
    for (int i = 0; i < kLedCount; i++) hal.setRgbColor(i, f.led[i].r, f.led[i].g, f.led[i].b);
    hal.refreshRgb();
}

}  // namespace stackchan::leds
