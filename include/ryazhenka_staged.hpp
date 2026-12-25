#pragma once
// Atmosphère keeps two of its files open while it runs: the new ones are left beside them as *.aio, and the helper of the restart
// puts them in place. The note says what the last installation has left there and in place of what. Files without it are left by an
// older version of the program, files that differ from it are out of date: the card has been filled in another way since. Neither
// may ever be put in place, that would bring an old firmware back.
#include <cstdio>
#include <filesystem>
#include <string>

#include "ryazhenka_leftovers.hpp"

namespace ryazhenka::staged {

inline constexpr const char* kFiles[] = {"atmosphere/package3", "atmosphere/stratosphere.romfs"};
inline constexpr const char* kNote = "config/aio-switch-updater/staged.txt";

inline std::string sum(const std::string& path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) return "-";
    char s[40];
    std::snprintf(s, sizeof s, "%08x %llu", static_cast<unsigned>(leftovers::crcOf(path)), static_cast<unsigned long long>(size));
    return s;
}

// The line of the note about one of the two files; empty — nothing waits beside it. root ends with a slash.
inline std::string line(const std::string& root, const std::string& file)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(root + file + ".aio", ec)) return "";
    return file + " " + sum(root + file + ".aio") + " > " + sum(root + file) + "\n";
}

// The installation has come to its end. What is the same as the file in use has nothing to wait for.
inline bool note(const std::string& root)
{
    std::string text;
    std::error_code ec;
    for (const std::string file : kFiles) {
        const std::string l = line(root, file);
        if (l.empty()) continue;
        if (sum(root + file + ".aio") == sum(root + file)) std::filesystem::remove(root + file + ".aio", ec);
        else text += l;
    }
    if (text.empty()) { std::filesystem::remove(root + kNote, ec); return true; }
    std::filesystem::create_directories(std::filesystem::path(root + kNote).parent_path(), ec);
    std::FILE* f = std::fopen((root + kNote).c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

// A restart has something to put in place. One of the two is enough: the helper may have been cut off between them.
inline bool waiting(const std::string& root)
{
    std::string text;
    for (const std::string file : kFiles) {
        std::error_code ec;
        if (!std::filesystem::exists(root + file + ".aio", ec)) continue;
        if (text.empty() && (text = leftovers::readSome(root + kNote, 1024)).empty()) return false;
        if (text.find(line(root, file)) != std::string::npos) return true;
    }
    return false;
}

// Before the helper is started: it would put everything it finds in place.
inline void dropStale(const std::string& root)
{
    const std::string text = leftovers::readSome(root + kNote, 1024);
    for (const std::string file : kFiles) {
        const std::string l = line(root, file);
        std::error_code ec;
        if (!l.empty() && text.find(l) == std::string::npos) std::filesystem::remove(root + file + ".aio", ec);
    }
}

}  // namespace ryazhenka::staged
