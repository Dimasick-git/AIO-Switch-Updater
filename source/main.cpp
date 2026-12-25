/*
 * Ryazhenka Updater — the start of the program and its main loop. Everything on the screen is in source/ryz.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include <switch.h>

#include <curl/curl.h>

#include <algorithm>
#include <array>

#include "app.hpp"
#include "constants.hpp"
#include "current_cfw.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "pads.hpp"
#include "ryazhenka_catalog.hpp"
#include "ryazhenka_crash_handler.hpp"
#include "ryazhenka_haptics.hpp"
#include "ryazhenka_logger.hpp"
#include "sys.hpp"

CFW CurrentCfw::running_cfw;
// libnx: 1 — the applet or the application ends together with the program, instead of going back to the homebrew loader.
extern "C" u32 __nx_applet_exit_mode;

namespace {

// RyazhaHome opens the program from its settings on the tab it wants: --tab=update, parts or tools; --tab=firmware — the page of
// the system firmware (app::Firmware). -1: started by itself.
int tabOf(int argc, char** argv)
{
    static constexpr const char* TABS[] = {"update", "parts", "tools", "firmware"};
    for (int i = 1; i < argc; ++i)
        for (int k = 0; k < 4; ++k)
            if (argv[i] && std::string("--tab=") + TABS[k] == argv[i]) return k;
    return -1;
}

// For the journal: how long the start took and which frames came late. Only frames one right after another count.
struct Part { u32 all = 0, late = 0; };
struct Slow { u32 at = 0, ms = 0, turn = 0; };
struct Pace {
    u64 born = armGetSystemTick(), last = 0, turn = 0;    // turn — what the logic of this frame took, the rest is the drawing
    u32 first = 0;                           // ms from the start of the program to the first picture
    Part start, work;                        // the first two seconds of the picture, everything after them
    std::array<Slow, 6> slow{};              // the longest ones: when, how long and how much of it was the logic
    static u32 ms(u64 ticks) { return (u32)(armTicksToNs(ticks) / 1000000); }
    void frame()
    {
        const u64 t = armGetSystemTick();
        const u32 at = ms(t - born), long_ = last ? (u32)(armTicksToNs(t - last) / 1000) : 0;    // us
        last = t;
        if (!first) first = at;
        if (!long_) return;
        Part& part = at < first + 2000 ? start : work;
        ++part.all;
        if (long_ < 19000) return;
        ++part.late;
        auto least = std::min_element(slow.begin(), slow.end(), [](const Slow& a, const Slow& b) { return a.ms < b.ms; });
        if (long_ / 1000 > least->ms) *least = {at, long_ / 1000, ms(turn)};
    }
    void rest() { last = 0; }
    void tell()
    {
        std::sort(slow.begin(), slow.end(), [](const Slow& a, const Slow& b) { return a.at < b.at; });
        std::string s = "[app] first picture after " + std::to_string(first) + " ms; late frames: " + std::to_string(start.late) + " of " + std::to_string(start.all) +
                        " at the start, " + std::to_string(work.late) + " of " + std::to_string(work.all) + " later;";
        for (const Slow& f : slow) if (f.ms) s += " " + std::to_string(f.at) + "+" + std::to_string(f.ms) + "(" + std::to_string(f.turn) + ")";
        ryazhenka::log::info(s);
    }
} g_pace;

void loop()
{
    constexpr u64 DIRECTIONS = HidNpadButton_AnyLeft | HidNpadButton_AnyRight | HidNpadButton_AnyUp | HidNpadButton_AnyDown;
    constexpr u64 FIRST = 400, NEXT = 95;    // ms: a held direction repeats
    auto now = [] { return armTicksToNs(armGetSystemTick()) / 1000000; };
    pads::Reader reader;
    u64 repeat = 0;
    bool touched = false;    // the journal says once that the screen answers
    while (!app::Done()) {
        if (!appletMainLoop()) app::Close();    // HOME, turning the console off
        const u64 t = now();
        const pads::Out in = reader.Turn(pads::Read(), t);
        u64 dir = in.down & DIRECTIONS;
        if (dir) repeat = t + FIRST;
        else if ((in.held & DIRECTIONS) && t >= repeat) { dir = in.held & DIRECTIONS; repeat = t + NEXT; }
        HidTouchScreenState touch{};
        const bool finger = hidGetTouchScreenStates(&touch, 1) && touch.count > 0;
        if (in.down) ryazhenka::haptics::from(in.who, false);
        else if (finger) ryazhenka::haptics::from(0, true);
        if (finger && !touched) ryazhenka::log::info("[app] the first finger at " + std::to_string(touch.touches[0].x) + ", " + std::to_string(touch.touches[0].y));
        touched = touched || finger;
        g_pace.turn = armGetSystemTick();
        app::Turn(in.down, dir & HidNpadButton_AnyLeft, dir & HidNpadButton_AnyRight, dir & HidNpadButton_AnyUp, dir & HidNpadButton_AnyDown, finger, touch.touches[0].x, touch.touches[0].y);
        g_pace.turn = armGetSystemTick() - g_pace.turn;
        ryazhenka::catalog::pollRefresh();
        if (app::Busy()) { app::Draw(1.f); g_pace.frame(); }
        else { g_pace.rest(); svcSleepThread(16000000); }    // nothing moves: the picture on the screen stays as it is
    }
}

}  // namespace

int main(int argc, char** argv)
{
    if (R_FAILED(romfsInit())) return EXIT_FAILURE;
    pads::Setup();
    hidInitializeTouchScreen();
    nifmInitialize(NifmServiceType_Admin);    // first: the kind asked for later does not count, and the network settings need this one
    setInitialize();
    setsysInitialize();
    plInitialize(PlServiceType_User);
    nsInitialize();
    // GitHub answers from far away, after about 0.1 s. A download can't be faster than one receive buffer in that time: libnx starts with
    // 64 KB and lets it grow to 256. While the card is being written it does not grow at all, so what it starts with counts as well.
    SocketInitConfig net = *socketGetDefaultInitConfig();
    net.tcp_rx_buf_size = 256u << 10;
    net.tcp_rx_buf_max_size = 1u << 20;
    const bool wide = R_SUCCEEDED(socketInitialize(&net));
    if (!wide) socketInitializeDefault();
    nxlinkStdio();
    // Once, after the sockets and before any other call, also from other threads.
    curl_global_init(CURL_GLOBAL_ALL);
    pmdmntInitialize();
    pminfoInitialize();
    splInitialize();

    fs::createTree(CONFIG_PATH);
    ryazhenka::log::init();
    ryazhenka::crash::install();
    ryazhenka::log::info(std::string(APP_TITLE " " APP_VERSION) + (wide ? "" : ", small network buffers"));
    CurrentCfw::running_cfw = CurrentCfw::getCFW();

    const bool on = app::Start(tabOf(argc, argv));
    if (on) {
        loop();
        g_pace.tell();
        // Who still reads the network has to stop before curl goes.
        download::shutdown();
        ryazhenka::catalog::signalShutdown();
        app::Stop();
    }
    // An installation has removed /hbmenu.nro, and the loader would look for it now: the error 2347-0003. Homebrew Menu closes the same way.
    if (sys::LoaderLost()) __nx_applet_exit_mode = 1;

    splExit();
    pminfoExit();
    pmdmntExit();
    curl_global_cleanup();
    socketExit();
    nsExit();
    plExit();
    setsysExit();
    setExit();
    nifmExit();
    romfsExit();
    return on ? EXIT_SUCCESS : EXIT_FAILURE;
}
