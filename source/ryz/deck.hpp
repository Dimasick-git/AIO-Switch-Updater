/*
 * Ryazhenka Updater — the frame of the interface: the header with tabs, the page between it and the living capsule at the
 * bottom, pages opened over the tabs, the footer, the status line and the controllers.
 * A tab or a page draws everything between the header and the capsule (y 118…480) and its line on the capsule. Keys and
 * touches of an open list or question are handled here; the page gets the ready answer (Answer).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "kit.hpp"

namespace deck {

constexpr float kLeft = 108, kTop = 124, kBottom = 468;       /* the place of the content: from the left edge of the first tile */
constexpr float kEnd = 632;                                   /* the bottom of the content where the capsule does not rest */
constexpr float kRoom = 1280 - 2 * kLeft;

/* Back — leave: a page opened over the tabs closes, a tab asks to quit the program */
enum class Act { None, Back };

using Hints = std::vector<std::pair<std::string, std::string>>;      /* key and what it does; the first pair is at the right edge */

class Page {
public:
    virtual ~Page() = default;
    virtual std::string Name() = 0;           /* the caption of the tab or the title of the page */
    virtual kit::G Icon() { return kit::G::None; }              /* of a page opened over the tabs: in the header instead of ours */
    virtual void Open() {}                    /* the interface is up: create pictures (gfx::PoolCreate) */
    virtual void Close() {}
    virtual void Enter() {}                   /* shown: start the entrance */
    virtual void Leave() {}
    virtual void Sync() {}                    /* once a turn of the main loop, also when the page is not visible */
    /* the capsule rests or shows a message. L and R never come here: they switch tabs */
    virtual Act Keys(u64 down, bool left, bool right, bool up, bool dn) = 0;
    /* the answer of a list or a question of this page (the capsule is still open: close or change it here) */
    virtual Act Answer(const kit::Capsule::Out &o) { (void)o; return Act::None; }
    /* a touch outside the header and the list; returns the button (HidNpadButton_…) this touch stands for, or 0 */
    virtual u64 Touch(bool down, float x, float y) = 0;
    virtual void Draw(float alpha, float dt) = 0;
    virtual void Head(float x, float y, float w, float alpha, bool full) = 0;       /* the line on the capsule, see kit::Capsule::Head */
    virtual bool Quiet() { return false; }                    /* the capsule does not rest here: it comes for messages and questions only */
    virtual std::string Note() { return ""; }                 /* under the title */
    virtual void Footer(Hints &f) = 0;
    virtual bool Busy() { return false; }
    virtual int Count() { return 0; }                         /* the number on the tab */
    virtual float Progress() { return -1; }                   /* the line under the tab 0…1; −1 — none */
    virtual void Sheet() {}                                   /* «+»: rows of its own go first in the menu; nothing by default */
    virtual bool Inside() { return false; }                   /* something is open inside the page: B closes it, not the program */
};

constexpr int kMaxPages = 4;
struct Setup {
    kit::G badge = kit::G::Refresh;
    std::string title;                        /* wider than 210 points — squeezed, then cut */
    std::function<std::string()> note;        /* under it on every tab */
    std::vector<Page *> tabs;                 /* live forever */
    std::function<void()> menu;               /* «+» */
    std::function<void()> quit;               /* the user confirmed leaving */
    std::function<bool()> stay;               /* true — cannot leave now (something is being written) */
    std::function<std::string()> stops;       /* what leaving now would break off, in words; empty — nothing */
    bool guest = false;                       /* opened out of the settings of RyazhaHome: B goes back there without a question */
};
bool Open(const Setup &s, int tab = 0);       /* false — no memory for pictures, or the font is not there */
void Close();
void Push(std::unique_ptr<Page> p);           /* a page over the tabs; B closes it */
void Pop();
bool Top(const Page *p);                      /* this page is in front now */
const Page *Shown();                          /* the page in front; only to compare: it may be closed later */
void Show(int tab);
int Tab();
void OpenMenu();                              /* the same as «+» */
void Quit();                                  /* leave the program, with a question when that breaks something off */

/* ---- one frame ---- */
void Update(u64 down, bool left, bool right, bool up, bool dn);
u64 Touch(bool down, float x, float y);       /* returns the button the touch stands for */
void Frame(float alpha);                      /* draws everything, blur included */
bool Busy();                                  /* something moves: the next frame is needed */

/* ---- for the pages ---- */
/* a picture drawn by the one who asks: its middle, its size */
using Thumb = std::function<void(float cx, float cy, float size, float alpha)>;
kit::Capsule &Cap();
/* whose list or question is on the capsule (Capsule::tag): 1…9 — of the frame itself, further — of the page in front */
enum { kTagTell = 1, kTagMenu = 2, kTagQuit = 3, kTagPage = 10 };
void Say(kit::G icon, const std::string &text);               /* a message, fades by itself */
void Tell(kit::G icon, const std::string &title, const std::string &text);     /* a question with one button «OK» */
void Ask(kit::G icon, const std::string &title, const std::string &text, std::vector<std::string> buttons, std::function<void(int)> then, int focus = 0, int danger = -1, Thumb pict = nullptr);
/* while it lives, a question comes by itself: a work has ended. It waits until the open one is answered and takes no press for half a second */
struct Itself { Itself(); ~Itself(); };
/* a list with actions of its own: then(row, dir) — dir ±1 for «‹ value ›» rows, 0 for a press; it closes the capsule itself */
void Menu(std::vector<kit::Row> rows, std::function<void(int, int)> then, int focus = 0);

struct CapButton { kit::G icon; std::string label; bool enabled = true, strong = false; };
constexpr float kBtnR = 27, kBtnStep = 68;
inline float ButtonX(int i, int n) { return kit::kCapX + kit::kCapW - 50 - (n - 1 - i) * kBtnStep; }
/* the line on the capsule: a picture, two lines of text and round buttons at the right; focus — the chosen button or −1, its caption is under
 * the capsule. zones, id — where the touch zones of the buttons go */
void CapLine(float x, float y, float w, float alpha, const Thumb &thumb, const std::string &title, const std::string &sub,
             const std::vector<CapButton> &buttons, int focus, kit::Zones *zones, int id);
/* a tile cut by the edge of the screen goes out of focus: 0 — sharp, 1 — a blot */
inline float Away(float x, float w) { return kit::Smooth(std::max(x + w - 1262, 18 - x) / (w * 0.85f)); }
constexpr float kAwayStep = 0.07f;
/* nothing here: an icon, what happened, what to do and a button (an empty caption — without it) */
void Nothing(kit::G icon, const std::string &title, const std::string &text, const std::string &button, float alpha, kit::Zones *zones, int id, float mid = 296);

}
