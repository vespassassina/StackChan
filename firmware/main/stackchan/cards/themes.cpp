#include "themes.h"
#include <cctype>

namespace stackchan::cards {

static const Theme kThemes[] = {
    {"default",  0xFFFFFF, 0x000000},
    {"midnight", 0x7FB4FF, 0x050A1A},
    {"mint",     0x81DBBD, 0x0B1F18},
    {"amber",    0xFFB84D, 0x1A1100},
    {"paper",    0x1A1A1A, 0xF2EEE3},
    {"rose",     0xFF9EC4, 0x1F0B14},
    {"cyber",    0x00F0FF, 0x060A18},
};

size_t themeCount() { return sizeof(kThemes) / sizeof(kThemes[0]); }

const Theme* themeAt(size_t index) { return index < themeCount() ? &kThemes[index] : nullptr; }

static bool sameName(const char* a, const char* b)
{
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
    return *a == *b;
}

const Theme* themeByName(const char* name)
{
    if (!name) return nullptr;
    for (const auto& t : kThemes)
        if (sameName(t.name, name)) return &t;
    return nullptr;
}

const char* nextThemeName(const char* current)
{
    for (size_t i = 0; i < themeCount(); ++i)
        if (current && sameName(kThemes[i].name, current)) return kThemes[(i + 1) % themeCount()].name;
    return kThemes[0].name;
}

}  // namespace stackchan::cards
