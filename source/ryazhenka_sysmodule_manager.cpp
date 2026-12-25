/**
 * @file ryazhenka_sysmodule_manager.cpp
 * @brief See ryazhenka_sysmodule_manager.hpp.
 * @author Dimasick-git
 */

#include "ryazhenka_sysmodule_manager.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "extract.hpp"
#include "fs.hpp"
#include "ryazhenka_logger.hpp"
#include "upd_clean.hpp"

namespace ryazhenka::sysmodule {

namespace {

constexpr const char kContents[] = "/atmosphere/contents/";
constexpr const char kFlag[] = "/flags/boot2.flag";

// Games: their folders hold mods and cheats, a database of codes brings thousands of them. Applets of the system, HOME and
// sys-quick among them: the system starts those itself.
bool other(u64 id) {
    return (id >= 0x0100000000010000 && id < 0x0200000000000000) || (id >= 0x0100000000001000 && id < 0x0100000000002000);
}

// What the program calls itself: its main.npdm says it, the first file of the archive or the second. Empty — not readable.
std::string ownName(const std::string& nsp) {
    std::FILE* f = std::fopen(nsp.c_str(), "rb");
    if (!f) return "";
    u8 head[0x400] = {};
    char name[17] = {};
    const size_t got = std::fread(head, 1, sizeof head, f);
    u32 count, names;
    std::memcpy(&count, head + 4, 4);
    std::memcpy(&names, head + 8, 4);
    const size_t text = 0x10 + size_t{0x18} * std::min<u32>(count, 32);
    if (got > text && !std::memcmp(head, "PFS0", 4)) {
        for (size_t i = 0x10; i < text; i += 0x18) {
            u64 at;
            u32 where;
            std::memcpy(&at, head + i, 8);
            std::memcpy(&where, head + i + 16, 4);
            if (where >= got - text || std::strncmp(reinterpret_cast<char*>(head) + text + where, "main.npdm", got - text - where)) continue;
            if (std::fseek(f, static_cast<long>(text + names + at + 0x20), SEEK_SET) || std::fread(name, 1, 16, f) != 16) name[0] = 0;
        }
    }
    std::fclose(f);
    return std::ranges::all_of(std::string(name), [](unsigned char c) { return c > ' ' && c < 0x7F; }) ? name : "";
}

}  // namespace

std::vector<Entry> list() {
    std::vector<Entry> all;
    std::error_code ec;
    for (std::filesystem::directory_iterator i(kContents, ec), end; !ec && i != end; i.increment(ec)) {
        Entry e;
        e.title_id = i->path().filename().string();
        const u64 id = extract::parseId(e.title_id);
        if (!id || other(id)) continue;
        std::ranges::transform(e.title_id, e.title_id.begin(), [](unsigned char c) { return std::toupper(c); });
        e.dir = kContents + i->path().filename().string();
        std::error_code no;
        const auto has = [&](const char* name) { return std::filesystem::exists(e.dir + name, no); };
        e.enabled = has(kFlag);
        const bool system = id >= 0x0100000000000000 && id < 0x0100000000000100;
        const auto about = has("/toolbox.json") ? fs::parseJsonFile(e.dir + "/toolbox.json") : nlohmann::ordered_json::object();
        // Without a flag, a place for it and a word about itself it is a helper: the program that needs it starts it, the console must not
        if (!e.enabled && about.empty() && !(system ? has("/exefs.nsp") || has("/exefs/main") : has("/flags"))) continue;
        if (about.contains("name") && about["name"].is_string()) e.display_name = about["name"].get<std::string>();
        if (e.display_name.empty()) e.display_name = id == 0x00FF0000636C6BFF ? "Ryazha-clk" : ownName(e.dir + "/exefs.nsp");
        if (e.display_name.empty()) e.display_name = e.title_id;
        if (!e.enabled && system) e.enabled = e.critical = true;
        all.push_back(std::move(e));
    }
    std::ranges::sort(all, {}, [](const Entry& e) { return std::pair(e.display_name == e.title_id, upd::clean::Low(e.display_name)); });    // the nameless last
    return all;
}

bool setEnabled(const Entry& entry, bool enable) {
    if (entry.critical) return false;
    const std::string flag = entry.dir + kFlag;
    std::error_code ec;
    bool ok = true;
    if (enable) {
        fs::createTree(flag);
        std::FILE* f = std::fopen(flag.c_str(), "wb");
        ok = f && std::fclose(f) == 0;
    } else {
        std::filesystem::remove(flag, ec);
        ok = !ec;
    }
    log::info("module " + entry.title_id + (enable ? ": on" : ": off") + (ok ? "" : ", failed"));
    return ok;
}

}  // namespace ryazhenka::sysmodule
