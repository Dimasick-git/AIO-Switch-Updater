#pragma once

/**
 * @file ryazhenka_sysmodule_manager.hpp
 * @brief The modules in /atmosphere/contents and whether Atmosphère starts them with the console (flags/boot2.flag).
 * @author Dimasick-git
 */

#include <string>
#include <vector>

namespace ryazhenka::sysmodule {

struct Entry {
    std::string title_id;             ///< 16 hex digits, upper case
    std::string display_name;         ///< from toolbox.json, else what the program calls itself, else the id
    std::string dir;                  ///< /atmosphere/contents/<id>
    bool enabled = false;
    bool critical = false;            ///< a program of the system itself: it starts without the flag and is never switched
};

/// By name. The other folders of contents — mods and cheats of games, replaced applets, helpers which another program
/// starts when it needs them — are not here.
std::vector<Entry> list();

/// Works from the next start of the console.
bool setEnabled(const Entry& entry, bool enable);

}  // namespace ryazhenka::sysmodule
