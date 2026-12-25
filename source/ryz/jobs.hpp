/*
 * Ryazhenka Updater — work on the card: downloads, unpacking, backups. One at a time, on a thread of its own, step by step.
 * A step that cannot be stopped holds the HOME button to its end; the console does not sleep until the last one. The interface shows Now();
 * the end is told on the main thread.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <functional>
#include <string>
#include <vector>

namespace jobs {

struct Step {
    std::string name;                         /* «Скачиваем» */
    std::function<void()> run;                /* the result is the status of util:: (0 and 2xx — good); an exception — failed */
    bool bytes = false;                       /* the progress is in bytes: show how much and how fast */
    bool stop = false;                        /* can be stopped here: nothing has been put in its place yet */
    double sim = 1.0;                         /* the PC stand: how many seconds it takes */
};
struct End {
    bool ok = false, stopped = false;
    long code = 0;                            /* the status it failed with */
    std::string why;                          /* what went wrong, for the user */
    std::vector<std::string> notes;           /* what else to tell: moved files and so on */
};
struct Plan {
    std::string id, title;                    /* whose work it is and how it is called: «Fizeau» */
    std::vector<Step> steps;
    std::function<void(const End &)> end;     /* on the main thread */
    bool writes = true;                       /* false — it only asks: the HOME button is not held */
};
struct State {
    bool on = false;
    std::string id, title, step;
    int at = 0, of = 1;                       /* the step 0… and how many */
    float part = -1;                          /* of this step 0…1; −1 — not known */
    u64 got = 0, all = 0, rate = 0;           /* bytes, when the step has them */
    bool stop = false;                        /* can be stopped now */
    bool hold = false;                        /* files are being put in their places: the program must not be left now */
    bool stopping = false;
    bool wait = false;                        /* it waits for its turn */
    float Whole() const { return (at + (part > 0 ? part : 0.f)) / (of > 0 ? of : 1); }
};

bool Start(Plan p);                           ///< false — something is running already
void Poll();                                  ///< once a turn of the main loop
const State &Now();
bool For(const std::string &id);              ///< this one runs now; «@fw» also stands for its parts, «@fw:23.6.0»
void Stop();
/* a work that goes on without this program: shown like the others, holds neither the card nor the buttons. s.on = false — it is over */
void Side(State s, std::function<void()> stop = nullptr);
/* the same, many of them: the queue of the components. Each is shown on its own card */
void Row(std::vector<State> all, std::function<void(const std::string &id)> stop);
bool Queued(const std::string &id);           ///< one of those
const State *Of(const std::string &id);       ///< the work of this one, of any kind; nullptr — none
void Stop(const std::string &id);
void Last();                                  ///< the program is asked to close: stop if it can be stopped, no more work after this one
bool Closing();                               ///< …it was: what has stopped now is not the choice of the user
/* somebody else may be writing to the card as well: asked by the worker before the first step that cannot be stopped, told after the last */
void Guard(std::function<void(bool on)> alone);
/* from the worker */
void Note(const std::string &line);
void Name(const std::string &step);           ///< the step got another name on the way
void Why(const std::string &text);            ///< what went wrong, better than the status tells it

}
