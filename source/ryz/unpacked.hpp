/*
 * Ryazhenka Updater — which firmware lies unpacked in the folder firmware. The names of its files are the hashes of what is in them, so
 * their sum tells one firmware from another: a note about files that are gone does not name those that somebody else has put there.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0. Checked on a PC: tests/unpacked.cpp.
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace unpacked {

struct Names {
    uint32_t count = 0, sum = 0;
    void Add(std::string_view name) {         /* in any order */
        if (name.size() < 5 || name.substr(name.size() - 4) != ".nca") return;
        uint32_t h = 2166136261u;
        for (const unsigned char c : name) h = (h ^ c) * 16777619u;
        sum += h; count++;
    }
};
inline std::string Note(const std::string &tag, const Names &n) {
    char s[64];
    snprintf(s, sizeof(s), "%.24s %u %08x\n", tag.c_str(), (unsigned)n.count, (unsigned)n.sum);
    return s;
}
/* the version the note tells of, empty: it is about other files */
inline std::string Tag(const std::string &note, const Names &n) {
    char tag[25] = {};
    unsigned count = 0, sum = 0;
    return sscanf(note.c_str(), "%24s %u %x", tag, &count, &sum) == 3 && count == n.count && sum == n.sum ? tag : "";
}

}
