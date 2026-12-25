/**
 * @file ryazhenka_backup.cpp
 * @brief See ryazhenka_backup.hpp.
 * @author Dimasick-git
 */

#include "ryazhenka_backup.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <set>

#include <switch.h>

#include "constants.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_leftovers.hpp"
#include "ryazhenka_logger.hpp"
#include "ryazhenka_staged.hpp"

namespace ryazhenka::backup {

namespace {

constexpr const char kLive[] = "/atmosphere/";
constexpr const char kRoot[] = "/aio-backup/";
constexpr const char kPrefix[] = "atmosphere-";
constexpr const char kNote[] = ".txt";                  // beside a finished copy: how many bytes and files it has
constexpr std::uint64_t kMargin = 16u << 20;

using Files = std::map<std::string, std::uint64_t>;     // the path inside the folder and the size

// Not a part of the firmware: what it writes itself while it runs, and our own unfinished files.
bool foreign(const std::string& low) {
    using upd::clean::Under;
    for (const char* dir : {"logs/", "crash_reports/", "fatal_errors/", "fatal_reports/", "erpt_reports/", "automatic_backups/"})
        if (Under(low, dir)) return true;
    return low.ends_with(".aio") || low.ends_with(".aio-new") || low.ends_with(".aio-prev") || low.ends_with(".aio-part");
}

// The system keeps them open: they are replaced while it is down.
bool held(const std::string& low) { return low == "package3" || low == "stratosphere.romfs"; }

Files filesOf(const std::string& root, std::uint64_t& bytes) {
    Files files;
    bytes = 0;
    std::vector<std::string> folders{""};
    while (!folders.empty()) {
        const std::string dir = folders.back();
        folders.pop_back();
        std::error_code ec;
        for (std::filesystem::directory_iterator i(root + dir, ec), end; !ec && i != end; i.increment(ec)) {
            const std::string name = dir + i->path().filename().string();
            std::error_code one;
            if (i->is_directory(one)) {
                if (!foreign(upd::clean::Low(name + "/"))) folders.push_back(name + "/");
            } else if (!foreign(upd::clean::Low(name))) {
                const std::uint64_t size = i->file_size(one);
                files[name] = one ? 0 : size;
                bytes += one ? 0 : size;
            }
        }
    }
    return files;
}

bool roomFor(std::uint64_t bytes) {
    s64 free = 0;
    return R_SUCCEEDED(fs::getFreeStorageSD(free)) && free > 0 && static_cast<std::uint64_t>(free) >= bytes + kMargin;
}

std::string now() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", &tm);
    return buf;
}

// atmosphere-YYYYMMDD-HHMM of the older versions is UTC, with the seconds — the time of the console
std::int64_t timeOf(const std::string& name) {
    std::tm tm{};
    const int n = std::sscanf(name.c_str() + std::char_traits<char>::length(kPrefix), "%4d%2d%2d-%2d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
    if (n < 5) return 0;
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    tm.tm_isdst = -1;
    std::time_t t = std::mktime(&tm);
    if (n == 5) {
        std::tm utc{};
        gmtime_r(&t, &utc);
        utc.tm_isdst = -1;
        t += t - std::mktime(&utc);
    }
    return t;
}

bool same(const std::string& a, std::uint64_t size, const std::string& b) {
    std::error_code ec;
    return std::filesystem::is_regular_file(b, ec) && std::filesystem::file_size(b, ec) == size && !ec && leftovers::crcOf(a) == leftovers::crcOf(b);
}

void report(std::string* to, const std::string& file) {
    log::error("backup: " + file);
    if (to) *to = file;
}

}  // namespace

std::string snapshot(std::string* failed) {
    auto& progress = ProgressEvent::instance();
    std::uint64_t bytes = 0, done = 0;
    const Files files = filesOf(kLive, bytes);
    if (files.empty()) { progress.setStatusCode(500); report(failed, kLive); return {}; }
    if (!roomFor(bytes)) { progress.setStatusCode(507); return {}; }
    progress.setTotalSteps(static_cast<int>(bytes >> 10) + 1);
    progress.setStep(0);
    const std::string dest = kRoot + std::string(kPrefix) + now();
    for (const auto& [name, size] : files) {
        const std::string to = dest + "/" + name;
        fs::createTree(to);
        if (!fs::copyFile(kLive + name, to)) {
            progress.setStatusCode(roomFor(0) ? 500 : 507);
            report(failed, name);
            fs::removeDir(dest);
            return {};
        }
        done += size;
        progress.setStep(static_cast<int>(done >> 10));
    }
    fs::writeFile(dest + kNote, std::to_string(bytes) + " " + std::to_string(files.size()) + "\n");
    progress.setStatusCode(200);
    log::info("backup: " + dest + ", " + std::to_string(files.size()) + " files");
    return dest;
}

std::vector<Entry> list() {
    std::vector<Entry> all;
    std::error_code ec;
    for (std::filesystem::directory_iterator i(kRoot, ec), end; !ec && i != end; i.increment(ec)) {
        const std::string name = i->path().filename().string();
        std::error_code one;
        if (!name.starts_with(kPrefix) || !i->is_directory(one)) continue;
        Entry e;
        e.path = kRoot + name;
        e.when = timeOf(name);
        const std::string note = leftovers::readSome(e.path + kNote, 64);
        e.whole = !note.empty();
        e.bytes = std::strtoull(note.c_str(), nullptr, 10);
        all.push_back(std::move(e));
    }
    std::ranges::sort(all, [](const Entry& a, const Entry& b) { return a.when > b.when; });
    return all;
}

bool restore(const std::string& path, std::string* failed) {
    auto& progress = ProgressEvent::instance();
    std::uint64_t bytes = 0, present = 0, done = 0;
    const std::string from = path + "/";
    const Files files = filesOf(from, bytes);
    // Without these two it is not a copy of a firmware: an older version could stop half way.
    if (!files.count("package3") || !files.count("stratosphere.romfs")) { progress.setStatusCode(500); report(failed, path); return false; }
    const Files live = filesOf(kLive, present);
    if (!roomFor(present + bytes)) { progress.setStatusCode(507); return false; }
    if (snapshot(failed).empty()) return false;

    // From here on the firmware is a mixture. While the mark is on the card the program says so and does not restart the console.
    std::error_code ec;
    if (!std::filesystem::exists(INSTALLING_PATH, ec)) {
        fs::createTree(INSTALLING_PATH);
        fs::writeFile(INSTALLING_PATH, "restore " + path + "\n");
    }
    progress.setTotalSteps(static_cast<int>(bytes >> 10) + 1);
    progress.setStep(0);
    std::set<std::string> kept;
    for (const auto& [name, size] : files) {
        const std::string low = upd::clean::Low(name), to = kLive + name, staged = to + ".aio";
        kept.insert(low);
        if (held(low)) std::filesystem::remove(staged, ec);
        if (!same(from + name, size, to)) {
            fs::createTree(to);
            if (!fs::copyFile(from + name, held(low) ? staged : to)) {
                progress.setStatusCode(roomFor(0) ? 500 : 507);
                report(failed, name);
                return false;
            }
        }
        done += size;
        progress.setStep(static_cast<int>(done >> 10));
    }
    if (std::filesystem::exists(path + kNote, ec))
        for (const auto& [name, size] : live) {
            if (kept.count(upd::clean::Low(name)) || held(upd::clean::Low(name))) continue;
            std::filesystem::remove(kLive + name, ec);          // it is in the copy that has just been made
            for (const std::string& dir : upd::clean::Folders("atmosphere/" + name))
                if (!std::filesystem::is_empty("/" + dir, ec) || ec || !std::filesystem::remove("/" + dir, ec)) break;
        }
    if (!staged::note("/")) { progress.setStatusCode(roomFor(0) ? 500 : 507); report(failed, staged::kNote); return false; }
    std::remove(INSTALLING_PATH);       // the firmware is whole again: the restart may finish it
    progress.setStatusCode(200);
    log::info("backup: restored " + path);
    return true;
}

int pruneOlderThan(int days) {
    int removed = 0;
    const std::int64_t limit = std::time(nullptr) - days * 86400ll;
    for (const Entry& e : list()) {
        if (!e.when || e.when >= limit || !fs::removeDir(e.path)) continue;
        std::remove((e.path + kNote).c_str());
        ++removed;
    }
    return removed;
}

}  // namespace ryazhenka::backup
