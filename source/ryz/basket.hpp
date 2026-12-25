/*
 * Ryazhenka Updater — components asked for one after another. The list is given to the HOME menu of Ryazhenka (upd_relay.hpp): it downloads and
 * installs them with this program closed too. Where nobody answers, this program takes them one by one, and what is left stays on the card
 * for the next start.
 * No card and no clock inside: the texts of the files and the time come from outside (ryz_queue.cpp, tests/basket.cpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "upd_relay.hpp"

namespace relay {
using namespace upd::relay;

struct Piece {
    Want want;
    Answer now;
    bool own = false;                         /* the HOME menu asked for it by itself: «Update» on its main screen */
    bool mine = false;                        /* what is left of it only this program can do: it needs a restart, or the server tells no size */
    bool late = false;                        /* it ended while this program was closed: the HOME menu has told the user */
    bool old = false;                         /* it was asked for in another run of this program */
    bool Over() const { return now.phase == Phase::Ready || now.phase == Phase::Fail; }
    bool Going() const { return mine || !Over(); }
};

class Basket {
    static constexpr double kFirst = 5, kNext = 10;          /* seconds without an answer: nobody is there */
    static constexpr double kStep = 0.5, kGap = 3;           /* the looks are half a second apart; a longer gap — this program itself was standing */
    static constexpr double kLet = 3;                        /* the HOME menu sees within two seconds that the question is gone */
    Wants ask;                                               /* what lies on the card, or will in a moment */
    std::vector<Piece> all;                                  /* ours in the order of the numbers, then those of the HOME menu */
    std::vector<Piece> ended;
    std::set<std::uint64_t> told;                            /* those of the HOME menu whose end was noticed */
    std::string seen;                                        /* the last answer without its beat */
    bool home = false, heard = false, first = true, unsent = false, lies = false, kept = false;
    std::uint64_t beat = 0, held = 0;
    double last = 0, looked = 0, from = 0;                   /* the last answer; the last look; when this program may begin by itself */

    static bool Self(std::uint64_t id) { return id & kSelf; }
    Piece *At(std::uint64_t id) { for (Piece &p : all) if (p.want.id == id) return &p; return nullptr; }
    /* the rest is for this program: an archive to install with a restart, a server that tells no size */
    static bool Mine(const Want &w, const Answer &a) { return (a.phase == Phase::Ready && w.only) || (a.phase == Phase::Fail && (a.why == "boot" || a.why == "bad")); }
    void Forget(std::uint64_t id) {
        ask.list.erase(std::remove_if(ask.list.begin(), ask.list.end(), [id](const Want &w) { return w.id == id; }), ask.list.end());
        all.erase(std::remove_if(all.begin(), all.end(), [id](const Piece &p) { return p.want.id == id; }), all.end());
        unsent = true;
    }
    void Put(Want w) {
        Piece p;
        p.now.id = w.id; p.now.phase = Phase::Wait;
        p.want = w;
        ask.list.push_back(std::move(w));
        all.insert(std::find_if(all.begin(), all.end(), [](const Piece &x) { return x.own; }), std::move(p));
        unsent = true;
    }
    bool Waits() const { return std::any_of(all.begin(), all.end(), [](const Piece &p) { return !p.Over(); }); }

public:
    static constexpr char kMine[] = "queue.ini";             /* the list of this program, for the next start; beside its settings */

    /* the program is opened: home — the text of home.ini, job — of parts.job, mine — of its own list; empty — there is no such file */
    void Open(const std::string &menu, const std::string &job, const std::string &mine, double now) {
        const bool asked = !ask.list.empty();                /* somebody was quicker than the card */
        home = false;
        if (menu.compare(0, 9, "version=1") == 0) detail::Each(menu, [this](const std::string &k, const std::string &v) { if (k == "parts") home = v == "1"; });
        std::vector<Want> v;
        bool old = false;                     /* a hold or a drop of the last time: this program was cut off */
        for (const std::string *s : { &job, &mine }) {
            Wants w;
            if (s->empty() || !Read(*s, w)) continue;
            old = old || w.hold || !w.drop.empty();
            for (Want &x : w.list) if (x.id && !Self(x.id) && std::none_of(v.begin(), v.end(), [&](const Want &y) { return y.id == x.id; })) v.push_back(std::move(x));
        }
        std::sort(v.begin(), v.end(), [](const Want &a, const Want &b) { return a.id < b.id; });
        lies = !job.empty(); kept = !mine.empty();
        for (Want &w : v) { const std::uint64_t id = w.id; Put(std::move(w)); At(id)->old = true; }
        unsent = asked || (home ? kept || old || (lies && v.empty()) : lies);   /* where it already lies it stays as it is */
        looked = now; last = now + kNext - kFirst;           /* it writes rarely while the program is closed */
        first = true;
    }
    /* files to write, by their names; an empty text — to remove. Say Again() when it did not work */
    std::vector<std::pair<std::string, std::string>> Write() {
        std::vector<std::pair<std::string, std::string>> o;
        if (!unsent) return o;
        unsent = false;
        const std::string name = std::string(kParts) + ".job";
        if (home) {
            const bool none = ask.list.empty() && ask.drop.empty() && !ask.hold;
            if (!none || lies) o.push_back({ name, none ? "" : TextOf(ask) });
            lies = !none;
            if (kept) o.push_back({ kMine, "" });
            kept = false;
        } else {
            Wants w;
            w.list = ask.list;
            if (!w.list.empty() || kept) o.push_back({ kMine, w.list.empty() ? "" : TextOf(w) });
            kept = !w.list.empty();
            if (lies) o.push_back({ name, "" });
            lies = false;
        }
        return o;
    }
    void Again() { unsent = true; lies = kept = true; }

    /* how many of them were taken; what is in the queue already is not taken twice */
    int Add(std::vector<Want> v, const std::function<std::uint64_t()> &serial, double now) {
        int n = 0;
        const bool idle = !Waits();
        for (Want &w : v) {
            if (Has(w.link) || ask.list.size() >= kMost) continue;
            w.id = serial() & ~kSelf;
            Put(std::move(w));
            n++;
        }
        if (n && idle) { heard = false; last = now; }
        return n;
    }
    bool Has(const std::string &link) const {
        return std::any_of(all.begin(), all.end(), [&](const Piece &p) {
            if (!p.Going()) return false;
            if (p.want.link == link) return true;
            Link a, b;                        /* the same place from the same repository, only written another way */
            return p.own && Read(p.want.link, a) && Read(link, b) && KeyOf(p.want.link) == KeyOf(link) && a.to == b.to;
        });
    }
    void Cancel(std::uint64_t id) {
        if (Self(id)) {
            if (!home || !At(id)) return;
            ask.drop.push_back(id);
            all.erase(std::remove_if(all.begin(), all.end(), [id](const Piece &p) { return p.want.id == id; }), all.end());
            unsent = true;
        } else Forget(id);
    }
    /* this program has done it, or the user does not want it any more */
    void Done(std::uint64_t id) { Forget(id); }

    /* the look: state — the text of parts.state, nullptr — it could not be read. true — something to show has changed */
    bool Look(const std::string *state, double now) {
        /* put away with the HOME button or asleep: nobody wrote for it then, and that time is no silence */
        if (const double gap = now - looked; gap > kGap) last += gap - kStep;
        looked = now;
        if (!home) return false;
        bool change = false;
        Answers t;
        if (state && Read(*state, t)) {
            if (!heard || t.beat != beat) { heard = true; beat = t.beat; last = now; }
            held = t.held;
            t.beat = 0;
            const std::string text = TextOf(t);
            if (change = first || text != seen; change) { seen = text; Take(t); }
            first = false;
        }
        if (now - last <= (heard ? kNext : kFirst)) return change;
        if (std::any_of(all.begin(), all.end(), [](const Piece &p) { return !p.own && !p.Over(); })) { Alone(now); return true; }
        return Leave() || change;             /* those of the HOME menu are known from its answers only */
    }
    /* what this program is to do itself: the first one waiting, or what the HOME menu has left to it; nullptr — nothing now */
    const Piece *Next(double now, const std::set<std::uint64_t> &skip = {}) const {
        for (const Piece &p : all) if ((p.mine || (!home && !p.Over() && now >= from)) && !skip.count(p.want.id)) return &p;
        return nullptr;
    }
    const std::vector<Piece> &All() const { return all; }
    bool Home() const { return home; }
    bool Going() const { return std::any_of(all.begin(), all.end(), [](const Piece &p) { return p.Going(); }); }
    /* what has come to its end since the last time */
    std::vector<Piece> Ended() { return std::exchange(ended, {}); }

    /* this program is about to change the card itself: the HOME menu finishes what it is putting there and waits. serial 0 — it may go on */
    void Hold(std::uint64_t serial) { ask.hold = serial; unsent = true; }
    bool Held() const { return !home || !ask.hold || held == ask.hold || !Waits(); }

private:
    void Take(const Answers &t) {
        const bool late = first;
        for (const Answer &a : t.list) {
            if (!a.id || a.phase == Phase::None) continue;
            Piece *p = At(a.id);
            if (Self(a.id)) {
                if (std::find(ask.drop.begin(), ask.drop.end(), a.id) != ask.drop.end()) continue;
                if (!p) { Piece n; n.own = true; n.want.id = a.id; n.want.title = a.title; n.want.link = a.link; all.push_back(std::move(n)); p = &all.back(); }
            } else if (!p) continue;          /* the answer to a question that was taken back */
            const bool was = p->mine;
            p->now = a;
            p->mine = !p->own && Mine(p->want, a);
            if (p->mine && !was) p->late = late;
        }
        /* those of the HOME menu that it does not name any more */
        const auto named = [&](std::uint64_t id) { return std::any_of(t.list.begin(), t.list.end(), [id](const Answer &a) { return a.id == id; }); };
        all.erase(std::remove_if(all.begin(), all.end(), [&](const Piece &p) { return p.own && !named(p.want.id); }), all.end());
        const std::size_t drops = ask.drop.size();
        ask.drop.erase(std::remove_if(ask.drop.begin(), ask.drop.end(), [&](std::uint64_t id) { return !named(id); }), ask.drop.end());
        unsent = unsent || drops != ask.drop.size();
        for (std::size_t i = 0; i < all.size(); i++) {
            const Piece p = all[i];
            if (!p.Over() || p.mine || (p.own && !told.insert(p.want.id).second)) continue;
            ended.push_back(p);
            ended.back().late = late;
            if (!p.own) { Forget(p.want.id); i--; }
        }
    }
    bool Leave() {
        const std::size_t n = all.size();
        all.erase(std::remove_if(all.begin(), all.end(), [](const Piece &p) { return p.own; }), all.end());
        return all.size() != n;
    }
    /* nobody answers: the question is taken back, and what was waiting is done here */
    void Alone(double now) {
        home = false; from = now + kLet; unsent = true;
        ask.drop.clear(); ask.hold = 0;
        Leave();
        for (Piece &p : all) if (!p.mine) { const std::uint64_t id = p.now.id; p.now = Answer(); p.now.id = id; p.now.phase = Phase::Wait; }
    }
};

}
