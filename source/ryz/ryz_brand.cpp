/*
 * Ryazhenka Updater — the own icons of the projects (see emblem.hpp). The flat ones are drawn from shapes measured on the originals,
 * the painted ones are cut into parts: romfs:/brand. At rest an icon is what it is on the page of its project.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "base.hpp"
#include "emblem_stage.hpp"
#include <string>

namespace emblem {
namespace {

/* ---- the parts from romfs: s — for a card, l — for the open one ---- */
enum Pic : u8 { RyzS, RyzL, RingS, RingL, Word, RcuS, RcuL, HandS, HandL, SwordS, SwordL, LetterS, LetterL, FrameS, FrameL, Pics };
struct File { const char *name; int w, h; };
constexpr File kFiles[Pics] = {
    { "ryz_s", 113, 84 }, { "ryz_l", 284, 212 }, { "ring_s", 104, 104 }, { "ring_l", 264, 264 }, { "word", 220, 54 }, { "rcu_s", 112, 112 }, { "rcu_l", 264, 264 },
    { "hand_s", 104, 104 }, { "hand_l", 194, 269 }, { "sword_s", 104, 104 }, { "sword_l", 192, 192 }, { "letter_s", 104, 104 }, { "letter_l", 256, 256 }, { "frame_s", 104, 104 }, { "frame_l", 256, 256 },
};
int g_pic[Pics];
bool g_have[Pics];
constexpr u32 Parts() { u32 n = 0; for (auto &f : kFiles) n += (u32)((f.w * 4 + 255) & ~255) * f.h + 512; return n; }

constexpr float kSide = kCell;
void Put(const Stage &s, int id, float x, float y, float w, float h, const Pose &q = {}, float light = 0, float at = 0, bool add = false) { if (g_have[id]) s.Image(g_pic[id], x, y, w, h, q, light, at, add); }
/* a picture over the whole square; half — 1, 2: only the upper left or the lower right half of it, moved by d along the cut */
void Full(const Stage &s, int id, float zoom, float light = 0, float at = 0, int half = 0, float d = 0) {
    if (!g_have[id] || g_pic[id] < 0) return;
    static constexpr P corner[3][4] = { { { 0, 0 }, { kSide, 0 }, { kSide, kSide }, { 0, kSide } }, { { 0, 0 }, { kSide, 0 }, { 0, kSide }, { 0, kSide } }, { { kSide, 0 }, { kSide, kSide }, { 0, kSide }, { 0, kSide } } };
    gfx::Quad o = gfx::Rect(0, 0, 1, 1);
    const float off = half == 1 ? -d : half == 2 ? d : 0;
    for (int n = 0; n < 4; n++) {
        const P c = corner[half][n], v = s.Screen({ c.x + off, c.y - off });
        o.x[n] = v.x; o.y[n] = v.y; o.lx[n] = c.x * s.k; o.ly[n] = c.y * s.k;
        o.u[n] = 0.5f + (c.x / kSide - 0.5f) / zoom; o.v[n] = 0.5f + (c.y / kSide - 0.5f) / zoom;
    }
    o.sw = o.sh = kSide * s.k; o.rad = s.flat ? 0 : kRound * s.k; o.mode = gfx::M_IMAGE; o.tex = g_pic[id]; o.sampler = 0; o.mul[3] = s.alpha;
    if (light > 0.004f) { o.black[0] = C01(at); o.black[3] = C01(light); }
    gfx::Draw(o);
}
/* a round light: r — where it ends */
void Glow(const Stage &s, float x, float y, float r, const C &c, float a, const Pose &q = {}) {
    if (a * s.alpha <= 0.004f) return;
    const P m = s.Screen(Apply({ x, y }, q));
    const float h = r * s.k * 0.5f;
    gfx::Quad o = gfx::Rect(m.x, m.y, 4 * h, 4 * h);
    for (int n = 0; n < 4; n++) { o.lx[n] -= h; o.ly[n] -= h; }
    o.sw = o.sh = 2 * h; o.rad = h; o.soft = h; o.mode = gfx::M_SHADOW;
    for (int i = 0; i < 3; i++) o.mul[i] = c.v[i];
    o.mul[3] = C01(a) * s.alpha;
    Add(o);
    gfx::Draw(o);
}
/* a rainbow ring along the edge of the square, grown by `grow`; soft — its light around */
void Neon(const Stage &s, float rad, float grow, float thick, float soft, float a, float turn) {
    if (a * s.alpha <= 0.004f) return;
    const P m = s.Screen({ 48, 48 });
    const float h = (48 + grow) * s.k, e = soft > 0 ? 3 * soft * s.k : 1;
    gfx::Quad o = gfx::Rect(m.x, m.y, 2 * (h + e), 2 * (h + e));
    for (int n = 0; n < 4; n++) { o.lx[n] -= e; o.ly[n] -= e; }
    o.sw = o.sh = 2 * h; o.rad = std::max(0.f, rad + grow - thick) * s.k; o.thick = thick * s.k; o.soft = soft * s.k; o.mode = gfx::M_WHEEL;
    o.black[0] = turn - floorf(turn); o.black[3] = 1; o.mul[3] = C01(a) * s.alpha;
    gfx::Draw(o);
}
/* letters w units wide with their middle at (x, y) */
void Say(const Stage &s, const char *t, float x, float y, float w, const C &c, float a = 1) {
    const int size = (int)lrintf(w * s.k0 * 40 / std::max(1.f, kit::LineW(t, 40)));
    if (size < 8) return;
    const gfx::Xform keep = gfx::XformNow();
    const P m = s.Screen({ x, y });
    const float ink[4] = { c.v[0], c.v[1], c.v[2], a * s.alpha }, off = size * 0.018f;
    gfx::XformScale(s.k / s.k0, m.x, m.y);
    for (int i = -1; i < 2; i += 2) kit::Line(t, size, m.x + i * off, m.y + size * 0.355f, ink, 1);
    gfx::XformSet(keep);
}
/* the fade that keeps its direction on the screen however the part is turned: across `len` units around the middle of the part */
Fade Slope(const Pose &q, P mid, float dx, float dy, float len, const C &to) {
    static constexpr P corner[4] = { { 0, 0 }, { kCell, 0 }, { kCell, kCell }, { 0, kCell } };
    const P m = Apply(mid, q);
    Fade f{ { to.v[0], to.v[1], to.v[2], 1 }, {} };
    for (int n = 0; n < 4; n++) { const P v = Apply(corner[n], q); f.at[n] = 0.5f + ((v.x - m.x) * dx + (v.y - m.y) * dy) / len; }
    return f;
}

/* ---- the mark of Atmosphère: two shapes with curved sides, from its own drawing ---- */
struct Bez { float x1, y1, x2, y2, x, y; bool line; };
constexpr float kAtmos = 0.42f;               /* units in a point of that drawing */
std::vector<P> Outline(P at, const Bez *b, int n) {
    std::vector<P> o;
    auto put = [&](float x, float y) { o.push_back({ 48 + (x - 86) * kAtmos, 48 + (y - 67.7f) * kAtmos }); };
    for (int i = 0; i < n; i++) {
        const Bez &c = b[i];
        for (int k = 1; !c.line && k < 12; k++) {
            const float t = k / 12.f, u = 1 - t;
            put(u * u * u * at.x + 3 * u * u * t * c.x1 + 3 * u * t * t * c.x2 + t * t * t * c.x, u * u * u * at.y + 3 * u * u * t * c.y1 + 3 * u * t * t * c.y2 + t * t * t * c.y);
        }
        put(c.x, c.y);
        at = { c.x, c.y };
    }
    return o;
}
const std::vector<P> &Atmos(int k) {
    static const Bez white[] = {
        { 131.5f, 119.28f, 110.16f, 97.92f, 86, 83.92f, false }, { 63.71f, 71, 40, 69.97f, 22.47f, 68.33f, false }, { 0, 0, 0, 0, 70.27f, 7.73f, true }, { 77.1f, -0.92f, 89.67f, -2.42f, 98.36f, 4.37f, false },
        { 99.61f, 5.36f, 100.74f, 6.48f, 101.73f, 7.73f, false }, { 0, 0, 0, 0, 169.15f, 93.2f, true }, { 171.99f, 96.82f, 171.99f, 101.9f, 169.15f, 105.51f, false }, { 0, 0, 0, 0, 148.48f, 131.72f, true }, { 146.59f, 134.1f, 143.79f, 135.43f, 140.89f, 135.51f, false } };
    static const Bez blue[] = {
        { 107.83f, 124.76f, 97.09f, 123.26f, 86, 123.26f, false }, { 73.08f, 123.26f, 60.63f, 125.3f, 48.96f, 129.07f, false }, { 43.73f, 130.76f, 38.66f, 132.79f, 33.77f, 135.15f, false }, { 30, 136.1f, 25.94f, 134.78f, 23.47f, 131.64f, false },
        { 0, 0, 0, 0, 2.85f, 105.51f, true }, { 0, 101.9f, 0, 96.82f, 2.85f, 93.2f, false }, { 0, 0, 0, 0, 23.14f, 67.49f, true }, { 23.43f, 67.48f, 23.71f, 67.48f, 24, 67.48f, false }, { 74.56f, 67.48f, 118.72f, 94.76f, 142.46f, 135.35f, false },
        { 141.17f, 135.59f, 139.84f, 135.58f, 138.54f, 135.3f, false }, { 132.01f, 132.13f, 125.15f, 129.53f, 118.03f, 127.57f, false } };
    static const std::vector<P> a = Outline({ 140.89f, 135.51f }, white, 9), b = Outline({ 118.03f, 127.57f }, blue, 11);
    return k ? b : a;
}

}  // namespace

const u32 kOwnBytes = Parts();

bool OwnMake() {
    for (int i = 0; i < Pics; i++) {
        if (g_have[i]) continue;
        const File &f = kFiles[i];
        g_have[i] = true; g_pic[i] = -1;
        const base::Blob b = base::ReadFile((std::string("romfs:/brand/") + f.name + ".png").c_str());
        std::vector<u8> px; int w = 0, h = 0;
        if (kit::Decode(b, px, w, h) && w == f.w && h == f.h) { g_pic[i] = gfx::PoolCreate(w, h); if (g_pic[i] >= 0) gfx::UpdateRgba(g_pic[i], px.data()); }
        else base::Log("brand: no %s (%d bytes, %d x %d)", f.name, (int)b.size(), w, h);
        return true;
    }
    return false;
}

float OwnField(E e, int k, P p) {
    switch (e) {
        case E::Ryz: { static const P v[3] = { { 34.5f, 50 }, { 61.5f, 50 }, { 48, 16 } }; return Or({ Disc(p, 48, 59, 16), Poly(p, v, 0.8f) }); }        /* a drop */
        case E::Atmos: { const auto &v = Atmos(k); return PolyN(p, v.data(), (int)v.size(), 0); }
        case E::Rcu: return Star(p, 48, 48, 40, 9, 4, 1.2f);          /* a spark */
        case E::Sword:
            if (k) { const float x = (p.x - 48) / 47; return (fabsf(p.y - 48) - 4.2f * std::max(0.f, 1 - x * x)) * 0.98f; }        /* the trace of a cut */
            return Star(p, 48, 48, 42, 7, 4, 0.8f);
        case E::Fizz: {
            static const P sun = { 48, 47.5f };
            if (!k) { P v[7]; for (int i = 0; i < 7; i++) { const float a = kPi + i * kTau / 7; v[i] = { sun.x + 39.1f * sinf(a), sun.y - 39.1f * cosf(a) }; } return PolyN(p, v, 7, 0); }
            static const P hill[8] = { { 13.1f, 53.75f }, { 31.9f, 43.4f }, { 40.4f, 41.6f }, { 48.75f, 44 }, { 62.25f, 53.5f }, { 78.75f, 71.9f }, { 48, 86.6f }, { 17.25f, 71.9f } };
            if (k == 1) return Poly(p, hill, 0);
            static const P end[6] = { { 25.6f, 36.44f }, { 21.9f, 36.44f }, { 17.8f, 40.6f }, { 17.8f, 55.4f }, { 21.9f, 59.56f }, { 25.6f, 59.56f } };      /* the left Joy-Con of a console lying flat around (48, 48) */
            return Poly(k == 2 ? p : P{ 96 - p.x, p.y }, end, 0);
        }
        case E::Bulb: return Or({ Disc(p, 48, 36.4f, 26.1f), Box(p, 48.1f, 60, 14.8f, 10.5f, 2) });
        case E::Player: {
            if (k == 3) { static const P v[3] = { { 41.7f, 38.6f }, { 41.7f, 57.4f }, { 57.2f, 48 } }; return Poly(p, v, 1.9f); }
            return std::max({ Box(p, 48, 48, 48, 48, kRound), p.x - 48, p.y - 48, k ? Disc(p, 48, 48, k == 1 ? 41.6f : 34.1f) : -1e9f });
        }
        case E::Prism: {
            static const P all[5] = { { 18.75f, 66.75f }, { 36, 25.5f }, { 59.25f, 25.5f }, { 77.25f, 66.75f }, { 48, 81.75f } }, left[3] = { { 36, 25.5f }, { 48, 81.75f }, { 18.75f, 66.75f } }, right[3] = { { 59.25f, 25.5f }, { 77.25f, 66.75f }, { 48, 81.75f } };
            return !k ? Poly(p, all, 0) : Poly(p, k == 1 ? left : right, 0);
        }
        case E::Leaves: { static const P v[5] = { { 32.6f, 5.3f }, { 63.4f, 5.3f }, { 63.4f, 29.7f }, { 48, 45.4f }, { 32.6f, 29.7f } }; return Poly(p, v, 0); }
        case E::Milk: {
            if (k) return Cut(std::max(Oval(p, 48.2f, 23.3f, 23, 10.2f), 23.3f - p.y), Oval(p, 48.2f, 23.3f, 19, 5.6f));      /* the rim */
            static const P v[4] = { { 30.6f, 23.7f }, { 65.8f, 23.7f }, { 62.3f, 72.4f }, { 34.3f, 72.4f } };
            return Poly(p, v, 0.5f);
        }
        default: return 1e9f;
    }
}

/* everything is at rest without h and p; lit — how much the focus has filled the card: the icon stays a little alive with it */
void OwnAct(const Stage &s, float h, float p) {
    const float lit = s.lit;
    const bool big = s.k0 > 1.6f && !s.flat;  /* the open card */
    switch (s.e) {
        case E::Ryz: {                        /* the mountain comes out of its neon frame, a drop falls; pressed — it jumps and splashes */
            const float run = std::max(Hump(h, 0, 0.94f), Hump(p, 0, 0.66f)), base = big ? 1.f : 1.16f, dy = big ? -10.7f : -1.f;
            const float jump = Hump(p, 0.10f, 0.50f), sit = Hump(p, 0, 0.18f) + 0.8f * Hump(p, 0.46f, 0.68f), hit = Hump(h, 0.55f, 0.80f);
            s.Chip(9, 0x000000);
            Pose f; f.a = 1 - 0.45f * run;
            Put(s, big ? RingL : RingS, 48, 48, 106.2f, 106.2f, f);
            Neon(s, 9, 0, 1.5f, 0, run, 0.9f * Ramp(h, 0, 0.94f) + Ramp(p, 0, 0.66f));
            Neon(s, 9, 0, 1.5f, 3.2f, 0.9f * run, 0.9f * Ramp(h, 0, 0.94f) + Ramp(p, 0, 0.66f));
            if (const float t = Fast(p, 0.02f, 0.5f); p >= 0 && t < 1) Neon(s, 9, 16 * t, 1.6f, 0, 0.8f * (1 - t), 0.3f);       /* a wave goes away from the frame */
            if (big) Put(s, Word, 48, 72.6f, 62.1f, 15.2f);
            Pose m; m.py = 48 + dy + 27;
            const float pop = base * (1 + (big ? 0.05f : 0.17f) * lit + 0.05f * Hump(h, 0.02f, 0.40f));
            m.sx = pop * (1 + 0.11f * sit - 0.05f * jump + 0.025f * hit); m.sy = pop * (1 - 0.17f * sit + 0.07f * jump - 0.03f * hit); m.dy = -10 * jump;
            const float white[3] = { 1, 1, 1 }, size = (big ? 1.f : 1.5f) * 0.062f;
            auto drop = [&](float x, float y, float k, float a, float turn = 0) { Pose q = At(x, y, k * size, turn, a); s.Shape(0, q, white); };
            /* the splash comes from behind the mountain: white on white is not seen */
            static constexpr float fly[6][3] = { { -30, -46, 1.2f }, { -17, -62, 1.6f }, { -4, -70, 1.1f }, { 9, -66, 1.5f }, { 22, -56, 1.2f }, { 34, -40, 1.0f } };
            for (auto &v : fly) if (const float t = (p - 0.16f) / 0.56f; t > 0 && t < 1) {
                const float vy = v[1] + 124 * t;
                drop(48 + v[0] * t * 1.35f, 30 + dy + v[1] * t + 62 * t * t, v[2] * (big ? 1.6f : 1.35f), 1 - Ramp(t, 0.72f, 1), atan2f(-v[0] * 1.35f, vy));
            }
            Put(s, big ? RyzL : RyzS, 48, 48 + dy, 80.2f, 59.9f, m, 0.75f * Hump(h, 0.10f, 0.72f), Ramp(h, 0.08f, 0.74f));
            const P tip = Apply({ 54.8f, 48 + dy + 5.4f }, m), low = Apply({ 54.9f, 48 + dy + 8.4f }, m);
            const float fall = C01((h - 0.34f) / 0.20f), grow = h < 0 ? 1.f : h < 0.54f ? 1 - fall : Ramp(h, 0.66f, 0.92f);
            if (h >= 0.34f && h < 0.60f) drop(low.x, low.y + (big ? 6.f : 9.f) * fall * fall, 1.1f, 1 - C01((h - 0.52f) / 0.08f));
            else if (p < 0 || p > 0.6f) drop(Mix(tip.x, low.x, grow), Mix(tip.y, low.y, grow), grow, 1);
            for (int i = 0; i < 2; i++) if (const float t = (h - 0.54f) / 0.26f; t > 0 && t < 1) drop(low.x + (i ? 1 : -1) * 9 * t, low.y + 8 - 11 * t + 13 * t * t, 0.6f, 1 - t);
            break;
        }
        case E::Atmos: {                      /* the halves breathe apart and close; pressed — it bounces */
            const float sit = Hump(p, 0, 0.18f) + 0.6f * Hump(p, 0.44f, 0.66f), jump = Hump(p, 0.10f, 0.48f);
            s.Chip(kRound, 0x373A4D, { 0x6B72A8, 48, 60, 24, 34, 0.35f * lit + 0.5f * Hump(h, 0, 0.9f) });
            Pose w, b; w.py = b.py = 72; w.sx = b.sx = 1 + 0.05f * lit + 0.10f * sit; w.sy = b.sy = 1 + 0.05f * lit - 0.15f * sit; w.dy = b.dy = -9 * jump;
            w.dy -= 5.5f * Hump(h, 0.02f, 0.62f); b.turn = -0.13f * Hump(h, 0.06f, 0.70f); b.dx = -2.5f * Hump(h, 0.06f, 0.70f); b.dy += 1.5f * Hump(h, 0.06f, 0.70f);
            const C ice(0x9FC1DB), deep(0x554BBA);
            const Fade a = Down(ice, 53.7f, 87), c = Down(deep, 48, 79.5f);
            s.Shape(0, w, C(0xFFFFFF), &a);
            s.Shape(1, b, C(0x90B9D9), &c);
            break;
        }
        case E::Sword: {                      /* a glint runs down the blade; pressed — it cuts the picture in two */
            const int id = big ? SwordL : SwordS;
            const float zoom = 1 + 0.05f * lit + 0.05f * Hump(h, 0, 0.6f), cut = Hump(p, 0.10f, 0.62f);
            s.Chip(kRound, 0x3A1A0C);
            if (cut > 0.002f) { Full(s, id, zoom, 0, 0, 1, 3.4f * cut); Full(s, id, zoom, 0, 0, 2, 3.4f * cut); }
            else Full(s, id, zoom, 0.40f * Hump(h, 0.05f, 0.70f), Ramp(h, 0.05f, 0.70f));
            if (const float t = Ramp(h, 0.10f, 0.62f), a = Hump(h, 0.08f, 0.66f); a > 0) { const P at{ 34 + 46 * t, 35 + 53 * t }; Glow(s, at.x, at.y, 22, 0xBFE6FF, 0.75f * a); Glow(s, at.x, at.y, 9, 0xFFFFFF, a); }
            if (const float a = Hump(h, 0.50f, 0.90f); a > 0) s.Shape(0, At(80, 87, 0.20f + 0.16f * a, 0.5f * h, a), C(0xFFFFFF));
            if (p >= 0 && p < 0.34f) {
                const float t = Fast(p, 0, 0.13f), a = 1 - Ramp(p, 0.12f, 0.34f);
                Pose q; q.turn = 2.356f; q.sx = 1.46f * t; q.sy = 1.3f * a; q.a = a;
                Glow(s, 48, 48, 60, 0xFFD9A0, 0.55f * a);
                s.Shape(1, q, C(0xFFFFFF));
            }
            break;
        }
        case E::Rcu: {                        /* the star makes one turn like a coin and flashes; pressed — a burst of sparks */
            const float turn = kTau * Smooth(C01((h - 0.02f) / 0.66f)), c = h < 0 ? 1.f : cosf(turn), wide = c < 0 ? std::min(c, -0.05f) : std::max(c, 0.05f);
            const float flash = std::max(Hump(h, 0.48f, 0.92f), Hump(p, 0, 0.40f));
            s.Chip(kRound, 0x040102, { 0x9A2A08, 48, 47, 16, 38, 0.30f + 0.35f * lit + 0.5f * flash });
            Pose q; const float size = 0.93f + 0.07f * lit - 0.14f * Hump(p, 0, 0.16f) + 0.13f * Hump(p, 0.12f, 0.46f);
            q.sx = size * wide; q.sy = size * (1 + 0.03f * Hump(h, 0.02f, 0.66f)); q.turn = 0.10f * Wob(p, 3, 5);
            Put(s, big ? RcuL : RcuS, 48, 48.6f, 94, 94, q, 0.55f * Hump(h, 0.62f, 0.95f), Ramp(h, 0.60f, 0.95f));
            const float edge = h < 0 ? 0 : powf(1 - fabsf(c), 3) * 0.8f;
            q.a = edge + 0.75f * Hump(p, 0, 0.34f);
            Put(s, big ? RcuL : RcuS, 48, 48.6f, 94, 94, q, 0, 0, true);
            for (int i = 0; i < 9; i++) if (const float t = (p - 0.05f - 0.012f * (i * 5 % 9)) / 0.52f; t > 0 && t < 1) {
                const float a = i * kTau / 9 + 0.35f, r = Mix(16.f, i & 1 ? 47.f : 58.f, 1 - (1 - t) * (1 - t));
                s.Shape(0, At(48 + r * sinf(a), 47 - r * cosf(a), (0.20f + 0.06f * (i % 3)) * (1 - t * t), a, 1), C(i % 3 ? 0xFFB24D : 0xFFFFFF));
            }
            break;
        }
        case E::Hand: {                       /* the current runs through the joints up to the fingers; pressed — all of it lights up */
            static constexpr struct { float x, y, t, r; u32 c; } node[] = {      /* on the poster, points */
                { 272, 532, 0.02f, 30, 0xFFB030 }, { 371, 674, 0.00f, 30, 0xFFB030 }, { 354, 597, 0.06f, 30, 0xFFB030 }, { 490, 550, 0.10f, 26, 0xFF6A20 }, { 308, 441, 0.12f, 30, 0xFFB030 }, { 452, 478, 0.14f, 32, 0xFFC040 },
                { 302, 305, 0.24f, 34, 0xFFC040 }, { 397, 272, 0.22f, 34, 0xFFC040 }, { 509, 294, 0.26f, 34, 0xFFC040 }, { 199, 232, 0.30f, 58, 0xFF4030 }, { 294, 165, 0.36f, 60, 0xFF9020 }, { 392, 112, 0.42f, 66, 0xFFB040 }, { 508, 155, 0.48f, 60, 0xFF9020 },
                { 690, 385, 0.54f, 56, 0xFFD070 }, { 200, 640, 0.40f, 70, 0x20C8D8 } };
            const float zoom = 1 + 0.05f * lit + 0.09f * Hump(p, 0, 0.36f);
            Pose q;
            if (big) {                        /* the whole poster turns a little */
                const float w = 72.2f, sway = Wob(h, 1.1f, 2.4f);
                q.sx = zoom * (1 - 0.10f * fabsf(sway)); q.sy = zoom; q.turn = 0.035f * sway;
                Put(s, HandL, 48, 48, w * 1.06f, 106, q, 0.35f * Hump(h, 0.3f, 0.95f), Ramp(h, 0.3f, 0.95f));
            } else { s.Chip(kRound, 0x07040A); Full(s, HandS, zoom, 0.30f * Hump(h, 0.35f, 0.95f), Ramp(h, 0.35f, 0.95f)); q.sx = q.sy = zoom; }
            for (auto &n : node) {
                const bool tip = n.r > 50;
                const float a = 0.95f * Hump(h, n.t, n.t + 0.30f) + (tip ? 0.45f * Hump(h, n.t + 0.10f, 0.95f) : 0.f) + 1.1f * Hump(p, 0, tip ? 0.55f : 0.34f);
                const float x = big ? 48 + (n.x - 410) / 820 * 76.5f : (n.x - 75) / 690 * kSide, y = big ? 48 + (n.y - 567.5f) / 1135 * 106 : (n.y - 45) / 690 * kSide, k = big ? 0.0934f : 0.139f;
                Glow(s, x, y, n.r * k * 2.3f, n.c, 0.8f * a, q);
                Glow(s, x, y, n.r * k * 0.9f, 0xFFF4D8, 0.9f * a, q);
            }
            break;
        }
        case E::Fizz: {                       /* the console rocks on the hill, the sun gets warmer; pressed — the evening comes and goes */
            s.Chip(kRound, 0xF4F4F4);
            const float dusk = Hump(p, 0.02f, 0.72f), warm = Hump(h, 0.05f, 0.92f);
            Pose sun, con; sun.py = con.py = 48;
            sun.sx = sun.sy = 1 + 0.04f * warm + 0.02f * lit;
            con.dx = 11.06f + 2 * Wob(h, 1.2f, 3); con.dy = -8.1f - 2.5f * Hump(h, 0, 0.45f) - 8 * Hump(p, 0.04f, 0.42f); con.turn = -0.1037f + 0.17f * Wob(h, 1.6f, 2.8f) - 0.25f * Hump(p, 0.04f, 0.46f);
            con.sx = con.sy = 1 + 0.03f * lit;
            const C day(C(0xFECE7A, 0xFF8A3C, 0.75f * warm)), night(0x4A4FB5);
            float c[3]; for (int i = 0; i < 3; i++) c[i] = Mix(day.v[i], night.v[i], dusk);
            s.Shape(0, sun, c);
            s.Shape(2, con, C(0x00C9D1));
            s.Shape(3, con, C(0xFF073B));
            s.Round(48, 48, 22.4f, 11.56f, 0.1f, con, C(0x363636));
            s.Shape(1, sun, C(0x879FCB, 0x3E4F8F, dusk));
            break;
        }
        case E::Bulb: {                       /* it blinks and lights up; pressed — the light bursts out of it */
            static constexpr float blink[] = { 0, 1, 0.15f, 0.9f, 0.3f, 1, 1 };
            const float at = C01(h / 0.36f) * 5.99f, on = h < 0 ? 0 : Mix(blink[(int)at], blink[std::min(6, (int)at + 1)], at - floorf(at)) * (1 - Ramp(h, 0.70f, 0.95f));
            const float light = std::max({ on, 0.35f * lit, Hump(p, 0, 0.60f) }), out = Fast(p, 0, 0.34f);
            s.Chip(kRound, 0x5D4F4E, { 0xFFD65A, 48, 36, 18, 40, 0.75f * light });
            Pose q; q.py = 70; q.sx = q.sy = 1 + 0.02f * lit - 0.07f * Hump(p, 0, 0.16f) + 0.06f * Hump(p, 0.12f, 0.40f); q.turn = 0.05f * Wob(h, 2.4f, 4);
            for (int i = -3; i < 4; i++) {
                const float a = i * 0.60f, r0 = 29 + 5 * (p >= 0 ? out : 0), len = 1.6f + 2.2f * std::max(on, Hump(p, 0, 0.5f));
                Pose y = q; y.a = C01(1.2f * std::max(on, Hump(p, 0, 0.6f)));
                const P m = Apply({ 48 + (r0 + len) * sinf(a), 36.4f - (r0 + len) * cosf(a) }, q);
                Pose z = At(m.x, m.y, 1, a + q.turn, y.a);
                s.Round(48, 48, 1.3f, len, 1.3f, z, C(0xFFE28A));
            }
            s.Round(48.2f, 74.3f, 11.8f, 3.6f, 1.2f, q, C(0xEEEEEE));
            s.Round(47.9f, 81.2f, 7.8f, 3.3f, 2.2f, q, C(0xDCDCDA));
            const C low(0xFAA313, 0xFFD24A, light);
            const Fade f = Down(low, 14, 70);
            s.Shape(0, q, C(0xFFC812, 0xFFF0B0, 0.85f * light), &f);
            const P w = Apply({ 48.3f, 37.4f }, q);
            Say(s, "Edizon", w.x, w.y, 37.9f, 0xFFFFFF);
            break;
        }
        case E::Player: {                     /* the sound moves; pressed — pause and on again */
            const C navy(0x1E2F3F), paper(0xFDFDFD);
            static constexpr u32 blue[3] = { 0x11B4F5, 0x10A9EC, 0x1095E0 }, red[3] = { 0xFE4237, 0xE42E20, 0xD32918 };
            s.Chip(kRound, 0x1E2F3F);
            Pose half; half.turn = kPi;
            for (int i = 0; i < 3; i++) { s.Shape(i, {}, C(blue[i])); s.Shape(i, half, C(red[i])); }
            const float env = std::max(Hump(h, 0, 0.95f), 0.8f * Hump(p, 0.05f, 0.7f)), t = std::max(h, p);
            static constexpr float bar[12][2] = { { 1.5f, 1.5f }, { 4.7f, -2.25f }, { 8.44f, 6.4f }, { 12.2f, -16.1f }, { 16.1f, 21.75f }, { 19.9f, -12.75f }, { 75.9f, 12.4f }, { 79.9f, -22.1f }, { 83.8f, 15.75f }, { 87.6f, -6.75f }, { 91.1f, 1.5f }, { 94.4f, -2.25f } };
            static constexpr u32 own[12] = { 0x11B4F5, 0, 0x10A9EC, 0, 0x1095E0, 0, 0, 0xD32918, 0, 0xE62F1F, 0, 0xFE4237 };
            for (int i = 0; i < 12; i++) {    /* a bar of one side goes into the other: down from the line or up */
                const float len = bar[i][1] * (1 + env * (0.42f * sinf(kTau * 3.1f * t + i * 1.9f) + 0.16f * sinf(kTau * 5.3f * t + i))), lo = len > 0 ? 45.f : 48 + len, hi = len > 0 ? 48 + len : 51.f, w = i == 0 || i == 11 ? 1.5f : 1.85f;
                s.Round(bar[i][0], (lo + hi) / 2, w, (hi - lo) / 2, w, {}, own[i] ? C(own[i]).v : navy.v);
            }
            if (const float w = Fast(p, 0, 0.5f); p >= 0 && w < 1) { Pose q; q.a = 0.40f * (1 - w); s.Dot(48, 48, 26 + 19 * w, q, paper); }
            Pose q; q.sx = q.sy = 1 + 0.05f * Hump(h, 0.05f, 0.4f) + 0.04f * Hump(h, 0.45f, 0.8f) - 0.08f * Hump(p, 0, 0.2f) + 0.03f * lit;
            s.Dot(48, 48, 26, q, paper); s.Dot(48, 48, 18.75f, q, navy);
            const float pause = Ramp(p, 0.02f, 0.14f) * (1 - Ramp(p, 0.42f, 0.56f));
            Pose play = q; play.sx *= 1 - 0.9f * pause; play.sy = play.sx; play.a = 1 - pause;
            s.Shape(3, play, paper);
            if (pause > 0) for (int i = -1; i < 2; i += 2) { Pose z = q; z.a = pause; s.Round(48 + i * 5.2f, 48, 2.7f, 9.4f * pause, 1.4f, z, paper); }
            break;
        }
        case E::Prism: {                      /* its pixels are put in again, the light comes out in colours; pressed — it turns around */
            s.Chip(kRound, 0x191919, { 0x1C3F66, 48, 54, 20, 36, 0.5f * lit + 0.4f * Hump(h, 0, 0.9f) });
            const float c = p < 0 ? 1.f : cosf(kTau * Smooth(C01(p / 0.62f))), rays = Hump(h, 0.22f, 0.95f);
            static constexpr u32 light[4] = { 0xFF5C5C, 0xFFC93C, 0x4FD68A, 0x5CA8FF };
            for (int i = 0; i < 4; i++) { Pose r = At(70 + 13 * Ramp(h, 0.22f, 0.5f), 49 + 6.6f * i, 1, 0.10f + 0.16f * (i - 1.5f), 0.9f * rays); s.Round(48, 48, 13 * Ramp(h, 0.22f, 0.5f) + 0.1f, 1.7f, 1.7f, r, C(light[i])); }
            Pose q; q.sx = (c < 0 ? std::min(c, -0.06f) : std::max(c, 0.06f)) * (1 + 0.04f * lit); q.sy = 1 + 0.04f * lit + 0.04f * Hump(p, 0, 0.6f); q.py = 53;
            s.Shape(0, q, C(0x2783DE)); s.Shape(1, q, C(0x5E9FE8)); s.Shape(2, q, C(0x125EAA));
            auto pixel = [&](float x, float y, float r, float rad, u32 colour, float from) {
                const float k = h < 0 ? 1 : (1 - Ramp(h, 0, 0.10f)) + std::max(0.f, Back(h, from, from + 0.24f)) * (h > from ? 1 : 0);
                const P m = Apply({ x, y }, q); Pose z = At(m.x, m.y - 8 * (h > from ? 1 - Fast(h, from, from + 0.2f) : 0), k); z.sx *= q.sx; z.sy *= q.sy;
                s.Round(48, 48, r, r, rad, z, C(colour));
            };
            pixel(47.25f, 42.75f, 6.75f, 1.5f, 0xFFFFFF, 0.12f); pixel(58.5f, 54, 4.5f, 0.75f, 0x72BC8F, 0.26f);
            break;
        }
        case E::Leaves: {                     /* the pad goes a quarter further; pressed — its buttons go down one after another */
            s.Chip(kRound, 0xFFFFFF);
            for (int n = 0; n < 4; n++) {
                const float push = Hump(p, 0.10f * n, 0.10f * n + 0.26f), a = -0.2269f + n * kPi / 2 + (h < 0 ? 0 : kPi / 2 * Back(h, 0.06f, 0.62f)), out = 3 * Hump(h, 0, 0.62f) - 3.2f * push + 0.6f * lit;
                Pose q; q.px = 48; q.py = 48.2f; q.turn = a; q.dx = out * sinf(a); q.dy = -out * cosf(a); q.sx = q.sy = 0.96f;
                const C lo(0x437B8D), in(0x76B5C7);
                const Fade f = Slope(q, { 48, 24 }, 0.25f, 0.97f, 44, lo), g = Slope(q, { 48, 24 }, 0.25f, 0.97f, 36, in);
                s.Shape(0, q, C(0x5389A8), &f);
                q.grow = -3.25f;
                s.Shape(0, q, C(0xA9DBE8, 0xFFFFFF, 0.8f * push), &g);
            }
            break;
        }
        case E::Milk: {                       /* the glass is filled, the answer is typed; pressed — it splashes */
            s.Chip(kRound, 0x2F1C4A, { 0x7C3AED, 104, 104, 46, 76, 1 });
            const C white(0xFFFFFF), glass(0xF3F0F8);
            static constexpr float ball[3][4] = { { 28.1f, 28.7f, 8.3f, 0.15f }, { 72.4f, 23.3f, 6, 0.17f }, { 73.9f, 75.8f, 9.8f, 0.14f } };
            for (int i = 0; i < 3; i++) { Pose q; q.a = ball[i][3]; q.dy = -5 * Hump(h, 0.08f * i, 0.8f) - 6 * Hump(p, 0.05f * i, 0.6f); s.Dot(ball[i][0], ball[i][1], ball[i][2], q, white); }
            Pose q; q.py = 72; q.sx = 1 + 0.06f * Hump(p, 0, 0.18f); q.sy = 1 - 0.10f * Hump(p, 0, 0.18f) + 0.05f * Hump(p, 0.14f, 0.42f); q.turn = 0.04f * Wob(h, 2, 4);
            Pose rim = q; rim.a = 0.45f; s.Shape(1, rim, white);
            const float level = h < 0 ? 20.f : Mix(73.f, 20.f, Ramp(h, 0.05f, 0.62f)) + 1.2f * sinf(kTau * 3 * h) * Hump(h, 0.05f, 0.7f);
            Pose cup = q; cup.a = 0.30f;
            const Fade f = Down(glass, level - 0.5f, level + 0.5f, 0.94f / 0.30f);
            s.Shape(0, cup, glass, &f);
            for (int i = 0; i < 2; i++) {
                const float w = (i ? 21.f : 22.5f) * (h < 0 ? 1 : Ramp(h, 0.40f + 0.16f * i, 0.66f + 0.16f * i)), x = i ? 36.f : 34.5f, y = (i ? 53.2f : 42.f) + q.dy;
                Pose l = q; l.a = 0.40f; if (w > 0.2f) s.Round(x + w, y, w, 1.9f, 0.4f, l, C(0x8B5CF6));
            }
            for (int i = 0; i < 4; i++) if (const float t = (h - 0.10f - 0.09f * i) / 0.42f; t > 0 && t < 1) { Pose b; b.a = 0.8f * Hump(t, 0, 1); s.Dot(41 + 4.6f * (i * 3 % 4), 68 - 34 * t, 1.5f, b, white); }
            for (int i = 0; i < 6; i++) if (const float t = (p - 0.10f) / 0.56f; t > 0 && t < 1) { Pose b; b.a = 1 - Ramp(t, 0.7f, 1); s.Dot(48 + (i - 2.5f) * 13 * t, 24 - (34 + 9 * (i * 2 % 3)) * t + 58 * t * t, 2.2f - 0.4f * (i % 3), b, white); }
            if (big) Say(s, "RYAZHA AI", 48, 86.6f, 55, 0xFFFFFF);
            break;
        }
        case E::Letter: {                     /* the neon sign is switched on; pressed — its light goes away in a ring */
            static constexpr float blink[] = { 1, 0.15f, 0.9f, 0.25f, 0.5f, 1, 1 };
            const float at = C01(h / 0.40f) * 5.99f, on = h < 0 ? 1 : Mix(blink[(int)at], blink[std::min(6, (int)at + 1)], at - floorf(at)), size = 113;
            const float over = std::max(Hump(h, 0.38f, 0.92f), Hump(p, 0, 0.5f));
            s.Chip(kRound, 0x120A05, { 0x6A2E08, 48, 48, 22, 40, 0.25f + 0.30f * lit + 0.45f * over });
            Pose f; f.a = on;
            Put(s, big ? FrameL : FrameS, 48, 48, size, size, f);
            f.a = 0.7f * over; Put(s, big ? FrameL : FrameS, 48, 48, size, size, f, 0, 0, true);
            if (const float t = Fast(p, 0.04f, 0.52f); p >= 0 && t < 1) { Pose g; g.sx = g.sy = 1 + 0.42f * t; g.a = 0.9f * (1 - t); Put(s, big ? FrameL : FrameS, 48, 48, size, size, g, 0, 0, true); }
            Pose q; q.py = 72; q.sx = 1 + 0.04f * lit + 0.10f * Hump(p, 0, 0.18f); q.sy = 1 + 0.04f * lit - 0.14f * Hump(p, 0, 0.18f) + 0.08f * Hump(p, 0.14f, 0.44f);
            q.dy = -5 * Hump(h, 0.36f, 0.72f) - 8 * Hump(p, 0.12f, 0.46f);
            Put(s, big ? LetterL : LetterS, 48, 48, size, size, q, 0.5f * Hump(h, 0.45f, 0.95f), Ramp(h, 0.45f, 0.95f));
            break;
        }
        default: break;
    }
}

}
