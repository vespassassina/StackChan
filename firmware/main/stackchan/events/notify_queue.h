// Non-interrupting agent notification buffer: holds the latest interaction note
// while the robot is speaking or waking up, and flushes it once Listening is ready.
// Pure logic, host-testable.
#pragma once
#include <cstdint>
#include <string>

namespace stackchan::events {

constexpr uint32_t kNotifyTtlMs = 15000;  // expire stale queued events after 15 s

class NotifyQueue {
public:
    void enqueue(const std::string& text, uint32_t nowMs)
    {
        if (text.empty()) return;
        _text     = text;
        _queuedAt = nowMs;
        _has      = true;
    }

    // Returns the pending text once canSend is true, clearing the slot.
    // Returns empty if nothing is queued, canSend is false, or the entry expired.
    std::string poll(uint32_t nowMs, bool canSend)
    {
        if (!_has) return {};
        if (nowMs - _queuedAt > kNotifyTtlMs) {
            _has = false;
            _text.clear();
            return {};
        }
        if (!canSend) return {};
        _has = false;
        std::string out = std::move(_text);
        _text.clear();
        return out;
    }

    bool empty() const { return !_has; }

private:
    bool        _has      = false;
    uint32_t    _queuedAt = 0;
    std::string _text;
};

}  // namespace stackchan::events
