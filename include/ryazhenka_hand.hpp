#pragma once
/**
 * @file ryazhenka_hand.hpp
 * @brief Ryzhand settings Ryazhenka Updater follows: sounds, vibration and the Switch 2 highlight colours.
 * @author Dimasick-git
 *
 * The colours are the s2_highlight_color_1..4 of the Ryzhand theme — the same four RyazhaHome takes for its accent
 * and its focus frame — so the updater looks like the rest of the system. Header-only so tests/ui_data.cpp can
 * check it on the host.
 */
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <map>
#include <string>

namespace ryazhenka::hand {
using Ini = std::map<std::string, std::string>;

inline std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \r\t");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \r\t") - a + 1);
}

inline Ini read(const std::string& path, const std::string& section) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() > 65536) return {};
    f.seekg(0);
    Ini ini;
    bool active = false;
    for (std::string line; std::getline(f, line);) {
        if (line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        line = trim(line.substr(0, line.find(';')));
        if (line.empty() || line.front() == '#') continue;
        if (line.front() == '[') active = line == "[" + section + "]";
        else if (active) {
            auto pos = line.find('=');
            if (pos != line.npos) ini[trim(line.substr(0, pos))] = trim(line.substr(pos + 1));
        }
    }
    return ini;
}

inline int number(const std::string& s, int fallback, int base = 10) {
    int n;
    auto result = std::from_chars(s.data(), s.data() + s.size(), n, base);
    return result.ec == std::errc{} && result.ptr == s.data() + s.size() ? n : fallback;
}

struct Rgb {
    std::uint8_t r = 0, g = 0, b = 0;
};

/// RyazhaHome's colours when Ryzhand has no theme: the orange Ryzhand theme (s2_highlight_color_1..4).
inline constexpr std::array<Rgb, 4> kDefaultHighlight{{{0xFF, 0xB8, 0x4D}, {0xFF, 0xCC, 0x80}, {0xFF, 0xE5, 0xB3}, {0xFF, 0xEB, 0xCC}}};

struct Settings {
    bool sound = true, navigation = true, enter = true, back = true, wall = true;
    bool vibration = true, buttons = true, touch = true;
    std::string name;                                ///< theme name, for the log
    std::array<Rgb, 4> highlight = kDefaultHighlight;  ///< s2_highlight_color_1..4
    bool themed = false;                             ///< at least the accent came from the theme
};

inline Settings load(const std::string& dir) {
    Settings out;
    auto config = read(dir + "config.ini", "ryazhahand");
    auto enabled = [&](const char* key) {
        auto s = config[key];
        return s != "false" && s != "0" && s != "off";
    };
    out.sound = enabled("sound_effects");
    out.navigation = enabled("sound_navigation");
    out.enter = enabled("sound_enter");
    out.back = enabled("sound_exit");
    out.wall = enabled("sound_wall");
    out.vibration = enabled("haptic_feedback");
    out.buttons = enabled("button_haptics");
    out.touch = enabled("touch_haptics");
    auto name = config["current_theme"];
    if (name.size() > 128 || name.find_first_of("/\\:") != name.npos || name.find("..") != name.npos ||
        name.find('\0') != name.npos) name.clear();
    auto ini = read(dir + "theme.ini", "theme");
    if (ini.empty() && !name.empty()) {
        auto file = name;
        if (file.size() < 4 || file.substr(file.size() - 4) != ".ini") file += ".ini";
        ini = read(dir + "themes/" + file, "theme");
    }
    auto color = [&](const std::string& key, Rgb& out_rgb) {
        auto s = ini[key];
        if (!s.empty() && s.front() == '#') s.erase(0, 1);
        const int n = s.size() == 6 ? number(s, -1, 16) : -1;
        if (n < 0) return false;
        out_rgb = {std::uint8_t(n >> 16), std::uint8_t(n >> 8), std::uint8_t(n)};
        return true;
    };
    for (int i = 0; i < 4; ++i) {
        const auto n = std::to_string(i + 1);
        const bool got = color("s2_highlight_color_" + n, out.highlight[i]) || color("highlight_color_" + n, out.highlight[i]);
        if (got && i == 0) out.themed = true;
    }
    out.name = name.empty() ? "RyazhaHand" : name;
    return out;
}
}  // namespace ryazhenka::hand
