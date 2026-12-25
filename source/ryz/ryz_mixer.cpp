/*
 * Ryazhenka Updater — puts the sounds that play together (see mixer.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "mixer.hpp"
#include <algorithm>
#include <cstring>
#include <mutex>

namespace mixer {
namespace {
struct Shot { Pcm pcm; size_t at = 0; };
std::mutex g_mx;
std::vector<Shot> g_shots;
}

Pcm Make(const std::vector<s16> &pcm, int rate, float volume) {
    const size_t n = pcm.size() / 2;
    if (!n || rate <= 0) return nullptr;
    auto out = std::make_shared<std::vector<s16>>((size_t)((u64)n * kRate / rate) * 2);
    for (size_t i = 0; i < out->size() / 2; i++) {
        const u64 at = (u64)i * rate;
        const size_t a = std::min(n - 1, (size_t)(at / kRate)), b = std::min(n - 1, a + 1);
        const float part = (float)(at % kRate) / kRate;
        for (int c = 0; c < 2; c++) {
            const float v = (pcm[a * 2 + c] + (pcm[b * 2 + c] - pcm[a * 2 + c]) * part) * volume;
            (*out)[i * 2 + c] = (s16)std::clamp(v, -32768.f, 32767.f);
        }
    }
    return out;
}
void Play(const Pcm &p) {
    if (!p || p->empty()) return;
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_shots.size() >= 8) g_shots.erase(g_shots.begin());
    g_shots.push_back({ p, 0 });
}
void Mix(s16 *out, int frames) {
    std::lock_guard<std::mutex> lk(g_mx);
    memset(out, 0, (size_t)frames * 4);
    for (auto &s : g_shots) {
        const size_t n = std::min((size_t)frames * 2, s.pcm->size() - s.at);
        for (size_t i = 0; i < n; i++) out[i] = (s16)std::clamp(out[i] + (*s.pcm)[s.at + i], -32768, 32767);
        s.at += n;
    }
    g_shots.erase(std::remove_if(g_shots.begin(), g_shots.end(), [](const Shot &s) { return s.at >= s.pcm->size(); }), g_shots.end());
}
bool Quiet() { std::lock_guard<std::mutex> lk(g_mx); return g_shots.empty(); }

}
