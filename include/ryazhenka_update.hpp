#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace ryazhenka::update {
inline bool newer(std::string_view latest, std::string_view local) {
    using Version = std::array<unsigned, 3>;
    auto parse = [](std::string_view text, Version& version) {
        if (!text.empty() && (text.front() == 'v' || text.front() == 'V')) text.remove_prefix(1);
        for (size_t i = 0; i < version.size(); ++i) {
            if (text.empty()) return false;
            auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), version[i]);
            if (error != std::errc{}) return false;
            text.remove_prefix(end - text.data());
            if (text.empty()) return true;
            if (text.front() != '.' || text.size() == 1) return false;
            text.remove_prefix(1);
        }
        return false;
    };
    Version a{}, b{};
    return parse(latest, a) && parse(local, b) && a > b;
}

inline bool validEntry(std::string_view name) {
    if (name.empty() || name.front() == '/' || name.find_first_of(":\\") != name.npos ||
        name.find('\0') != name.npos || name.size() >= 0x301) return false;
    while (!name.empty()) {
        const auto slash = name.find('/');
        const auto part = name.substr(0, slash);
        if (part.empty() || part == ".." || part == ".") return false;
        if (slash == name.npos) break;
        name.remove_prefix(slash + 1);
    }
    return true;
}

// The boot helper consumes payload.bin.aio after finalising the two AMS files.
// Stage it beside the current payload. Never truncate the only bootable copy.
inline bool stageHelper(const std::string& helper, const std::string& payload) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto temp = payload + ".aio-new", backup = payload + ".aio";
    if (fs::exists(backup, ec) || ec || fs::exists(temp, ec) || ec ||
        !fs::is_regular_file(payload, ec) || ec || !fs::file_size(payload, ec) || ec) return false;
    std::ifstream in(helper, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || in.tellg() > std::streamoff(1024 * 1024)) return false;
    std::string data(static_cast<size_t>(in.tellg()), 0);
    in.seekg(0);
    if (!in.read(data.data(), data.size())) return false;
    std::ofstream out(temp, std::ios::binary);
    out.write(data.data(), data.size());
    out.close();
    std::string check(data.size(), 0);
    std::ifstream verify(temp, std::ios::binary);
    const bool ok = out && verify.read(check.data(), check.size()) && check == data;
    verify.close();
    if (ok) {
        fs::rename(payload, backup, ec);
        if (!ec) {
            fs::rename(temp, payload, ec);
            if (!ec) return true;
            fs::rename(backup, payload, ec);
        }
    }
    fs::remove(temp, ec);
    return false;
}

// A new installation begins before the restart: the real payload comes back to its place first, or the helper would be taken for it.
inline void unstageHelper(const std::string& helper, const std::string& payload) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto backup = payload + ".aio";
    if (!fs::is_regular_file(backup, ec)) return;
    auto read = [](const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    if (!fs::exists(payload, ec) || read(payload) == read(helper)) {
        fs::remove(payload, ec);
        fs::rename(backup, payload, ec);
    } else {
        fs::remove(backup, ec);
    }
}

// The version a program tells about itself: behind the code stands «ASET» with the place of the control data. Empty — it is not a program.
inline std::string nroVersion(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    auto at = [&](uint64_t pos, char* to, size_t n) { return bool(in.seekg(std::streamoff(pos)) && in.read(to, n)); };
    auto num = [](const char* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | (unsigned char)p[n]; return v; };
    char head[0x20], assets[0x28], text[17] = {};
    if (!at(0, head, sizeof head) || std::string_view(head + 0x10, 4) != "NRO0") return "";
    const uint64_t code = num(head + 0x18, 4);
    if (!at(code, assets, sizeof assets) || std::string_view(assets, 4) != "ASET" || num(assets + 0x20, 8) < 0x3070) return "";
    return at(code + num(assets + 0x18, 8) + 0x3060, text, 16) ? std::string(text) : "";
}

inline bool installNro(const std::string& staged, const std::string& dest, size_t expected) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (expected < 0x80 || fs::file_size(staged, ec) != expected || ec) return false;
    {
        std::ifstream in(staged, std::ios::binary);
        char header[0x80];
        if (!in.read(header, sizeof header) || std::string_view(header + 16, 4) != "NRO0") return false;
        uint32_t size = 0;
        for (int i = 0; i < 4; ++i) size |= uint32_t((unsigned char)header[24+i]) << (8*i);
        if (size < sizeof header || size > expected) return false;
    }
    const auto backup = dest + ".aio-prev";
    if (fs::exists(backup, ec) || ec) return false;
    const bool existed = fs::is_regular_file(dest, ec);
    if (existed) {
        fs::rename(dest, backup, ec);
        if (ec) return false;
    }
    fs::rename(staged, dest, ec);
    if (ec) {
        if (existed) fs::rename(backup, dest, ec);
        return false;
    }
    if (existed) fs::remove(backup, ec);
    return true;
}
}
