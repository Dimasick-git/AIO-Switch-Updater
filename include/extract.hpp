#pragma once

#include <switch.h>

#include <functional>
#include <set>
#include <string>
#include <vector>

#include "constants.hpp"

namespace extract {

    struct Options
    {
        std::string root = ROOT_PATH;    ///< where to, ends with a slash
        /// Names the archive of an installation over the card. Until it ends interrupted() is true, and the same archive goes on
        /// with the decisions made before anything was written.
        std::string id;
        bool keep = true;                ///< what the user has set up stays (ryazhenka_settings.hpp)
    };

    struct Report
    {
        unsigned settings = 0, modules = 0;    ///< left as they were: settings of the user, modules switched off
        std::vector<std::string> busy;         ///< in use, could not be replaced
        bool self = false;                     ///< this program was in the archive as well: its new build waits beside, see renew()
    };

    /// Unpacks an archive over the card. The status in ProgressEvent: 200, 406 — not an archive or a broken one, 507 — no room,
    /// 500 — the card does not take the files.
    bool extract(const std::string& archive, const Options& how = {}, Report* report = nullptr);
    /// An installation over the card began and never came to its end (a power cut, a crash).
    bool interrupted();

    /// The program itself: the new .nro takes the place of the old one only when it is complete.
    bool updateApplication(const std::string& archive);

    enum class Renewed { Not, Done, Busy };
    /// After extract() with Report::self. The build out of the archive replaces the running one, unless it is older or the same: a pack must
    /// not leave the former program behind. romfs has to be closed meanwhile, it keeps the running .nro open.
    Renewed renew();

    /// The names of all files of an archive, in lower case. False — it cannot be read.
    bool list(const std::string& archive, std::set<std::string>& files);
    /// One small text file of an archive; empty when there is none.
    std::string read(const std::string& archive, const std::string& name, size_t limit = 4 << 20);

    /// Codes out of a database: …/<title>/cheats/<build>.txt of the wanted games go to `contents`. How many files, -1 — see the status.
    int extractCheats(const std::string& archive, const std::string& contents, const std::function<bool(u64)>& wanted);
    /// 16 hex digits: a title or a build. 0 — it is not one.
    u64 parseId(const std::string& name);

}  // namespace extract
