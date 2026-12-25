/*
 * Ryazhenka Updater — the three tabs and what they share.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <string>
#include <functional>
#include "deck.hpp"
#include "jobs.hpp"

namespace pages {

deck::Page &Update();
deck::Page &Parts();
deck::Page &Tools();

/* the work that runs now, two lines for the capsule: «Устанавливаем Fizeau», «Скачиваем · 12 МБ из 38 МБ · 9 МБ/с» */
std::string JobTitle();
std::string JobLine(bool percent = true);     /* false: the percent are shown beside */
std::string JobLine(const jobs::State &j, bool percent = true);
/* «12 МБ из 38 МБ» and « · 9 МБ/с · ещё 3 с»; what is not known is left out */
std::string Got(u64 got, u64 all);
std::string Pace(u64 got, u64 all, u64 rate);
/* a work with one step: tells about the end by itself unless `then` is given; false — another one runs. The lists fill again after it.
 * writes — the card or a controller is written: the console is kept awake and the HOME button held */
bool Work(const std::string &id, const std::string &title, const std::string &step, std::function<void()> run, std::function<void()> then = nullptr, double sim = 1.0, bool writes = false);
/* restart or turn off, into the new files of the firmware when they are waiting; tells when it does not work */
void Reboot(bool off = false);
/* told once a download of this program has begun: it can be left */
const char *LeaveLater();
/* the picture at the left of the capsule: an icon on a plate of its colour */
deck::Thumb Plate(kit::G g);

}
