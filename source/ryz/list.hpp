/*
 * Ryazhenka Updater — a page with a list of rows over the tabs: toggles, actions, choices. As in the settings of the console a row
 * tells everything itself: the name, the explanation under it, the value at the right. The capsule comes only with a message, a
 * question or a work that no row shows.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "deck.hpp"

namespace list {

/* the value of a row: a fact; what is chosen or in use; something is wrong */
enum class Tone : u8 { Fact, Hot, Bad };

struct Row {
    std::string label, value;
    std::string hint;                         /* under the label, up to two lines */
    Tone tone = Tone::Fact;
    int toggle = -1;                          /* 0 or 1 — a switch at the right */
    int mark = -1;                            /* 0 or 1 — this one is taken: a circle or a check mark at the right */
    bool enabled = true, head = false;        /* head — a caption between groups, cannot be chosen */
    bool chosen = false;                      /* the one in use now: a check mark at the right */
    bool goes = false;                        /* opens something: an arrow at the right */
    u64 game = 0;                             /* its picture at the left */
    deck::Thumb pict;                         /* or this one; only where there is something to show */
    std::string job;                          /* while this work runs the row shows how far it is and A stops it */
    std::string act;                          /* what A does; empty — «Select» */
    std::function<void()> run;                /* A */
    std::string moreAct, otherAct;
    std::function<void()> more, other;        /* X, Y */
};
struct Page {
    std::string name;
    std::function<std::string()> note;        /* under the name in the header */
    kit::G icon = kit::G::Layers;
    std::function<std::vector<Row>()> fill;
    std::function<bool()> poll;               /* once a turn: true — fill again */
    std::function<bool()> wait;               /* true — the rows are still on the way */
    std::string empty, emptyText;             /* there are no rows */
    std::function<void()> retry;              /* a button «Try again» then */
    int focus = 0;
};
std::unique_ptr<deck::Page> Open(Page p);
void Refresh();                               ///< the lists fill their rows again on the next turn

}
