// upd_relay.hpp and source/ryz/errand.hpp: a download given to the HOME menu. The menu here is a small one of our own, with a clock of its own:
// it answers, falls silent, stops, begins by itself. No word may be lost and nothing may be waited for longer than promised.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include "errand.hpp"

#include <cstdio>
#include <map>
#include <string>

using namespace relay;

static int bad = 0;
static void must(bool ok, const char* what) { if (!ok) { ++bad; std::printf("BAD  %s\n", what); } }

struct World {
    std::map<std::string, std::string> files;
    double now = 100;
    int lockedReads = 0, lockedWrites = 0, writes = 0;    // the other side has the file open: so many tries fail
    Card card()
    {
        return {[this](const std::string& n, std::string& s) { if (lockedReads > 0) { --lockedReads; return false; } const auto i = files.find(n); if (i == files.end()) return false; s = i->second; return true; },
                [this](const std::string& n, const std::string& s) { ++writes; if (lockedWrites > 0) { --lockedWrites; return false; } files[n] = s; return true; },
                [this](const std::string& n) { files.erase(n); }};
    }
};

// The HOME menu as the protocol describes it: looks every half a second, writes once in a second.
struct Menu {
    World& w;
    explicit Menu(World& w) : w(w) {}
    bool on = true;
    double rate = 10e6, wrote = -9;
    State st;
    std::uint64_t part = 0;
    std::string partOf;
    int gone = 0;
    void write(double every)
    {
        if (w.now - wrote < every) return;
        wrote = w.now;
        ++st.beat;
        w.files["firmware.state"] = TextOf(st);
    }
    void turn(double dt)
    {
        if (!on) return;
        Job j;
        if (!w.files.count("firmware.job")) {
            if (++gone >= 4 && st.serial) { part = 0; partOf.clear(); w.files.erase("firmware.state"); st = State(); }
            return;
        }
        gone = 0;
        if (!Read(w.files["firmware.job"], j)) return;
        const Phase was = st.phase;
        const bool fresh = j.serial != st.serial;
        if (fresh) {
            st = State();
            st.serial = j.serial; st.file = j.file; st.size = j.size;
            if (partOf != j.file) { part = 0; partOf = j.file; }
        }
        if (!Good(j)) { st.phase = Phase::Fail; st.why = "bad"; }
        else if (!j.run) { st.phase = Phase::Pause; st.rate = 0; }
        else if (st.phase != Phase::Ready && st.phase != Phase::Fail) {
            if (part < j.size) { st.phase = Phase::Run; st.rate = (std::uint64_t)rate; part = std::min<std::uint64_t>(j.size, part + (std::uint64_t)(rate * dt)); }
            else st.phase = st.phase == Phase::Check ? Phase::Ready : Phase::Check;
        }
        st.got = part;
        write(fresh || st.phase != was ? 0 : 1);
    }
};

static Job firmware(std::uint64_t serial, const char* file = "Firmware-23.6.0.zip")
{
    Job j;
    j.serial = serial;
    j.url = "https://github.com/THZoria/NX_Firmware/releases/download/23.6.0/Firmware.23.6.0.zip";
    j.file = file; j.size = 100000000;
    j.title = "Прошивка 23.6.0"; j.done = "Прошивка 23.6.0 загружена"; j.hint = "Две\nстроки"; j.open = "--tab=firmware";
    return j;
}

struct Seen { int steps = 0; std::uint64_t got = 0; double took = 0; };

template <class Want> static News follow(World& w, Menu& m, Errand& e, Seen& s, Want want)
{
    const double from = w.now;
    const News n = Follow(e, 999, want,
        [&](const State& t) { ++s.steps; if (t.got < s.got) must(false, "the progress goes back"); s.got = t.got; },
        [&] { w.now += 0.5; m.turn(0.5); }, [&] { return w.now; });
    s.took = w.now - from;
    return n;
}
static Wish go() { return Wish::Go; }

int main()
{
    // the files
    {
        Job j = firmware(7), k;
        must(Read(TextOf(j), k) && k.serial == 7 && k.run && k.url == j.url && k.file == j.file && k.size == j.size && k.title == j.title && k.open == j.open, "a question survives the file");
        must(k.hint == "Две строки", "a line break does not make a line of its own");
        const std::string whole = TextOf(j);
        for (std::size_t n = 0; n + 6 < whole.size(); ++n) if (Read(whole.substr(0, n), k)) { must(false, "a torn file is not read"); break; }
        std::string windows;
        for (char c : whole) { if (c == '\n') windows += '\r'; windows += c; }
        must(Read(windows, k) && k.file == j.file, "CRLF is read too");
        std::string later = whole;
        later.replace(later.find("version=1"), 9, "version=2");
        must(!Read(later, k), "another version is not ours");
        State t, u;
        t.serial = 7; t.beat = 3; t.phase = Phase::Fail; t.why = "http"; t.code = 404; t.got = 5; t.size = 6; t.need = 1ull << 33; t.rate = 9; t.file = "a-1.zip";
        must(Read(TextOf(t), u) && u.phase == Phase::Fail && u.why == "http" && u.code == 404 && u.need == 1ull << 33 && u.beat == 3 && u.file == t.file && u.rate == 9, "an answer survives the file");
        must(!Read("version=1\nserial=7\nphase=dance\nend=1\n", u), "an unknown phase is no answer");
        must(!Read("", u) && !Read("end=1\n", u), "an empty file is no answer");
    }
    // what may be asked for
    {
        must(Good(firmware(1)), "the firmware is fine");
        for (const char* f : {"", ".zip", "..zip", "../a.zip", "a/b.zip", "a\\b.zip", "a..b.zip", "a.nro", "a b.zip", "Прошивка.zip"}) must(!GoodFile(f), f);
        must(GoodFile("Ryazhenka-v8.1.6.zip") && GoodFile("Firmware-23.6.0.zip"), "our names are fine");
        Job j = firmware(1); j.url = "http://github.com/a/b.zip"; must(!Good(j), "only https");
        j = firmware(1); j.url = "https://github.com.evil.net/a.zip"; must(!Good(j), "only GitHub");
        j = firmware(1); j.size = 0; must(!Good(j), "the size is known");
        j = firmware(1); j.size = 5ull << 30; must(!Good(j), "FAT32 does not hold it");
        j = firmware(1); j.sha256 = "abc"; must(!Good(j), "half a sum");
        j.sha256 = std::string(64, 'A'); must(!Good(j), "the sum is written in small letters");
        j.sha256 = std::string(64, 'a'); must(Good(j), "a sum");
        must(!Good(firmware(0)), "a question has a number");
    }
    // is the HOME menu able to
    {
        World w;
        Errand e(kFirmware, w.card());
        must(!e.Can(), "no file, no help");
        w.files[kHome] = "version=1\n"; must(e.Can(), "it can");
        w.files[kHome] = "version=12\n"; must(!e.Can(), "a version we do not know");
    }
    // from the first word to the last
    {
        World w; Menu m{w}; Seen s;
        w.files["firmware.state"] = TextOf([] { State t; t.serial = 41; t.phase = Phase::Ready; t.file = "Firmware-23.6.0.zip"; t.beat = 5; return t; }());
        Errand e(kFirmware, w.card());
        e.Ask(firmware(42), w.now);
        must(e.Look(w.now) == News::None, "the answer to another question does not count");
        must(follow(w, m, e, s, go) == News::Ready && s.got == 100000000 && s.steps >= 10 && s.took < 14, "it is downloaded");
        e.Drop();
        for (int i = 0; i < 6; ++i) m.turn(0.5);
        must(!w.files.count("firmware.job") && !w.files.count("firmware.state"), "nothing is left after it");
    }
    // both sides hold the files for a moment
    {
        World w; Menu m{w}; Seen s;
        w.lockedWrites = 2; w.lockedReads = 3;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        must(!w.files.count("firmware.job"), "the first writing did not work");
        must(follow(w, m, e, s, go) == News::Ready && w.writes == 3, "it is written again, once it works not any more");
    }
    // nobody is there
    {
        World w; Menu m{w}; Seen s; m.on = false;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        must(follow(w, m, e, s, go) == News::Silent && s.took > 4.9 && s.took < 6.1, "five seconds without the first answer");
    }
    // it falls silent on the way
    {
        World w; Menu m{w}; Seen s; int n = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        const News r = follow(w, m, e, s, [&] { if (++n == 8) m.on = false; return Wish::Go; });
        must(r == News::Silent && s.took > 13 && s.took < 15.1, "ten seconds without another one");
        must(e.Now().got > 0, "how much there was is known");
    }
    // put away with the HOME button for ten minutes: the menu writes no progress then, the clock goes on, and the first look back finds the old answer
    for (const bool there : {true, false}) {
        World w; Menu m{w}; int n = 0; double back = 0;
        std::uint64_t got = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        const News r = Follow(e, 999, go, [&](const State& t) { got = t.got; },
            [&] { w.now += 0.5; if (++n != 6) { m.turn(0.5); return; } w.now += 600; m.part = 70000000; m.on = there; back = w.now; }, [&] { return w.now; });
        if (there) must(r == News::Ready && got == 100000000 && w.now - back < 6, "it is followed further");
        else must(r == News::Silent && w.now - back > 8 && w.now - back < 11, "a menu that is gone by then is noticed as always");
    }
    // the same right after the question, before the first answer
    {
        World w; Menu m{w}; int n = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        const News r = Follow(e, 999, go, [](const State&) {}, [&] { w.now += 0.5; if (++n == 2) { w.now += 600; return; } if (n > 4) m.turn(0.5); }, [&] { return w.now; });
        must(r == News::Ready, "it still waits for the first answer");
    }
    // no network: it is there and waits
    {
        World w; Seen s; int n = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        State t; t.serial = 1; t.phase = Phase::Wait; t.why = "net"; t.file = "Firmware-23.6.0.zip";
        const double from = w.now;
        const News r = Follow(e, 9, [&] { return w.now - from > 60 ? Wish::Leave : Wish::Go; }, [&](const State& q) { ++n; must(q.why == "net", "why it waits"); },
            [&] { w.now += 0.5; if ((long)(w.now * 2) % 6 == 0) { ++t.beat; w.files["firmware.state"] = TextOf(t); } }, [&] { return w.now; });
        must(r == News::None && n > 100, "it may wait as long as it says so");
    }
    // its turn has not come: told only when that takes time
    {
        World w; int run = 0, wait = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        State t; t.serial = 1; t.phase = Phase::Wait; t.file = "Firmware-23.6.0.zip";
        const double from = w.now;
        Follow(e, 9, [&] { return w.now - from > 9 ? Wish::Leave : Wish::Go; }, [&](const State& q) { if (q.phase == Phase::Run) { ++run; must(!wait, "first silently"); } else { ++wait; must(q.why.empty(), "a queue has no reason"); } },
            [&] { w.now += 0.5; ++t.beat; w.files["firmware.state"] = TextOf(t); }, [&] { return w.now; });
        must(run >= 5 && run <= 7 && wait >= 10, "three seconds of silence, then the word");
    }
    // stopped, closed, opened again, gone on
    {
        World w; Menu m{w}; int n = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        bool shown = false;
        int after = 0;
        const News r = Follow(e, 999, [&] { return ++n > 6 ? Wish::Pause : Wish::Go; }, [&](const State& q) { if (shown) ++after; shown |= q.phase == Phase::Pause; },
            [&] { w.now += 0.5; m.turn(0.5); }, [&] { return w.now; });
        must(r == News::Paused, "it stops");
        must(shown && !after, "the stop is shown at once, and nothing else after it");
        const auto half = m.part;
        must(half > 0 && half < 100000000 && e.Now().got == half, "half of it is there");
        for (int i = 0; i < 40; ++i) { w.now += 0.5; m.turn(0.5); }
        must(m.part == half, "it stands still");
        Errand again(kFirmware, w.card());
        must(again.Join({}, w.now) && again.What().size == 100000000 && !again.What().run, "the question is still there");
        must(again.Look(w.now) == News::Paused, "it is still stopped");
        Job j = again.What(); j.run = true; j.serial = 2;
        again.Ask(j, w.now);
        Seen t; t.got = half;
        must(follow(w, m, again, t, go) == News::Ready && t.took < 14 - half / 10e6 + 1.6, "it goes on from where it was");
    }
    // the program is closed, the download is not
    {
        World w; Menu m{w}; Seen s; int n = 0;
        Errand e(kFirmware, w.card());
        e.Ask(firmware(1), w.now);
        must(follow(w, m, e, s, [&] { return ++n > 4 ? Wish::Leave : Wish::Go; }) == News::None, "the program leaves");
        for (int i = 0; i < 40; ++i) { w.now += 0.5; m.turn(0.5); }
        Errand again(kFirmware, w.card());
        must(again.Join({}, w.now) && again.Look(w.now) == News::Ready, "ready when it is opened again");
    }
    // opened again, and the HOME menu is another one now
    {
        World w; Menu m{w}; Seen s; m.on = false;
        State t; t.serial = 5; t.phase = Phase::Run; t.beat = 77; t.got = 10; t.file = "Firmware-23.6.0.zip";
        w.files["firmware.job"] = TextOf(firmware(5));
        w.files["firmware.state"] = TextOf(t);
        Errand e(kFirmware, w.card());
        must(e.Join({}, w.now), "there was a question");
        must(follow(w, m, e, s, go) == News::Silent && s.took > 9 && s.took < 16, "an old answer is not taken for a new one for long");
    }
    // the HOME menu began by itself
    {
        World w; Seen s;
        State t; t.serial = 0; t.phase = Phase::Run; t.beat = 1; t.got = 10; t.file = "Firmware-23.6.0.zip";
        w.files["firmware.state"] = TextOf(t);
        Errand e(kFirmware, w.card());
        must(!e.Join({}, w.now) && !e.Join(firmware(0, "Firmware-23.5.0.zip"), w.now), "another file is not ours");
        must(e.Join(firmware(0), w.now) && e.Look(w.now) == News::Step && e.Now().got == 10, "its own download is followed");
        Menu m{w};
        must(follow(w, m, e, s, [] { return Wish::Pause; }) == News::Paused && e.What().serial == 999, "and can be stopped: now it is asked for");
    }
    // it refuses, it fails
    {
        World w; Menu m{w}; Seen s;
        Errand e(kFirmware, w.card());
        Job j = firmware(1); j.file = "../evil.zip";
        e.Ask(j, w.now);
        must(follow(w, m, e, s, go) == News::Silent, "refused: like without it");
        State t; t.serial = 2; t.phase = Phase::Fail; t.why = "room"; t.need = 500; t.beat = 1;
        e.Ask(firmware(2), w.now);
        w.files["firmware.state"] = TextOf(t);
        must(e.Look(w.now) == News::Failed && e.Now().why == "room" && e.Now().need == 500, "why it failed");
    }
    std::printf(bad ? "relay: %d BAD\n" : "relay: ok\n", bad);
    return bad ? 1 : 0;
}
