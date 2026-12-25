/*
 * Ryazhenka Updater — the picture of a Pro Controller (see pad_pict.hpp): three layers of one mask, each with its own colour.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "pad_pict.hpp"
#include "gfx.hpp"
#include <vector>

namespace pad_pict {
namespace {

constexpr int kLayers = 3;                      /* rim, body, buttons */
int g_tex = -1;
bool g_tried = false;

void Layer(int n, float cx, float cy, float k, const float rgb[3], float a) {
    gfx::Quad q = gfx::Rect(cx, cy, kW * k, kH * k);
    const float v0 = (float)n / kLayers, v1 = (float)(n + 1) / kLayers;
    q.v[0] = q.v[1] = v0; q.v[2] = q.v[3] = v1;
    q.tex = g_tex; q.mode = gfx::M_IMAGE; q.sampler = 0;
    q.mul[0] = rgb[0]; q.mul[1] = rgb[1]; q.mul[2] = rgb[2]; q.mul[3] = a;
    gfx::Draw(q);
}

}  // namespace

void Prepare() {
    if (g_tried) return;
    g_tried = true;
    const int w = kW * kScale, h = kH * kScale * kLayers;
    const size_t total = (size_t)w * h;
    std::vector<u8> rgba(total * 4, 255);        /* white, the opacity comes from the mask, the colour from mul */
    size_t pos = 0;
    for (u32 i = 0; i + 1 < kMaskSize && pos < total; i += 2)
        for (u8 n = kMask[i]; n && pos < total; n--, pos++) rgba[pos * 4 + 3] = kMask[i + 1];
    if (pos == total) g_tex = gfx::CreateRgba(w, h, rgba.data());
}

void Pro(float cx, float cy, float k, const float body[3], const float btn[3], bool dark, float a) {
    if (g_tex < 0 || a <= 0.003f) return;
    float rim[3];
    for (int i = 0; i < 3; i++) rim[i] = dark ? body[i] + (1.f - body[i]) * 0.5f : body[i] * 0.5f;
    Layer(0, cx, cy, k, rim, a);
    Layer(1, cx, cy, k, body, a);
    Layer(2, cx, cy, k, btn, a);
}

}  // namespace pad_pict
