/*
 * Ryazhenka Updater — общее у вкладок: строки, числа и даты, простые фигуры, свои значки, прокрутка и «живая
 * капсула». Капсула — та же форма, что у нижнего ряда главного экрана: в покое на ней сведения о выбранном и кнопки, а всё
 * остальное — сообщение, отсчёт, список действий, вопрос — не новые окна, а она же, выросшая вверх.
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <cstdio>
#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include "gfx.hpp"

namespace kit {

/* ---- язык, числа, даты ---- */
const char *T(const char *ru, const char *en, const char *de, const char *fr, const char *es, const char *it);
int Lang();                                   /* 0 — русский, 1 — английский и прочие, дальше как в T */
void SetLang(int lang);
template <class... A> std::string F(const char *f, A... a) { char b[512]; snprintf(b, sizeof(b), f, a...); return b; }
std::string FKey(const char *k);              /* знак кнопки: A, B, X, Y, L, R, ZL, ZR, Plus, Minus */
std::string Dec(double v, int digits);
std::string Size(u64 bytes);
u32 Mb(u64 bytes);
const char *Rus(u32 n, const char *one, const char *few, const char *many);     /* 1 раз, 2 раза, 5 раз */
struct tm Local(u64 t);
int DayNo(u64 t);                             /* номер местного дня: разность двух — дней между датами */
std::string Date(u64 t, bool year);           /* «22 декабря», «22 декабря 2026» */
std::string When(u64 t, u64 now);             /* «сегодня в 9:05», «вчера в 21:40», «3 дня назад», дата */
std::string Fold(std::string s);              /* для поиска: без регистра, «ё» как «е» */
std::string FileName(const std::string &path);
std::string Quoted(const std::string &name);
const char *Cancel();

/* ---- время и движение ---- */
u64 Now();
float Sec(u64 t);                             /* секунд с тика t; 0 — очень давно */
float C01(float v);
float Mix(float a, float b, float t);
float Out(float u);                           /* быстро вначале, мягко в конце */
float Smooth(float u);
void Spring(float &x, float &v, float to, float w, float dt);     /* критически затухающая: без перелёта, при любом шаге */
void Keep(float sec);                         /* столько ещё что-то движется — рисовать каждый кадр */
void Dirty();                                 /* изменилось — нужен кадр */
bool Moving();
void FrameStart();                            /* раз в кадр, до рисования */

/* ---- простое рисование; точки экрана 1280×720 ---- */
bool Dark();
struct Ink { float fg[4], dim[4], faint[4], acc[4], hot[4], tile[4], line[4]; };    /* текст, второстепенный, бледный, цвет темы, он же для букв, подложка, черта */
Ink Inks(float a);
void Set(float o[4], const float c[4], float a);
void Quad(gfx::Quad &q, const float c[4]);
void Fill(float x, float y, float w, float h, const float c[4], float rad = 0, float blur = 0);
void Shadow(float cx, float cy, float w, float h, float rad, float soft, const float c[4]);
/* сверху прозрачно, внизу — цвет c (left — справа прозрачно, слева цвет): под текст на картинке */
void Fade(float x, float y, float w, float h, const float c[4], float rad = 0, bool left = false, float part = 1);
void Rim(float cx, float cy, float w, float rad, float a);        /* светлая кромка, как у плиток игр */
void Ring(float cx, float cy, float r, float thick, const float c[4]);
void Arc(float cx, float cy, float r, float thick, float part, const float c[4]);   /* дуга сверху по часовой стрелке, доля 0…1 */
void Picture(int tex, float cx, float cy, float size, float rad, float soft, float part, const float c[4]);
/* картинка w×h с кадрированием по центру (tw×th — её размер) и скруглением; sampler 0 */
void Cover(int tex, float x, float y, float w, float h, float tw, float th, float rad, const float c[4]);

float Asc(int size);
/* строка по нижней линии букв; align 0 слева, 1 по середине, 2 справа; длиннее maxw — сжимается до minSq, потом «…» */
float Line(const std::string &s, int size, float x, float base, const float c[4], int align = 0, float maxw = 0, float minSq = 0.88f);
float LineW(const std::string &s, int size);
int Para(const std::string &s, int size, float x, float base, float maxw, float step, const float c[4], int lines, bool draw = true, int align = 0);
void TextReset();                             /* забыть подогнанные строки (уход с экрана) */

/* ---- картинки ---- */
void Shrink(const u8 *src, int w, int x0, int y0, int side, u8 *dst, int n);      /* квадрат из RGBA → n×n, треугольный фильтр */
void Resize(const u8 *src, int w, int h, u8 *dst, int dw, int dh);                /* RGBA целиком с кадрированием по центру */
void Soften(std::vector<u8> &rgba, int n);
bool Decode(const std::vector<u8> &file, std::vector<u8> &rgba, int &w, int &h);  /* PNG или JPEG, 16…4096 точек по стороне */

/* ---- свои значки ---- */
enum class G : u8 { None, Play, Home, HomeOn, Star, StarOn, More, Download, Refresh, Trash, Check, Close, Info, Warn, Search, Sort, Hide, Show, Memory,
                    Bell, Box, Code, Left, Right, Clock, Globe, Stop, Plus, Power, Gear, Shield, Bolt, Key, Folder, Layers, Gauge, Drop, Save, Film, Tv,
                    Music, Puzzle, Pad, Cube, Chart, Wrench, Handheld, Touch, Spark, Wand, History, Broom, Pulse, Doc, Link, Talk, Copy, Lan, Wifi0, Wifi1, Wifi2, Count };
constexpr u32 kGlyphBytes = (u32)G::Count * (96 * 96 * 4 + 256) + 8 * 64 * 4 + 256;
void GlyphsOpen();                            /* после gfx::PoolOpen */
void Glyph(G g, float cx, float cy, float size, const float c[4]);

/* ---- мелочи ---- */
void RoundButton(float cx, float cy, float r, G g, bool focus, bool strong, bool enabled, float alpha);     /* strong — главная: цвет темы */
float ChipW(const std::string &s, G icon = G::None);
struct Scroller;
/* высота 44; strip — лента, на которой фильтр стоит, id — который он на ней */
void Chip(float x, float cy, const std::string &s, bool on, bool focus, float alpha, G icon = G::None, const Scroller *strip = nullptr, int id = 0);
void Badge(const std::string &s, float cx, float cy, bool hot, float alpha);      /* пилюля поверх плитки */
void Progress(float x, float y, float w, float h, float part, float alpha);       /* part < 0 — сколько осталось, неизвестно */
void Spinner(float cx, float cy, float r, float alpha);
void Glow(float cx, float cy, float w, float h, const float rgb[3], float a);     /* мягкое пятно света под содержимым */

/* зоны касания записывает рисование: нажимается ровно то, что видно; верхняя — последняя */
struct Zone { int id = -1, arg = 0; float x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
struct Zones {
    std::vector<Zone> v;
    void Clear() { v.clear(); }
    void Add(int id, float x, float y, float w, float h, int arg = 0) { v.push_back({ id, arg, x, y, x + w, y + h }); }
    const Zone *At(float x, float y) const;
};

/* прокрутка вдоль одной оси, точки экрана: пружина к цели, палец, бросок, тугой край, толчок в упор */
struct Scroller {
    float pos = 0, vel = 0, goal = 0, lo = 0, hi = 0, omega = 14;
    void Range(float a, float b);             /* границы; цель поджимается к ним */
    void To(float g, float w = 18.f);
    void Snap(float p);                       /* сразу на место */
    void Step(float dt);
    void Press(float along, float across);    /* палец лёг: координаты вдоль и поперёк ленты */
    bool Drag(float along, float across);     /* ведут; true — это листание, а не нажатие */
    bool Release();                           /* true — было листание */
    void Bump(int dir);
    float At() const;                         /* pos вместе с толчком */
    bool Held() const { return held; }
    bool Caught() const { return caught; }    /* палец остановил катящуюся ленту: нажатием не считать */
    bool Moving() const;
    float Lead() const { return own && !held ? goal - pos : 0.f; }        /* how far the strip still has to go after the choice; led by a finger — 0 */

    bool held = false, dragging = false, cross = false, caught = false;
    bool own = false;                         /* goes after the choice (To), not after a finger */
    float a0 = 0, c0 = 0, p0 = 0, a1 = 0, v1 = 0;
    u64 t1 = 0, bumpT = 0;
    int bumpDir = 0;
};

/* The selection frame, one for the whole screen: from a card to a button of the capsule, to a filter, to a row of a menu and back it
 * travels. When the strip goes after the choice the frame goes at once to where the card will stop: at the edge of the screen it stands
 * still and the cards run under it. A strip led by a finger takes the frame along, and at its very end both jump and come back. */
enum class Spot : u8 { None, Card, Chip, Button, Row, Answer, Empty };
struct Cursor {
    /* key — what is chosen inside the spot; x, y, w, h — where it is now; s — its strip (nullptr — it stands), down — a vertical one */
    void Draw(Spot spot, u64 key, const Scroller *s, bool down, float x, float y, float w, float h, float alpha, float thick, float rad);
    void Over();                              /* after everything else: between two parts of the screen the frame is above all */
    void Cut() { frame = 0; }                 /* another page: in place at once */
    void Bump(int dx, int dy);                /* there is nothing further that way: it jumps towards it and comes back */
    bool ghost = false;                       /* the page that leaves, the blurred picture: the frame is just where it belongs */
    float lit = -1;                           /* the capsule shows new contents: a frame that has come there is seen in full; < 0 — as asked */

private:
    void Paint();
    float at[7] = {}, off[7] = {}, goal = 0, span = 0;       /* on the screen: middle, size, alpha, thickness, rounding — as drawn, and how far off when the way began */
    u64 key = 0, t = 0, frame = 0, bumpT = 0;
    int bumpX = 0, bumpY = 0;
    Spot spot = Spot::None;
    bool own = false, whole = false, late = false;
};
Cursor &Aim();
void Wall(int dx, int dy);                    /* the end of a row or of a list: the jump, the sound, the vibration */

/* ---- живая капсула ---- */
constexpr float kCapX = 225, kCapY = 495, kCapW = 830, kCapH = 98, kCapBottom = kCapY + kCapH;

struct Row {
    G icon = G::None;
    std::string label, value, hint;           /* hint — пояснение под списком, пока строка выбрана */
    bool enabled = true, side = false, danger = false;    /* side — «‹ value ›»: влево и вправо меняют значение */
    int toggle = -1;                          /* 0 или 1 — переключатель справа вместо значения */
};

class Capsule {
public:
    enum class Mode : u8 { Info, Message, Sheet, Ask };
    enum class K : u8 { None, Row, Side, Button, Action, Back };
    struct Out { K k = K::None; int i = 0, dir = 0; };          /* i — строка или кнопка; dir — ±1 у Side */
    /* сведения: x, y, w — место строки высотой kCapH; full — с кнопками (в покое), иначе шапка списка */
    using Head = std::function<void(float x, float y, float w, float alpha, bool full)>;

    void Reset();
    void Message(G icon, const std::string &text, float sec = 2.6f);
    /* сообщение с отсчётом и действием: «X Вернуть»; Key и Touch отвечают Action. Кончилось — Expired() один раз */
    void Offer(G icon, const std::string &text, float sec, const char *key, const std::string &action);
    bool Expired();
    void Sheet(std::vector<Row> rows, int focus = 0);
    void Rows(std::vector<Row> rows);         /* список открыт, значения сменились */
    /* pict — вместо значка сверху: (середина x, середина y, размер, непрозрачность) */
    using Pict = std::function<void(float, float, float, float)>;
    void Ask(G icon, const std::string &title, const std::string &text, std::vector<std::string> buttons, int focus = 0, int danger = -1, Pict pict = nullptr);
    void Close();                             /* назад к сведениям */

    Mode Now() const { return mode; }
    bool Modal() const { return mode == Mode::Sheet || mode == Mode::Ask; }
    bool Offers() const { return mode == Mode::Message && !actionKey.empty(); }
    const std::string &ActionName() const { return action; }
    int Focus() const { return mode == Mode::Ask ? askFocus : focus; }
    Out Key(u64 down, bool left, bool right, bool up, bool dn);   /* только когда Modal */
    /* true — касание забрала капсула (Modal — забирает всё); out — итог, когда палец отпустили */
    bool Touch(bool down, float x, float y, Out &out);
    void Draw(float alpha, const Head &head);
    bool Busy() const;
    std::string Debug() const;

    int tag = 0;                              /* чей это список или вопрос — помечает вкладка */

private:
    struct Rect { float x, y, w, h, r; };
    Rect Want() const;
    Rect Shape() const;
    void Go(Mode m);
    void Content(Mode m, const Rect &r, float a, const Head &head, bool live);

    Mode mode = Mode::Info, was = Mode::Info;
    Rect from{ kCapX, kCapY, kCapW, kCapH, kCapH / 2 };
    u64 t = 0;                                /* когда сменилась форма */
    /* у каждого вида своё: прежний дорисовывается, пока гаснет */
    G icon = G::None, askIcon = G::None;
    std::string text, actionKey, action;      /* сообщение */
    float life = 0; u64 lifeT = 0;
    std::vector<Row> rows; int focus = 0;     /* список */
    std::vector<float> knob; u64 knobT = 0;   /* где ползунки переключателей */
    std::string title, askText; Pict pict;    /* вопрос */
    std::vector<std::string> buttons; int askFocus = 0, danger = -1;
    Zones zones;
    struct { bool seen = false, was = false, moved = false, hit = false, mine = false; Zone z; float x0 = 0, y0 = 0; } finger;
};

}
