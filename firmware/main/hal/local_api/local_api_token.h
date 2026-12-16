/*
 * Pure logic for the local MCP endpoint's 4-character token. No ESP-IDF here, so it is host-testable.
 */
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace local_api {

// 32 symbols, no 0/O/1/I: easy to read off the robot's screen.
inline constexpr std::string_view kAlphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
inline constexpr size_t kTokenLen           = 4;

// `rand32` gives a uniform 32-bit number per call (esp_random on the device).
template <typename Rand>
std::string generateToken(Rand rand32)
{
    std::string t;
    for (size_t i = 0; i < kTokenLen; ++i) t += kAlphabet[rand32() % kAlphabet.size()];
    return t;
}

inline bool isValidToken(std::string_view t)
{
    if (t.size() != kTokenLen) return false;
    for (char c : t)
        if (kAlphabet.find(c) == std::string_view::npos) return false;
    return true;
}

// "Bearer ABCD" -> token compare in constant time. Anything else is false.
inline bool bearerMatches(std::string_view header, std::string_view token)
{
    constexpr std::string_view kPrefix = "Bearer ";
    if (!isValidToken(token) || header.size() != kPrefix.size() + kTokenLen) return false;
    if (header.substr(0, kPrefix.size()) != kPrefix) return false;
    auto got = header.substr(kPrefix.size());
    unsigned diff = 0;
    for (size_t i = 0; i < kTokenLen; ++i) diff |= (unsigned char)(got[i] ^ token[i]);
    return diff == 0;
}

// 4 symbols is weak, so 3 wrong guesses in a row trip it: the caller switches the API off.
class Throttle {
public:
    static constexpr int kMaxFails        = 3;
    static constexpr uint32_t kLockoutMs  = 60000;

    bool locked(uint32_t now_ms) const { return _fails >= kMaxFails && (now_ms - _locked_at) < kLockoutMs; }

    // True when this miss reaches kMaxFails: the API must be disabled.
    bool recordFail(uint32_t now_ms)
    {
        if (_fails >= kMaxFails && (now_ms - _locked_at) >= kLockoutMs) _fails = 0;
        if (++_fails >= kMaxFails) _locked_at = now_ms;
        return _fails >= kMaxFails;
    }

    void recordOk() { _fails = 0; }

    // Milliseconds of lockout left; 0 when not locked.
    uint32_t remainingMs(uint32_t now_ms) const { return locked(now_ms) ? kLockoutMs - (now_ms - _locked_at) : 0; }

private:
    int _fails          = 0;
    uint32_t _locked_at = 0;
};

enum class ServerAction { None, Start, Stop };

// One place decides what the lifecycle worker does next, so quick on/off toggles cannot cross each other.
inline ServerAction nextAction(bool wanted, bool running, bool online)
{
    if (wanted && !running && online) return ServerAction::Start;
    if (!wanted && running) return ServerAction::Stop;
    return ServerAction::None;
}

}  // namespace local_api
