// What a pairing keeps in NVS, as one string: "3;host;port;otaPort;otaPath;label;token".
// Older "2;host;port;otaPort;label;token" and "1;host;port;label;token" still read, with defaults.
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
    int otaPort = 8099;                  // voice server (xiaozhi OTA) port; see kSpeechOtaPort
    std::string otaPath = "/xiaozhi/ota/";  // see kDefaultOtaPath
};

constexpr const char* kDefaultOtaPath = "/xiaozhi/ota/";

// A URL path: starts with '/', no separator, space or control characters, at most 64.
inline bool pathOk(const std::string& s)
{
    if (s.size() < 1 || s.size() > 64 || s[0] != '/') return false;
    for (char c : s)
        if (c == ';' || c <= ' ' || c == 0x7f) return false;
    return true;
}

// Empty gives the default; a missing leading '/' is added.
inline std::string normalizePath(const std::string& s)
{
    if (s.empty()) return kDefaultOtaPath;
    return s[0] == '/' ? s : "/" + s;
}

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
    if (p.port < 1 || p.port > 65535 || p.otaPort < 1 || p.otaPort > 65535 || !pathOk(p.otaPath)) return "";
    return "3;" + p.host + ";" + std::to_string(p.port) + ";" + std::to_string(p.otaPort) + ";" + p.otaPath + ";" +
           p.label + ";" + p.token;
}

// Digits only, 1..65535. Empty gives `def`; anything else gives 0 (invalid).
inline int parsePort(const std::string& s, int def)
{
    if (s.empty()) return def;
    if (s.size() > 5) return 0;
    int port = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return 0;
        port = port * 10 + (c - '0');
    }
    return (port < 1 || port > 65535) ? 0 : port;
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
    bool v3 = !parts.empty() && parts[0] == "3";
    bool v2 = !parts.empty() && parts[0] == "2";
    bool v1 = !parts.empty() && parts[0] == "1";
    if ((v1 && parts.size() != 5) || (v2 && parts.size() != 6) || (v3 && parts.size() != 7) || (!v1 && !v2 && !v3))
        return std::nullopt;
    Pairing p;
    p.host = parts[1];
    size_t li = v3 ? 5 : v2 ? 4 : 3;
    p.label = parts[li];
    p.token = parts[li + 1];
    if (p.host.empty() || p.token.empty() || parts[2].empty()) return std::nullopt;
    p.port = parsePort(parts[2], 0);
    if (p.port == 0) return std::nullopt;
    if (v2 || v3) {
        if (parts[3].empty()) return std::nullopt;
        p.otaPort = parsePort(parts[3], 0);
        if (p.otaPort == 0) return std::nullopt;
    }
    if (v3) {
        if (!pathOk(parts[4])) return std::nullopt;
        p.otaPath = parts[4];
    }
    return p;
}

// The brain's default HTTP port. It serves the xiaozhi OTA endpoint and the voice socket itself
// (D-118): 8003 is its legacy sidecar, which sends robots to the wrong voice port.
constexpr int kDefaultBrainPort = 8099;
constexpr int kSpeechOtaPort    = kDefaultBrainPort;

// The xiaozhi OTA endpoint on the speech server (same host as the brain).
inline std::string otaUrl(const Pairing& p)
{
    return "http://" + p.host + ":" + std::to_string(p.otaPort) + p.otaPath;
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
