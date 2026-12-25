/*
 * Ryazhenka Updater — putting the downloaded Ryazhenka on the card and the restart that finishes it.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <string>
#include "jobs.hpp"

namespace pack {

constexpr char kJob[] = "pack";
bool Install(const std::string &zip, const std::string &tag, std::function<void(const jobs::End &)> end);

/* a pack that an older updater or a PC has put on the card leaves what former packs had: looked for once at the start, moved away in
 * the background; end — when there was something */
void Late(std::function<void(const jobs::End &)> end);
void Poll();                                  ///< once a turn of the main loop
void Stop();

bool Waiting();                               ///< new files of the firmware are on the card, they work after a restart
bool Broken();                                ///< an installation was cut off half way: it has to be done again
std::string Installed();                      ///< the version put on the card last by this program, empty — not known
/* a console with a modchip finishes the installation with payload.bin of the card: false — it is not there */
bool Ready();
std::string NoPayload();                      ///< what to tell then
bool Reboot(bool off = false);                ///< restart or turn off, into the new files if they are waiting; false — it did not work

}
