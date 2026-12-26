/*
 * Ryazhenka Updater — what can be put on the card: entries of nx-links.json with their icon, story and the files that tell
 * whether they are there already; installing one of them.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "jobs.hpp"
#include "queue.hpp"
#include "shelf.hpp"

namespace parts {

enum class Kind : unsigned char { Cfw, Boot, Payload, Hekate, Custom };
/* an address as nx-links.json writes it: a direct link, @latest_asset:OWNER/REPO[#glob], @download_to:<path>:<…>, @reorg_ppsspp:… */
struct Source { std::string id, title, url; Kind kind = Kind::Custom; };

/* after = what to do when it is done: nothing, tell about a restart, offer to restart into it */
enum class After : unsigned char { Nothing, Restart, Boot };
/* done here, by this program. file — the archive when it is on the card already */
bool Install(const Source &s, After after, std::function<void(const jobs::End &)> end, const std::string &file = "");
/* the queue (queue.hpp): asked for here, done one after another. Once a turn of the main loop — what has ended, what this program does itself */
void Take(std::vector<relay::Want> v);
void Serve();

std::unique_ptr<shelf::Model> Shelf();

/* the version inside a program or an overlay on the card; empty — no file, "?" — it is there, the version is not known */
std::string VersionOf(const std::string &path);

void Changed();                               ///< the files or the hidden sections changed: read again
void Stop();                                  ///< nothing reads the card any more
void Look();                                  ///< ask for the latest versions now, however old the answers are
/* «… Restart now?» */
void AskRestart(const std::string &title, const std::string &text = "");

/* pages opened from the shelves (ryz_page_games.cpp) */
void OpenFirmware();
void Turn();                                  ///< once a turn of the main loop: the firmware that is downloaded without this program
void OpenCheats();
void OpenOutdated();
/* the databases of cheats go through the queue too */
std::string CheatsJob(const std::string &link);              ///< the row that shows it, empty — not a database
void CheatsDone(const std::string &link);                    ///< it is on the card
bool CheatsHere(const relay::Want &w, std::function<void(const jobs::End &)> end);     ///< done by this program

}
