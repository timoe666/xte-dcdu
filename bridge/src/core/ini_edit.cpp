// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ini_edit.hpp"

#include <cctype>
#include <vector>

namespace dcdu {
namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

}  // namespace

std::string ini_set(std::string_view text, std::string_view section, std::string_view key,
                    std::string_view value) {
    const std::string eol = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string_view l = text.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
        if (!l.empty() && l.back() == '\r') l.remove_suffix(1);
        lines.emplace_back(l);
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }
    const std::string new_line = std::string(key) + " = " + std::string(value);

    bool in_section = false;
    int section_last = -1;  // last non-empty line inside the wanted section
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string_view t = trim(lines[i]);
        if (!t.empty() && t.front() == '[' && t.back() == ']') {
            in_section = iequals(trim(t.substr(1, t.size() - 2)), section);
            if (in_section) section_last = static_cast<int>(i);
            continue;
        }
        if (!in_section) continue;
        if (!t.empty()) section_last = static_cast<int>(i);
        if (t.empty() || t.front() == ';' || t.front() == '#') continue;
        const size_t eq = t.find('=');
        if (eq == std::string_view::npos) continue;
        if (iequals(trim(t.substr(0, eq)), key)) {
            lines[i] = new_line;
            goto done;
        }
    }
    if (section_last >= 0) {
        lines.insert(lines.begin() + section_last + 1, new_line);
    } else {
        if (!lines.empty() && !trim(lines.back()).empty()) lines.emplace_back();
        lines.push_back("[" + std::string(section) + "]");
        lines.push_back(new_line);
    }
done:
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        out += lines[i];
        if (i + 1 < lines.size() || (!text.empty() && text.back() == '\n')) out += eol;
    }
    if (text.empty()) out += eol;
    return out;
}

}  // namespace dcdu
