// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/log.hpp"

#include <windows.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

namespace dcdu::log {
namespace {

std::mutex g_mu;
LogLevel g_level = LogLevel::Normal;
FILE* g_file = nullptr;
std::function<void(const std::string&)> g_sink;

void write(const char* tag, const char* fmt, va_list args) {
    // Size the buffer to the message: some lines (the GlassOut panel list) run to several KB.
    va_list probe;
    va_copy(probe, args);
    const int len = std::vsnprintf(nullptr, 0, fmt, probe);
    va_end(probe);
    if (len < 0) return;  // invalid format: nothing sensible to print
    std::string msg(static_cast<size_t>(len), '\0');
    std::vsnprintf(msg.data(), msg.size() + 1, fmt, args);

    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now.time_since_epoch()) % 1000;
    std::tm local{};
    localtime_s(&local, &t);
    char stamp[32];
    std::snprintf(stamp, sizeof stamp, "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min,
                  local.tm_sec, static_cast<int>(ms.count()));

    std::lock_guard lock(g_mu);
    std::fprintf(stdout, "%s %s%s\n", stamp, tag, msg.c_str());
    std::fflush(stdout);
    if (g_file) {
        std::fprintf(g_file, "%s %s%s\n", stamp, tag, msg.c_str());
        std::fflush(g_file);
    }
    if (g_sink) g_sink(std::string(stamp) + " " + tag + msg);
}

}  // namespace

bool init(LogLevel level, const std::string& file) {
    std::lock_guard lock(g_mu);
    g_level = level;
    if (g_file) {
        std::fclose(g_file);
        g_file = nullptr;
    }
    if (file.empty()) return true;
    // |file| is UTF-8 (user folders may contain non-ASCII characters).
    const int n = MultiByteToWideChar(CP_UTF8, 0, file.data(), static_cast<int>(file.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, file.data(), static_cast<int>(file.size()), wide.data(), n);
    return _wfopen_s(&g_file, wide.c_str(), L"a") == 0 && g_file != nullptr;
}

void set_sink(std::function<void(const std::string& line)> sink) {
    std::lock_guard lock(g_mu);
    g_sink = std::move(sink);
}

void info(const char* fmt, ...) {
    if (g_level == LogLevel::Quiet) return;
    va_list args;
    va_start(args, fmt);
    write("", fmt, args);
    va_end(args);
}

void warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    write("WARN ", fmt, args);
    va_end(args);
}

void verbose(const char* fmt, ...) {
    if (g_level != LogLevel::Verbose) return;
    va_list args;
    va_start(args, fmt);
    write("", fmt, args);
    va_end(args);
}

}  // namespace dcdu::log
