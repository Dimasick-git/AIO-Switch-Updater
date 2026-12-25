/*
 * Ryazhenka Updater — отрисовка на видеочипе (deko3d): прямоугольники с материалами Nintendo, текст, отсечение.
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <string>

namespace gfx {

constexpr int W = 1280, H = 720;

enum Mode : u8 { M_MAT = 0, M_MAT_TEXA = 1, M_BORDER = 2, M_TEXT = 3, M_WHEEL = 4, M_SHADOW = 5, M_IMAGE = 6, M_GLASS = 7, M_BLUR = 8, M_ARC = 9, M_NV12 = 10,
                 M_VIVID = 11 /* картинка ярче как есть: thick — насыщенность, soft — контраст (1 — без изменений) */,
                 M_SHAPE = 12, M_FILL = 13 };
/* M_SHAPE — a field of distances in one channel of the picture (black — which one: 1 0 0 0 …): soft — how many points of the
 * screen the whole span of the field makes, rad — grown by so many points. M_FILL — a rounded card (rad) of the colour black
 * with a disc of the colour white on it: u, v — points from the middle of the disc, thick — its radius, soft — its edge.
 * More: M_SHAPE with thick = 1 goes from the colour mul to the colour white, lx — how far (0…1); M_IMAGE with black.a > 0 — a
 * slanting light runs over the picture (black.r — where, black.a — how strong); M_WHEEL with black.a = 1 — a rainbow, black.r — its turn */
/* M_IMAGE при soft > 0 — край не точный, а мягкий, шириной soft в обе стороны (четырёхугольник больше формы на soft с каждой
 * стороны, UV за краем — крайняя точка: sampler 0). thick — доля второй картинки, которую положат следом поверх (её альфа —
 * та же, умноженная на долю): вдвоём они дают край одной, а середина не просвечивает. soft = 0 — картинка как всегда */

struct Blend {
    bool custom = false;
    u8 op = 1, src = 4, dst = 5;        /* коды Nintendo: 1 сложение; 4 альфа источника; 5 1-альфа */
    bool customA = false;
    u8 opA = 1, srcA = 4, dstA = 5;
    bool operator==(const Blend &o) const {
        return custom == o.custom && op == o.op && src == o.src && dst == o.dst &&
               customA == o.customA && opA == o.opA && srcA == o.srcA && dstA == o.dstA;
    }
};

/* Один прямоугольник: четыре угла (ЛВ, ПВ, ПН, ЛН) в точках экрана, UV углов, параметры шейдера. */
struct Quad {
    float x[4], y[4];
    float u[4] = { 0, 1, 1, 0 }, v[4] = { 0, 0, 1, 1 };
    float lx[4] = { 0, 0, 0, 0 }, ly[4] = { 0, 0, 0, 0 };   /* локальные точки (для скруглений) */
    float sw = 0, sh = 0;              /* размер формы */
    float rad = 0, thick = 0, soft = 0;
    Mode mode = M_MAT;
    float black[4] = { 0, 0, 0, 0 }, white[4] = { 1, 1, 1, 1 }, mul[4] = { 1, 1, 1, 1 };
    int tex = -1;                      /* номер текстуры (-1 — белая 1x1) */
    int sampler = 8;                   /* wrapU*3 + wrapV: 0 край, 1 повтор, 2 зеркало */
    Blend blend;
};

/* Прямоугольник по центру и размеру с UV 0..1 и локальными точками 0..w/0..h. */
Quad Rect(float cx, float cy, float w, float h);

bool Init();
void Exit();

/* Картинка RGBA8 от кода (иконка, аватар) w x h. Возвращает номер или -1. */
int CreateRgba(int w, int h, const u8 *rgba);
void UpdateRgba(int id, const u8 *rgba);
/* Кадр w x h меньше текстуры — в её левый верхний угол (плеер Альбома в общей текстуре 1280x720). */
void UpdateRgbaRect(int id, int w, int h, const u8 *rgba);
/* Картинки, нужные лишь пока открыт экран (значки программ homebrew): свой блок памяти из кучи. Общая память текстур назад не
 * возвращается никогда, а этот блок — целиком при PoolClose; номера картинок ждут следующего открытия и до него показывают
 * белую точку. PoolOpen: false — кучи не хватило, экран обходится без картинок. Звать до Begin или после End */
bool PoolOpen(u32 bytes);
void PoolClose();                            /* ждёт, пока видеочип дорисует; можно звать всегда */
int PoolCreate(int w, int h);                /* RGBA8, пустая; -1 — блока нет или он полон. Писать — UpdateRgba */
/* Свободно в памяти текстур, байт. Выделение идёт подряд и не возвращается: необязательные картинки
 * (игры статьи) берут только то, что сверх запаса под иконки, аватары и снимок игры. */
u32 FreeData();
int TexW(int id);
int TexH(int id);

/* Атлас текста (R8): номер текстуры и запись глифа. */
int AtlasTex();
u8 *AtlasPixels(int *stride, int *w, int *h);
void AtlasDirty();
void AtlasWait();                            /* the chip has finished with the letters: they may be wiped */

void SetWheel(const float anchors[4][3], float rot);

void SetClear(float r, float g, float b);
float AlphaMul();                          /* нынешняя общая прозрачность (вложить свою, не сбив внешнюю) */
void SetXform(float s, float px, float py, float tx, float ty);   /* масштаб вокруг (px, py) и сдвиг всего, что дальше (появление окон) */
void ResetXform();
void XformShift(float dx, float dy);         /* сдвиг внутри нынешнего преобразования (своя анимация не сбивает смену экрана) */
struct Xform { float s = 1, px = 0, py = 0, tx = 0, ty = 0; bool on = false; };
Xform XformNow();                            /* запомнить нынешнее преобразование и потом вернуть его XformSet */
void XformSet(const Xform &x);
void XformScale(float s, float cx, float cy);   /* масштаб вокруг точки внутри нынешнего преобразования */
void SetAlphaMul(float a);                  /* общая прозрачность всего, что рисуется дальше (смена экранов) */   /* цвет под кадром: фон темы, а не чёрный */
bool Begin();
u64 FrameNo();                               /* номер нарисованного кадра: растёт в Begin (рамка выбора едет только между соседними) */                          /* false — не наша очередь рисовать */
/* a picture drawn by ourselves: between BeginTarget and End everything goes into it */
int CreateTarget(int w, int h);
bool BeginTarget(int id);
void Draw(const Quad &q);
void PushClip(int y0, int y1);
void PushClipRect(int x0, int y0, int x1, int y1);
void PopClip();
void End();

}
