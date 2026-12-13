// SPDX-License-Identifier: GPL-3.0-or-later
#include "discovery.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace discovery {
namespace {

const char* g_name = "";
const char* g_id   = "";
const char* g_fw   = "";
uint16_t    g_port = 0;
bool (*g_busy)()   = nullptr;

void task(void*) {
    WiFiUDP udp;
    bool listening = false;
    char rx[32];
    for (;;) {
        if (WiFi.status() != WL_CONNECTED) {
            if (listening) { udp.stop(); listening = false; }
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }
        if (!listening) listening = udp.begin(DISCOVERY_PORT);
        int n = listening ? udp.parsePacket() : 0;
        if (n > 0) {
            int r = udp.read(rx, sizeof(rx) - 1);
            rx[r > 0 ? r : 0] = '\0';
            if (strncmp(rx, "XTE-DCDU?", 9) == 0) {
                char tx[128];
                int l = snprintf(tx, sizeof(tx),
                                 "XTE-DCDU! name=%s id=%s port=%u fw=%s busy=%d\n", g_name,
                                 g_id, (unsigned)g_port, g_fw, (g_busy && g_busy()) ? 1 : 0);
                udp.beginPacket(udp.remoteIP(), udp.remotePort());
                udp.write((const uint8_t*)tx, (size_t)l);
                udp.endPacket();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

}  // namespace

void begin(const char* name, const char* id, uint16_t tcp_port, const char* fw_version,
           bool (*busy)()) {
    g_name = name;
    g_id   = id;
    g_port = tcp_port;
    g_fw   = fw_version;
    g_busy = busy;
    xTaskCreatePinnedToCore(task, "discovery", 4096, nullptr, 1, nullptr, 0);
}

}  // namespace discovery
