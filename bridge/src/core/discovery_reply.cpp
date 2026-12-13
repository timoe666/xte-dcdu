// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/discovery_reply.hpp"

#include <cctype>
#include <charconv>

namespace dcdu {

std::optional<FoundDisplay> parse_discovery_reply(std::string_view text, std::string ip) {
    constexpr std::string_view kTag = "XTE-DCDU!";
    if (text.substr(0, kTag.size()) != kTag) return std::nullopt;
    FoundDisplay d;
    d.ip = std::move(ip);
    size_t pos = kTag.size();
    while (pos < text.size()) {
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
        size_t end = pos;
        while (end < text.size() && !std::isspace(static_cast<unsigned char>(text[end]))) ++end;
        const std::string_view tok = text.substr(pos, end - pos);
        pos = end;
        const size_t eq = tok.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view key = tok.substr(0, eq), val = tok.substr(eq + 1);
        if (key == "name") d.name = val;
        else if (key == "id") d.id = val;
        else if (key == "fw") d.fw = val;
        else if (key == "busy") d.busy = (val == "1");
        else if (key == "port") {
            unsigned p = 0;
            auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), p);
            if (ec == std::errc{} && ptr == val.data() + val.size() && p > 0 && p <= 65535)
                d.port = static_cast<uint16_t>(p);
        }
    }
    return d;
}

std::optional<FoundDisplay> pick_display(const std::vector<FoundDisplay>& found,
                                         std::string_view preferred_id) {
    if (found.empty()) return std::nullopt;
    if (!preferred_id.empty())
        for (const auto& d : found)
            if (d.id == preferred_id) return d;
    for (const auto& d : found)
        if (!d.busy) return d;
    return found.front();
}

bool is_auto_host(std::string_view host) {
    if (host.empty()) return true;
    if (host.size() != 4) return false;
    for (size_t i = 0; i < 4; ++i)
        if (std::tolower(static_cast<unsigned char>(host[i])) != "auto"[i]) return false;
    return true;
}

}  // namespace dcdu
