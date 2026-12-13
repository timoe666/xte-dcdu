// SPDX-License-Identifier: GPL-3.0-or-later
// Wires GlassOut -> image pipeline -> display, and display buttons -> simulator.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/send_policy.hpp"
#include "core/sim_link.hpp"

namespace dcdu {

// Snapshot for the GUI's status lamps and the source dropdown.
struct AppStatus {
    bool glassout_connected = false;
    std::string msfs_state;   // as reported by GlassOut: connected, waiting-for-flight, ...
    std::string aircraft;
    std::vector<std::string> fragments;  // GlassOut fragment names (active profile first)
    std::vector<std::string> panels;     // GlassOut panel names
    std::string showing;      // fragment/panel currently subscribed, empty if none
    bool receiving = false;   // DCDU frames arrived recently
    bool display_connected = false;
    std::string display_host;  // IP in use (or being tried), empty while searching
    bool display_searching = false;
    bool sim_connected = false;
};

class App {
public:
    App(Config cfg, std::unique_ptr<SimLink> sim, Clock clock);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Runs until |stop| becomes true. Returns the process exit code.
    int run(const std::atomic<bool>& stop);

    // Thread-safe; may be called while run() is executing on another thread.
    AppStatus status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace dcdu
