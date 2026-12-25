/*
 * Downloads that go on when Ryazhenka Updater is closed: the program asks, the HOME menu downloads. They talk through two small files in
 * /RyazhaHome/Update/jobs/: <name>.job says what to download, <name>.state how far it is. Each has one writer, the other side only
 * reads it. A file that cannot be opened now or has no last line is no news: what was known before still counts.
 * Components are small and many: they have one list, parts.job, and one answer, parts.state; the HOME menu also installs them.
 * Here is only the text of the files, not the card: both sides and the tests use the same header.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-2.0-or-later.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace upd::relay {

inline constexpr char kDir[] = "/RyazhaHome/Update/", kJobs[] = "/RyazhaHome/Update/jobs/", kStore[] = "/RyazhaHome/Update/parts/";
inline constexpr char kHome[] = "home.ini";                 /* the HOME menu writes it at every start: it can do this */
inline constexpr char kPack[] = "ryazhenka", kFirmware[] = "firmware";

struct Job {
    std::uint64_t serial = 0;                               /* another one for every question, the answer repeats it */
    bool run = true;                                        /* false — paused, what is there stays */
    std::string url, file, sha256;                          /* file — a name in kDir; no sha256 — only the size can be checked */
    std::uint64_t size = 0;
    std::string title, done, hint, open;                    /* the words of the notices, in the language of the console; open — how they start the updater */
};
enum class Phase : std::uint8_t { None, Wait, Run, Pause, Check, Ready, Fail, Put };        /* Put — a component takes its place on the card */
struct State {
    std::uint64_t serial = 0, beat = 0;                     /* serial 0 — the HOME menu began by itself; beat grows with every writing */
    Phase phase = Phase::None;
    std::string why, file;                                  /* why: net, http (code), room (need), sum, card, bad */
    std::uint64_t got = 0, size = 0, rate = 0, need = 0;
    int code = 0;
};

namespace detail {
inline constexpr const char *kPhases[] = { "", "wait", "run", "pause", "check", "ready", "fail", "put" };
inline Phase PhaseOf(const std::string &v) { for (int i = 1; i <= (int)Phase::Put; i++) if (v == kPhases[i]) return (Phase)i; return Phase::None; }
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
        else if (k == "phase") t.phase = detail::PhaseOf(v);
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

/* ---- components: a list of what to install, one after another -------------------------------------------------------------------- */
/* parts.job — the list of the updater, parts.own — that of the HOME menu itself, the same text; parts.state — how far each of them is.
 * home.ini says «parts=1» when the HOME menu can do it */
inline constexpr char kParts[] = "parts", kOwn[] = "parts.own";
inline constexpr std::size_t kMost = 100;                   /* in one list */
inline constexpr std::uint64_t kSelf = 1ull << 62;          /* this bit of the number: asked by the HOME menu itself */

struct Want {
    std::uint64_t id = 0;                                   /* another one for every press, the answer repeats it; the smaller one goes first */
    std::string title, link;                                /* link — as in the catalogue of the updater, see Link */
    bool keep = true, restart = false;                      /* the settings of the user stay; it works after a restart of the console */
    bool only = false;                                      /* only download and check it: the updater installs it itself, with a restart */
    std::string games;                                      /* a database of cheats: only for these games, sixteen digits each, by commas */
};
struct Wants {
    std::uint64_t hold = 0;                                 /* not 0 — the updater wants to change the card itself: nothing may be put there now */
    std::vector<std::uint64_t> drop;                        /* what the HOME menu asked by itself and the user has stopped */
    std::vector<Want> list;                                 /* one that is not here any more is cancelled */
};
struct Answer {
    std::uint64_t id = 0;
    Phase phase = Phase::None;
    std::string title, link, tag;                           /* tag — the release it was taken from, once known */
    std::string file;                                       /* only: the whole archive, a name in kStore; the updater takes it from there */
    std::string why;                                        /* net, http (code), room (need), sum, card, busy, hold, memory, zip, none, bad, boot */
    std::uint64_t got = 0, size = 0, rate = 0, need = 0;
    int code = 0;
};
struct Answers {
    std::uint64_t beat = 0, held = 0;                       /* held — repeats hold once nothing is being put on the card */
    std::vector<Answer> list;
};

inline std::string TextOf(const Wants &w) {
    std::string s = "version=1\n";
    if (w.hold) detail::Put(s, "hold", std::to_string(w.hold));
    for (std::uint64_t id : w.drop) detail::Put(s, "drop", std::to_string(id));
    for (const Want &x : w.list) {
        detail::Put(s, "item", std::to_string(x.id));       /* what follows belongs to it */
        detail::Put(s, "title", x.title);
        detail::Put(s, "link", x.link);
        if (!x.keep) detail::Put(s, "keep", "0");
        if (x.restart) detail::Put(s, "restart", "1");
        if (x.only) detail::Put(s, "only", "1");
        if (!x.games.empty()) detail::Put(s, "games", x.games);
    }
    return s + "end=1\n";
}
inline bool Read(const std::string &text, Wants &out) {
    Wants w;
    const bool ok = detail::Each(text, [&](const std::string &k, const std::string &v) {
        if (k == "hold") w.hold = detail::Num(v);
        else if (k == "drop") w.drop.push_back(detail::Num(v));
        else if (k == "item") { w.list.emplace_back(); w.list.back().id = detail::Num(v); }
        else if (w.list.empty()) return;
        else if (k == "title") w.list.back().title = v;
        else if (k == "link") w.list.back().link = v;
        else if (k == "keep") w.list.back().keep = v != "0";
        else if (k == "restart") w.list.back().restart = v == "1";
        else if (k == "only") w.list.back().only = v == "1";
        else if (k == "games") w.list.back().games = v;
    });
    if (w.list.size() > kMost) w.list.resize(kMost);
    if (ok) out = std::move(w);
    return ok;
}
inline std::string TextOf(const Answers &p) {
    std::string s = "version=1\n";
    detail::Put(s, "beat", std::to_string(p.beat));
    if (p.held) detail::Put(s, "held", std::to_string(p.held));
    for (const Answer &x : p.list) {
        detail::Put(s, "item", std::to_string(x.id));
        detail::Put(s, "phase", detail::kPhases[(int)x.phase]);
        if (x.id & kSelf) { detail::Put(s, "title", x.title); detail::Put(s, "link", x.link); }      /* the updater knows its own */
        if (!x.tag.empty()) detail::Put(s, "tag", x.tag);
        if (!x.file.empty()) detail::Put(s, "file", x.file);
        if (x.size) { detail::Put(s, "got", std::to_string(x.got)); detail::Put(s, "size", std::to_string(x.size)); }
        if (x.rate) detail::Put(s, "rate", std::to_string(x.rate));
        if (!x.why.empty()) detail::Put(s, "why", x.why);
        if (x.code) detail::Put(s, "code", std::to_string(x.code));
        if (x.need) detail::Put(s, "need", std::to_string(x.need));
    }
    return s + "end=1\n";
}
inline bool Read(const std::string &text, Answers &out) {
    Answers p;
    const bool ok = detail::Each(text, [&](const std::string &k, const std::string &v) {
        if (k == "beat") p.beat = detail::Num(v);
        else if (k == "held") p.held = detail::Num(v);
        else if (k == "item") { p.list.emplace_back(); p.list.back().id = detail::Num(v); }
        else if (p.list.empty()) return;
        else if (k == "phase") p.list.back().phase = detail::PhaseOf(v);
        else if (k == "title") p.list.back().title = v;
        else if (k == "link") p.list.back().link = v;
        else if (k == "tag") p.list.back().tag = v;
        else if (k == "file") p.list.back().file = v;
        else if (k == "got") p.list.back().got = detail::Num(v);
        else if (k == "size") p.list.back().size = detail::Num(v);
        else if (k == "rate") p.list.back().rate = detail::Num(v);
        else if (k == "why") p.list.back().why = v;
        else if (k == "code") p.list.back().code = std::atoi(v.c_str());
        else if (k == "need") p.list.back().need = detail::Num(v);
    });
    if (ok) out = std::move(p);
    return ok;
}

/* what a link of the catalogue says:
 *   [@download_to:/place:]@latest_asset:OWNER/REPO[#name of the file, one * stands for anything]
 *   @reorg_ppsspp:OWNER/REPO — the same as @latest_asset
 *   [@download_to:/place:]https://… — a direct address */
struct Link {
    std::string to;                                         /* a single file goes there: «/switch/a.nro»; empty — an archive for the root of the card */
    std::string repo, pick;                                 /* the newest release of OWNER/REPO; no pick — the first file of the right kind */
    std::string url;                                        /* the direct address; «…/releases/latest/download/name» becomes repo and pick */
    /* the kind of the file: «.zip» or the ending of its place */
    std::string Ending() const { const std::size_t dot = to.rfind('.'); return to.empty() ? ".zip" : dot == std::string::npos ? "" : to.substr(dot); }
};
inline bool Read(std::string t, Link &out) {
    Link l;
    const auto cut = [&t](const char *head) { const std::string h = head; if (t.compare(0, h.size(), h)) return false; t.erase(0, h.size()); return true; };
    if (cut("@download_to:")) {
        const std::size_t sep = t.find(':');
        if (sep == std::string::npos || sep < 2 || t[0] != '/') return false;
        l.to = t.substr(0, sep);
        t.erase(0, sep + 1);
    }
    const auto good = [](const std::string &repo) {
        const std::size_t slash = repo.find('/');
        if (slash == std::string::npos || !slash || slash + 1 == repo.size() || repo.find('/', slash + 1) != std::string::npos || repo.size() > 140) return false;
        for (char c : repo) if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.' || c == '_' || c == '-' || c == '/')) return false;
        return repo.find("..") == std::string::npos;
    };
    if (cut("@latest_asset:") || cut("@reorg_ppsspp:")) {
        const std::size_t hash = t.find('#');
        l.repo = t.substr(0, hash);
        if (hash != std::string::npos) l.pick = t.substr(hash + 1);
        if (!good(l.repo)) return false;
    } else {
        static constexpr char hub[] = "https://github.com/", last[] = "/releases/latest/download/";
        if (t.compare(0, 8, "https://") || t.size() < 12 || t.size() > 600) return false;
        for (char c : t) if ((unsigned char)c <= ' ' || c == '"' || c == '\\') return false;
        const std::size_t at = t.find(last);
        if (!t.compare(0, sizeof(hub) - 1, hub) && at != std::string::npos && good(t.substr(sizeof(hub) - 1, at - sizeof(hub) + 1))) {
            l.repo = t.substr(sizeof(hub) - 1, at - sizeof(hub) + 1);
            l.pick = t.substr(at + sizeof(last) - 1);
        } else l.url = t;
    }
    out = std::move(l);
    return true;
}
/* two links to the same thing have the same key, however they are written: «dimasick-git/fizeau» */
inline std::string KeyOf(const std::string &link) {
    Link l;
    std::string k = !Read(link, l) ? link : !l.repo.empty() ? l.repo : l.url;
    for (char &c : k) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return k;
}
/* does the name of a file suit the pick: the same, or with one * for anything */
inline bool Suits(const std::string &name, const std::string &pick) {
    const std::size_t star = pick.find('*');
    if (star == std::string::npos) return name == pick;
    const std::string a = pick.substr(0, star), b = pick.substr(star + 1);
    return name.size() >= a.size() + b.size() && !name.compare(0, a.size(), a) && !name.compare(name.size() - b.size(), b.size(), b);
}

}
