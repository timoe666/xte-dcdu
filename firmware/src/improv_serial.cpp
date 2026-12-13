// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal Improv-Serial implementation, see improv_serial.h.
//
// Packet: "IMPROV" | version(1)=1 | type(1) | length(1) | data | checksum(1)
// checksum = sum of all preceding bytes (mod 256). Other text on the serial
// port (our debug log) is ignored by ESP Web Tools, so logging can stay on.
#include "improv_serial.h"

#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace improv {
namespace {

enum : uint8_t {
    TYPE_CURRENT_STATE = 0x01,
    TYPE_ERROR_STATE   = 0x02,
    TYPE_RPC           = 0x03,
    TYPE_RPC_RESULT    = 0x04,
};
enum : uint8_t {
    STATE_AUTHORIZED   = 0x02,  // ready to receive credentials
    STATE_PROVISIONING = 0x03,
    STATE_PROVISIONED  = 0x04,
};
enum : uint8_t {
    ERR_NONE            = 0x00,
    ERR_INVALID_RPC     = 0x01,
    ERR_UNKNOWN_RPC     = 0x02,
    ERR_UNABLE_CONNECT  = 0x03,
    ERR_UNKNOWN         = 0xFF,
};
enum : uint8_t {
    CMD_WIFI_SETTINGS = 0x01,
    CMD_GET_STATE     = 0x02,
    CMD_GET_INFO      = 0x03,
    CMD_SCAN          = 0x04,
};

const char* g_fw_name = "";
const char* g_fw_ver  = "";
const char* g_chip    = "";
const char* g_dev     = "";
ConnectFn   g_connect = nullptr;

void send_packet(uint8_t type, const uint8_t* data, uint8_t len) {
    uint8_t buf[6 + 3 + 255 + 1];
    memcpy(buf, "IMPROV", 6);
    buf[6] = 1;  // protocol version
    buf[7] = type;
    buf[8] = len;
    if (len) memcpy(buf + 9, data, len);
    uint8_t sum = 0;
    for (size_t i = 0; i < 9u + len; ++i) sum += buf[i];
    buf[9 + len] = sum;
    Serial.write(buf, 10 + len);
    Serial.write('\n');
}

void send_state(uint8_t state) { send_packet(TYPE_CURRENT_STATE, &state, 1); }
void send_error(uint8_t err) { send_packet(TYPE_ERROR_STATE, &err, 1); }

// RPC result: command | total_len | (len|string)*
void send_result(uint8_t cmd, const String* strs, size_t n) {
    uint8_t data[255];
    size_t p = 2;
    for (size_t i = 0; i < n; ++i) {
        size_t l = strs[i].length();
        if (p + 1 + l > sizeof(data)) break;
        data[p++] = (uint8_t)l;
        memcpy(data + p, strs[i].c_str(), l);
        p += l;
    }
    data[0] = cmd;
    data[1] = (uint8_t)(p - 2);
    send_packet(TYPE_RPC_RESULT, data, (uint8_t)p);
}

uint8_t current_state() {
    return WiFi.status() == WL_CONNECTED ? STATE_PROVISIONED : STATE_AUTHORIZED;
}

void send_provisioned_result(uint8_t cmd) {
    // No web UI on the device, so no "visit device" URL: empty list.
    send_result(cmd, nullptr, 0);
}

void handle_rpc(const uint8_t* d, uint8_t len) {
    if (len < 2 || d[1] != len - 2) { send_error(ERR_INVALID_RPC); return; }
    const uint8_t cmd = d[0];
    const uint8_t* p = d + 2;
    const uint8_t n = d[1];

    switch (cmd) {
    case CMD_WIFI_SETTINGS: {
        if (n < 2) { send_error(ERR_INVALID_RPC); return; }
        uint8_t sl = p[0];
        if (1u + sl + 1u > n) { send_error(ERR_INVALID_RPC); return; }
        uint8_t pl = p[1 + sl];
        if (1u + sl + 1u + pl > n) { send_error(ERR_INVALID_RPC); return; }
        String ssid, pass;
        ssid.reserve(sl); pass.reserve(pl);
        for (int i = 0; i < sl; ++i) ssid += (char)p[1 + i];
        for (int i = 0; i < pl; ++i) pass += (char)p[2 + sl + i];
        send_error(ERR_NONE);
        send_state(STATE_PROVISIONING);
        bool ok = g_connect && g_connect(ssid, pass);
        if (ok) {
            send_state(STATE_PROVISIONED);
            send_provisioned_result(CMD_WIFI_SETTINGS);
        } else {
            send_error(ERR_UNABLE_CONNECT);
            send_state(STATE_AUTHORIZED);
        }
        break;
    }
    case CMD_GET_STATE: {
        uint8_t s = current_state();
        send_state(s);
        if (s == STATE_PROVISIONED) send_provisioned_result(CMD_GET_STATE);
        break;
    }
    case CMD_GET_INFO: {
        String info[4] = {g_fw_name, g_fw_ver, g_chip, g_dev};
        send_result(CMD_GET_INFO, info, 4);
        break;
    }
    case CMD_SCAN: {
        int found = WiFi.scanNetworks(false, false);
        for (int i = 0; i < found; ++i) {
            String ssid = WiFi.SSID(i);
            if (ssid.isEmpty()) continue;
            bool dup = false;  // one entry per SSID (mesh networks repeat)
            for (int j = 0; j < i && !dup; ++j) dup = (WiFi.SSID(j) == ssid);
            if (dup) continue;
            String r[3] = {ssid, String(WiFi.RSSI(i)),
                           WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"};
            send_result(CMD_SCAN, r, 3);
        }
        WiFi.scanDelete();
        send_result(CMD_SCAN, nullptr, 0);  // end of list
        break;
    }
    default:
        send_error(ERR_UNKNOWN_RPC);
        break;
    }
}

// Byte-wise parser; resyncs on the "IMPROV" header.
void task(void*) {
    static const char kHdr[] = "IMPROV";
    uint8_t buf[6 + 3 + 255 + 1];
    size_t pos = 0;
    for (;;) {
        while (Serial.available() > 0) {
            int c = Serial.read();
            if (c < 0) break;
            uint8_t b = (uint8_t)c;
            if (pos < 6) {
                if (b == (uint8_t)kHdr[pos]) buf[pos++] = b;
                else pos = (b == (uint8_t)kHdr[0]) ? (buf[0] = b, 1) : 0;
                continue;
            }
            buf[pos++] = b;
            if (pos == 7 && buf[6] != 1) { pos = 0; continue; }   // unknown version
            if (pos < 9) continue;
            const uint8_t len = buf[8];
            if (pos < 9u + len + 1u) continue;
            uint8_t sum = 0;
            for (size_t i = 0; i < 9u + len; ++i) sum += buf[i];
            const bool ok = (sum == buf[9 + len]);
            const uint8_t type = buf[7];
            pos = 0;
            if (!ok) { send_error(ERR_INVALID_RPC); continue; }
            if (type == TYPE_RPC) handle_rpc(buf + 9, len);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

}  // namespace

void begin(const char* fw_name, const char* fw_version, const char* chip,
           const char* device_name, ConnectFn connect) {
    g_fw_name = fw_name;
    g_fw_ver  = fw_version;
    g_chip    = chip;
    g_dev     = device_name;
    g_connect = connect;
    // 6 KB stack: WiFi.scanNetworks + String handling.
    xTaskCreatePinnedToCore(task, "improv", 6144, nullptr, 1, nullptr, 0);
}

}  // namespace improv
