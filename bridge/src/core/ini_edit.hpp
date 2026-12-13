// SPDX-License-Identifier: GPL-3.0-or-later
// Changes one value in INI text while keeping comments, order and everything else.
// Used by the GUI to save its settings into msfs-dcdu.ini.
#pragma once

#include <string>
#include <string_view>

namespace dcdu {

// Sets [section] key = value. Replaces the first existing "key = ..." line of that
// section (case-insensitive names, inline comment dropped), else adds the key at the end
// of the section, else appends the section. Line endings of the text are kept.
std::string ini_set(std::string_view text, std::string_view section, std::string_view key,
                    std::string_view value);

}  // namespace dcdu
