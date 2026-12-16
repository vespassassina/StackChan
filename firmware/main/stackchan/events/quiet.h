// No-talking mode: after a quiet spell with no interaction the robot stops starting talk on its own.
// Pure clock, so host tests cover it. Interaction = the user speaking, the robot speaking, a wake word,
// a screen tap, a head touch, a wave. Merely listening is not interaction (D-050).
#pragma once
#include <cctype>
#include <cstdint>
#include <cstring>

namespace stackchan::events {

class QuietClock {
public:
    static constexpr uint32_t kDefaultMs = 120000;  // 2 minutes

    void setEnabled(bool on, uint32_t now)
    {
        enabled_ = on;
        last_    = now;
    }
    bool enabled() const { return enabled_; }
    void poke(uint32_t now) { last_ = now; }  // any real interaction: leaves quiet mode
    bool quiet(uint32_t now) const { return enabled_ && (uint32_t)(now - last_) >= timeout_; }
    void setTimeout(uint32_t ms) { timeout_ = ms; }

private:
    bool enabled_     = false;
    uint32_t last_    = 0;
    uint32_t timeout_ = kDefaultMs;
};

// The server echoes an event we sent (app_notify_agent) back as recognised speech.
// That echo is not the user talking. Compare ignoring case and trailing punctuation.
inline bool isEventEcho(const char* stt, const char* notify)
{
    auto trimmed = [](const char* s) {
        size_t n = std::strlen(s);
        while (n && (std::ispunct((unsigned char)s[n - 1]) || std::isspace((unsigned char)s[n - 1]))) n--;
        return n;
    };
    const size_t a = trimmed(stt), b = trimmed(notify);
    if (b == 0 || a != b) return false;
    for (size_t i = 0; i < a; i++)
        if (std::tolower((unsigned char)stt[i]) != std::tolower((unsigned char)notify[i])) return false;
    return true;
}

// Quiet mode closes an open listening session, so a stray touch or wave can no longer make the agent talk.
// A reply in progress is left to finish.
inline bool shouldEndSession(bool quiet, bool listening) { return quiet && listening; }

// D-067: a silent listen ends after 2 minutes, no-talking mode or not. The local server keeps a
// silent session open for a day (close_connection_no_voice_time 86400), so the robot never stood by.
constexpr uint32_t kSilentListenMs = 120000;
inline bool shouldEndListen(bool quiet, uint32_t sinceInteractionMs, bool listening)
{
    return shouldEndSession(quiet || sinceInteractionMs >= kSilentListenMs, listening);
}

// D-058: what may open a conversation from idle. Only deliberate acts. A single head press
// (phantom pads) and a hand near the proximity sensor (leaning in) woke the agent unasked.
enum class WakeSource { WakeWord, DoubleTap, ScreenTap, HeadPress, HandNear };
inline bool startsTalk(WakeSource s) { return s != WakeSource::HeadPress && s != WakeSource::HandNear; }

}  // namespace stackchan::events
