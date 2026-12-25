/*
 * Ryazhenka Updater — the interface as a whole: the three tabs, the «+» menu, what happens once a turn of the main loop. The
 * console view (ryz_view.cpp) and the PC stand drive it the same way.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>

namespace app {

constexpr int Firmware = 3;                   /* not a tab: the page of the system firmware over «Components» */
/* pictures, fonts, threads; false — no memory or no fonts. tab — RyazhaHome has opened the program on it, −1 — it was started by itself */
bool Start(int tab = -1);
void Stop();
/* one turn: pressed buttons (with the finger: the button it stands for), directions with repeat, the finger */
void Turn(u64 down, bool left, bool right, bool up, bool dn, bool touch, float x, float y);
void Draw(float alpha);
bool Busy();                                  ///< something moves: the next frame is needed
bool Done();                                  ///< the user left the program
void Leave();                                 ///< leave it now
void Close();                                 ///< the console asks to close it: what is being written comes to its end first
void Language();                              ///< the language of the console or of the settings changed

}
