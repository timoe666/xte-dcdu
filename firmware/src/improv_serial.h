// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal Improv-Serial implementation (https://www.improv-wifi.com/serial/).
// Lets the ESP Web Tools flash page ask for the Wi-Fi name/password right
// after flashing, over the same USB cable. No extra library needed.
#pragma once

#include <Arduino.h>

namespace improv {

// Tries to join the given network. Blocking (up to ~20 s). Returns true when
// connected. Called from the Improv task.
using ConnectFn = bool (*)(const String& ssid, const String& pass);

// Starts a small FreeRTOS task that listens on Serial for Improv packets.
// All strings must stay valid for the lifetime of the program.
void begin(const char* fw_name, const char* fw_version, const char* chip,
           const char* device_name, ConnectFn connect);

}  // namespace improv
