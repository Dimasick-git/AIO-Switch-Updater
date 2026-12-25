#pragma once

// Log lines go to stdout (nxlink) and, with "verbose_log": true in /config/aio-switch-updater/config.json, to a rotated file on
// the card.

#include <string>
#include <string_view>
#include <vector>

namespace ryazhenka::log {

enum class Level {
    trace,
    debug,
    info,
    warn,
    error,
};

void init();

void write(Level level, std::string_view message);

// The last lines of this run, the oldest first.
std::vector<std::string> tail();

inline void trace(std::string_view m) { write(Level::trace, m); }
inline void debug(std::string_view m) { write(Level::debug, m); }
inline void info(std::string_view m)  { write(Level::info,  m); }
inline void warn(std::string_view m)  { write(Level::warn,  m); }
inline void error(std::string_view m) { write(Level::error, m); }

} // namespace ryazhenka::log
