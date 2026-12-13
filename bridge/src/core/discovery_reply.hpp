// SPDX-License-Identifier: GPL-3.0-or-later
// Finding the display on the network (pure part: message format and choice).
//
// The bridge broadcasts "XTE-DCDU?" to UDP port 4712; each display answers with
//   XTE-DCDU! name=xte-dcdu id=A1B2C3 port=4711 fw=1.0.0 busy=0
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dcdu {

constexpr uint16_t kDiscoveryPort = 4712;
constexpr std::string_view kDiscoveryRequest = "XTE-DCDU?";

struct FoundDisplay {
    std::string ip;    // where the answer came from
    std::string name;  // host name, e.g. "xte-dcdu"
    std::string id;    // unique per board (from its MAC), may be empty (mDNS result)
    uint16_t port = 4711;
    std::string fw;
    bool busy = false;  // another bridge/plugin is connected right now
};

// Parses one answer. Unknown keys are ignored; nullopt if it is not a display answer.
std::optional<FoundDisplay> parse_discovery_reply(std::string_view text, std::string ip);

// The display to use: the one with |preferred_id| if present, else the first that is not
// busy, else the first. nullopt for an empty list.
std::optional<FoundDisplay> pick_display(const std::vector<FoundDisplay>& found,
                                         std::string_view preferred_id);

// "auto" or empty host in the config means: find the display on the network.
bool is_auto_host(std::string_view host);

}  // namespace dcdu
