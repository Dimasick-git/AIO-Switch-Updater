#pragma once

#include <switch.h>

#include <json.hpp>
#include <set>
#include <string>

namespace fs {
    bool removeDir(const std::string& path);
    /// An empty object when there is no such file or it is broken.
    nlohmann::ordered_json parseJsonFile(const std::string& path);
    bool writeJsonToFile(const nlohmann::ordered_json& data, const std::string& path);
    /// The new file takes the place of the old one: FAT does not rename over an existing file.
    bool replaceFile(const std::string& fresh, const std::string& path);
    /// Writes next to the old file first: a failure or a power cut never leaves half of a file in its place.
    bool writeFile(const std::string& path, const std::string& data);
    bool copyFile(const std::string& from, const std::string& to);
    /// copy_files.txt: a line per file, «from|to». Returns the lines that could not be done.
    std::string copyFiles(const std::string& path);
    /// Makes the folders of the path; what follows the last slash is the name of a file.
    void createTree(const std::string& path);
    std::set<std::string> readLineByLine(const std::string& path);
    Result getFreeStorageSD(s64& free);
}  // namespace fs
