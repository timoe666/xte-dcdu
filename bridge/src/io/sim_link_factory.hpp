// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <memory>
#include <string>

#include "core/send_policy.hpp"  // Clock
#include "core/sim_link.hpp"

namespace dcdu {

// SimConnect backend. SimConnect.dll is searched at run time (see io/simconnect_dyn.hpp);
// |simconnect_dll| is an optional user-chosen path tried first. Without a DLL the link
// never connects and button presses are only logged.
// |simconnect_dll| is UTF-8.
std::unique_ptr<SimLink> make_sim_link(Clock clock, const std::string& simconnect_dll = {});

// True when a usable SimConnect.dll was found (loads it on first call).
bool simconnect_available(const std::string& simconnect_dll = {});

const char* sim_backend_name();

}  // namespace dcdu
