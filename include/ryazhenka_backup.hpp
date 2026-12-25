#pragma once

/**
 * @file ryazhenka_backup.hpp
 * @brief Copies of /atmosphere on the card and the way back from them.
 * @author Dimasick-git
 */

#include <cstdint>
#include <string>
#include <vector>

namespace ryazhenka::backup {

struct Entry {
    std::string path;             ///< /aio-backup/atmosphere-20261223-184210
    std::int64_t when = 0;        ///< seconds of 1970, from the name
    std::uint64_t bytes = 0;      ///< 0 — not known (a copy of an older version)
    bool whole = false;           ///< the copy was finished: what it does not have was not there
};

/// Copies /atmosphere to /aio-backup/atmosphere-<time>. Logs, crash reports and the copies Atmosphère makes itself are left out.
/// Empty — it failed: nothing is left behind, the status is in ProgressEvent, `failed` names the file.
std::string snapshot(std::string* failed = nullptr);

/// The newest first.
std::vector<Entry> list();

/// Brings a copy back, file by file: nothing is deleted in advance and at no moment a file is missing or half written. The
/// present state is saved first. The two files Atmosphère keeps open are left as *.aio for the helper of the restart.
/// What the copy does not have goes away only if the copy is whole.
bool restore(const std::string& path, std::string* failed = nullptr);

/// How many copies were removed.
int pruneOlderThan(int days);

}  // namespace ryazhenka::backup
