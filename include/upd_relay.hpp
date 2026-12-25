/*
 * Downloads that go on when Ryazhenka Updater is closed: the program asks, the HOME menu downloads. They talk through two small files in
 * /RyazhaHome/Update/jobs/: <name>.job says what to download, <name>.state how far it is. Each has one writer, the other side only
 * reads it. A file that cannot be opened now or has no last line is no news: what was known before still counts.
 * Here is only the text of the files, not the card: both sides and the tests use the same header.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-2.0-or-later.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace upd::relay {

inline constexpr char kDir[] = "/RyazhaHome/Update/", kJobs[] = "/RyazhaHome/Update/jobs/";
inline constexpr char kHome[] = "home.ini";                 /* the HOME menu writes it at every start: it can do this */
inline constexpr char kPack[] = "ryazhenka", kFirmware[] = "firmware";

struct Job {
    std::uint64_t serial = 0;                               /* another one for every question, the answer repeats it */
    bool run = true;                                        /* false — paused, what is there stays */
    std::string url, file, sha256;                          /* file — a name in kDir; no sha256 — only the size can be checked */
    std::uint64_t size = 0;
    std::string title, done, hint, open;                    /* the words of the notices, in the language of the console; open — how they start the updater */
};
enum class Phase : std::uint8_t { None, Wait, Run, Pause, Check, Ready, Fail };
struct State {
    std::uint64_t serial = 0, beat = 0;                     /* serial 0 — the HOME menu began by itself; beat grows with every writing */
    Phase phase = Phase::None;
    std::string why, file;                                  /* why: net, http (code), room (need), sum, card, bad */
    std::uint64_t got = 0, size = 0, rate = 0, need = 0;
    int code = 0;
};

namespace detail {
inline constexpr const char *kPhases[] = { "", "wait", "run", "pause", "check", "ready", "fail" };
/* line(key, value) for every «key=value»; false — another version, or the end is missing */
template <class Fn> bool Each(const std::string &s, Fn line) {
    bool ours = false;
    for (std::size_t at = 0; at < s.size();) {
        const std::size_t to = s.find('\n', at) == std::string::npos ? s.size() : s.find('\n', at);
        std::string l = s.substr(at, to - at);
        at = to + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const std::size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        if (k == "end") return ours && v == "1";
        if (k == "version") ours = v == "1"; else line(k, v);
    }
    return false;
}
inline std::uint64_t Num(const std::string &v) { return std::strtoull(v.c_str(), nullptr, 10); }
inline void Put(std::string &s, const char *key, std::string v) {
    for (char &c : v) if (c == '\n' || c == '\r') c = ' ';
    s += key; s += '='; s += v; s += '\n';
}
}

inline std::string TextOf(const Job &j) {
    std::string s = "version=1\n";
    detail::Put(s, "serial", std::to_string(j.serial));
    detail::Put(s, "want", j.run ? "run" : "pause");
    detail::Put(s, "url", j.url);
    detail::Put(s, "file", j.file);
    detail::Put(s, "size", std::to_string(j.size));
    detail::Put(s, "sha256", j.sha256);
    detail::Put(s, "title", j.title);
    detail::Put(s, "done", j.done);
    detail::Put(s, "hint", j.hint);
    detail::Put(s, "open", j.open);
    return s + "end=1\n";
}
inline bool Read(const std::string &text, Job &out) {
    Job j;
    const bool ok = detail::Each(text, [&](const std::string &k, const std::string &v) {
        if (k == "serial") j.serial = detail::Num(v);
        else if (k == "want") j.run = v != "pause";
        else if (k == "url") j.url = v;
        else if (k == "file") j.file = v;
        else if (k == "size") j.size = detail::Num(v);
        else if (k == "sha256") j.sha256 = v;
        else if (k == "title") j.title = v;
        else if (k == "done") j.done = v;
        else if (k == "hint") j.hint = v;
        else if (k == "open") j.open = v;
    });
    if (ok) out = j;
    return ok;
}
inline std::string TextOf(const State &t) {
    std::string s = "version=1\n";
    detail::Put(s, "serial", std::to_string(t.serial));
    detail::Put(s, "beat", std::to_string(t.beat));
    detail::Put(s, "phase", detail::kPhases[(int)t.phase]);
    detail::Put(s, "file", t.file);
    detail::Put(s, "got", std::to_string(t.got));
    detail::Put(s, "size", std::to_string(t.size));
    detail::Put(s, "rate", std::to_string(t.rate));
    detail::Put(s, "why", t.why);
    detail::Put(s, "code", std::to_string(t.code));
    detail::Put(s, "need", std::to_string(t.need));
    return s + "end=1\n";
}
inline bool Read(const std::string &text, State &out) {
    State t;
    const bool ok = detail::Each(text, [&](const std::string &k, const std::string &v) {
        if (k == "serial") t.serial = detail::Num(v);
        else if (k == "beat") t.beat = detail::Num(v);
        else if (k == "phase") { for (int i = 1; i <= (int)Phase::Fail; i++) if (v == detail::kPhases[i]) t.phase = (Phase)i; }
        else if (k == "file") t.file = v;
        else if (k == "got") t.got = detail::Num(v);
        else if (k == "size") t.size = detail::Num(v);
        else if (k == "rate") t.rate = detail::Num(v);
        else if (k == "why") t.why = v;
        else if (k == "code") t.code = std::atoi(v.c_str());
        else if (k == "need") t.need = detail::Num(v);
    });
    if (ok && t.phase != Phase::None) out = t;
    return ok && t.phase != Phase::None;
}

/* a name in kDir and nothing else: no folders, no hidden files, only an archive */
inline bool GoodFile(const std::string &f) {
    if (f.size() < 5 || f.size() > 80 || f[0] == '.' || f.compare(f.size() - 4, 4, ".zip")) return false;
    for (char c : f) if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.' || c == '_' || c == '-')) return false;
    return f.find("..") == std::string::npos;
}
/* what the HOME menu may take: from GitHub, of a known size that FAT32 can hold */
inline bool Good(const Job &j) {
    if (j.url.compare(0, 19, "https://github.com/") || !GoodFile(j.file) || !j.size || j.size >= 0xFFFFFFFFull) return false;
    if (!j.sha256.empty() && j.sha256.size() != 64) return false;
    for (char c : j.sha256) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return j.serial != 0;
}

}
