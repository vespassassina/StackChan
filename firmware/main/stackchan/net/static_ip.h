// Fixed IP for the Wi-Fi station. Pure, host-testable. DHCP stays the default:
// a disabled or missing config means "ask the router".
// Stored as "1;ip;mask;gw;dns" (enabled) or "0" (DHCP).
#pragma once
#include <cstdint>
#include <optional>
#include <string>

namespace stackchan::net {

struct StaticIp {
    bool enabled = false;
    std::string ip, mask, gw, dns;  // dns may be empty: the gateway answers
};

// Dotted quad, four decimal parts 0..255, no spaces, no empty part.
inline bool parseIpv4(const std::string& s, uint32_t* out)
{
    uint32_t acc = 0;
    int parts = 0;
    size_t i = 0;
    while (parts < 4) {
        if (i >= s.size() || s[i] < '0' || s[i] > '9') return false;
        uint32_t n = 0;
        int digits = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            n = n * 10 + (s[i] - '0');
            if (++digits > 3 || n > 255) return false;
            i++;
        }
        acc = (acc << 8) | n;
        parts++;
        if (parts < 4) {
            if (i >= s.size() || s[i] != '.') return false;
            i++;
        }
    }
    if (i != s.size()) return false;
    if (out) *out = acc;
    return true;
}

// Contiguous ones then zeros, at least one of each (/1../31).
inline bool maskOk(uint32_t m)
{
    if (m == 0 || m == 0xFFFFFFFFu) return false;
    uint32_t inv = ~m;
    return (inv & (inv + 1)) == 0;
}

inline bool valid(const StaticIp& c)
{
    if (!c.enabled) return true;
    uint32_t ip, mask, gw, dns;
    if (!parseIpv4(c.ip, &ip) || !parseIpv4(c.mask, &mask) || !parseIpv4(c.gw, &gw)) return false;
    if (!maskOk(mask)) return false;
    if (!c.dns.empty() && !parseIpv4(c.dns, &dns)) return false;
    if ((ip & mask) != (gw & mask) || ip == gw) return false;
    if ((ip & ~mask) == 0 || (ip & ~mask) == ~mask) return false;  // network or broadcast address
    return true;
}

inline std::string encode(const StaticIp& c)
{
    if (!valid(c)) return "";
    if (!c.enabled) return "0";
    return "1;" + c.ip + ";" + c.mask + ";" + c.gw + ";" + c.dns;
}

inline std::optional<StaticIp> decode(const std::string& s)
{
    if (s == "0") return StaticIp{};
    if (s.size() < 2 || s[0] != '1' || s[1] != ';') return std::nullopt;
    StaticIp c;
    c.enabled = true;
    std::string* f[4] = {&c.ip, &c.mask, &c.gw, &c.dns};
    size_t pos = 2;
    for (int i = 0; i < 4; i++) {
        size_t semi = s.find(';', pos);
        if (i < 3) {
            if (semi == std::string::npos) return std::nullopt;
            *f[i] = s.substr(pos, semi - pos);
            pos = semi + 1;
        } else {
            if (semi != std::string::npos) return std::nullopt;
            *f[i] = s.substr(pos);
        }
    }
    if (!valid(c)) return std::nullopt;
    return c;
}

}  // namespace stackchan::net
