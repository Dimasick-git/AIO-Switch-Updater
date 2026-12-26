/*
 * Ryazhenka Updater — the clock, the network and the battery at the top right, the connected controllers at the bottom left:
 * the console with the Joy-Con on its rails, a pair of Joy-Con, one held sideways, any other controller. Both look and behave
 * as in RyazhaHome, point for point: the same places, sizes, colours and rules. A Joy-Con slides up when attached and slides
 * away when taken off, a line in its colour runs down the edge of the screen.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <vector>

namespace status {

void Start();
void Stop();
void Poll();                                       ///< once a turn of the main loop
void Line(float right, float cy, float alpha);
float Pads(float x, float cy, float alpha);        ///< returns where the row ends
void Streak(float alpha);
/* the controllers of a colour set, drawn as in the row at the bottom left. rgb: 0xRRGGBB — body and buttons of the left Joy-Con, of
 * the right one; two of them — a Pro Controller */
void Sample(const std::vector<int> &rgb, float cx, float cy, float scale, float alpha);
bool Busy();

/* what the console reports; on the PC stand it is given by the script */
struct Rgb { float r = 0.2f, g = 0.2f, b = 0.2f; };
struct Colours { Rgb body, button{ 1, 1, 1 }; };
enum class Style : u8 { Handheld, Dual, Left, Right, Other };
enum class Model : u8 { Standard, Oled, Lite };
struct Pad {
    int id = 0;                                    ///< 0…7 — players 1…8, 8 — the console in hands
    Style style = Style::Handheld;
    Colours left, right;
    bool hasLeft = false, hasRight = false;        ///< in hands: on the rails; a pair: which halves are connected
};
struct Info {
    int battery = -1;                              ///< percent, −1 — not known
    bool percent = true;                           ///< also as a number: a setting of the console
    u8 charge = 0;                                 ///< 1 — a charger is connected, 2 — one that does not fit
    int wifi = -1;                                 ///< bars 0…3, −1 — no connection
    bool cable = false, linked = false;            ///< the network comes through a cable; it works
    bool plane = false;                            ///< the airplane mode
    bool operator==(const Info &) const = default;
};
struct Console { Model model = Model::Standard; Rgb shell; };
Console ReadConsole();
void ReadPower(Info &i);                           ///< the battery: once a second
void ReadNet(Info &i);                             ///< the network and the airplane mode: it may take a while
Info Net();                                        ///< the same for TakeNet. Any thread, one at a time
void TakeNet(const Info &net);                     ///< once in two seconds
std::vector<Pad> ReadPads(Model model);
bool Docked();
bool Slept();                                      ///< the console has slept since the last call; the clock is set right again

}
