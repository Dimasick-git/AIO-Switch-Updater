/*
 * Ryazhenka Updater — colours of the interface: the console theme (white or black), the accent and the highlight of the
 * Ryzhand theme (theme.ini, picked up while running), the frame of the selection, the toggle.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <vector>

namespace look {

void Start();                        ///< console theme and theme.ini, before the first frame
constexpr const char *kFile = "sdmc:/config/ryazhahand/theme.ini";
bool Take(const std::vector<u8> &ini);      ///< what kFile holds now, the console is asked for its own theme too; true — redraw
void FrameStart();                   ///< once a frame, before drawing: the highlight turns
bool Dark();
void SetDark(bool dark);
void Clear(float c[3]);              ///< the plain background of the theme

/* colours: main text, secondary, track of a slider, the accent, the accent for letters (darker on white) */
void Fg(float c[4], float a);
void Dim(float c[4], float a);
void Track(float c[4], float a);
void Accent(float c[4], float a);
void AccentInk(float c[4], float a);

/* The frame of the selection where it is told to be: thick — width of the ring, radius — of the item. It travels in kit::Cursor. */
void Ring(float cx, float cy, float w, float h, float alpha, float thick, float radius);
void Toggle(float right, float cy, float t, float alpha, bool enabled = true);

}
