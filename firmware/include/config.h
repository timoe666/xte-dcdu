// Copyright (C) 2026 rodavrow
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Network config. Wi-Fi credentials are NOT compile-time: they are captured
// at runtime through a captive-portal AP (see WiFiManager use in main.cpp)
// and persisted in NVS. The values below are only used for non-Wi-Fi knobs.
#ifndef LISTEN_PORT
#define LISTEN_PORT 4711
#endif
#ifndef LINK_TIMEOUT_MS
#define LINK_TIMEOUT_MS 5000
#endif
// Firmware version, set by the release build (-DFW_VERSION=\"1.2.3\").
#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif
// mDNS / DHCP host name (xte-dcdu.local). Also used for OTA uploads.
#ifndef DEVICE_HOSTNAME
#define DEVICE_HOSTNAME "xte-dcdu"
#endif
#ifndef WIFI_AP_SSID
#define WIFI_AP_SSID "XTE-DCDU-Setup"
#endif
// AP password for the setup portal. Must be >=8 chars or empty for an open AP.
// Default is open so the user can find and connect to it without docs.
#ifndef WIFI_AP_PSK
#define WIFI_AP_PSK ""
#endif
// How long (seconds) the setup portal stays open before rebooting and
// retrying the saved network. 0 = forever.
#ifndef WIFI_PORTAL_TIMEOUT_S
#define WIFI_PORTAL_TIMEOUT_S 180
#endif
// How long (ms) to wait for the saved network on boot before falling back
// to the setup portal.
#ifndef WIFI_CONNECT_TIMEOUT_MS
#define WIFI_CONNECT_TIMEOUT_MS 20000
#endif
// Hold this button (index into BTN_PIN_n) at boot for this many ms to wipe
// stored credentials and force the setup portal. Set BTN_RESET_INDEX to -1
// to disable.
#ifndef BTN_RESET_INDEX
#define BTN_RESET_INDEX 0
#endif
#ifndef BTN_RESET_HOLD_MS
#define BTN_RESET_HOLD_MS 3000
#endif

// ----------------------------------------------------------------------------
// Board selector.
//
// Default build: ESP32-S3-DevKitC-1 + external ILI9341 SPI TFT + 11 buttons.
// Pass -DBOARD_JC3248W535 to target the JC3248W535(C) all-in-one board
// (ESP32-S3 + 3.5" AXS15231B QSPI 320x480 display + 8 buttons on header P2).
//
// Board-specific overrides are applied *before* the generic defaults below,
// so the generic #ifndef blocks only fill in anything left unset.
// ----------------------------------------------------------------------------
#if defined(BOARD_JC3248W535)
  // Display: 320(W) x 480(H) native portrait; we render landscape 480x320.
  #define DISPLAY_WIDTH   480
  #define DISPLAY_HEIGHT  320
  // 8 buttons on header P2 (IO5, IO6, IO7, IO15, IO16, IO46, IO9, IO14).
  #define BTN_COUNT       8
  #define BTN_PIN_0       5
  #define BTN_PIN_1       6
  #define BTN_PIN_2       7
  #define BTN_PIN_3       15
  #define BTN_PIN_4       16
  #define BTN_PIN_5       46
  #define BTN_PIN_6       9
  #define BTN_PIN_7       14

  // --------------------------------------------------------------------------
  // Touch (added for the touch-only build). The AXS15231B also contains the
  // capacitive touch controller, reached over I2C at 0x3B on SDA=4 / SCL=8.
  // INT (11) and RST (12) are NOT used: they share pins with the SD slot and
  // the controller works fine polled.
  // --------------------------------------------------------------------------
  #ifndef TOUCH_ENABLED
  #define TOUCH_ENABLED   1
  #endif
#endif

#ifndef TOUCH_ENABLED
#define TOUCH_ENABLED 0
#endif

// --------------------------------------------------------------------------
// BRT / DIM buttons (local backlight control, not sent to the PC).
// JC3248W535C header P3: GND, 3V3, IO17, IO18. Button between IO and GND.
// This build: BRT = IO18, DIM = IO17.
// Set BRT_PIN / DIM_PIN to -1 to disable.
// --------------------------------------------------------------------------
#ifndef BRT_PIN
  #ifdef BOARD_JC3248W535
    #define BRT_PIN 18   // swapped to match this build's wiring
  #else
    #define BRT_PIN -1
  #endif
#endif
#ifndef DIM_PIN
  #ifdef BOARD_JC3248W535
    #define DIM_PIN 17   // swapped to match this build's wiring
  #else
    #define DIM_PIN -1
  #endif
#endif
#ifndef BL_PWM_PIN
#define BL_PWM_PIN 1          // JC3248W535C backlight, active HIGH
#endif
#ifndef BL_REPEAT_DELAY_MS
#define BL_REPEAT_DELAY_MS 400 // hold this long before auto-repeat starts
#endif
#ifndef BL_REPEAT_MS
#define BL_REPEAT_MS 150       // auto-repeat interval while held
#endif
#ifndef TOUCH_I2C_ADDR
#define TOUCH_I2C_ADDR  0x3B
#endif
#ifndef TOUCH_SDA
#define TOUCH_SDA       4
#endif
#ifndef TOUCH_SCL
#define TOUCH_SCL       8
#endif
// Screen rotation (Arduino_GFX): 1 = USB-C on the left, 3 = USB-C on the right
// (original project default; "display mounted inverted").
#ifndef DISPLAY_ROTATION
#define DISPLAY_ROTATION 3
#endif
// If touches land mirrored, flip an axis here (applied after rotation).
#ifndef TOUCH_INVERT_X
#define TOUCH_INVERT_X  0
#endif
#ifndef TOUCH_INVERT_Y
#define TOUCH_INVERT_Y  0
#endif
// Width (px) of the left and right touch columns. The middle stays inactive
// so a finger on the message text never presses anything.
#ifndef TOUCH_ZONE_W
#define TOUCH_ZONE_W    150
#endif
#ifndef TOUCH_POLL_MS
#define TOUCH_POLL_MS   15
#endif
// Consecutive "no touch" samples before a release is sent (absorbs dropouts).
#ifndef TOUCH_RELEASE_SAMPLES
#define TOUCH_RELEASE_SAMPLES 3
#endif
// Draw an outline around the pressed zone.
#ifndef TOUCH_FEEDBACK
#define TOUCH_FEEDBACK  1
#endif
// 1 = print every touch coordinate to the serial monitor (calibration).
#ifndef TOUCH_DEBUG
#define TOUCH_DEBUG     0
#endif

// ----------------------------------------------------------------------------
// Display pinout: ILI9341 SPI on ESP32-S3-DevKitC-1 (default board).
// All pins overridable at build time via -D flags.
// Ignored when BOARD_JC3248W535 selects the AXS15231B QSPI panel.
// ----------------------------------------------------------------------------
#ifndef TFT_CS
#define TFT_CS    10
#endif
#ifndef TFT_DC
#define TFT_DC    11
#endif
#ifndef TFT_RST
#define TFT_RST   14
#endif
#ifndef TFT_MOSI
#define TFT_MOSI  13
#endif
#ifndef TFT_SCK
#define TFT_SCK   12
#endif
#ifndef TFT_MISO
#define TFT_MISO   9
#endif
#ifndef TFT_BL
#define TFT_BL    -1   // -1 if backlight tied to 3.3V
#endif

#ifndef SPI_HOST_USE
#define SPI_HOST_USE  SPI2_HOST   // FSPI on ESP32-S3
#endif

#ifndef SPI_FREQ_WRITE
#define SPI_FREQ_WRITE  40000000  // 40 MHz
#endif

#ifndef DISPLAY_WIDTH
#define DISPLAY_WIDTH   320
#endif
#ifndef DISPLAY_HEIGHT
#define DISPLAY_HEIGHT  240
#endif

// Render mode: fit-to-height (preserves all DCDU content; horizontal
// letterboxing). Toggle to 0 for fit-to-width (vertical crop).
#ifndef DCDU_FIT_MODE_HEIGHT
#define DCDU_FIT_MODE_HEIGHT 1
#endif

// JPEG buffer size in PSRAM. 64 KB is overkill for a 269x201 q75 frame.
#ifndef JPEG_BUF_BYTES
#define JPEG_BUF_BYTES (64 * 1024)
#endif

// ----------------------------------------------------------------------------
// Push-button configuration.
//
// 11 momentary buttons, active-low with internal pull-up resistors enabled.
// Each button connects between the GPIO pin and GND — no external resistors
// needed.  Override any pin at build time with -D BTN_PIN_N=xx in
// platformio.ini build_flags.
//
// Default assignments avoid SPI-TFT pins (9–14) and ESP32-S3 strapping /
// USB pins (0, 3, 19, 20, 43, 44, 45, 46).
// ----------------------------------------------------------------------------
#ifndef BTN_COUNT
#define BTN_COUNT 11
#endif

#ifndef BTN_DEBOUNCE_MS
#define BTN_DEBOUNCE_MS 20   // ms of stable state before sending event
#endif

#ifndef BTN_POLL_MS
#define BTN_POLL_MS     10   // button-task polling interval (ms)
#endif

#ifndef BTN_PIN_0
#define BTN_PIN_0   1
#endif
#ifndef BTN_PIN_1
#define BTN_PIN_1   2
#endif
#ifndef BTN_PIN_2
#define BTN_PIN_2   4
#endif
#ifndef BTN_PIN_3
#define BTN_PIN_3   5
#endif
#ifndef BTN_PIN_4
#define BTN_PIN_4   6
#endif
#ifndef BTN_PIN_5
#define BTN_PIN_5   7
#endif
#ifndef BTN_PIN_6
#define BTN_PIN_6   8
#endif
#ifndef BTN_PIN_7
#define BTN_PIN_7  15
#endif
#ifndef BTN_PIN_8
#define BTN_PIN_8  16
#endif
#ifndef BTN_PIN_9
#define BTN_PIN_9  17
#endif
#ifndef BTN_PIN_10
#define BTN_PIN_10 18
#endif

