// What a pairing keeps in NVS, as one string: "1;host;port;label;token".
// Pure codec; the NVS read/write lives in hal/. Bad input decodes to nothing.
#pragma once
#include <optional>
#include <string>
#include <vector>

namespace stackchan::pairing {

struct Pairing {
    std::string host;
    int port = 0;
    std::string label;
    std::string token;
};

inline bool fieldOk(const std::string& f, bool allowEmpty)
{
    if (f.empty()) return allowEmpty;
    for (char c : f)
        if (c == ';' || c == '\n' || c == '\r' || c == '\0') return false;
    return true;
}

// Empty string means "refused": a field is empty or holds a separator.
inline std::string encodePairing(const Pairing& p)
{
    if (!fieldOk(p.host, false) || !fieldOk(p.label, true) || !fieldOk(p.token, false)) return "";
    if (p.port < 1 || p.port > 65535) return "";
    return "1;" + p.host + ";" + std::to_string(p.port) + ";" + p.label + ";" + p.token;
}

inline std::optional<Pairing> decodePairing(const std::string& s)
{
    std::vector<std::string> parts;
    size_t from = 0;
    for (;;) {
        size_t i = s.find(';', from);
        if (i == std::string::npos) { parts.push_back(s.substr(from)); break; }
        parts.push_back(s.substr(from, i - from));
        from = i + 1;
    }
    if (parts.size() != 5 || parts[0] != "1") return std::nullopt;
    Pairing p;
    p.host = parts[1];
    p.label = parts[3];
    p.token = parts[4];
    if (p.host.empty() || p.token.empty() || parts[2].empty() || parts[2].size() > 5) return std::nullopt;
    int port = 0;
    for (char c : parts[2]) {
        if (c < '0' || c > '9') return std::nullopt;
        port = port * 10 + (c - '0');
    }
    if (port < 1 || port > 65535) return std::nullopt;
    p.port = port;
    return p;
}

// The brain's default HTTP port, and the speech server's OTA port on the same host.
constexpr int kDefaultBrainPort = 8099;
constexpr int kSpeechOtaPort    = 8003;

// The xiaozhi OTA endpoint on the speech server (same host as the brain).
inline std::string otaUrl(const Pairing& p)
{
    return "http://" + p.host + ":" + std::to_string(kSpeechOtaPort) + "/xiaozhi/ota/";
}

// Base URL of the brain's HTTP API.
inline std::string brainBase(const Pairing& p)
{
    return "http://" + p.host + ":" + std::to_string(p.port);
}


// True when `url` is the OTA address this pairing would write. Used so a
// re-pair never saves our own address as the "previous" one to restore.
inline bool isPairedOtaUrl(const std::string& url, const Pairing& p) { return url == otaUrl(p); }

}  // namespace stackchan::pairing
