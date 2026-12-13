// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal thread-safe logger: one timestamped line per event to the console and,
// optionally, a file.
#pragma once

#include <functional>
#include <string>

#include "core/config.hpp"

namespace dcdu::log {

// Safe to call more than once (tests). |file| empty = console only.
// Returns false (and keeps logging to the console) if the file cannot be opened.
bool init(LogLevel level, const std::string& file);

// Also hands every printed line (with timestamp) to |sink|, e.g. the GUI's log view.
// Pass nullptr to remove. Called with the log lock held: keep it short, do not log.
void set_sink(std::function<void(const std::string& line)> sink);

void info(const char* fmt, ...);     // shown at normal and verbose
void warn(const char* fmt, ...);     // always shown, prefixed "WARN"
void verbose(const char* fmt, ...);  // only at verbose

}  // namespace dcdu::log
