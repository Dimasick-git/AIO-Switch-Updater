/*
 * Ryazhenka Updater — a download given to the HOME menu of Ryazhenka: it goes on when this program is closed. An errand writes the question,
 * reads the answers and knows when nobody answers: then the program downloads by itself, as without that HOME menu.
 * No card and no clock inside: both come from outside, the tests give their own (tests/relay.cpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <string>
#include <utility>
#include "upd_relay.hpp"

namespace relay {
using namespace upd::relay;

struct Card {                                 /* files in kJobs, by their names */
    std::function<bool(const std::string &name, std::string &text)> read;
    std::function<bool(const std::string &name, const std::string &text)> write;
    std::function<void(const std::string &name)> remove;
};
enum class News : unsigned char { None, Step, Paused, Ready, Failed, Silent };

class Errand {
    static constexpr double kFirst = 5, kNext = 10;          /* seconds without an answer: nobody is there */
    static constexpr double kQueue = 3;                      /* it waits for its turn a moment before every download: not worth a word */
    static constexpr double kStep = 0.5, kGap = 3;           /* the looks are half a second apart; a longer gap — this program itself was standing */
    Card card;
    std::string name;
    Job job;
    State state;
    bool unsent = false, heard = false;
    std::uint64_t beat = 0;
    double last = 0, queued = 0, looked = 0;                 /* the last answer; since when it waits for its turn; the last look */
    void Send() { unsent = !card.write(name + ".job", TextOf(job)); }
public:
    Errand(std::string name, Card card) : card(std::move(card)), name(std::move(name)) {}
    bool Can() const {
        std::string s;
        return card.read(kHome, s) && (s.compare(0, 9, "version=1") == 0 && (s.size() == 9 || s[9] == '\n' || s[9] == '\r'));
    }
    /* a new question; the same file goes on from where it is */
    void Ask(Job j, double now) { job = std::move(j); state = State(); heard = false; last = looked = now; queued = 0; Send(); }
    /* the program was opened again: what was asked the last time, or what the HOME menu took up by itself — then `own` describes the same file.
     * false — there is nothing to follow */
    bool Join(const Job &own, double now) {
        std::string s;
        State t;
        Job j;
        state = State(); heard = false; looked = now; last = now + kNext - kFirst;      /* it writes rarely while the program is closed */
        if (card.read(name + ".job", s) && Read(s, j)) { job = j; return true; }
        if (own.file.empty() || !card.read(name + ".state", s) || !Read(s, t) || t.serial || t.file != own.file) return false;
        job = own; job.serial = 0;
        return true;
    }
    /* serial: for the case when the HOME menu began by itself and has no question yet */
    void Pause(std::uint64_t serial, double now) {
        if (!job.run) return;
        job.run = false;
        if (!job.serial) { job.serial = serial; heard = false; last = now; }
        Send();
    }
    void Drop() { card.remove(name + ".job"); }
    News Look(double now) {
        if (unsent) Send();
        /* put away with the HOME button or asleep: nobody wrote for it then, and that time is no silence */
        if (const double gap = now - looked; gap > kGap) last += gap - kStep;
        looked = now;
        std::string s;
        State t;
        const bool news = card.read(name + ".state", s) && Read(s, t) && t.serial == job.serial && (t.file.empty() || t.file == job.file);
        if (news) {
            if (!heard || t.beat != beat) { heard = true; beat = t.beat; last = now; }
            if (t.phase != Phase::Wait || !t.why.empty()) queued = 0;
            else if (!queued) queued = now;
            if (queued && now - queued < kQueue) t.phase = Phase::Run;
            state = t;
            if (t.phase == Phase::Ready) return News::Ready;
            if (t.phase == Phase::Fail) return t.why == "bad" ? News::Silent : News::Failed;      /* it does not take such a question: like without it */
            if (t.phase == Phase::Pause) return News::Paused;
        }
        if (now - last > (heard ? kNext : kFirst)) return News::Silent;
        return news ? News::Step : News::None;
    }
    const State &Now() const { return state; }
    const Job &What() const { return job; }
};

/* ---- the real card (ryz_errand.cpp) ---- */
Card Files(std::size_t most = 4096);          ///< a longer file is not one of ours
double Clock();                               ///< seconds, for the errands
std::uint64_t Serial();                       ///< a number no question had
void Forget(const char *name);                ///< worker: takes the question back — the HOME menu stops and removes what is not whole
void Carry(const std::string &from, const std::string &to);         ///< the begun archive of the same file goes there, when it is the longer one
std::string Room(std::uint64_t need);         ///< empty — there is so much free on the card, else what to tell
std::string Why(const std::string &why, int code = 0, std::uint64_t need = 0);         ///< for the user
std::string Why(const State &t);              ///< the same; what it tries again by itself is told so

/* what the user wants now, asked before every look */
enum class Wish : unsigned char { Go, Pause, Leave };
/* until it is over, stopped or nobody answers; News::None — the program is leaving, the download goes on without it. step — how it is now;
 * what the user has stopped is shown so at once, the answer comes a little later */
template <class Want, class Step, class Sleep, class Clock> News Follow(Errand &e, std::uint64_t serial, Want want, Step step, Sleep sleep, Clock now) {
    for (bool told = false;;) {
        const Wish w = want();
        if (w == Wish::Leave) return News::None;
        if (w == Wish::Pause && !told) {
            told = true;
            e.Pause(serial, now());
            State t = e.Now();
            t.phase = Phase::Pause; t.rate = 0;
            step(t);
        }
        const News n = e.Look(now());
        if (n == News::Step) { if (!told) step(e.Now()); }
        else if (n != News::None) return n;
        sleep();
    }
}

}
