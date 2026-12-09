#pragma once

#include <string>

// THAI: Thai names for the scenes and entrances of the Better Debug Warp Screen. Both take the English name used by
// the warp list (leading padding and the "N:" number prefix of scenes are handled) and return Thai text. A name that
// has no translation comes back unchanged, so a missing entry only shows English.
std::string DebugWarpThai_Scene(const std::string& english);
std::string DebugWarpThai_Entrance(const std::string& english);
