// Pure logic for the robot's web setup page: the one-visit key, the three-strike lock, and the
// checks on what the page may save. No ESP-IDF here, so it is host-testable.
#pragma once
#include <hal/local_api/local_api_token.h>
#include <cstdint>
#include <string>
#include <string_view>

namespace stackchan::websetup {

inline constexpr size_t kKeyLen = 8;
inline constexpr int kMaxStrikes = 3;

// `rand32`: a uniform 32-bit number per call (esp_random on the device).
template <typename Rand>
std::string generateKey(Rand rand32)
{
    std::string k;
    for (size_t i = 0; i < kKeyLen; ++i) k += local_api::kAlphabet[rand32() % local_api::kAlphabet.size()];
    return k;
}

// D-059: one key kept across visits, so a bookmarked page keeps working. A saved key that is not
// 8 alphabet symbols (none yet, or erased by a lockout) is replaced by a fresh one.
template <typename Rand>
std::string keyFor(std::string_view saved, Rand rand32)
{
    bool ok = saved.size() == kKeyLen;
    for (char c : saved) ok = ok && local_api::kAlphabet.find(c) != std::string_view::npos;
    return ok ? std::string(saved) : generateKey(rand32);
}

enum class Auth { Ok, Bad, Locked };

// One visit to the Web setup screen = one Session. Three wrong keys in a row lock it for good.
class Session {
public:
    explicit Session(std::string key) : key_(std::move(key)) {}

    Auth check(std::string_view candidate)
    {
        if (locked()) return Auth::Locked;
        // compare every byte, so timing does not reveal how much of the key matched
        unsigned diff = candidate.size() ^ key_.size();
        for (size_t i = 0; i < key_.size(); ++i) diff |= (unsigned char)(i < candidate.size() ? candidate[i] : 0) ^ (unsigned char)key_[i];
        if (diff == 0) { strikes_ = 0; return Auth::Ok; }
        if (++strikes_ >= kMaxStrikes) return Auth::Locked;
        return Auth::Bad;
    }
    bool locked() const { return strikes_ >= kMaxStrikes; }
    const std::string& key() const { return key_; }

private:
    std::string key_;
    int strikes_ = 0;
};

// Separators the pairing codec uses, plus control characters, are never stored.
inline bool plainChars(std::string_view s, bool allowSpace)
{
    for (char c : s) {
        if (c == ';' || c == 0x7f || (unsigned char)c < 0x20) return false;
        if (c == ' ' && !allowSpace) return false;
    }
    return true;
}

inline bool hostOk(std::string_view h)
{
    if (h.empty() || h.size() > 63) return false;
    for (char c : h) {
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-';
        if (!ok) return false;
    }
    return true;
}

// http://host[:port]/path or https://..., at most 200 chars, no spaces or separators (D-084).
inline bool otaUrlOk(std::string_view u)
{
    if (u.size() > 200 || !plainChars(u, false)) return false;
    size_t skip = 0;
    if (u.substr(0, 7) == "http://") skip = 7;
    else if (u.substr(0, 8) == "https://") skip = 8;
    else return false;
    return u.size() > skip;
}

// ws://host[:port]/path or wss://..., at most 200 chars, no spaces or separators.
inline bool voiceUrlOk(std::string_view u)
{
    if (u.size() > 200 || !plainChars(u, false)) return false;
    size_t skip = 0;
    if (u.substr(0, 5) == "ws://") skip = 5;
    else if (u.substr(0, 6) == "wss://") skip = 6;
    else return false;
    return u.size() > skip;
}

inline bool voiceTokenOk(std::string_view t) { return t.size() <= 128 && plainChars(t, false); }

// The websocket client sends "Authorization: <token>"; a bare token gets "Bearer " in front.
inline std::string bearer(const std::string& t)
{
    return t.find(' ') == std::string::npos ? "Bearer " + t : t;
}

}  // namespace stackchan::websetup
