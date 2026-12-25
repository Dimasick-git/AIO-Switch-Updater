#pragma once

#include <switch.h>

#include <string>
#include <vector>

#include "constants.hpp"

namespace util {

    /// Where an archive of this kind is kept while it is being installed.
    const char* archivePath(contentType type);
    bool isArchive(const std::string& path);
    /// Both leave the result in the status of ProgressEvent.
    void downloadArchive(const std::string& url, contentType type);
    /// keep: what the user has set up on the card stays.
    void extractArchive(contentType type, bool keep = true);
    /// The system firmware, all of it or nothing: what was in its folder goes away, the archive stays.
    void extractFirmware(const std::string& archive);

    std::vector<std::string> fetchPayloads();
    void shutDown(bool reboot = false);
    void rebootToPayload(const std::string& path);

    /// The .nro that runs now.
    std::string getAppPath();
    bool isErista();
    /// Started over the album: less memory, no web browser.
    bool isApplet();
    /// /atmosphere/contents/ or the same of another firmware.
    std::string getContentsPath();
    bool openWebBrowser(const std::string& url);

}  // namespace util
