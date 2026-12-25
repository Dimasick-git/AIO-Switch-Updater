#include "ryazhenka_logger.hpp"

#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>

#include "ryazhenka_config.hpp"

namespace ryazhenka::log {

namespace {

std::mutex g_mutex;
bool g_file = false;
std::deque<std::string> g_last;

// kLogFilePath → .1 → … → .N when the log has grown to kLogRotateBytes. Failures do not matter.
void rotate() {
    std::error_code ec;
    const auto size = std::filesystem::file_size(kLogFilePath, ec);
    if (ec || size < kLogRotateBytes) return;
    const std::string base = kLogFilePath;
    for (int i = kLogRotateKeep; i >= 1; --i) {
        const std::string to = base + "." + std::to_string(i);
        std::filesystem::remove(to, ec);
        std::filesystem::rename(i == 1 ? base : base + "." + std::to_string(i - 1), to, ec);
    }
}

} // namespace

void init() {
    // Off by default: "verbose_log": true in config.json turns it on.
    std::string text;
    if (std::FILE* f = std::fopen("/config/aio-switch-updater/config.json", "r")) {
        char buf[4096];
        text.assign(buf, std::fread(buf, 1, sizeof buf, f));
        std::fclose(f);
    }
    const size_t key = text.find("\"verbose_log\"");
    const size_t value = key == std::string::npos ? key : text.find_first_not_of(" \t\r\n:", key + 13);
    std::lock_guard lock(g_mutex);
    g_file = value != std::string::npos && text.compare(value, 4, "true") == 0;
}

void write(Level level, std::string_view message) {
    static constexpr const char* kTags[] = {"TRACE", "DEBUG", "INFO", "WARN", "ERROR"};
    char when[32] = "";
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tm);
    const std::string line = std::string(when) + " [" + kTags[static_cast<int>(level)] + "] " + std::string(message);
    std::lock_guard lock(g_mutex);
    std::puts(line.c_str());
    g_last.push_back(line);
    if (g_last.size() > 200) g_last.pop_front();
    if (!g_file) return;
    rotate();
    if (std::FILE* f = std::fopen(kLogFilePath, "a")) {
        std::fprintf(f, "%s\n", line.c_str());
        std::fclose(f);
    }
}

std::vector<std::string> tail() {
    std::lock_guard lock(g_mutex);
    return {g_last.begin(), g_last.end()};
}

} // namespace ryazhenka::log
