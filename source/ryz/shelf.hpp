/*
 * Ryazhenka Updater — a shelf of cards in two rows: what can be installed, what can be done. A chosen card has its line and
 * buttons on the capsule; a card with a story opens to the full width.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "deck.hpp"
#include "emblem.hpp"

namespace shelf {

struct Item {
    std::string id, title;
    std::string sub;                          /* what it is: the second line on the capsule */
    std::string ver;                          /* its version, «2.6.1 → 2.6.3»: after it */
    std::string by;                           /* whose it is: on the open card before the version */
    std::string about;                        /* the story on the open card; empty — A presses the first button */
    std::vector<std::string> facts;           /* small lines under the story */
    std::vector<std::pair<std::string, bool>> news;          /* what is new in it: lines, true — a heading */
    kit::G icon = kit::G::Box;                /* the small one: in questions and messages */
    emblem::E pict = emblem::E::Archive;       /* the picture of the card */
    u32 colour = 0;                           /* 0xRRGGBB under the sign of one without a picture; 0 — the usual one */
    u32 chips = 0;                            /* bit n — it is behind the chip n */
    enum class Mark : u8 { None, Have, New } mark = Mark::None;
};
constexpr u32 In(int chip) { return 1u << chip; }
struct Button { int id = 0; deck::CapButton look; };

class Model {
public:
    virtual ~Model() = default;
    virtual std::string Name() = 0;
    virtual void Start() {}                                   /* the tab is shown for the first time */
    virtual u32 Generation() = 0;                             /* grows when Items would answer something new */
    virtual std::vector<Item> Items() = 0;
    virtual std::vector<std::string> Groups() = 0;            /* the chips after «All», by number; one without cards is not shown */
    virtual int Counted() { return -1; }                      /* the chip that tells how many cards it has */
    virtual std::vector<Button> Buttons(const Item &i) = 0;   /* the first one is also X */
    virtual void Press(const Item &i, int button) = 0;
    virtual std::string Other() { return ""; }                /* what Y does for all of them, empty — nothing */
    virtual void DoOther() {}
    virtual void Opened(const Item &i) { (void)i; }           /* the card is open: time to ask what is new in it */
    virtual int Count() { return 0; }
    virtual kit::G Icon() { return kit::G::Layers; }
};
std::unique_ptr<deck::Page> Open(std::unique_ptr<Model> m);

/* the picture of a tile for a question; it comes alive when the question opens. tint — see emblem::Draw */
deck::Thumb Picture(emblem::E e, u32 tint = 0);

}
