/*
 * Ryazhenka Updater — long texts: the description of a release, the changelog, help. The start of it on a card and the whole
 * text on a page of its own.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "deck.hpp"
#include "rel_core.hpp"

namespace notes {

using Lines = std::vector<rel::NoteLine>;

/* the beginning of the text in a box: whole lines only, the last one is pale when there is more */
void Preview(const Lines &n, float x, float top, float w, float bottom, float alpha);

struct Page {
    std::string name, note;                   /* the title in the header and under it */
    kit::G icon = kit::G::Info;
    Lines lines;
    std::function<void(float, float, float, float, int, kit::Zones *, bool)> head;     /* the line on the capsule: x, y, w, alpha, focus, zones, full; empty — no capsule, the text goes down to the footer */
    std::function<std::string()> act;         /* what A does, empty — nothing */
    std::function<void()> run;
};
std::unique_ptr<deck::Page> Open(Page p);

/* the light edge of a card, as the tiles have */
void Edge(float x, float y, float w, float h, float rad, float a);
/* a pill with an icon over a picture, its right edge at `right` */
void Pill(const std::string &s, kit::G icon, float right, float cy, bool hot, float alpha);

}
