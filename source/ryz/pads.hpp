/*
 * Ryazhenka Updater — the buttons of every controller: the console in the hands and eight players, with any mix of Joy-Con.
 * A Joy-Con of its own over Bluetooth is held sideways, one attached to the console never is. What is held while a controller
 * appears, or while a Joy-Con is attached or taken off, is not a press until it is let go. tests/pads.cpp runs it on the PC.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <array>

namespace pads {

constexpr int kAll = 9;                       /* the console, then the players 1…8 */
constexpr u64 kCalm = 250;                    /* ms after a controller appeared or changed */
struct Raw { u32 style = 0, halves = 0; u64 keys = 0; };      /* one of them as the system tells it; style 0 — it is not here */
struct Out { u64 down = 0, held = 0; int who = 0; };          /* who — whose press it is */

inline HidNpadIdType Id(int i) { return i ? (HidNpadIdType)(HidNpadIdType_No1 + i - 1) : HidNpadIdType_Handheld; }

/* by default the system gives a program nothing of the console in the hands until both Joy-Con are attached: one is enough */
inline void Setup() {
    padConfigureInput(kAll - 1, HidNpadStyleSet_NpadStandard);
    hidSetNpadHandheldActivationMode(HidNpadHandheldActivationMode_Single);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
}

inline std::array<Raw, kAll> Read() {
    std::array<Raw, kAll> all;
    for (int i = 0; i < kAll; i++) {
        const HidNpadIdType id = Id(i);
        const u32 style = i ? hidGetNpadStyleSet(id) & HidNpadStyleSet_NpadStandard : (u32)HidNpadStyleTag_NpadHandheld;
        HidNpadCommonState s{};
        size_t n = 0;
        if (style & HidNpadStyleTag_NpadHandheld) n = hidGetNpadStatesHandheld(id, &s, 1);
        else if (style & HidNpadStyleTag_NpadFullKey) n = hidGetNpadStatesFullKey(id, &s, 1);
        else if (style & HidNpadStyleTag_NpadJoyDual) n = hidGetNpadStatesJoyDual(id, &s, 1);
        else if (style & HidNpadStyleTag_NpadJoyLeft) n = hidGetNpadStatesJoyLeft(id, &s, 1);
        else if (style & HidNpadStyleTag_NpadJoyRight) n = hidGetNpadStatesJoyRight(id, &s, 1);
        if (n && (s.attributes & HidNpadAttribute_IsConnected)) all[i] = { style, s.attributes & (HidNpadAttribute_IsLeftConnected | HidNpadAttribute_IsRightConnected), s.buttons };
    }
    return all;
}

/* the buttons as they lie under the thumbs of the one who holds it sideways: the rightmost is A, SL and SR are L and R, the only
 * stick is the left one. The left Joy-Con has no «+»: its «−» stands for it */
inline u64 Turned(u64 keys, u32 style) {
    static constexpr u64 left[][2] = {
        { HidNpadButton_Down, HidNpadButton_A }, { HidNpadButton_Left, HidNpadButton_B }, { HidNpadButton_Right, HidNpadButton_X }, { HidNpadButton_Up, HidNpadButton_Y },
        { HidNpadButton_LeftSL, HidNpadButton_L }, { HidNpadButton_LeftSR, HidNpadButton_R }, { HidNpadButton_Minus, HidNpadButton_Plus }, { HidNpadButton_StickL, HidNpadButton_StickL },
        { HidNpadButton_StickLRight, HidNpadButton_StickLUp }, { HidNpadButton_StickLDown, HidNpadButton_StickLRight }, { HidNpadButton_StickLLeft, HidNpadButton_StickLDown }, { HidNpadButton_StickLUp, HidNpadButton_StickLLeft } };
    static constexpr u64 right[][2] = {
        { HidNpadButton_X, HidNpadButton_A }, { HidNpadButton_A, HidNpadButton_B }, { HidNpadButton_Y, HidNpadButton_X }, { HidNpadButton_B, HidNpadButton_Y },
        { HidNpadButton_RightSL, HidNpadButton_L }, { HidNpadButton_RightSR, HidNpadButton_R }, { HidNpadButton_Plus, HidNpadButton_Plus }, { HidNpadButton_StickR, HidNpadButton_StickL },
        { HidNpadButton_StickRUp, HidNpadButton_StickLRight }, { HidNpadButton_StickRLeft, HidNpadButton_StickLUp }, { HidNpadButton_StickRDown, HidNpadButton_StickLLeft }, { HidNpadButton_StickRRight, HidNpadButton_StickLDown } };
    if (!(style & (HidNpadStyleTag_NpadJoyLeft | HidNpadStyleTag_NpadJoyRight))) return keys;
    u64 out = 0;
    for (auto &[from, to] : style & HidNpadStyleTag_NpadJoyLeft ? left : right) if (keys & from) out |= to;
    return out;
}

class Reader {
    struct Pad { u64 now = 0, stale = 0, calm = 0; u32 link = 0; };       /* stale — held since before the controller came */
    std::array<Pad, kAll> pads;
public:
    /* once a turn of the main loop; ms — any clock that only goes forward */
    Out Turn(const std::array<Raw, kAll> &raw, u64 ms) {
        Out o;
        for (int i = 0; i < kAll; i++) {
            const Raw &r = raw[i];
            Pad &p = pads[i];
            const u32 link = r.style ? 1u << 31 | r.halves << 16 | r.style : 0;
            const u64 keys = r.style ? Turned(r.keys, r.style) : 0;
            if (link != p.link) { p.link = link; p.calm = ms + kCalm; }
            if (ms < p.calm) p.stale |= keys;
            p.stale &= keys;
            const u64 now = keys & ~p.stale, down = now & ~p.now;
            p.now = now;
            o.held |= now;
            if (down) { o.down |= down; o.who = i; }
        }
        return o;
    }
};

}
