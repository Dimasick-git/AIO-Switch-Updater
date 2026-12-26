/*
 * Ryazhenka Updater — the pictures of the tiles: a square with round corners each. The projects have their own icons, the other tiles
 * show the pictures made for this program (romfs:/avatars); until its picture is there, a tile shows the sign of its item. All of
 * them come alive when the focus reaches them and do something else when they are pressed.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>

namespace emblem {

enum class E : u8 {
    None,
    /* made for the program: the names of the files are in ryz_emblem.cpp */
    Firmware, Hekate, Lockpick, Explorer, Tuner, Reverse, Tune, Sysmodules, Mission, Monitor, Fps, Cheats, Add, Link, Archive,
    Modules, Backups, Health, Sweep, Games, JoyCon, ProCon, Payload, Network, Browser, Copy, Language, Hide, Log, About,
    /* the own icons of the projects, as they are on their pages */
    Ryz, Atmos, Sword, Rcu, Hand, Fizz, Bulb, Player, Prism, Leaves, Milk, Letter, Count
};
constexpr E kOwn = E::Ryz;                    /* from here on */

constexpr float kHover = 0.95f, kPress = 0.75f;       /* how long the movements last, seconds */
u32 Bytes();                                          ///< what all the pictures take from the pool
bool Make();                                          ///< takes what is ready to the video chip; false — all are there. Only outside of a frame
void Stop();                                          ///< nothing is prepared any more
/* a picture in its own square. size — the side of it; lit — how much of the focus is on it (0 … 1): it stays a little closer then.
 * hover, press — seconds since the focus came and since the press; a negative one — at rest. tint — the colour of a tile that has only
 * a sign, 0 — the usual one */
void Draw(E e, float cx, float cy, float size, float lit, float alpha, float hover = -1, float press = -1, u32 tint = 0);
/* a picture that fills a whole card: its ground goes on to the edges; one that takes all of its square lies on itself, enlarged and out
 * of focus. (cx, cy), size — where the picture is and how large. still — as one piece: nothing in it shows through when it is half
 * transparent or drawn several times */
struct Card { float x, y, w, h, rad; };
void Cover(E e, u32 tint, const Card &c, float cx, float cy, float size, float lit, float alpha, float hover = -1, float press = -1, bool still = false);
u32 Deep(E e, u32 tint = 0);                          ///< the dark colour that goes with it: carries white letters
void Rest(E e, float cx, float cy, float size, float alpha);         ///< at rest and as one piece
void Bake();                                          ///< once, before a frame: puts all of them, at rest, into one picture

}
