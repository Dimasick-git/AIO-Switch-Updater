/*
 * Ryazhenka Updater — what sounds when. The sounds are those of the console's own HOME menu, read from the console (bfsar.hpp), given
 * out the way RyazhaHome and Homebrew Menu do it. The buttons vibrate along; the switches for both are those of Ryazhahand.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once

namespace ryazhenka::hand { struct Settings; }

namespace snd {

enum S {
    Card, Row, Btn,                           ///< the focus came to a card, a row or a tab, a button
    Ok, Back, Open,                           ///< pressed, back, a question or a list opened
    Edge, Wall,                               ///< the shelf of cards ends here, nowhere to go
    Bad, Fail,                                ///< not now, it did not work out
    Look, Halt,                               ///< something is fetched, it is held or dropped
    On, Off, Done,                            ///< switched on, switched off, finished
    Kinds
};
bool Start();                                 ///< opens the output, the sounds come a moment later; false — it will be silent
void Stop();
void Poll();                                  ///< once a turn: the vibration ends
void Take(const ryazhenka::hand::Settings &s);     ///< the switches of Ryazhahand
void Play(S s);

}
