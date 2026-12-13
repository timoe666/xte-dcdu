// SPDX-License-Identifier: GPL-3.0-or-later
// Lets the PC bridge find the display without typing an IP address.
//
// The bridge broadcasts the text  "XTE-DCDU?"  to UDP port DISCOVERY_PORT.
// Every display answers the sender (unicast) with one line:
//   XTE-DCDU! name=xte-dcdu id=A1B2C3 port=4711 fw=1.0.0 busy=0
// busy=1 means another bridge/plugin is currently connected.
//
// The display is also announced via mDNS as  xte-dcdu.local, service
// _xte-dcdu._tcp  (useful for OTA and for curious users).
#pragma once

#include <Arduino.h>

#ifndef DISCOVERY_PORT
#define DISCOVERY_PORT 4712
#endif

namespace discovery {

// Starts a small FreeRTOS task. |busy| is polled when a request comes in.
void begin(const char* name, const char* id, uint16_t tcp_port, const char* fw_version,
           bool (*busy)());

}  // namespace discovery
