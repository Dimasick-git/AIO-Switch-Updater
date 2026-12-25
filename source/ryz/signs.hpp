/*
 * Ryazhenka Updater — the small signs of the header (Wi-Fi, cable, plane, bolt) and the pictures of the console and its Joy-Con.
 * Each one is a set of layers; a layer is a mask made once from its shape at the size of the screen, so its edges fall on whole
 * points and stay sharp, and it is drawn in any colour.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>

namespace signs {

enum class S : u8 {
    Wave0, Wave1, Wave2, NoNet, Lan, Plane, Bolt, Cross,
    LeftRim, LeftBody, LeftKeys, RightRim, RightBody, RightKeys,          /* a Joy-Con: 14 x 34, the rail side has no rim */
    BoxRim, BoxShell, OledBlack, OledScreen, PlainBlack, PlainScreen,     /* the console without Joy-Con: 55 x 34 */
    LiteRim, LiteShell, LiteBlack, LiteScreen, LiteKeys,
    Count
};

constexpr int kSheetW = 256, kSheetH = 192;                                /* all the masks lie on one picture of the pool */
constexpr u32 kBytes = kSheetW * kSheetH * 4 + 256;
void Open();                                                              ///< makes the masks; only outside of a frame, after gfx::PoolOpen
void Put(S s, float cx, float cy, const float c[4], float turn = 0);      ///< whole cx, cy — sharp; turn: radians, clockwise

}  // namespace signs
