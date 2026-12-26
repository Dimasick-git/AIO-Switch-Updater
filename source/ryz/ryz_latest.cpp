/*
 * Ryazhenka Updater — the latest versions of the components (see latest.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "latest.hpp"
#include "base.hpp"
#include "rel_core.hpp"
#include "sys.hpp"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <ctime>
#include <map>
#include <mutex>

namespace latest {
namespace {

constexpr char kFile[] = "sdmc:/config/aio-switch-updater/latest.txt";
constexpr u64 kFresh = 6 * 3600;
constexpr size_t kLines = 60;
struct Entry { std::string tag, haveTag, haveVer; u64 at = 0; };          /* at — when it was asked, POSIX; have… — what was installed last */
std::map<std::string, Entry> g_all, g_card;   /* g_card — as the file was when it was last read or written */
std::map<std::string, Story> g_told;
std::vector<std::string> g_ask, g_tell;       /* wait for the thread */
std::mutex g_mx;
std::atomic<u32> g_gen{ 1 };
std::atomic<bool> g_save{ false };            /* there is something to write down: the thread does it, the card may be slow */
bool g_read = false;

/* a line for each: repo|tag|when|installed tag|its version */
std::map<std::string, Entry> Card() {
    std::map<std::string, Entry> o;
    const base::Blob b = base::ReadFile(kFile);
    const std::string s(b.begin(), b.end());
    for (size_t at = 0; at < s.size();) {
        const size_t end = std::min(s.find('\n', at), s.size());
        std::string f[5];
        for (int k = 0; k < 5 && at <= end; k++) { const size_t bar = std::min(s.find('|', at), end); f[k] = s.substr(at, bar - at); at = bar + 1; }
        at = end + 1;
        while (!f[4].empty() && (u8)f[4].back() < ' ') f[4].pop_back();
        if (f[0].find('/') != std::string::npos) o[f[0]] = { f[1], f[3], f[4], strtoull(f[2].c_str(), nullptr, 10) };
    }
    return o;
}
void Read() {
    if (g_read) return;
    g_read = true;
    g_all = g_card = Card();
}
void Write() {
    static std::mutex io;                     /* the thread and the interface */
    std::lock_guard<std::mutex> w(io);
    const std::map<std::string, Entry> now = Card();
    std::string s;
    {
        std::lock_guard<std::mutex> l(g_mx);
        for (auto &[repo, f] : now) {         /* the HOME menu writes here too, when it has installed something */
            const Entry &was = g_card[repo];
            Entry &e = g_all[repo];
            if (f.at > e.at && !f.tag.empty()) { e.tag = f.tag; e.at = f.at; }
            if ((f.haveTag != was.haveTag || f.haveVer != was.haveVer) && e.haveTag == was.haveTag && e.haveVer == was.haveVer) { e.haveTag = f.haveTag; e.haveVer = f.haveVer; }
        }
        g_card = g_all;
        for (auto &[repo, e] : g_all) s += repo + "|" + e.tag + "|" + std::to_string(e.at) + "|" + e.haveTag + "|" + e.haveVer + "\n";
    }
    base::WriteFile(kFile, s.data(), s.size());
}
Story Fetch(const std::string &repo) {
    Story o; o.ready = true;
    std::string text;
    if (!sys::LatestNotes(repo, o.tag, o.at, text)) return o;
    for (auto &n : rel::Notes(text, kLines)) {
        if (n.text.empty() || n.kind == rel::LineKind::Rule) continue;
        const bool head = n.kind == rel::LineKind::Title || n.kind == rel::LineKind::Heading || n.kind == rel::LineKind::Sub;
        const bool numbered = n.text[0] >= '0' && n.text[0] <= '9' && n.text.find(". ") < 4;      /* «3. …» needs no dot */
        o.lines.push_back({ (n.kind == rel::LineKind::Bullet && !numbered ? "• " : "") + n.text, head });
    }
    return o;
}
/* until there is nothing to do; what the user looks at goes first */
bool Turn(const std::function<bool()> &over) {
    std::vector<std::string> ask;
    std::string tell;
    if (g_save.exchange(false)) Write();
    {
        std::lock_guard<std::mutex> l(g_mx);
        if (!g_tell.empty()) { tell = g_tell.back(); g_tell.pop_back(); }
        else ask.swap(g_ask);
    }
    if (!tell.empty()) {
        Story s = Fetch(tell);
        { std::lock_guard<std::mutex> l(g_mx); g_told[tell] = std::move(s); }
        g_gen++;
        return true;
    }
    if (ask.empty()) return false;
    size_t done = 0;
    sys::LatestTags(ask, [&](const std::string &repo, const std::string &tag) {
        std::lock_guard<std::mutex> l(g_mx);
        Entry &e = g_all[repo];
        e.at = (u64)time(nullptr);
        if (!tag.empty() && e.tag != tag) { e.tag = tag; g_gen++; }
        done++;
        return !over() && g_tell.empty();
    });
    if (!done) return true;                   /* no connection: until the next time */
    if (done < ask.size() && !over()) { std::lock_guard<std::mutex> l(g_mx); if (!g_tell.empty()) g_ask.insert(g_ask.end(), ask.begin() + (long)done, ask.end()); }
    Write();
    return true;
}

#ifndef RYZ_HOST
Thread g_th;
std::atomic<bool> g_run{ true }, g_live{ false };
bool g_open = false;                          /* the thread is to be closed */
void Worker(void *) {
    const auto over = [] { return !g_run; };
    while (g_run) {
        if (Turn(over)) continue;
        std::lock_guard<std::mutex> l(g_mx);  /* nothing came in the meantime */
        if (g_ask.empty() && g_tell.empty() && !g_save) { g_live = false; return; }
    }
    g_live = false;
}
void Kick() {
    if (!g_run) return;
    { std::lock_guard<std::mutex> l(g_mx); if (g_live || (g_ask.empty() && g_tell.empty() && !g_save)) return; g_live = true; }
    if (g_open) { threadWaitForExit(&g_th); threadClose(&g_th); g_open = false; }
    if (R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2D, 1)) && R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2D, -2))) { g_live = false; base::Log("[latest] no thread"); return; }
    if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); g_live = false; return; }
    g_open = true;
}
#else
void Kick() { while (Turn([] { return false; })) {} }
#endif

}  // namespace

std::string Short(const std::string &tag) {
    size_t a = 0;
    while (a < tag.size() && !isdigit((u8)tag[a])) a++;
    size_t b = a;
    while (b < tag.size() && (isdigit((u8)tag[b]) || (tag[b] == '.' && b + 1 < tag.size() && isdigit((u8)tag[b + 1])))) b++;
    return tag.substr(a, b - a);
}
void Ask(const std::vector<std::string> &repos) {
    {
        std::lock_guard<std::mutex> l(g_mx);
        Read();
        const u64 now = (u64)time(nullptr);
        for (auto &r : repos) {
            const Entry &e = g_all[r];
            if (now >= e.at && now - e.at < kFresh) continue;
            if (std::find(g_ask.begin(), g_ask.end(), r) == g_ask.end()) g_ask.push_back(r);
        }
    }
    Kick();
}
void Again() { std::lock_guard<std::mutex> l(g_mx); Read(); for (auto &e : g_all) e.second.at = 0; }
std::string Tag(const std::string &repo) { std::lock_guard<std::mutex> l(g_mx); Read(); const auto i = g_all.find(repo); return i == g_all.end() ? "" : i->second.tag; }
bool Newer(const std::string &repo, const std::string &ver) {
    std::lock_guard<std::mutex> l(g_mx);
    Read();
    const auto i = g_all.find(repo);
    if (i == g_all.end() || i->second.tag.empty()) return false;
    const Entry &e = i->second;
    const bool noted = !e.haveTag.empty() && Short(e.haveVer) == Short(ver);       /* the HOME menu notes the numbers only */
    if (noted && e.tag == e.haveTag) return false;
    const rel::Version a = rel::ParseVersion(Short(e.tag)), b = rel::ParseVersion(Short(ver));
    return b.ok ? a.ok && rel::Compare(a, b) > 0 : noted;                 /* the file does not tell: the note does */
}
void Installed(const std::string &repo, const std::string &tag, const std::string &ver) {
    {
        std::lock_guard<std::mutex> l(g_mx);
        Read();
        Entry &e = g_all[repo];
        if (!tag.empty()) e.tag = tag;
        if (repo.empty() || e.tag.empty()) return;
        e.haveTag = e.tag; e.haveVer = ver;
    }
    g_gen++;
    g_save = true;
    Kick();
}
void Tell(const std::string &repo) {
    {
        std::lock_guard<std::mutex> l(g_mx);
        const auto i = g_told.find(repo);
        if (i != g_told.end() && (!i->second.ready || !i->second.lines.empty())) return;
        g_told[repo] = {};
        g_tell.push_back(repo);
    }
    Kick();
}
Story Told(const std::string &repo) { std::lock_guard<std::mutex> l(g_mx); const auto i = g_told.find(repo); return i == g_told.end() ? Story{} : i->second; }
u32 Generation() { return g_gen; }
void Stop() {
#ifndef RYZ_HOST
    g_run = false;                            /* what waits for an answer is broken off by download::shutdown */
    if (g_open) { threadWaitForExit(&g_th); threadClose(&g_th); g_open = false; }
#endif
    if (g_save.exchange(false)) Write();
}

}
