/*
 * Ryazhenka Updater — the archive of the system firmware. The HOME menu of Ryazhenka downloads it and goes on when this program is closed;
 * where nobody answers, a thread of this program does it: it can be closed too and goes on from the same place the next time. Nothing here
 * holds the buttons. The interface reads snapshots (Get).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <string>
#include "rel.hpp"
#include "sys.hpp"

namespace fw {

struct Status {
    std::string tag;                          /* which one, empty — none */
    rel::Load load = rel::Load::None;
    u64 got = 0, size = 0, rate = 0;          /* bytes; bytes a second */
    std::string why;                          /* Waiting, Failed: what to tell the user */
    bool seen = false;                        /* it has been going on in this run of the program */
    bool home = false;                        /* the HOME menu has answered: closing this program changes nothing */
    bool here = false;                        /* this program downloads it: closed, it goes on the next time */
};
void Start();
void Stop();
bool Load(const sys::Firmware &f);            ///< false — not such a one: not from GitHub or of an unknown size
void Pause();
void Go();                                    ///< on from where it is
void Drop();                                  ///< the archive, whole or not, is not needed any more
Status Get();
u32 Generation();                             ///< grows when Get would answer something new
u32 Changes();                                ///< the same without the bytes: another version, another state
std::string File();                           ///< the whole archive, empty — there is none

}
