/*
 * Ryazhenka Updater — what the pictures of the tiles are made of: cut-out parts, shapes as distances to their edge and movements in
 * time, on a canvas of 96 x 96 units. For ryz_emblem.cpp (made for the program) and ryz_brand.cpp (the own icons of the projects).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include "emblem.hpp"
#include "gfx.hpp"
#include "kit.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace emblem {
using kit::C01;
using kit::Mix;
using kit::Smooth;

constexpr float kPi = 3.14159265f, kTau = 2 * kPi;
constexpr int kCell = 96;                     /* a picture is drawn on 96 x 96 units, a unit is a texel */
constexpr float kRange = 12;                  /* a texel keeps the distance to the edge, up to so many units to each side */

/* ---- shapes: the distance to the edge, negative inside ---- */
struct P { float x, y; };
inline float Len(float x, float y) { return sqrtf(x * x + y * y); }
inline float Disc(P p, float x, float y, float r) { return Len(p.x - x, p.y - y) - r; }
inline float Box(P p, float x, float y, float hw, float hh, float r) {
    const float dx = fabsf(p.x - x) - (hw - r), dy = fabsf(p.y - y) - (hh - r);
    return Len(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - r;
}
inline float Seg(P p, float x0, float y0, float x1, float y1, float r) {
    const float vx = x1 - x0, vy = y1 - y0, t = C01(((p.x - x0) * vx + (p.y - y0) * vy) / (vx * vx + vy * vy));
    return Len(p.x - x0 - vx * t, p.y - y0 - vy * t) - r;
}
inline float PolyN(P p, const P *v, int n, float r) {                 /* r rounds the corners outwards */
    float d = 1e9f; bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        d = std::min(d, Seg(p, v[j].x, v[j].y, v[i].x, v[i].y, 0));
        if ((v[i].y > p.y) != (v[j].y > p.y) && p.x < (v[j].x - v[i].x) * (p.y - v[i].y) / (v[j].y - v[i].y) + v[i].x) in = !in;
    }
    return (in ? -d : d) - r;
}
template <int N> float Poly(P p, const P (&v)[N], float r) { return PolyN(p, v, N, r); }
inline float Oval(P p, float cx, float cy, float rx, float ry) {
    const float x = p.x - cx, y = p.y - cy, a = Len(x / rx, y / ry), b = Len(x / (rx * rx), y / (ry * ry));
    return b < 1e-6f ? -std::min(rx, ry) : a * (a - 1) / b;
}
inline float Star(P p, float cx, float cy, float r, float in, int n, float round) {
    float d = 1e9f; bool inside = false;
    P a{};
    for (int i = 0; i <= 2 * n; i++) {
        const float t = i * kPi / n, q = (i & 1 ? in : r) - round;
        const P v{ cx + q * sinf(t), cy - q * cosf(t) };
        if (i) {
            d = std::min(d, Seg(p, a.x, a.y, v.x, v.y, 0));
            if ((v.y > p.y) != (a.y > p.y) && p.x < (a.x - v.x) * (p.y - v.y) / (a.y - v.y) + v.x) inside = !inside;
        }
        a = v;
    }
    return (inside ? -d : d) - round;
}
inline float Or(std::initializer_list<float> v) { float m = 1e9f; for (float d : v) m = std::min(m, d); return m; }
inline float Cut(float a, float b) { return std::max(a, -b); }

/* ---- time: all of them are at rest before the beginning and after the end ---- */
inline float Ramp(float t, float a, float b) { return Smooth(C01((t - a) / (b - a))); }
inline float Fast(float t, float a, float b) { const float u = 1 - C01((t - a) / (b - a)); return 1 - u * u * u; }
inline float Back(float t, float a, float b) { const float u = C01((t - a) / (b - a)) - 1; return 1 + 2.7f * u * u * u + 1.7f * u * u; }      /* goes a little too far and returns */
inline float Hump(float t, float a, float b) { const float u = (t - a) / (b - a); if (u <= 0 || u >= 1) return 0; const float s = sinf(kPi * u); return s * s; }
inline float Wob(float t, float hz, float fade) { return t <= 0 ? 0 : sinf(kTau * hz * t) * expf(-fade * t) * (1 - Ramp(t, 0.55f, 0.9f)); }

/* ---- parts ---- */
struct C {                                    /* 0xRRGGBB */
    float v[3];
    C(u32 c) { for (int i = 0; i < 3; i++) v[i] = (c >> (16 - 8 * i) & 255) / 255.f; }
    C(u32 a, u32 b, float t) { const C x(a), y(b); for (int i = 0; i < 3; i++) v[i] = Mix(x.v[i], y.v[i], C01(t)); }
    operator const float *() const { return v; }
};
struct Pose { float dx = 0, dy = 0, turn = 0, sx = 1, sy = 1, px = 48, py = 48, a = 1, grow = 0; };      /* moved, turned (radians, clockwise) and scaled around (px, py); grow — a shape thicker by so many units */
inline P Apply(P v, const Pose &q) {
    const float x = (v.x - q.px) * q.sx, y = (v.y - q.py) * q.sy, c = cosf(q.turn), s = sinf(q.turn);
    return { q.px + q.dx + c * x - s * y, q.py + q.dy + s * x + c * y };
}
/* a colour that changes along the part: `to` is reached where at = 1; at — in the corners of the canvas, clockwise from the upper left */
struct Fade { float to[4]; float at[4]; };
inline Fade Down(const float *to, float y0, float y1, float a = 1) { const float d = y1 - y0, u = -y0 / d, v = (kCell - y0) / d; return { { to[0], to[1], to[2], a }, { u, u, v, v } }; }      /* from y0 to y1 */

constexpr float kRound = 21.5f;               /* the corner of an icon */
/* a soft light of another colour in the square: its middle, radius, edge and strength */
struct Spot { u32 colour; float x, y, r, soft, k; };
inline void Add(gfx::Quad &q) { q.blend = {}; q.blend.custom = q.blend.customA = true; q.blend.op = 1; q.blend.src = 4; q.blend.dst = 1; q.blend.opA = 1; q.blend.srcA = 0; q.blend.dstA = 1; }      /* light over what is there */

struct Stage {
    E e;
    float cx, cy, k, alpha, lit;              /* k — points of the screen in a unit */
    float k0;                                 /* the same without the movement of the whole picture */
    bool flat = false;                        /* put away for later: without a shadow, the corners are cut then */
    int fields = -1;                          /* the shapes of an own icon: a field of distances in each channel */
    u32 tint = 0;                             /* the colour under a sign */
    const Card *card = nullptr;               /* the ground goes on over all of it */

    P Screen(P v) const { return { cx + (v.x - 48) * k, cy + (v.y - 48) * k }; }
    /* the square with its shadow, or the whole card */
    void Chip(float rad, u32 bg, const Spot &spot = { 0, 48, 48, 0, 1, 0 }) const {
        const float side = kCell * k;
        const P m = Screen({ 48, 48 }), c = Screen({ spot.x, spot.y });
        const float dark[4] = { 0, 0, 0, 0.30f * alpha };
        if (flat) rad = 0; else if (!card) kit::Shadow(m.x, m.y + 2.6f * k, side - 6 * k, side - 6 * k, rad * k, 7 * k, dark);
        gfx::Quad q = card ? gfx::Rect(card->x + card->w / 2, card->y + card->h / 2, card->w, card->h) : gfx::Rect(m.x, m.y, side, side);
        const C a(bg), b(bg, spot.colour, spot.k);
        for (int n = 0; n < 4; n++) { q.u[n] = q.x[n] - c.x; q.v[n] = q.y[n] - c.y; q.black[n] = n < 3 ? a.v[n] : 1.f; q.white[n] = n < 3 ? b.v[n] : 1.f; }
        q.mul[3] = alpha; q.mode = gfx::M_FILL; q.rad = card ? card->rad : rad * k; q.thick = spot.r * k; q.soft = std::max(1.f, spot.soft * k);
        gfx::Draw(q);
    }
    /* a cut-out part w x h units with its middle at (x, y); light, at — a slanting light runs over it; add — only brightens; from — the
     * piece of the picture it is: left, top, right, bottom, 0 … 1 */
    void Image(int tex, float x, float y, float w, float h, const Pose &q = {}, float light = 0, float at = 0, bool add = false, const float *from = nullptr) const {
        if (tex < 0 || q.a * alpha <= 0.004f) return;
        gfx::Quad o = gfx::Rect(x, y, w, h);
        for (int n = 0; n < 4; n++) {
            const P v = Screen(Apply({ o.x[n], o.y[n] }, q));
            o.x[n] = v.x; o.y[n] = v.y;
            if (from) { o.u[n] = from[n == 1 || n == 2 ? 2 : 0]; o.v[n] = from[n > 1 ? 3 : 1]; }
        }
        o.mode = gfx::M_IMAGE; o.tex = tex; o.sampler = 0; o.mul[3] = C01(q.a) * alpha;
        if (light > 0.004f) { o.black[0] = C01(at); o.black[3] = C01(light); }
        if (add) Add(o);
        gfx::Draw(o);
    }
    void Shape(int i, const Pose &q, const float *colour, const Fade *fade = nullptr) const {
        if (fields < 0 || q.a * alpha <= 0.004f) return;
        gfx::Quad o = gfx::Rect(48, 48, kCell, kCell);
        for (int n = 0; n < 4; n++) { const P v = Screen(Apply({ o.x[n], o.y[n] }, q)); o.x[n] = v.x; o.y[n] = v.y; }
        const float s = k * sqrtf(std::max(0.01f, fabsf(q.sx * q.sy)));
        o.mode = gfx::M_SHAPE; o.tex = fields; o.sampler = 0; o.soft = 2 * kRange * s; o.rad = q.grow * s;
        for (int n = 0; n < 4; n++) { o.black[n] = n == i ? 1.f : 0.f; o.mul[n] = n < 3 ? colour[n] : alpha * q.a; }
        if (fade) { o.thick = 1; for (int n = 0; n < 4; n++) { o.lx[n] = fade->at[n]; o.white[n] = n < 3 ? fade->to[n] : fade->to[3] * o.mul[3]; } }
        gfx::Draw(o);
    }
    /* a rounded rectangle, a disc: made on the spot, the corners stay round however it is stretched */
    void Round(float x, float y, float hw, float hh, float rad, const Pose &q, const float *colour) const {
        const float w = hw * fabsf(q.sx) * k, h = hh * fabsf(q.sy) * k, c = cosf(q.turn), s = sinf(q.turn), e1 = 1;
        if (w < 0.05f || h < 0.05f || q.a * alpha <= 0.004f) return;
        const P m = Screen(Apply({ x, y }, q));
        gfx::Quad o = gfx::Rect(0, 0, 2 * (w + e1), 2 * (h + e1));
        for (int n = 0; n < 4; n++) {
            const float u = o.x[n], v = o.y[n];
            o.x[n] = m.x + c * u - s * v; o.y[n] = m.y + s * u + c * v;
            o.lx[n] -= e1; o.ly[n] -= e1;
            o.mul[n] = n < 3 ? colour[n] : alpha * q.a;
        }
        o.sw = 2 * w; o.sh = 2 * h; o.mode = gfx::M_IMAGE; o.tex = -1;
        o.rad = std::max(0.02f, std::min({ rad * k * std::min(fabsf(q.sx), fabsf(q.sy)), w, h }));
        gfx::Draw(o);
    }
    void Dot(float x, float y, float r, const Pose &q, const float *colour) const { Round(x, y, r, r, r, q, colour); }
};
inline Pose At(float x, float y, float s = 1, float turn = 0, float a = 1) { Pose q; q.dx = x - 48; q.dy = y - 48; q.sx = q.sy = s; q.turn = turn; q.a = a; return q; }

/* ---- the own icons (ryz_brand.cpp) ---- */
constexpr int OwnShapes(E e) {
    switch (e) {
        case E::Fizz: case E::Player: return 4;
        case E::Prism: return 3;
        case E::Atmos: case E::Sword: case E::Milk: return 2;
        case E::Ryz: case E::Rcu: case E::Leaves: case E::Bulb: return 1;
        default: return 0;
    }
}
float OwnField(E e, int k, P p);
void OwnAct(const Stage &s, float h, float p);
/* the cut-out parts from romfs: how many there are; the dots of one of them, empty — it is not right (any thread); it goes to the video chip */
int OwnFiles();
void OwnRead(int i, std::vector<u8> &px);
void OwnTake(int i, const std::vector<u8> &px);
extern const u32 kOwnBytes;                   /* what these parts take from the pool */

}
