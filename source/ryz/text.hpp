/*
 * Ryazhenka Updater — текст системными шрифтами консоли (stb_truetype, атлас на видеочипе).
 * Метрики — как у PIL на ПК (размер = em в точках, привязка «слева-по-верху строки»).
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include "gfx.hpp"
#include <vector>
#include <string>

namespace text {

struct Box { float x0, y0, x1, y1; };

bool Init();               /* шрифты: pl, если не готов — системные архивы 0810/0811 */
bool Ready();              /* основной шрифт есть — без него текст не рисуется */
/* Габарит строки (без переносов), как textbbox у PIL. */
Box Measure(const std::vector<u32> &s, int size);
Box MeasureUtf8(const std::string &s, int size);
/* Шаг строк многострочного текста (как у PIL: низ «A» + 4 на крупном). */
float LineStep(int size);
/* Ширина по сумме продвижений (getlength). */
float Length(const std::vector<u32> &s, int size);
/* Нарисовать строку: (x, y) — левый верх строки (как ImageDraw.text). sx < 1 — строка сжата по ширине (знаки и шаг). */
void Draw(const std::vector<u32> &s, int size, float x, float y, const float rgba[4], const gfx::Blend &blend, float sx = 1.f);
void SetBold(bool on);     /* «Жирный шрифт» (Специальные возможности): каждый знак — вторым проходом со сдвигом */
bool Bold();
/* Перед кадром: при переполнении атлас очищается. */
void FrameStart();

#ifdef RYZ_HOST
/* ПК-стенд: строки, нарисованные с начала кадра (для проверок без чтения картинки). */
struct HostText { std::string s; float x, y; int size; float alpha; };
const std::vector<HostText> &HostTexts();
#endif

}
