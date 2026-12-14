#pragma once
#include <cstddef>
#include <cstdint>

namespace stackchan::cards {

// Face colour themes (U5). primary = eyes and mouth, secondary = background. RGB 0xRRGGBB.
struct Theme {
    const char* name;
    uint32_t primary;
    uint32_t secondary;
};

size_t themeCount();
const Theme* themeAt(size_t index);
const Theme* themeByName(const char* name);  // case-insensitive, nullptr if unknown
const char* nextThemeName(const char* current);  // wraps; unknown name gives "default"

}  // namespace stackchan::cards
