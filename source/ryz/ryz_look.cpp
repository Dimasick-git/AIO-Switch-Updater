/*
 * Ryazhenka Updater — colours of the interface (see look.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "look.hpp"
#include "base.hpp"
#include "gfx.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace look {
namespace {

bool g_dark = true;
/* the orange Ryzhand theme: used until theme.ini says otherwise */
float g_anchor[4][3] = { { 0xFF, 0xB8, 0x4D }, { 0xFF, 0xE5, 0xB3 }, { 0xFF, 0xCC, 0x80 }, { 0xFF, 0xEB, 0xCC } };
float g_deep1[3] = { 0x99, 0x89, 0x6B }, g_deep3[3] = { 0x99, 0x8D, 0x7A };
std::string g_ini;
u64 g_pollT = 0;

float Seconds() { return (float)((armTicksToNs(armGetSystemTick()) / 1000000ull) % 6000000ull) / 1000.f; }

void Set(float c[4], float r, float g, float b, float a) { c[0] = r; c[1] = g; c[2] = b; c[3] = a; }

void Fill(float x, float y, float w, float h, const float c[4], float rad) {
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);
    q.mode = gfx::M_IMAGE; q.tex = -1; q.rad = rad;
    for (int i = 0; i < 4; i++) q.mul[i] = c[i];
    gfx::Draw(q);
}

/* a colour of theme.ini: «key = RRGGBB» at the start of a line, «#» allowed */
void Colour(const std::string &s, const char *key, float out[3]) {
    const size_t n = strlen(key);
    for (size_t pos = 0; (pos = s.find(key, pos)) != std::string::npos; pos++) {
        if (pos && s[pos - 1] != '\n') continue;
        size_t v = pos + n;
        while (v < s.size() && s[v] == ' ') v++;
        if (v >= s.size() || s[v] != '=') continue;
        for (v++; v < s.size() && (s[v] == ' ' || s[v] == '#');) v++;
        unsigned rgb = 0;
        if (sscanf(s.c_str() + v, "%6x", &rgb) == 1) { out[0] = (float)((rgb >> 16) & 0xFF); out[1] = (float)((rgb >> 8) & 0xFF); out[2] = (float)(rgb & 0xFF); }
        return;
    }
}
bool LoadIni() {
    const base::Blob b = base::ReadFile("sdmc:/config/ryazhahand/theme.ini");
    std::string s(b.begin(), b.end());
    if (s == g_ini) return false;
    g_ini = std::move(s);
    Colour(g_ini, "s2_highlight_color_1", g_anchor[0]);
    Colour(g_ini, "s2_highlight_color_3", g_anchor[1]);
    Colour(g_ini, "s2_highlight_color_2", g_anchor[2]);
    Colour(g_ini, "s2_highlight_color_4", g_anchor[3]);
    Colour(g_ini, "s2_highlight_color_3_deep", g_deep1);
    Colour(g_ini, "s2_highlight_color_4_deep", g_deep3);
    return true;
}
bool LoadConsole() {
    ColorSetId id{};
    if (R_FAILED(setsysGetColorSetId(&id))) return false;
    const bool dark = id == ColorSetId_Dark;
    if (dark == g_dark) return false;
    g_dark = dark;
    return true;
}

/* the four colours of the highlight now: two of them breathe; on white the same hue, richer and a little darker (HSV: S + 0.45,
 * V x 0.93) — the pale Ryzhand colours were hard to see there */
void Anchors(float sec, float out[4][3]) {
    const float rot = fmodf(sec, 6.f) / 6.f, pi = 3.14159265f;
    const float p1 = (cosf(2 * pi * 4 * rot) + 1) / 2, p3 = (cosf(2 * pi * (4 * rot - 0.2f)) + 1) / 2;
    for (int c = 0; c < 3; c++) {
        out[0][c] = g_anchor[0][c] / 255.f;
        out[1][c] = (g_anchor[1][c] * (1 - p1) + g_deep1[c] * p1) / 255.f;
        out[2][c] = g_anchor[2][c] / 255.f;
        out[3][c] = (g_anchor[3][c] * (1 - p3) + g_deep3[c] * p3) / 255.f;
    }
    if (g_dark) return;
    for (int i = 0; i < 4; i++) {
        float *c = out[i];
        const float mx = std::max({ c[0], c[1], c[2] }), mn = std::min({ c[0], c[1], c[2] });
        if (mx <= 0.f) continue;
        const float sat = (mx - mn) / mx, sat2 = std::min(1.f, sat + 0.45f), v2 = mx * 0.93f;
        for (int k = 0; k < 3; k++) {
            const float t = sat > 0.f ? (mx - c[k]) / (mx - mn + 1e-6f) : 0.f;
            c[k] = v2 * (1.f - sat2 * t);
        }
    }
}

}  // namespace

void Start() { LoadConsole(); LoadIni(); g_pollT = armGetSystemTick(); }
bool Poll() {
    const u64 n = armGetSystemTick();
    if (g_pollT && armTicksToNs(n - g_pollT) < 2'000'000'000ull) return false;
    g_pollT = n;
    const bool a = LoadConsole(), b = LoadIni();
    return a || b;
}
void FrameStart() {
    const float t = Seconds();
    float a[4][3];
    Anchors(t, a);
    gfx::SetWheel(a, fmodf(t, 6.f) / 6.f);
}
bool Dark() { return g_dark; }
void SetDark(bool dark) { g_dark = dark; }
void Clear(float c[3]) { c[0] = c[1] = c[2] = g_dark ? 0x14 / 255.f : 0xEB / 255.f; }

void Fg(float c[4], float a) { if (g_dark) Set(c, 1, 1, 1, a); else Set(c, 0.1f, 0.1f, 0.1f, a); }
void Dim(float c[4], float a) { if (g_dark) Set(c, 1, 1, 1, a * 0.6f); else Set(c, 0.1f, 0.1f, 0.1f, a * 0.55f); }
void Track(float c[4], float a) { if (g_dark) Set(c, 1, 1, 1, a * 0.2f); else Set(c, 0, 0, 0, a * 0.13f); }
void Accent(float c[4], float a) { for (int i = 0; i < 3; i++) c[i] = g_anchor[0][i] / 255.f; c[3] = a; }
/* the accent for letters: on white the same hue, richer and darker, until its contrast with the background reaches 3:1 */
void AccentInk(float c[4], float a) {
    Accent(c, a);
    if (g_dark) return;
    auto lin = [](float v) { return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f); };
    auto lum = [&](const float *k) { return 0.2126f * lin(k[0]) + 0.7152f * lin(k[1]) + 0.0722f * lin(k[2]); };
    const float mx = std::max({ c[0], c[1], c[2] });
    for (int k = 0; k < 3; k++) c[k] = std::max(0.f, mx - (mx - c[k]) * 1.35f);
    for (int i = 0; i < 40 && lum(c) > 0.21f; i++) for (int k = 0; k < 3; k++) c[k] *= 0.95f;
}

void Ring(float cx, float cy, float w, float h, float alpha, float thick, float radius) {
    const float W2 = w + 2 * thick, H2 = h + 2 * thick, pad = 26.f;
    gfx::Quad g = gfx::Rect(cx, cy, W2 + 2 * pad, H2 + 2 * pad);
    for (int i = 0; i < 4; i++) { g.lx[i] -= pad; g.ly[i] -= pad; }
    g.sw = W2; g.sh = H2; g.rad = radius; g.thick = thick; g.soft = 6.f; g.mode = gfx::M_WHEEL; g.mul[3] = alpha;
    gfx::Draw(g);
    gfx::Quad q = gfx::Rect(cx, cy, W2, H2);
    q.rad = radius; q.thick = thick; q.mode = gfx::M_WHEEL; q.mul[3] = alpha;
    gfx::Draw(q);
}

void Toggle(float right, float cy, float t, float alpha, bool enabled) {
    const float w = 52, h = 30, x = right - w, d = 24;
    t = std::max(0.f, std::min(1.f, t));
    float off[4], on[4], c[4];
    Track(off, alpha);
    Accent(on, alpha * (enabled ? 1.f : 0.5f));
    for (int i = 0; i < 4; i++) c[i] = off[i] + (on[i] - off[i]) * t;
    Fill(x, cy - h / 2, w, h, c, h / 2);
    const float kx = x + 3 + d / 2 + t * (w - 6 - d);
    const float shade[4] = { 0, 0, 0, alpha * 0.22f }, knob[4] = { 1, 1, 1, alpha * (enabled ? 1.f : 0.7f) };
    Fill(kx - d / 2 - 1.5f, cy - d / 2, d + 3, d + 3, shade, d / 2 + 1.5f);
    Fill(kx - d / 2, cy - d / 2, d, d, knob, d / 2);
}

}
