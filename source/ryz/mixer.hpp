/*
 * Ryazhenka Updater — puts the sounds that play together. Platform-free: whoever owns the output calls Mix().
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <memory>
#include <vector>

namespace mixer {

constexpr int kRate = 48000;
using Pcm = std::shared_ptr<const std::vector<s16>>;  ///< two channels, kRate

Pcm Make(const std::vector<s16> &pcm, int rate, float volume);       ///< two channels of any rate, made as loud as they will be
void Play(const Pcm &p);
void Mix(s16 *out, int frames);                       ///< two channels, kRate; may be called from another thread
bool Quiet();                                         ///< nothing sounds and nothing will

}
