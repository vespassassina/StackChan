// Idle snapshot (D-087): every 30 s of idle, one photo goes to the brain; a remark back within 10 s opens speech.
// Pure, so the host tests cover it.
#pragma once
#include <cctype>
#include <cstdint>
#include <string>

namespace stackchan {

constexpr uint32_t kIdleSnapshotIntervalMs = 30000;
constexpr uint32_t kIdleSnapshotReplyMs    = 10000;
constexpr size_t   kGlanceMaxChars         = 300;

class IdleSnapshot {
public:
    // Call every tick. True once: the worker should take a photo now.
    bool tick(bool enabled, bool idle, uint32_t nowMs)
    {
        if (!enabled || !idle) {
            _counting = false;
            return false;
        }
        if (!_counting) {
            _counting   = true;
            _countStart = nowMs;
            return false;
        }
        if (_busy || nowMs - _countStart < kIdleSnapshotIntervalMs) return false;
        _busy       = true;
        _startMs    = nowMs;
        _countStart = nowMs;
        return true;
    }
    // The worker is done (reply, error or timeout). Frees the next snapshot.
    void finish() { _busy = false; }
    bool busy() const { return _busy; }
    // Is a reply that arrives now still wanted?
    bool replyWanted(uint32_t nowMs) const { return _busy && nowMs - _startMs <= kIdleSnapshotReplyMs; }

private:
    bool     _counting   = false;
    bool     _busy       = false;
    uint32_t _countStart = 0;
    uint32_t _startMs    = 0;
};

// After a glance remark opens speech, tracking keeps running for this long (D-108).
constexpr uint32_t kGlanceKeepMs = 10000;

namespace detail {
inline std::string trimmed(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}
// Value of a top-level-ish JSON string field, unescaped. Empty if absent.
inline bool jsonString(const std::string& body, const char* key, std::string& out)
{
    const std::string k = std::string("\"") + key + "\"";
    size_t p            = body.find(k);
    if (p == std::string::npos) return false;
    p = body.find(':', p + k.size());
    if (p == std::string::npos) return false;
    p++;
    while (p < body.size() && isspace((unsigned char)body[p])) p++;
    if (p >= body.size() || body[p] != '"') return false;
    out.clear();
    for (p++; p < body.size() && body[p] != '"'; p++) {
        if (body[p] == '\\' && p + 1 < body.size()) {
            p++;
            out += body[p] == 'n' || body[p] == 't' ? ' ' : body[p];
        } else {
            out += body[p];
        }
    }
    return true;
}

// Phrasings the brain uses for "no comment" (upper-case, trailing . or ! already cut).
inline bool isNothingReply(const std::string& up)
{
    static const char* const kQuiet[] = {"NOTHING",           "NONE",           "NOTHING NEW",     "NOTHING NOTABLE",
                                         "NOTHING UNUSUAL",   "NOTHING SPECIAL", "NOTHING INTERESTING", "NOTHING TO REPORT",
                                         "NOTHING CHANGED",   "NO CHANGE",      "NO CHANGES",      "NOTHING HAS CHANGED", "SKIPPED"};
    for (const char* q : kQuiet)
        if (up == q) return true;
    return false;
}
}  // namespace detail

// The remark to act on, or "" when the brain had nothing to say.
inline std::string classifyGlanceReply(const std::string& body)
{
    std::string t = detail::trimmed(body);
    if (!t.empty() && t[0] == '{') {
        if (t.find("\"success\":false") != std::string::npos || t.find("\"success\": false") != std::string::npos) return "";
        std::string r;
        if (!detail::jsonString(t, "result", r)) return "";
        t = detail::trimmed(r);
    }
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') t = detail::trimmed(t.substr(1, t.size() - 2));
    std::string up;
    for (char c : t) up += (char)toupper((unsigned char)c);
    while (!up.empty() && (up.back() == '.' || up.back() == '!')) up.pop_back();
    if (up.empty() || detail::isNothingReply(up)) return "";
    if (t.size() > kGlanceMaxChars) t.resize(kGlanceMaxChars);
    return t;
}

}  // namespace stackchan
