// Ring buffer of what woke or moved the robot, newest last. Read it with the MCP tool
// self.robot.get_event_log or the serial log (tag EVT). Pure, host-testable.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace stackchan::events {

class Trace {
public:
    static constexpr int kCap = 60;

    void add(uint32_t ms, const char* src, const char* detail)
    {
        auto& e = _e[_n % kCap];
        e.ms    = ms;
        snprintf(e.src, sizeof e.src, "%s", src);
        snprintf(e.detail, sizeof e.detail, "%s", detail);
        _n++;
    }
    int count() const { return _n < kCap ? _n : kCap; }

    // JSON array, oldest first: [{"ms":123,"src":"touch","d":"..."}]
    std::string json() const
    {
        std::string o = "[";
        int first = _n < kCap ? 0 : _n - kCap;
        for (int i = first; i < _n; i++) {
            const auto& e = _e[i % kCap];
            char b[128];
            snprintf(b, sizeof b, "%s{\"ms\":%u,\"src\":\"%s\",\"d\":\"%s\"}", i > first ? "," : "", (unsigned)e.ms,
                     e.src, e.detail);
            o += b;
        }
        return o + "]";
    }

private:
    struct Entry { uint32_t ms; char src[16]; char detail[56]; };
    Entry _e[kCap] = {};
    int _n         = 0;
};

}  // namespace stackchan::events
