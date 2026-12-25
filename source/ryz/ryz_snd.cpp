/*
 * Ryazhenka Updater — what sounds when (see snd.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "snd.hpp"
#include "base.hpp"
#include "bfsar.hpp"
#include "mixer.hpp"
#include <atomic>
#include <cstdlib>
#include <cstring>
#ifndef RYZ_HOST
#include "ryazhenka_hand.hpp"
#include "ryazhenka_haptics.hpp"
#endif

namespace snd {
namespace {

/* the name in the archive; the same one RyazhaHome plays at this moment, for the end of a work and a failure — Homebrew Menu */
constexpr const char *kNames[Kinds] = {
    "SeGameIconFocus", "SeNaviFocus", "SeBtnFocus", "SeBtnDecide", "SeFooterDecideBack", "SeDialogOpen", "SeGameIconLimit", "SeKeyErrorCursor",
    "SeKeyError", "SeInsertError", "SeRefreshIn", "SeRefreshOut", "SeToggleBtnOn", "SeToggleBtnOff", "SeGameIconAdd",
};
mixer::Pcm g_pcm[Kinds];
std::atomic<bool> g_loaded{ false };          /* the sounds are in g_pcm, nobody writes there any more */
bool g_ready = false, g_all = true, g_allow[Kinds] = { true, true, true, true, true, true, true, true, true, true, true, true, true, true, true };

void Load(const char *file) {
    bfsar::Archive a;
    int n = 0;
    if (a.Open(base::ReadFile(file))) for (int i = 0; i < Kinds; i++) {
        bfsar::Wave w;
        if (a.Read(kNames[i], w)) { g_pcm[i] = mixer::Make(w.pcm, w.rate, std::min(2.f, w.volume) * 0.8f); n++; }
        else base::Log("[snd] no %s", kNames[i]);
    }
    base::Log("[snd] %d of %d, %u in the archive", n, (int)Kinds, (unsigned)a.Count());
    g_loaded = true;
}

#ifndef RYZ_HOST
/* ---- the output: blocks of 10 ms while something sounds, the thread sleeps the rest of the time ---- */
constexpr int kFrames = 480, kBufs = 3;
AudioOutBuffer g_out[kBufs];
bool g_busy[kBufs];
Thread g_thread;
UEvent g_wake;
std::atomic<bool> g_run{ false };

void Give(AudioOutBuffer *b) { for (int i = 0; i < kBufs; i++) if (b == &g_out[i]) g_busy[i] = false; }
void Loop(void *) {
    /* the HOME menu of the console is a program with files like any other; a theme that replaces its sounds is heard too */
    if (R_SUCCEEDED(romfsMountDataStorageFromProgram(0x0100000000001000, "qlaunch"))) {
        Load("qlaunch:/sound/qlaunch.bfsar");
        romfsUnmount("qlaunch");
    } else base::Log("[snd] the HOME menu cannot be read");
    while (g_run) {
        int busy = 0;
        for (bool b : g_busy) busy += b;
        if (!busy && mixer::Quiet()) { waitSingle(waiterForUEvent(&g_wake), UINT64_MAX); continue; }
        for (int i = 0; i < kBufs; i++) {
            if (g_busy[i] || mixer::Quiet()) continue;
            mixer::Mix((s16 *)g_out[i].buffer, kFrames);
            armDCacheFlush(g_out[i].buffer, kFrames * 4);
            g_busy[i] = R_SUCCEEDED(audoutAppendAudioOutBuffer(&g_out[i]));
            if (!g_busy[i]) svcSleepThread(5'000'000);
        }
        AudioOutBuffer *done = nullptr; u32 n = 0;
        if (R_SUCCEEDED(audoutWaitPlayFinish(&done, &n, 40'000'000)) && done) Give(done);
        while (R_SUCCEEDED(audoutGetReleasedAudioOutBuffer(&done, &n)) && n && done) Give(done);
    }
}
bool Begin() {
    if (R_FAILED(audoutInitialize())) return false;
    bool ok = R_SUCCEEDED(audoutStartAudioOut());
    for (int i = 0; i < kBufs && ok; i++) {
        g_out[i] = {}; g_busy[i] = false;
        g_out[i].buffer = aligned_alloc(0x1000, 0x1000);
        if (!g_out[i].buffer) { ok = false; break; }
        memset(g_out[i].buffer, 0, 0x1000);
        g_out[i].buffer_size = 0x1000; g_out[i].data_size = kFrames * 4;
    }
    if (ok) {
        ueventCreate(&g_wake, true);
        g_run = true;
        ok = R_SUCCEEDED(threadCreate(&g_thread, Loop, nullptr, nullptr, 0x10000, 0x2B, -2));
        if (ok && R_FAILED(threadStart(&g_thread))) { threadClose(&g_thread); ok = false; }
    }
    if (ok) return true;
    g_run = false;
    audoutStopAudioOut(); audoutExit();
    for (auto &b : g_out) { free(b.buffer); b.buffer = nullptr; }
    return false;
}
void Close() {
    if (!g_run) return;
    g_run = false;
    ueventSignal(&g_wake);
    threadWaitForExit(&g_thread); threadClose(&g_thread);
    audoutStopAudioOut(); audoutExit();
    for (auto &b : g_out) { free(b.buffer); b.buffer = nullptr; }
}
void Wake() { if (g_run) ueventSignal(&g_wake); }
void Shake(S s) {
    using namespace ryazhenka;
    switch (s) {
        case Card: case Row: case Btn: haptics::focus(); break;
        case Done: haptics::success(); break;
        case Edge: case Wall: case Bad: case Fail: haptics::error(); break;
        default: haptics::click(); break;
    }
}
#else
void Wake() {}
void Shake(S) {}
#endif

}  // namespace

bool Start() {
    if (g_ready) return true;
#ifndef RYZ_HOST
    g_ready = Begin();
    if (!g_ready) base::Log("[snd] no output");
#else
    const char *file = getenv("RYZ_SOUNDS");  /* the archive of a console, never in the repository */
    Load(file ? file : "");
    g_ready = true;
#endif
    return g_ready;
}
void Stop() {
#ifndef RYZ_HOST
    if (g_ready) Close();
    ryazhenka::haptics::exit();
#endif
    g_ready = false;
}
void Poll() {
#ifndef RYZ_HOST
    static u64 at = 0;
    ryazhenka::haptics::tick();
    const u64 now = armGetSystemTick();
    if (at && armTicksToNs(now - at) < 2'000'000'000ull) return;
    at = now;
    const auto s = ryazhenka::hand::load("sdmc:/config/ryazhahand/");
    g_all = s.sound;
    for (int i = 0; i < Kinds; i++) g_allow[i] = i <= Btn ? s.navigation : i == Back ? s.back : i == Edge || i == Wall || i == Bad ? s.wall : s.enter;
    ryazhenka::haptics::configure(s.vibration, s.buttons, s.touch);
#endif
}
void Play(S s) {
    if (s < 0 || s >= Kinds) return;
    static u64 told = 0;                      /* a pressed button and the question it opens are one sound; so are a result and its message */
    const u64 now = armGetSystemTick();
    if ((s == Ok || s == Open) && told && armTicksToNs(now - told) < 260'000'000ull) return;
    if (s == Ok || s == Open || s == Bad || s == Fail || s == Done) told = now;
    Shake(s);
    if (!g_ready || !g_all || !g_allow[s] || !g_loaded) return;
    mixer::Play(g_pcm[s]);
    Wake();
}

}
