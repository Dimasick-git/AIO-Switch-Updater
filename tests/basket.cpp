// source/ryz/basket.hpp: many components asked for at once. The HOME menu here is a small one that answers as the protocol says; it is silent, dies,
// was never there. Nothing asked for may be lost, done twice or waited for longer than promised.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include "basket.hpp"

#include <cstdio>
#include <map>

using namespace relay;

static int bad = 0, all = 0;
#define MUST(x) do { ++all; if (!(x)) { ++bad; std::printf("BAD  %d: %s\n", __LINE__, #x); } } while (0)

static const std::string kJob = std::string(kParts) + ".job", kState = std::string(kParts) + ".state", kList = Basket::kMine;
static std::uint64_t serial() { static std::uint64_t n = 1000; return ++n; }
static Want want(const std::string& title, const std::string& link, bool only = false)
{
    Want w;
    w.title = title; w.link = link; w.only = only;
    return w;
}

// The card and both programs around it. One turn is half a second.
struct World {
    std::map<std::string, std::string> files;
    double now = 50;
    Basket b;
    bool broken = false;                                // the card takes nothing
    std::vector<Piece> ended;
    // the HOME menu
    bool on = true;
    std::uint64_t beat = 0;
    std::map<std::uint64_t, Answer> done;               // what it says about each
    std::vector<Answer> own;                            // what it asked for by itself
    std::map<std::string, std::string> fate;            // the title of one that does not come to a good end — why
    int installed = 0;

    std::string file(const std::string& n) const { const auto i = files.find(n); return i == files.end() ? "" : i->second; }
    void open()
    {
        b = Basket();
        b.Open(file(kHome), file(kJob), file(kList), now);
    }
    void flush()
    {
        for (auto& [n, text] : b.Write()) {
            if (broken) { b.Again(); return; }
            if (text.empty()) files.erase(n);
            else files[n] = text;
        }
    }
    void menu()
    {
        if (!on) return;
        Wants w;
        const std::string job = file(kJob);
        if (!job.empty() && !Read(job, w)) return;
        for (std::uint64_t id : w.drop) own.erase(std::remove_if(own.begin(), own.end(), [id](const Answer& a) { return a.id == id; }), own.end());
        Answers p;
        p.beat = ++beat; p.held = w.hold;
        bool busy = w.hold;
        for (const Want& x : w.list) {
            Answer& a = done[x.id];
            a.id = x.id;
            if (!busy && a.phase != Phase::Ready && a.phase != Phase::Fail) {
                busy = true;
                const std::string why = fate.count(x.title) ? fate[x.title] : "";
                if (a.phase == Phase::None || a.phase == Phase::Wait) { a.phase = Phase::Run; a.size = 100; }
                else if (!why.empty()) { a.phase = Phase::Fail; a.why = why; }
                else { a.phase = Phase::Ready; a.tag = "v2"; if (x.only) a.file = std::to_string(x.id) + ".zip"; else installed++; }
            } else if (a.phase == Phase::None) a.phase = Phase::Wait;
            p.list.push_back(a);
        }
        for (const Answer& a : own) p.list.push_back(a);
        if (!p.list.empty() || p.held || files.count(kState)) files[kState] = TextOf(p);
    }
    void turn(int n = 1)
    {
        while (n--) {
            now += 0.5;
            flush();
            menu();
            const auto i = files.find(kState);
            b.Look(i == files.end() ? nullptr : &i->second, now);
            for (Piece& p : b.Ended()) ended.push_back(p);
        }
    }
    const Piece* of(const std::string& title) const { for (const Piece& p : b.All()) if (p.want.title == title) return &p; return nullptr; }
    int asked() const { Wants w; return Read(file(kJob), w) ? (int)w.list.size() : -1; }
};
static World with(bool home)
{
    World w;
    if (home) w.files[kHome] = "version=1\nparts=1\n";
    w.on = home;
    w.open();
    return w;
}

int main()
{
    // twenty at once: every one is done by the HOME menu, once, in the order of the presses
    {
        World w = with(true);
        std::vector<Want> v;
        for (int i = 0; i < 20; i++) v.push_back(want("P" + std::to_string(i), "@latest_asset:a/p" + std::to_string(i)));
        MUST(w.b.Home() && !w.b.Going());
        MUST(w.b.Add(v, serial, w.now) == 20 && w.b.Going() && w.b.All().size() == 20);
        MUST(w.b.Add({ v[3], v[19] }, serial, w.now) == 0 && w.b.Has(v[3].link) && !w.b.Has("@latest_asset:a/other"));
        w.turn();
        MUST(w.asked() == 20 && w.of("P0")->now.phase == Phase::Run && w.of("P1")->now.phase == Phase::Wait);
        MUST(!w.b.Next(w.now));                                         // nothing for this program to do
        w.turn(60);
        MUST(w.installed == 20 && w.ended.size() == 20 && !w.b.Going() && w.b.All().empty() && w.b.Home());
        for (int i = 0; i < 20; i++) MUST(w.ended[i].want.title == "P" + std::to_string(i) && w.ended[i].now.tag == "v2" && !w.ended[i].late);
        MUST(!w.files.count(kJob) && !w.files.count(kList));
        w.turn(100);                                                    // silence with nothing asked for is not a silence
        MUST(w.b.Home());
        MUST(w.b.Add({ v[0] }, serial, w.now) == 1);                    // and once more
        w.turn(4);
        MUST(w.installed == 21 && w.b.Home());
    }
    // the program is closed in the middle: the rest is done without it, and it learns so at the next start
    {
        World w = with(true);
        w.b.Add({ want("A", "@latest_asset:a/a"), want("B", "@latest_asset:a/b"), want("C", "@latest_asset:a/c") }, serial, w.now);
        w.turn(2);
        w.flush();
        for (int i = 0; i < 20; i++) w.menu();
        MUST(w.installed == 3);
        w.now += 4000;
        w.ended.clear();
        w.open();
        MUST(w.b.All().size() >= 2 && w.b.Going());
        w.turn(2);
        MUST(w.installed == 3 && !w.b.Going() && w.ended.size() >= 2 && w.ended.back().late);
        MUST(!w.files.count(kJob));
    }
    // nobody there: this program does them one by one, and what is left stays for the next start
    {
        World w = with(false);
        MUST(!w.b.Home());
        w.b.Add({ want("A", "@latest_asset:a/a"), want("B", "@latest_asset:a/b") }, serial, w.now);
        w.turn();
        MUST(w.files.count(kList) && !w.files.count(kJob));
        const Piece* p = w.b.Next(w.now);
        MUST(p && p->want.title == "A" && !p->mine);
        const std::uint64_t a = p->want.id;
        MUST(w.b.Next(w.now, { a }) && w.b.Next(w.now, { a })->want.title == "B");
        w.b.Done(a);
        w.turn();
        w.open();
        MUST(w.b.All().size() == 1 && w.b.Next(w.now)->want.title == "B" && w.b.Next(w.now)->old);
        w.b.Done(w.b.Next(w.now)->want.id);
        w.turn();
        MUST(!w.files.count(kList) && !w.b.Going() && !w.b.Next(w.now));
        // a HOME menu that can do it has come since then: it gets what was left
        w.b.Add({ want("C", "@latest_asset:a/c") }, serial, w.now);
        w.turn();
        w.files[kHome] = "version=1\nparts=1\n"; w.on = true;
        w.open();
        MUST(w.b.Home());
        w.turn(6);
        MUST(w.installed == 1 && !w.files.count(kList) && !w.files.count(kJob));
        // and the other way round: the pack has put an older one there
        w.on = false;
        w.b.Add({ want("D", "@latest_asset:a/d") }, serial, w.now);
        w.flush();
        MUST(w.files.count(kJob));
        w.files.erase(kHome);
        w.open();
        MUST(!w.b.Home() && w.b.Next(w.now)->want.title == "D");
        w.turn();
        MUST(!w.files.count(kJob) && w.files.count(kList));
    }
    // home.ini lies there, but the HOME menu is not running: five seconds, then the question is taken back and only then done here
    {
        World w = with(true);
        w.on = false;
        w.turn(40);
        w.b.Add({ want("A", "@latest_asset:a/a") }, serial, w.now);
        const double t = w.now;
        while (w.b.Home() && w.now < t + 60) w.turn();
        MUST(w.now - t > 4.9 && w.now - t < 6.1);
        MUST(!w.b.Next(w.now));                                         // it may have been only slow: time to see that the question is gone
        w.turn();
        MUST(!w.files.count(kJob) && w.files.count(kList));
        w.turn(6);
        MUST(w.b.Next(w.now) && w.b.Next(w.now)->want.title == "A");
    }
    // it answered and fell silent: ten seconds. Asleep or put away with the HOME button — that is no silence
    {
        World w = with(true);
        w.b.Add({ want("A", "@latest_asset:a/a"), want("B", "@latest_asset:a/b"), want("C", "@latest_asset:a/c") }, serial, w.now);
        w.turn(2);
        w.now += 3600;
        w.turn();
        MUST(w.b.Home());
        w.on = false;
        const double t = w.now;
        while (w.b.Home() && w.now < t + 60) w.turn();
        MUST(w.now - t > 9.4 && w.now - t < 11.1);
        w.turn(8);
        const Piece* p = w.b.Next(w.now);
        MUST(p && !w.b.All().empty() && !p->mine);
        MUST((int)w.b.All().size() + w.installed == 3);
    }
    // a firmware of the card: the HOME menu brings the archive, this program installs it
    {
        World w = with(true);
        w.b.Add({ want("AMS", "@latest_asset:a/ams", true), want("B", "@latest_asset:a/b") }, serial, w.now);
        w.turn(8);
        const Piece* p = w.b.Next(w.now);
        MUST(p && p->want.title == "AMS" && p->mine && !p->late && !p->now.file.empty() && p->now.tag == "v2");
        MUST(w.installed == 1 && w.ended.size() == 1 && w.ended[0].want.title == "B" && w.b.Going() && w.asked() == 1);
        // «Later»: at the next start it is still there and known as an old one
        w.open();
        w.turn();
        p = w.b.Next(w.now);
        MUST(p && p->mine && p->late && p->old);
        w.turn(60);
        MUST(w.b.Home() && w.b.Next(w.now));
        w.b.Done(p->want.id);
        w.turn();
        MUST(!w.b.Going() && !w.files.count(kJob));
    }
    // what it cannot do is left to this program, any other failure is told
    {
        World w = with(true);
        w.fate = { { "Boot", "boot" }, { "Bad", "bad" }, { "Net", "net" }, { "None", "none" } };
        w.b.Add({ want("Boot", "@latest_asset:a/1"), want("Bad", "https://a.b/c.zip"), want("Net", "@latest_asset:a/2"), want("None", "@latest_asset:a/3") }, serial, w.now);
        w.turn(12);
        MUST(w.ended.size() == 2 && w.ended[0].now.why == "net" && w.ended[1].now.why == "none");
        const Piece* p = w.b.Next(w.now);
        MUST(p && p->want.title == "Boot" && p->mine && w.b.Going());
        MUST(w.b.Next(w.now, { p->want.id })->want.title == "Bad");
        w.b.Done(p->want.id); w.b.Done(w.b.Next(w.now)->want.id);
        w.turn();
        MUST(!w.b.Going() && w.asked() == -1);
    }
    // «Update» on the main screen of the HOME menu: seen here, not asked for twice, can be taken out
    {
        World w = with(true);
        Answer a, c;
        a.id = kSelf | 5; a.phase = Phase::Run; a.title = "Fizeau"; a.link = "@latest_asset:Dimasick-git/Fizeau#Fizeau.zip"; a.size = 9;
        c = a; c.id = kSelf | 6; c.phase = Phase::Wait; c.title = "EdiZon"; c.link = "@latest_asset:Dimasick-git/EdiZon";
        w.own = { a, c };
        w.turn();
        MUST(w.b.All().size() == 2 && w.b.All()[0].own && w.b.Going() && !w.b.Next(w.now));
        MUST(w.b.Has("@latest_asset:Dimasick-git/Fizeau") && w.b.Add({ want("Fizeau", "@latest_asset:Dimasick-git/Fizeau") }, serial, w.now) == 0);
        w.b.Add({ want("B", "@latest_asset:a/b") }, serial, w.now);
        MUST(!w.b.All()[0].own && w.b.All()[1].own);                    // ours go first
        w.b.Cancel(c.id);
        MUST(w.b.All().size() == 2);
        w.turn(2);
        MUST(w.own.size() == 1);
        w.turn(2);
        Wants q;
        MUST(!Read(w.file(kJob), q) || q.drop.empty());                 // said once it is heard
        w.own[0].phase = Phase::Ready;
        w.ended.clear();
        w.turn(5);
        int n = 0;
        for (const Piece& p : w.ended) n += p.own;
        MUST(n == 1 && !w.b.Going());
        w.own.clear();
        w.turn();
        MUST(w.b.All().empty());
        // the HOME menu is gone with its own ones: they do not stay here for ever, and this program does not do them
        c.id = kSelf | 7;
        w.own = { c };
        w.turn();
        MUST(w.b.Going());
        w.on = false;
        w.turn(24);
        MUST(!w.b.Going() && w.b.Home() && !w.b.Next(w.now));
    }
    // pressed before the card was read: both that one and those left from the last time
    {
        World w = with(true);
        w.b.Add({ want("A", "@latest_asset:a/a") }, serial, w.now);
        w.flush();
        w.b = Basket();
        w.b.Add({ want("B", "@latest_asset:a/b") }, serial, w.now);
        w.b.Open(w.file(kHome), w.file(kJob), "", w.now);
        MUST(w.b.All().size() == 2 && w.of("A")->old && !w.of("B")->old);
        w.turn(8);
        MUST(w.installed == 2 && w.asked() == -1);
    }
    // cancel: the file is written without it, and it is not told as a failure
    {
        World w = with(true);
        w.b.Add({ want("A", "@latest_asset:a/a"), want("B", "@latest_asset:a/b"), want("C", "@latest_asset:a/c") }, serial, w.now);
        w.turn();
        w.b.Cancel(w.of("B")->want.id);
        w.turn(8);
        MUST(w.installed == 2 && w.ended.size() == 2 && w.ended[1].want.title == "C");
    }
    // this program is writing to the card itself: the HOME menu stands still until it is told to go on
    {
        World w = with(true);
        MUST(w.b.Held());
        w.b.Add({ want("A", "@latest_asset:a/a"), want("B", "@latest_asset:a/b") }, serial, w.now);
        w.turn();
        w.b.Hold(77);
        MUST(!w.b.Held());
        w.turn(2);
        MUST(w.b.Held() && w.asked() == 2);
        const int n = w.installed;
        w.turn(30);
        MUST(w.installed == n && w.b.Home());                           // it goes on answering
        w.b.Hold(0);
        w.turn(8);
        MUST(w.installed == 2);
        // cut off in the middle of it: the next start takes the hold away
        w.b.Add({ want("C", "@latest_asset:a/c") }, serial, w.now);
        w.b.Hold(78);
        w.turn();
        w.open();
        w.turn(6);
        MUST(w.installed == 3);
    }
    // a card that takes nothing for a while: asked again until it does
    {
        World w = with(true);
        w.broken = true;
        w.b.Add({ want("A", "@latest_asset:a/a") }, serial, w.now);
        w.turn(4);
        MUST(w.asked() == -1);
        w.broken = false;
        w.turn(5);
        MUST(w.installed == 1 && !w.files.count(kJob));
    }
    // a torn answer is no answer and no end of the world; a list over the limit is cut, not broken
    {
        World w = with(true);
        std::vector<Want> v;
        for (int i = 0; i < 130; i++) v.push_back(want("P" + std::to_string(i), "@latest_asset:a/p" + std::to_string(i)));
        MUST(w.b.Add(v, serial, w.now) == (int)kMost);
        w.turn();
        MUST(w.asked() == (int)kMost);
        const std::string whole = w.files[kState];
        for (std::size_t n = 0; n < whole.size(); n += 97) { const std::string part = whole.substr(0, n); w.b.Look(&part, w.now += 0.05); MUST(w.b.All().size() == kMost && w.b.Home()); }
    }
    std::printf("%d checks, %d wrong\n", all, bad);
    return bad != 0;
}
