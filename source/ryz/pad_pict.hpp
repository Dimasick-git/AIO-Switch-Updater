/*
 * Ryazhenka Updater — the picture of a Pro Controller for the row at the bottom left: three layers of one mask, each with its own
 * colour (rim, body, buttons) — the colours of the controller itself. The masks are the ones of RyazhaHome
 * (ryz_pad_pict_data.cpp, made by its host/tools/pad_pict_gen.py).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>

namespace pad_pict {

constexpr int kW = 56, kH = 40, kScale = 2;     /* the cell of a mask: points of the screen, points of the mask in one of them */
constexpr float kProW = 52.f;                   /* how wide the picture itself is (36 high, as the console next to it) */
extern const u32 kMaskSize;
extern const u8 kMask[];                        /* rim, body, buttons — a column; pairs «how many, value» */

void Prepare();                                 ///< makes the texture; only outside of a frame
void Pro(float cx, float cy, float k, const float body[3], const float btn[3], bool dark, float a);   ///< the rim: lighter than the body on black, darker on white

}  // namespace pad_pict
