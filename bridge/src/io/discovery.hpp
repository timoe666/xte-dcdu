// SPDX-License-Identifier: GPL-3.0-or-later
// Finds XTE-DCDU displays on the local network (UDP broadcast, mDNS name as fallback).
#pragma once

#include <vector>

#include "core/discovery_reply.hpp"

namespace dcdu {

// Broadcasts the request on every IPv4 interface and collects answers for |timeout_ms|.
// If nobody answers and |try_mdns| is set, resolves "xte-dcdu.local" as a fallback.
// Blocks for about |timeout_ms| (plus the name lookup when used).
std::vector<FoundDisplay> discover_displays(int timeout_ms = 700, bool try_mdns = true);

}  // namespace dcdu
