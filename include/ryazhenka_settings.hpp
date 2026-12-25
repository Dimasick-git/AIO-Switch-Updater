#pragma once
// An update must not wipe what the user has set up. What of an archive is the user's once it lies on the card:
//  - *.ini files, except those inside the packages of the overlay menu: there they are the menu itself, only config.ini of a
//    package belongs to the user;
//  - the files of this program (own links, hidden sections), the settings of DBI, the paired Bluetooth controllers, the memory
//    of the overlay menu.
//    Such a file stays, unless it equals one of the versions the releases have ever shipped: then nobody has touched it and the
//    new one takes its place. The versions are in romfs:/settings.txt («crc32 size path»), a pack may bring its own list;
//  - what is switched off: the start flag of a module that is on the card without it, the flags of the overlay menu.
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ryazhenka_leftovers.hpp"

namespace ryazhenka::settings {

inline constexpr const char* kList = "config/ryazhenka/settings.txt";
inline constexpr const char* kBundled = "romfs:/settings.txt";

using Versions = std::map<std::string, std::vector<upd::Shipped>>;    // by the path in lower case

struct Kept {
    std::set<std::string> names;                  // files of the archive that must not be written, lower case
    unsigned files = 0, modules = 0;              // settings left as they are, modules left switched off
};

inline void read(const std::string& text, Versions& out)
{
    if (text.compare(0, 20, "ryazhenka-settings 1")) return;
    for (size_t at = text.find('\n'); at != std::string::npos && ++at < text.size(); at = text.find('\n', at)) {
        char* e = nullptr;
        const char* line = text.c_str() + at;
        const unsigned long crc = std::strtoul(line, &e, 16);
        if (e != line + 8 || *e != ' ') continue;
        const unsigned long long size = std::strtoull(e + 1, &e, 10);
        if (*e != ' ') continue;
        const char* path = ++e;
        while (*e && *e != '\r' && *e != '\n') ++e;
        out[upd::clean::Low(std::string(path, static_cast<size_t>(e - path)))].push_back({static_cast<uint32_t>(crc), size});
    }
}

// low: the path inside the archive, in lower case
inline bool belongs(const std::string& low)
{
    using upd::clean::Under;
    if (Under(low, "config/aio-switch-updater/") || low == "atmosphere/bluetooth_devices.db" || low == "config/nx-ovlloader/heap_size.bin" ||
        low == "switch/dbi/dbi.config" || low == "switch/dbi/dbi.locations") return true;
    if (low.size() < 5 || low.compare(low.size() - 4, 4, ".ini") || Under(low, "atmosphere/config_templates/")) return false;
    const std::string name = low.substr(low.rfind('/') + 1);
    return name != "release.ini" && (!Under(low, "switch/.packages/") || name == "config.ini");
}

// The file on the card is one of the versions the releases have shipped: nobody has touched it.
inline bool untouched(const std::string& root, const std::string& low, const Versions& was)
{
    const auto it = was.find(low);
    if (it == was.end()) return false;
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(root + low, ec);
    if (ec) return false;
    bool same = false;
    for (const auto& v : it->second) same = same || v.size == size;
    if (!same) return false;
    const uint32_t crc = leftovers::crcOf(root + low);
    for (const auto& v : it->second) if (v.size == size && v.crc == crc) return true;
    return false;
}

// root: "/" on the console, a folder in the test. entries: the files of the archive, lower case
inline Kept plan(const std::string& root, const std::set<std::string>& entries, const Versions& was)
{
    namespace fs = std::filesystem;
    using upd::clean::Under;
    Kept r;
    std::error_code ec;
    auto file = [&](const std::string& p) { return fs::is_regular_file(root + p, ec); };
    const bool menu = fs::is_directory(root + "config/ryazhahand/flags", ec);
    for (const std::string& low : entries) {
        if (Under(low, "config/ryazhahand/flags/")) {
            if (menu && !file(low)) r.names.insert(low);
            continue;
        }
        const size_t flags = Under(low, "atmosphere/contents/") ? low.find("/flags/boot2.flag") : std::string::npos;
        if (flags != std::string::npos) {
            const std::string module = low.substr(0, flags);
            if (!file(low) && (file(module + "/exefs.nsp") || file(module + "/exefs/main"))) { r.names.insert(low); ++r.modules; }
            continue;
        }
        if (belongs(low) && file(low) && !untouched(root, low, was)) { r.names.insert(low); ++r.files; }
    }
    return r;
}

}  // namespace ryazhenka::settings
