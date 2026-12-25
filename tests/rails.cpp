// Joy-Con on the rails: a sleep and the dock move nothing on the screen, a hand does.
#include "rails.hpp"

#include <iostream>
#include <string>

static int g_bad = 0, g_all = 0;
static void must(bool ok, const std::string& what) { ++g_all; if (!ok) { ++g_bad; std::cout << "BAD  " << what << "\n"; } }

static rails::Watch g_watch;
static rails::Seen g_seen;
static double g_now;
static int g_slid[2], g_undo[2];

static void turn(bool slept = false)
{
    const auto step = g_watch.Turn(g_seen, g_now, slept);
    for (int i = 0; i < 2; ++i) { g_slid[i] += step[i] == rails::Step::Slid; g_undo[i] += step[i] == rails::Step::Undo; }
    g_now += 0.05;
}
static void go(double sec) { for (double end = g_now + sec; g_now < end;) turn(); }
static void see(bool left, bool right, int airLeft = 0, int airRight = 0) { g_seen.on[0] = left; g_seen.on[1] = right; g_seen.air[0] = airLeft; g_seen.air[1] = airRight; }
static void fresh(bool left, bool right, bool dock = false)
{
    g_watch = {}; g_seen = {}; g_now = 100; g_seen.dock = dock;
    see(left, right); go(3);
    g_slid[0] = g_slid[1] = g_undo[0] = g_undo[1] = 0;
}
static bool shown(bool left, bool right) { return g_watch.On(0) == left && g_watch.On(1) == right; }
static bool still() { return !g_slid[0] && !g_slid[1]; }

int main()
{
    // the program starts: what is on the rails did not slide there
    g_watch = {}; g_now = 100; see(true, true); turn();
    must(shown(true, true) && still(), "the start is not a movement");

    // a hand takes them off and puts them back
    fresh(true, true); see(true, false, 0, 0); turn();
    must(shown(true, false) && g_slid[1] == 1 && !g_slid[0], "taken off: at once");
    go(2); see(true, true); turn();
    must(shown(true, true) && g_slid[1] == 2, "put back: at once");
    fresh(true, true); see(false, false); turn();
    must(shown(false, false) && g_slid[0] == 1 && g_slid[1] == 1, "both taken off together");

    // a sleep: both are lost at once, found one after another; the news comes with the first turn, before the loss and after it
    for (double news : {0.0, -0.25, 0.15}) for (double left : {0.06, 0.9, 2.9}) {
        const std::string what = "sleep, news " + std::to_string(news) + ", left after " + std::to_string(left);
        fresh(true, true);
        if (news < 0) { turn(true); go(-news); }
        see(false, false);
        if (news == 0) turn(true); else if (news > 0) { go(news); turn(true); }
        bool all = shown(true, true);
        const int off = g_slid[0] + g_slid[1];
        must(news > 0 ? g_undo[0] == 1 && g_undo[1] == 1 : !off, what + ": the loss is not shown, or taken back");
        go(left); all &= shown(true, true); must(g_watch.Kept(0) && g_watch.Kept(1), what + ": they are kept");
        see(true, false); go(0.6); all &= shown(true, true); must(!g_watch.Kept(0) && g_watch.Kept(1), what + ": the left one is found");
        see(true, true); go(4); all &= shown(true, true); must(!g_watch.Kept(0) && !g_watch.Kept(1), what + ": the right one is found");
        must(all && g_slid[0] + g_slid[1] == off, what + ": nothing has moved");
    }

    // the console slept in the hands and one was really taken off meanwhile
    fresh(true, true); see(true, false); turn(true); go(1);
    must(shown(true, true) && still(), "taken off in the sleep: waited for");
    see(true, false, 0, 1); turn();
    must(shown(true, false) && still(), "it answers over the air: shown at once and without a movement");
    fresh(true, true); see(false, false); turn(true); go(5.8);
    must(shown(true, true), "lost for good: waited for up to six seconds");
    go(0.4);
    must(shown(false, false) && still(), "then gone, without a movement");
    fresh(true, true); see(false, false); turn(true); go(0.5); see(true, false); go(2.4);
    must(shown(true, true), "the second one: 2.5 s after the first");
    go(0.3);
    must(shown(true, false) && still(), "then gone");

    // a pair that works over the air all the time does not count as the ones from the rails
    fresh(true, true); see(true, true, 1, 1); go(1); see(false, false, 1, 1); turn(true); go(1);
    must(shown(true, true), "another pair over the air changes nothing");
    see(true, true, 1, 1); go(1); must(shown(true, true) && still(), "and they are found");

    // the program stood still behind the HOME menu
    fresh(true, true); g_now += 30; see(false, false, 1, 1); turn();
    must(shown(false, false) && still(), "taken off behind the HOME menu: as it is, without a movement");
    fresh(false, false); g_now += 30; see(true, true); turn();
    must(shown(true, true) && still(), "put on behind the HOME menu: as it is, without a movement");

    // after the first moments a hand is a hand again
    fresh(true, true); turn(true); go(2); see(false, true); turn();
    must(shown(false, true) && g_slid[0] == 1, "taken off two seconds after a sleep: shown");

    // the dock: the system stops seeing them, the news of the dock comes a bit earlier or later
    for (bool early : {true, false}) {
        const std::string what = early ? "dock, the news first" : "dock, the news last";
        fresh(true, true);
        if (early) { g_seen.dock = true; turn(); see(false, false); go(60); }
        else { see(false, false); turn(); must(g_slid[0] == 1, what + ": looks like a hand at first"); g_seen.dock = true; turn(); must(g_undo[0] == 1 && g_undo[1] == 1, what + ": taken back"); go(60); }
        must(shown(true, true) && !g_watch.Kept(0), what + ": they wait unseen");
        const int before = g_slid[0] + g_slid[1];
        if (early) { g_seen.dock = false; turn(); see(true, true); } else { see(true, true); turn(); g_seen.dock = false; }
        go(3);
        must(shown(true, true) && g_slid[0] + g_slid[1] == before && !g_watch.Kept(0), what + ": out of it nothing moves");
    }
    fresh(true, true); g_seen.dock = true; see(false, false); go(3); see(false, false, 0, 1); go(1);
    must(shown(true, false) && still(), "taken off in the dock: it works over the air");
    fresh(false, false, true); g_seen.dock = false; turn(); see(true, true); go(1);
    must(shown(true, true) && still(), "the program started in the dock and did not know them");

    std::cout << (g_bad ? "" : "OK  ") << g_all - g_bad << " of " << g_all << "\n";
    return g_bad != 0;
}
