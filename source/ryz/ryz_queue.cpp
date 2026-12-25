/*
 * Ryazhenka Updater — the queue of the components (see queue.hpp): the thread that reads and writes its files, so that the interface never
 * waits for the card.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "queue.hpp"
#include "base.hpp"
#include "errand.hpp"
#include "rel_load.hpp"
#include <atomic>
#include <mutex>

namespace queue {
namespace {

constexpr char kDir[] = "sdmc:/config/aio-switch-updater/";
constexpr std::size_t kMost = 128 << 10;      /* a hundred of them with the games of a cheat database */

std::mutex g_mx;                              /* g_box */
relay::Basket g_box;
std::atomic<u32> g_gen{1};
bool g_run = false;

bool Read(const std::string &name, std::string &s) {
    static const relay::Card card = relay::Files(kMost);
    if (name != relay::Basket::kMine) return card.read(name, s);
    const base::Blob b = base::ReadFile((kDir + name).c_str());
    s.assign(b.begin(), b.end());
    return !s.empty() && s.size() < kMost;
}
bool Write(const std::string &name, const std::string &s) {
    const std::string path = (name == relay::Basket::kMine ? std::string(kDir) : std::string("sdmc:") + relay::kJobs) + name;
    if (s.empty()) { rel::load::Remove(path); return rel::load::SizeOf(path) < 0; }
    return base::WriteFile(path.c_str(), s.data(), s.size());
}
/* what was asked since the last turn goes to the card */
void Flush() {
    std::vector<std::pair<std::string, std::string>> todo;
    { std::lock_guard<std::mutex> l(g_mx); todo = g_box.Write(); }
    bool good = true;
    for (auto &[name, text] : todo) good = Write(name, text) && good;
    if (good) return;
    base::Log("[queue] the list was not written");
    std::lock_guard<std::mutex> l(g_mx);
    g_box.Again();
}
void Open(bool alone = false) {               /* alone — without the thread there is nobody to follow the HOME menu */
    std::string menu, job, mine;
    if (alone || !Read(relay::kHome, menu)) menu.clear();
    if (!Read(std::string(relay::kParts) + ".job", job)) job.clear();
    if (!Read(relay::Basket::kMine, mine)) mine.clear();
    std::lock_guard<std::mutex> l(g_mx);
    g_box.Open(menu, job, mine, relay::Clock());
    if (!g_box.All().empty()) base::Log("[queue] %d left from the last time, the HOME menu %s", (int)g_box.All().size(), g_box.Home() ? "does them" : "does not take them");
}
/* false — there is nothing to look for until somebody asks */
bool Look() {
    bool home, going;
    { std::lock_guard<std::mutex> l(g_mx); home = g_box.Home(); going = g_box.Going(); }
    if (!home) return going;
    std::string s;
    const bool is = Read(std::string(relay::kParts) + ".state", s);
    std::lock_guard<std::mutex> l(g_mx);
    if (g_box.Look(is ? &s : nullptr, relay::Clock())) g_gen.fetch_add(1);
    if (!g_box.Home()) base::Log("[queue] the HOME menu does not answer: %d left for this program", (int)g_box.All().size());
    return g_box.Going();
}

#ifndef RYZ_HOST
Thread g_th;
UEvent g_wake;
std::atomic<bool> g_live{false};
void Wake() { if (g_live) ueventSignal(&g_wake); else Flush(); }
void Worker(void *) {
    Open();
    g_gen.fetch_add(1);
    while (g_live) {
        Flush();
        const bool going = Look();
        waitSingle(waiterForUEvent(&g_wake), going ? 500000000ull : 2000000000ull);
    }
    Flush();                                  /* what was asked right before leaving */
}
#else
void Wake() {}
/* the stand: a HOME menu of its own, when home.ini on its card says so: three seconds for each, by the virtual clock */
void Pretend() {
    static relay::Answers p;
    static double since = 0;
    std::string s;
    relay::Wants w;
    if (!Read(std::string(relay::kParts) + ".job", s) || !relay::Read(s, w)) w = {};
    const double now = relay::Clock();
    std::vector<relay::Answer> v;
    for (auto &x : w.list) {
        relay::Answer a; a.id = x.id; a.phase = relay::Phase::Wait;
        for (auto &q : p.list) if (q.id == x.id) a = q;
        v.push_back(a);
    }
    for (auto &a : v) {
        if (a.phase == relay::Phase::Ready || a.phase == relay::Phase::Fail) continue;
        if (a.phase == relay::Phase::Wait) { a.phase = relay::Phase::Run; since = now; }
        const double t = now - since;
        a.size = 14 << 20; a.got = (u64)(std::min(1.0, t / 2.4) * (double)a.size); a.rate = 6 << 20;
        if (t >= 2.4) { a.phase = relay::Phase::Put; a.rate = 0; }
        if (t >= 3) { a.phase = relay::Phase::Ready; a.tag = "v9.9.9"; }
        break;
    }
    p.list = v; p.beat++; p.held = w.hold;
    if (!v.empty() || w.hold) Write(std::string(relay::kParts) + ".state", relay::TextOf(p));
}
void Turn() {
    static double at = -9;
    if (!g_run || relay::Clock() - at < 0.5) return;
    at = relay::Clock();
    Flush();
    if (Home()) Pretend();
    Look();
}
#endif

}  // namespace

void Start() {
    if (g_run) return;
    { std::lock_guard<std::mutex> l(g_mx); g_box = relay::Basket(); }
#ifndef RYZ_HOST
    ueventCreate(&g_wake, true);
    g_live = true;
    if (R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x10000, 0x2C, 1)) && R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x10000, 0x2C, -2))) { g_live = false; base::Log("[queue] no thread"); }
    else if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); g_live = false; base::Log("[queue] the thread did not start"); }
    if (!g_live) { Open(true); return; }
#else
    Open();
#endif
    g_run = true;
}
void Stop() {
    if (!g_run) return;
    g_run = false;
#ifndef RYZ_HOST
    g_live = false;
    ueventSignal(&g_wake);
    threadWaitForExit(&g_th);
    threadClose(&g_th);
#else
    Flush();
#endif
}
int Add(std::vector<relay::Want> v) {
    int n;
    { std::lock_guard<std::mutex> l(g_mx); n = g_box.Add(std::move(v), relay::Serial, relay::Clock()); }
    if (n) { g_gen.fetch_add(1); Wake(); }
    return n;
}
bool Has(const std::string &link) { std::lock_guard<std::mutex> l(g_mx); return g_box.Has(link); }
void Cancel(u64 id) { { std::lock_guard<std::mutex> l(g_mx); g_box.Cancel(id); } g_gen.fetch_add(1); Wake(); }
void Done(u64 id) { { std::lock_guard<std::mutex> l(g_mx); g_box.Done(id); } g_gen.fetch_add(1); Wake(); }
std::vector<relay::Piece> All() { std::lock_guard<std::mutex> l(g_mx); return g_box.All(); }
std::vector<relay::Piece> Ended() { std::lock_guard<std::mutex> l(g_mx); return g_box.Ended(); }
bool Going() { std::lock_guard<std::mutex> l(g_mx); return g_box.Going(); }
bool Home() { std::lock_guard<std::mutex> l(g_mx); return g_box.Home(); }
bool Next(relay::Piece &p, const std::set<u64> &skip) {
    std::lock_guard<std::mutex> l(g_mx);
    const relay::Piece *n = g_box.Next(relay::Clock(), skip);
    if (n) p = *n;
    return n != nullptr;
}
u32 Generation() {
#ifdef RYZ_HOST
    Turn();
#endif
    return g_gen;
}
void Alone(bool on) {
#ifndef RYZ_HOST
    if (!g_live) return;
    { std::lock_guard<std::mutex> l(g_mx); g_box.Hold(on ? relay::Serial() : 0); }
    Wake();
    /* a big archive may be on its way to its place just now; a HOME menu that has died is noticed by the thread */
    for (int i = 0; on && i < 1200; i++) {
        { std::lock_guard<std::mutex> l(g_mx); if (g_box.Held()) return; }
        svcSleepThread(100000000);
    }
    if (on) base::Log("[queue] the HOME menu is still putting something");
#else
    (void)on;
#endif
}

}
