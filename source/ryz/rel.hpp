/*
 * Ryazhenka Updater — the latest Ryazhenka release: asks GitHub, keeps the answer and the picture on the card, downloads the
 * pack in parts and checks its sha256. A thread of its own; the interface reads snapshots (Get).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <memory>
#include "errand.hpp"
#include "rel_core.hpp"

namespace rel {

inline constexpr char kDir[] = "sdmc:/config/aio-switch-updater/pack/";       /* archives this program downloads itself, and what it knows about them */
bool ReadSmall(const std::string &path, size_t max, std::string &out);
bool WriteSmall(const std::string &path, const void *data, size_t n);         /* into kDir: next to the old one, then renamed */

struct Picture { int w = 0, h = 0; std::vector<u8> rgba; };
enum class Phase : u8 { Idle, Checking, Failed };
/* None — not on the card; Waiting — the connection is gone, resumes by itself; Paused — stopped by the user or the program was closed */
enum class Load : u8 { None, Waiting, Running, Paused, Verifying, Ready, Failed };
/* the same as the HOME menu tells it */
constexpr Load LoadOf(relay::Phase p) {
    switch (p) {
        case relay::Phase::Wait: return Load::Waiting;
        case relay::Phase::Run: return Load::Running;
        case relay::Phase::Pause: return Load::Paused;
        case relay::Phase::Check: return Load::Verifying;
        case relay::Phase::Ready: return Load::Ready;
        case relay::Phase::Fail: return Load::Failed;
        default: return Load::None;
    }
}
struct Status {
    Running run;                              /* what the console runs now */
    Release rel;                              /* the last answer; ok = false — there was none */
    std::shared_ptr<const Picture> picture;   /* nullptr — not there yet */
    u64 checked = 0;                          /* POSIX, 0 — never */
    Phase phase = Phase::Idle;
    std::string why;                          /* Failed: what went wrong, for the user */
    bool newer = false;                       /* the release is newer than what runs */
    Load load = Load::None;
    u64 got = 0; u32 rate = 0;                /* bytes; bytes a second, 0 — not known yet */
    std::string loadWhy;
    bool home = false;                        /* the HOME menu downloads it: closing this program changes nothing */
    bool here = false;                        /* this program downloads it: closed, it goes on the next time */
    bool queue = false;                       /* Waiting for its turn, nothing has gone wrong */
};

void Start();                                 ///< state from the card and the thread; checks at once
void Stop();                                  ///< an unfinished download stays on the card and goes on next time
void Check();
void Download();
void Pause();
void Cancel();                                ///< deletes what was downloaded
void Done();                                  ///< the release is installed: the archive is not needed
std::string File();                           ///< the verified archive, empty — not ready
Status Get();
u32 Generation();                             ///< grows when Get would answer something new

}
