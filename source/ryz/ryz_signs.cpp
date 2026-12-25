/*
 * Ryazhenka Updater — the signs of the header and the pictures of the console (see signs.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "signs.hpp"
#include "gfx.hpp"
#include "base.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace signs {
namespace {

/* the middle of a cell is (0, 0), y down; every size is even, so the middle is a whole point */
struct Size { u8 w, h; };
constexpr Size kSign{ 36, 24 }, kJoy{ 18, 38 }, kBox{ 60, 38 }, kLite{ 76, 34 };
constexpr Size SizeOf(S s) { return s < S::LeftRim ? kSign : s < S::BoxRim ? kJoy : s < S::LiteRim ? kBox : kLite; }

bool Rect(float x, float y, float x0, float y0, float x1, float y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
bool Disc(float x, float y, float cx, float cy, float r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }
/* a rectangle with corners r; left, right — which sides have them */
bool Round(float x, float y, float x0, float y0, float x1, float y1, float r, bool left = true, bool right = true) {
    if (!Rect(x, y, x0, y0, x1, y1)) return false;
    const float dx = std::max(left ? x0 + r - x : 0.f, right ? x - x1 + r : 0.f), dy = std::max(y0 + r - y, y - y1 + r);
    return dx <= 0 || dy <= 0 || dx * dx + dy * dy <= r * r;
}
bool Plus(float x, float y, float cx, float cy, float half, float thick) { return std::max(fabsf(x - cx), fabsf(y - cy)) <= half && std::min(fabsf(x - cx), fabsf(y - cy)) <= thick / 2; }
bool Four(float x, float y, float cx, float cy, float step, float r) { return Disc(x, y, cx - step, cy, r) || Disc(x, y, cx + step, cy, r) || Disc(x, y, cx, cy - step, r) || Disc(x, y, cx, cy + step, r); }
bool Poly(const float (*p)[2], int n, float x, float y) {
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++)
        if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}

/* a fan: from its foot at the bottom, 45 degrees to each side */
constexpr float kFoot = 9.75f;
bool Fan(float x, float y, float r0, float r1) { const float up = kFoot - y, r = hypotf(x, up); return r >= r0 && r <= r1 && atan2f(fabsf(x), up) <= 0.79f; }
bool NoNet(float x, float y) {
    const float ax = fabsf(x), up = 9.55f - y, r = hypotf(ax, up);
    if (r >= 17.9f && r <= 19.5f && atan2f(ax, up) <= 0.77f) return true;
    constexpr float x0 = 9.8f, y0 = -1.05f, y1 = 8.8f, len = 13.9f;       /* a straight line from under the end of the arc to the foot */
    const float t = ((ax - x0) * -x0 + (y - y0) * (y1 - y0)) / len, d = fabsf((ax - x0) * (y1 - y0) + (y - y0) * x0) / len;
    return t >= 0 && t <= len + 1 && d <= 0.9f;
}
/* a cable laid in two bends, a plug at each end; the right half is the left one turned around */
bool Lan(float x, float y) {
    x += 0.5f;
    if (x > 1.5f || (x > -1.5f && y > 0)) { x = -x; y = -y; }
    if (Rect(x, y, -11.5f, 6, -4.5f, 10)) return true;
    const float ax = fabsf(x + 4);
    const auto arch = [&](float half, float top, float r) { const float qx = ax - (half - r), qy = -y - (top - r); return ax <= half && y >= -top && (qx <= 0 || qy <= 0 || qx * qx + qy * qy <= r * r); };
    return y < 7 && arch(5.45f, 9.83f, 3.2f) && !arch(2.5f, 7.43f, 1.8f) && (x < 0 || y < 0 || ax >= 2.5f);
}
bool Plane(float x, float y) {
    const float ay = fabsf(y);
    if (x >= -11 && x <= 10.8f && ay <= (x < 7.6f ? 1.83f : 1.83f - 0.75f * (x - 7.6f) / 3.2f)) return true;
    if (ay <= 9.8f) { const float t = (9.8f - ay) / 8.f; if (t <= 1.05f && x >= -4.85f + 2.6f * t && x <= -1.66f + 4.82f * t) return true; }
    if (ay <= 4.45f && x >= -11) { const float t = (4.45f - ay) / 2.65f; return t <= 1.05f && x <= -10.05f + 2.8f * t; }
    return false;
}
bool Bolt(float x, float y) {
    static constexpr float p[10][2] = { { 1.7f, -9.2f }, { 3.05f, -8.7f }, { 1.1f, -1.35f }, { 4.4f, -1.35f }, { 5.3f, -0.9f }, { -1.6f, 8.9f }, { -2.9f, 8.8f }, { -1.1f, 1.35f }, { -5.1f, 1.2f }, { -4.6f, -0.05f } };
    return Poly(p, 10, x, y);
}
bool Slash(float x, float y) { const float ax = fabsf(x), ay = fabsf(y); return ax + ay <= 14.4f && fabsf(ax - ay) <= 1.23f; }

/* the keys of a Joy-Con: − or +, the stick, four round ones */
bool Keys(float x, float y, bool right) {
    if (right) return Rect(x, y, -5, -13, 0, -11.4f) || Rect(x, y, -3, -15, -2, -10) || Four(x, y, -0.5f, -4.4f, 2.45f, 1.42f) || Disc(x, y, -0.5f, 4.7f, 2.72f);
    return Rect(x, y, 0, -13, 4.4f, -11.6f) || Disc(x, y, 0, -5.5f, 2.72f) || Four(x, y, 0, 3.5f, 2.45f, 1.42f);
}

bool In(S s, float x, float y) {
    switch (s) {
        case S::Wave0: return Fan(x, y, 0, 6.05f);
        case S::Wave1: return Fan(x, y, 10.05f, 12.9f);
        case S::Wave2: return Fan(x, y, 16.95f, 19.8f);
        case S::NoNet: return NoNet(x, y);
        case S::Lan: return Lan(x, y);
        case S::Plane: return Plane(x, y);
        case S::Bolt: return Bolt(x, y);
        case S::Cross: return Slash(x, y);
        case S::LeftRim: return Round(x, y, -7, -17, 6, 17, 7.5f, true, false);
        case S::LeftBody: return Round(x, y, -6, -16, 6.25f, 16, 6.6f, true, false);
        case S::LeftKeys: return Keys(x, y, false);
        case S::RightRim: return Round(x, y, -6, -17, 7, 17, 7.5f, false, true);
        case S::RightBody: return Round(x, y, -6.25f, -16, 6, 16, 6.6f, false, true);
        case S::RightKeys: return Keys(x, y, true);
        case S::BoxRim: return Rect(x, y, -27, -17, 28, 17);
        case S::BoxShell: return Rect(x, y, -26, -16, 27, 16);
        case S::OledBlack: return Rect(x, y, -26, -15, 27, 15);
        case S::OledScreen: return Round(x, y, -24, -14, 25, 14, 1.3f);
        case S::PlainBlack: return Round(x, y, -25, -14, 26, 14, 1.6f);
        case S::PlainScreen: return Rect(x, y, -21, -11, 22, 11);
        case S::LiteRim: return Round(x, y, -36, -15, 36, 15, 7.25f);
        case S::LiteShell: return Round(x, y, -35, -14, 35, 14, 6.4f);
        case S::LiteBlack: return Round(x, y, -24, -13, 24, 13, 1.4f) || Disc(x, y, -29.5f, -4, 2.5f) || Rect(x, y, -30, 1.7f, -28, 7.2f) || Rect(x, y, -32, 3.5f, -26.2f, 5.3f) ||
                                  Four(x, y, 29.4f, -3.1f, 2.3f, 1.25f) || Disc(x, y, 29.4f, 5, 2.55f);
        case S::LiteScreen: return Rect(x, y, -21, -11, 21, 11);
        case S::LiteKeys: return Rect(x, y, -29.5f, -10.5f, -25.5f, -9.2f) || Plus(x, y, 27.5f, -9.9f, 2, 1.3f);
        default: return false;
    }
}

struct Cell { float u0, v0, u1, v1; };
Cell g_cell[(int)S::Count];
int g_tex = -1;
constexpr int kW = kSheetW, kH = kSheetH;

}  // namespace

void Open() {
    /* the cells row by row, one empty point around each */
    int px[(int)S::Count], py[(int)S::Count], x = 1, y = 1, row = 0;
    for (int i = 0; i < (int)S::Count; i++) {
        const Size z = SizeOf((S)i);
        if (x + z.w + 1 > kW) { x = 1; y += row + 1; row = 0; }
        px[i] = x; py[i] = y; x += z.w + 1; row = std::max<int>(row, z.h);
    }
    if (y + row + 1 > kH) { base::Log("[signs] %d rows do not fit", y + row + 1); return; }
    std::vector<u8> rgba((size_t)kW * kH * 4, 255);
    for (size_t i = 3; i < rgba.size(); i += 4) rgba[i] = 0;
    for (int i = 0; i < (int)S::Count; i++) {
        const Size z = SizeOf((S)i);
        for (int b = 0; b < z.h; b++) for (int a = 0; a < z.w; a++) {
            int n = 0;
            for (int k = 0; k < 64; k++) n += In((S)i, a - z.w / 2 + (k % 8 + 0.5f) / 8, b - z.h / 2 + (k / 8 + 0.5f) / 8);
            rgba[((size_t)(py[i] + b) * kW + px[i] + a) * 4 + 3] = (u8)(n * 255 / 64);
        }
        g_cell[i] = { (float)px[i] / kW, (float)py[i] / kH, (float)(px[i] + z.w) / kW, (float)(py[i] + z.h) / kH };
    }
    g_tex = gfx::PoolCreate(kW, kH);
    if (g_tex >= 0) gfx::UpdateRgba(g_tex, rgba.data());
}

void Put(S s, float cx, float cy, const float c[4], float turn) {
    if (g_tex < 0 || s >= S::Count || c[3] <= 0.004f) return;
    const Size z = SizeOf(s);
    const Cell &e = g_cell[(int)s];
    gfx::Quad q = gfx::Rect(cx, cy, z.w, z.h);
    if (turn != 0) {
        const float co = cosf(turn), si = sinf(turn);
        for (int i = 0; i < 4; i++) { const float dx = q.x[i] - cx, dy = q.y[i] - cy; q.x[i] = cx + co * dx - si * dy; q.y[i] = cy + si * dx + co * dy; }
    }
    q.u[0] = q.u[3] = e.u0; q.u[1] = q.u[2] = e.u1; q.v[0] = q.v[1] = e.v0; q.v[2] = q.v[3] = e.v1;
    q.tex = g_tex; q.mode = gfx::M_IMAGE; q.sampler = 0;
    for (int i = 0; i < 4; i++) q.mul[i] = c[i];
    gfx::Draw(q);
}

}  // namespace signs
