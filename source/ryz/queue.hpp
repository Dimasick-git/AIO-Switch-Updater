/*
 * Ryazhenka Updater — the queue of the components: any number of them is asked for at once and done one after another. The HOME menu of
 * Ryazhenka does it, then this program may be closed or a game played; without that HOME menu this program does (Next). Nothing here holds
 * the buttons. See basket.hpp for how the two agree.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include <switch.h>
#include "basket.hpp"

namespace queue {

void Start();
void Stop();
int Add(std::vector<relay::Want> v);          ///< how many of them were taken: what waits already is not taken twice
bool Has(const std::string &link);            ///< it waits or is being done
void Cancel(u64 id);
std::vector<relay::Piece> All();
std::vector<relay::Piece> Ended();            ///< what has come to its end since the last call
bool Going();                                 ///< something is left to do
bool Home();                                  ///< the HOME menu does it: closing this program changes nothing
u32 Generation();                             ///< grows when All would answer something new

/* what this program is to do itself now; Done — it is, or never will be */
bool Next(relay::Piece &p, const std::set<u64> &skip);
void Done(u64 id);

/* worker: this program is about to change the card. true — waits until the HOME menu has put its own in its place and stops there; false — it
 * may go on */
void Alone(bool on);

}
