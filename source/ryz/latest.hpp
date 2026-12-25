/*
 * Ryazhenka Updater — the latest version of every component. The number is taken from the address «releases/latest» leads to: the API
 * of GitHub answers sixty times an hour, and that is shared by everyone behind the same address of a provider. What is new in a release
 * is asked once, when its card is opened. The numbers stay on the card of the console.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <string>
#include <vector>
#include <switch.h>

namespace latest {

void Ask(const std::vector<std::string> &repos);     ///< in the background; an answer is good for six hours
void Again();                                        ///< the next Ask asks all of them
std::string Tag(const std::string &repo);            ///< empty — not known
std::string Short(const std::string &tag);           ///< «v3.5.3-sys-quick» → «3.5.3»
/* ver — the version of the file on the card, «?» — the file doesn't tell */
bool Newer(const std::string &repo, const std::string &ver);
/* it has just been installed: noted, because some programs keep the same number in all their releases. tag — of that release, empty — the latest */
void Installed(const std::string &repo, const std::string &tag, const std::string &ver);

struct Story { bool ready = false; std::string tag; u64 at = 0; std::vector<std::pair<std::string, bool>> lines; };     /* true — a heading */
void Tell(const std::string &repo);                  ///< ask what is new in the latest release
Story Told(const std::string &repo);                 ///< ready without lines — no answer, or nothing is written there

u32 Generation();                                    ///< grows with every answer
void Stop();

}
