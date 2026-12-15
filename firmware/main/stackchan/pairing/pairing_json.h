// Minimal flat-JSON helpers for the pairing replies. The brain sends small,
// flat objects; a full parser is not worth a dependency here.
#pragma once
#include <string>

namespace stackchan::pairing {

inline std::string jsonEscape(const std::string& s)
{
    std::string o;
    for (char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default: o += c;
        }
    }
    return o;
}

// Position just after `"key":` (whitespace allowed), or npos.
inline size_t jsonValuePos(const std::string& j, const std::string& key)
{
    const std::string needle = "\"" + key + "\"";
    size_t from = 0;
    while ((from = j.find(needle, from)) != std::string::npos) {
        size_t p = from + needle.size();
        while (p < j.size() && (j[p] == ' ' || j[p] == '\t' || j[p] == '\n')) ++p;
        if (p < j.size() && j[p] == ':') {
            ++p;
            while (p < j.size() && (j[p] == ' ' || j[p] == '\t' || j[p] == '\n')) ++p;
            return p;
        }
        from += needle.size();
    }
    return std::string::npos;
}

// String value of `key`, or "" when absent or not a string.
inline std::string jsonString(const std::string& j, const std::string& key)
{
    size_t p = jsonValuePos(j, key);
    if (p == std::string::npos || p >= j.size() || j[p] != '"') return "";
    std::string o;
    for (++p; p < j.size(); ++p) {
        char c = j[p];
        if (c == '"') return o;
        if (c == '\\' && p + 1 < j.size()) {
            char n = j[++p];
            o += (n == 'n') ? '\n' : (n == 't') ? '\t' : (n == 'r') ? '\r' : n;
        } else {
            o += c;
        }
    }
    return "";  // unterminated
}

// Integer value of `key`, or `def` when absent or not a number.
inline long jsonInt(const std::string& j, const std::string& key, long def)
{
    size_t p = jsonValuePos(j, key);
    if (p == std::string::npos || p >= j.size()) return def;
    bool neg = false;
    if (j[p] == '-') { neg = true; ++p; }
    if (p >= j.size() || j[p] < '0' || j[p] > '9') return def;
    long v = 0;
    for (; p < j.size() && j[p] >= '0' && j[p] <= '9' && v < 100000000; ++p) v = v * 10 + (j[p] - '0');
    return neg ? -v : v;
}

}  // namespace stackchan::pairing
