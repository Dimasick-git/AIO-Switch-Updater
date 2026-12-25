/*
 * Ryazhenka Updater — the archive of the system firmware (see fw.hpp). The HOME menu keeps it in /RyazhaHome/Update/, this program in
 * /config/aio-switch-updater/pack/, with firmware.job beside it: what it is and whether it was still going on.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "fw.hpp"
#include "base.hpp"
#include "errand.hpp"
#include "kit.hpp"
#include "rel_load.hpp"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <utility>
#include <vector>
#include <dirent.h>
#ifndef RYZ_HOST
#include "wire.hpp"
#endif

namespace fw {
using kit::F;
using kit::T;
namespace {

std::mutex g_mx;
Status g_st;
std::atomic<u32> g_gen{1}, g_changes{1};

std::string Home(const std::string &file) { return std::string("sdmc:") + relay::kDir + file; }
std::string Mine(const std::string &file) { return rel::kDir + file; }
bool Whole(const std::string &path, u64 size) { return rel::load::SizeOf(path) == (s64)size; }
u64 Begun(const std::string &path, u64 size) { return std::min<u64>(size, (u64)std::max<s64>(0, rel::load::SizeOf(path + ".part"))); }
/* what this program downloads itself; run — the user has not stopped it */
bool Noted(relay::Job &j) { std::string s; return rel::ReadSmall(Mine("firmware.job"), 4096, s) && relay::Read(s, j) && relay::Good(j); }
relay::Job JobOf(const sys::Firmware &f) {
    relay::Job j;
    std::string t;
    for (char c : f.tag) if (isalnum((u8)c) || c == '.' || c == '-' || c == '_') t += c;
    j.serial = relay::Serial();
    j.url = f.url; j.sha256 = f.sha; j.size = f.bytes;
    j.file = "Firmware-" + t + ".zip";
    j.title = F(T("Прошивка %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s"), f.tag.c_str());
    j.done = F(T("%s загружена", "%s is downloaded", "%s ist geladen", "%s est téléchargé", "%s está descargado", "%s è scaricato"), j.title.c_str());
    j.hint = T("Установить её можно в Ryazhenka Updater.", "Install it in Ryazhenka Updater.", "Installieren kannst du sie in Ryazhenka Updater.", "Installez-le dans Ryazhenka Updater.", "Instálalo en Ryazhenka Updater.", "Installalo in Ryazhenka Updater.");
    j.open = "--tab=firmware";
    return j;
}
std::string TagOf(const std::string &file) { return file.size() > 13 && !file.compare(0, 9, "Firmware-") ? file.substr(9, file.size() - 13) : ""; }
void Put(const std::function<void(Status &)> &change) {
    std::lock_guard<std::mutex> l(g_mx);
    const std::string tag = g_st.tag;
    const rel::Load load = g_st.load;
    change(g_st);
    if (tag != g_st.tag || load != g_st.load) g_changes.fetch_add(1);
    g_gen.fetch_add(1);
}

#ifndef RYZ_HOST
/* ---- the thread ---- */
enum class Cmd : u8 { None, Load, Go };
std::atomic<Cmd> g_cmd{Cmd::None};
std::atomic<bool> g_run{false}, g_pause{false}, g_drop{false};
bool g_can = false;                           /* the HOME menu can do it */
sys::Firmware g_what;                         /* under the lock */
Thread g_th;
UEvent g_wake;
rel::Wire g_wire;

void Note(const relay::Job &j) { const std::string s = relay::TextOf(j); rel::WriteSmall(Mine("firmware.job"), s.data(), s.size()); }
void Remove(const std::string &file) {
    if (!file.empty()) for (const std::string &p : { Home(file), Mine(file) }) for (const char *end : { "", ".part" }) rel::load::Remove(p + end);
    rel::load::Remove(Mine("firmware.job"));
}
/* archives of the firmware that nobody asks for: the question was lost on the way */
void Strays(const std::string &dir, const std::string &keep) {
    std::vector<std::string> gone;
    DIR *d = opendir(dir.c_str());
    if (!d) return;
    while (const dirent *e = readdir(d)) {
        const std::string n = e->d_name;
        if (!n.compare(0, 9, "Firmware-") && n.find(".zip") != std::string::npos && n != keep && n != keep + ".part") gone.push_back(n);
    }
    closedir(d);
    for (auto &n : gone) { base::Log("[fw] %s is not needed", n.c_str()); rel::load::Remove(dir + n); }
}
void Show(const relay::State &t, u64 size) {
    Put([&](Status &s) {
        s.load = rel::LoadOf(t.phase); s.home = true; s.here = false;
        s.got = std::min(t.got, size); s.size = size; s.rate = s.load == rel::Load::Running ? t.rate : 0;
        s.why = s.load == rel::Load::Waiting || s.load == rel::Load::Failed ? relay::Why(t) : "";
        s.seen |= s.load == rel::Load::Running || s.load == rel::Load::Waiting || s.load == rel::Load::Verifying;
    });
}
/* the HOME menu does it, this program looks on. false — nobody answers */
bool Track(relay::Errand &e) {
    const relay::Job j = e.What();
    const relay::News n = relay::Follow(e, relay::Serial(), [] { return !g_run || g_drop ? relay::Wish::Leave : g_pause ? relay::Wish::Pause : relay::Wish::Go; },
                                        [&](const relay::State &t) { Show(t, j.size); }, [] { waitSingle(waiterForUEvent(&g_wake), 500000000); }, relay::Clock);
    relay::State t = e.Now();
    base::Log("[fw] %s by the HOME menu: result %d, %llu KB, %s", j.file.c_str(), (int)n, (unsigned long long)t.got >> 10, t.why.c_str());
    const bool stop = g_pause.exchange(false);
    if (n == relay::News::None) return true;
    if (n == relay::News::Ready && Whole(Home(j.file), j.size)) { t.got = j.size; Show(t, j.size); return true; }
    if (n == relay::News::Paused || n == relay::News::Failed) { Show(t, j.size); return true; }
    if (Whole(Home(j.file), j.size)) { t.phase = relay::Phase::Ready; t.got = j.size; Show(t, j.size); return true; }      /* it got its name: it was checked */
    if (!stop) return false;
    t.phase = relay::Phase::Pause; t.got = Begun(Home(j.file), j.size);
    Show(t, j.size);
    return true;
}
/* here, while the program is open; what has come stays on the card. Returns in how many seconds to go on by itself, 0 — there is nothing to wait for */
u64 Here(relay::Job &j) {
    const std::string file = Mine(j.file);
    const u64 part = Begun(file, j.size);
    j.run = true;
    Note(j);
    Put([&](Status &s) { s.load = rel::Load::Running; s.got = part; s.rate = 0; s.why.clear(); s.home = false; s.here = s.seen = true; });
    base::Log("[fw] %s: %llu MB, on the card %llu KB", j.file.c_str(), (unsigned long long)j.size >> 20, (unsigned long long)part >> 10);
    const auto stop = [] { return !g_run || g_pause || g_drop; };
    rel::Pace pace(part);
    const auto step = [&](u64 n) {
        if (pace.Step(n, n >= j.size)) Put([&](Status &s) { s.got = n; s.rate = pace.rate; s.load = n >= j.size ? rel::Load::Verifying : rel::Load::Running; });
    };
    const auto wait = [&](int s) { for (int i = 0; i < s * 10; i++) { if (stop()) return false; svcSleepThread(100000000); } return true; };
    sys::Awake(true);
    const rel::Outcome o = Whole(file, j.size) ? rel::Outcome{ rel::Got::Ok, 0 } : rel::Download([&](u64 from, const rel::Sink &sink) { return g_wire.Serve(j.url, from, sink, stop); }, file, j.size, j.sha256, stop, step, wait);
    sys::Awake(false);
    base::Log("[fw] %s: result %d, HTTP %d", j.file.c_str(), (int)o.got, o.code);
    if (!g_run || g_drop) return 0;           /* closed: it goes on the next time */
    const auto over = [](rel::Load l, const std::string &why = "") { Put([&](Status &s) { s.load = l; s.rate = 0; s.why = why; if (l == rel::Load::Ready) s.got = s.size; }); };
    switch (o.got) {
        case rel::Got::Ok: over(rel::Load::Ready); break;
        case rel::Got::Stopped: over(rel::Load::Paused); break;
        case rel::Got::Net: over(rel::Load::Waiting, relay::Why("net")); return 20;
        case rel::Got::Server: over(rel::Load::Failed, relay::Why("http", o.code)); break;
        case rel::Got::Disk: over(rel::Load::Failed, relay::Why("card")); break;
        case rel::Got::Bad: over(rel::Load::Failed, relay::Why("sum")); break;
    }
    j.run = false;
    Note(j);
    return 0;
}
/* the HOME menu does not answer: what it has downloaded comes along */
void TakeOver(const relay::Job &j) { Note(j); relay::Forget(relay::kFirmware); relay::Carry(Home(j.file), Mine(j.file)); }
u64 Begin(relay::Errand &e, relay::Job &j) {
    const auto have = [&](const std::string &p) { return Whole(p, j.size) ? j.size : Begun(p, j.size); };
    const u64 part = std::max(have(Home(j.file)), have(Mine(j.file)));
    g_pause = false;
    Put([&](Status &s) { s = Status(); s.tag = TagOf(j.file); s.size = j.size; s.got = part; s.load = rel::Load::Running; s.seen = true; });
    /* the archive and as much again for unpacking it */
    if (const std::string w = relay::Room(j.size - part + j.size + (64ull << 20)); !w.empty()) { Put([&](Status &s) { s.load = rel::Load::Failed; s.why = w; }); return 0; }
    if (g_can) {
        relay::Carry(Mine(j.file), Home(j.file));
        rel::load::Remove(Mine("firmware.job"));
        j.serial = relay::Serial(); j.run = true;
        e.Ask(j, relay::Clock());
        if (Track(e)) return 0;
        TakeOver(j);
    }
    return Here(j);
}
void Worker(void *) {
    relay::Errand e(relay::kFirmware, relay::Files());
    relay::Job job;                           /* what the user wants, whether it was asked for already or not */
    bool here = false, begin = false;
    g_can = e.Can();
    if (e.Join({}, relay::Clock())) {         /* the HOME menu was asked the last time */
        job = e.What();
        Put([&](Status &s) { s.tag = TagOf(job.file); s.size = job.size; s.load = rel::Load::Paused; });
        const relay::News n = e.Look(relay::Clock());
        if (n == relay::News::Ready || !job.run || n == relay::News::Failed || n == relay::News::Paused) {
            relay::State t = e.Now();
            if (Whole(Home(job.file), job.size)) { t.phase = relay::Phase::Ready; t.got = job.size; }
            else if (t.phase != relay::Phase::Fail) { t.phase = relay::Phase::Pause; t.got = Begun(Home(job.file), job.size); }
            Show(t, job.size);
        } else if (!Track(e)) { TakeOver(job); here = true; }
    } else {
        /* a question that was cut off while it was being written: the HOME menu may still work on the previous one, it drops that by itself */
        if (rel::load::SizeOf(std::string("sdmc:") + relay::kJobs + relay::kFirmware + ".job") >= 0) relay::Forget(relay::kFirmware);
        if (Noted(job)) {                     /* it was downloaded here, and the program was closed */
            const bool whole = Whole(Mine(job.file), job.size);
            const u64 part = whole ? job.size : Begun(Mine(job.file), job.size);
            if (!part && !job.run) Remove(std::exchange(job, relay::Job()).file);
            else Put([&](Status &s) { s.tag = TagOf(job.file); s.size = job.size; s.got = part; s.here = true; s.load = whole ? rel::Load::Ready : rel::Load::Paused; });
            begin = !whole && job.run;
        }
    }
    if (g_run) for (const std::string &d : { Home(""), Mine("") }) Strays(d, job.file);
    u64 again = 0;                            /* tick when a download that lost the connection goes on; 0 — none */
    const auto later = [&](u64 s) { again = s ? armGetSystemTick() + s * armGetSystemTickFreq() : 0; };
    while (g_run) {
        if (g_drop.exchange(false)) {
            relay::Forget(relay::kFirmware);
            Remove(job.file);
            job = relay::Job();
            again = 0; here = begin = false;
            Put([](Status &s) { s = Status(); });
        }
        const Cmd c = g_cmd.exchange(Cmd::None);
        if (c == Cmd::Load) {
            sys::Firmware f;
            { std::lock_guard<std::mutex> l(g_mx); f = g_what; }
            const std::string was = job.file;
            job = JobOf(f);
            if (was != job.file) Remove(was);
        }
        if (c == Cmd::Load || (c == Cmd::Go && !job.file.empty())) begin = true;
        if (again && g_pause.exchange(false)) {      /* stopped while waiting for the connection */
            again = 0; job.run = false;
            Note(job);
            Put([](Status &s) { s.load = rel::Load::Paused; s.why.clear(); });
        }
        const u64 now = armGetSystemTick();
        if (std::exchange(begin, false)) { here = false; later(Begin(e, job)); }
        else if (std::exchange(here, false) || (again && now >= again)) { g_pause = false; later(Here(job)); }
        else if (!g_drop && g_run) waitSingle(waiterForUEvent(&g_wake), again ? armTicksToNs(again - now) : UINT64_MAX);
    }
}
#else
/* the stand has neither a network nor a HOME menu: the download goes by the virtual clock, 40 MB/s; the check takes half a second */
struct { bool on = false; u64 t = 0, base = 0; int shown = -1; } g_sim;
void Advance() {
    if (!g_sim.on) return;
    const double s = armTicksToNs(armGetSystemTick() - g_sim.t) / 1e9, past = s - (g_st.size - g_sim.base) / 40e6;
    const rel::Load now = past < 0 ? rel::Load::Running : past < 0.5 ? rel::Load::Verifying : rel::Load::Ready;
    const int shown = (int)(s * 2) * 10 + (int)now;
    if (shown == g_sim.shown) return;
    g_sim.shown = shown; g_sim.on = now != rel::Load::Ready;
    Put([&](Status &q) { q.got = std::min(q.size, g_sim.base + (u64)(s * 40e6)); q.rate = now == rel::Load::Running ? 40000000 : 0; q.load = now; });
}
#endif

}  // namespace

void Start() {
#ifndef RYZ_HOST
    if (g_run) return;
    ueventCreate(&g_wake, true);
    g_run = true;
    if (R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2C, 1)) && R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2C, -2))) { g_run = false; base::Log("[fw] no thread"); }
    else if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); g_run = false; base::Log("[fw] the thread did not start"); }
#else
    relay::Errand e(relay::kFirmware, relay::Files());
    if (relay::Job j; !e.Join({}, relay::Clock())) {
        if (!Noted(j)) return;
        const bool whole = Whole(Mine(j.file), j.size);
        g_st.tag = TagOf(j.file); g_st.size = j.size; g_st.got = whole ? j.size : Begun(Mine(j.file), j.size); g_st.load = whole ? rel::Load::Ready : rel::Load::Paused; g_st.here = true;
        if (!whole && j.run) Go();
        return;
    }
    const relay::News n = e.Look(relay::Clock());
    g_st.tag = TagOf(e.What().file); g_st.size = e.What().size; g_st.got = e.Now().got; g_st.load = rel::LoadOf(e.Now().phase);
    if (n == relay::News::Failed) g_st.why = relay::Why(e.Now().why, e.Now().code, e.Now().need);
    if (n == relay::News::Step) { g_st.seen = g_st.home = true; g_sim.on = true; g_sim.t = armGetSystemTick(); g_sim.base = g_st.got; }
#endif
}
void Stop() {
#ifndef RYZ_HOST
    if (!g_run) return;
    g_run = false;
    g_wire.Break();
    ueventSignal(&g_wake);
    threadWaitForExit(&g_th);
    threadClose(&g_th);
#endif
}
bool Load(const sys::Firmware &f) {
    if (!relay::Good(JobOf(f))) return false;
#ifndef RYZ_HOST
    if (!g_run) return false;
    { std::lock_guard<std::mutex> l(g_mx); g_what = f; }
    g_cmd = Cmd::Load;
    ueventSignal(&g_wake);
#else
    Put([&](Status &s) { s = Status(); s.tag = f.tag; s.size = f.bytes; });
    Go();
#endif
    return true;
}
void Pause() {
#ifndef RYZ_HOST
    g_pause = true;
    g_wire.Break();
    ueventSignal(&g_wake);
#else
    Advance(); g_sim.on = false;
    Put([](Status &s) { if (s.load == rel::Load::Running || s.load == rel::Load::Waiting) s.load = rel::Load::Paused; });
#endif
}
void Go() {
#ifndef RYZ_HOST
    g_cmd = Cmd::Go;
    ueventSignal(&g_wake);
#else
    const bool can = relay::Errand(relay::kFirmware, relay::Files()).Can();
    Put([&](Status &s) { s.load = rel::Load::Running; s.why.clear(); s.seen = true; s.home = can; s.here = !can; });
    g_sim.on = true; g_sim.t = armGetSystemTick(); g_sim.base = g_st.got; g_sim.shown = -1;
#endif
}
void Drop() {
#ifndef RYZ_HOST
    g_drop = true;
    g_wire.Break();
    ueventSignal(&g_wake);
#else
    g_sim.on = false;
    Put([](Status &s) { s = Status(); });
#endif
}
Status Get() { std::lock_guard<std::mutex> l(g_mx); return g_st; }
u32 Generation() {
#ifdef RYZ_HOST
    Advance();
#endif
    return g_gen;
}
u32 Changes() { Generation(); return g_changes; }
std::string File() {
    std::lock_guard<std::mutex> l(g_mx);
    return g_st.load == rel::Load::Ready ? (g_st.here ? Mine : Home)("Firmware-" + g_st.tag + ".zip") : "";
}

}
