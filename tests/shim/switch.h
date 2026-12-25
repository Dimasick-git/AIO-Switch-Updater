// A stand-in for libnx on the PC: the names and the values source/ryz/pads.hpp needs, and controllers tests/pads.cpp sets by hand;
// a clock tests/load.cpp moves.
#pragma once
#include <cstddef>
#include <cstdint>

using u8 = std::uint8_t; using u32 = std::uint32_t; using u64 = std::uint64_t; using s64 = std::int64_t; using Result = u32;

inline u64 g_ns = 0;
inline u64 armGetSystemTick() { return g_ns; }
inline u64 armTicksToNs(u64 ticks) { return ticks; }

enum HidNpadIdType { HidNpadIdType_No1 = 0, HidNpadIdType_No8 = 7, HidNpadIdType_Handheld = 0x20 };
enum : u32 {
    HidNpadStyleTag_NpadFullKey = 1, HidNpadStyleTag_NpadHandheld = 2, HidNpadStyleTag_NpadJoyDual = 4, HidNpadStyleTag_NpadJoyLeft = 8, HidNpadStyleTag_NpadJoyRight = 16,
    HidNpadStyleSet_NpadStandard = 31, HidNpadStyleTag_NpadSystemExt = 1u << 29,
    HidNpadAttribute_IsConnected = 1, HidNpadAttribute_IsLeftConnected = 4, HidNpadAttribute_IsRightConnected = 16,
};
enum HidNpadHandheldActivationMode { HidNpadHandheldActivationMode_Dual, HidNpadHandheldActivationMode_Single };
enum HidNpadJoyHoldType { HidNpadJoyHoldType_Vertical, HidNpadJoyHoldType_Horizontal };
enum HidNpadButton : u64 {
    HidNpadButton_A = 1u << 0, HidNpadButton_B = 1u << 1, HidNpadButton_X = 1u << 2, HidNpadButton_Y = 1u << 3, HidNpadButton_StickL = 1u << 4, HidNpadButton_StickR = 1u << 5,
    HidNpadButton_L = 1u << 6, HidNpadButton_R = 1u << 7, HidNpadButton_ZL = 1u << 8, HidNpadButton_ZR = 1u << 9, HidNpadButton_Plus = 1u << 10, HidNpadButton_Minus = 1u << 11,
    HidNpadButton_Left = 1u << 12, HidNpadButton_Up = 1u << 13, HidNpadButton_Right = 1u << 14, HidNpadButton_Down = 1u << 15,
    HidNpadButton_StickLLeft = 1u << 16, HidNpadButton_StickLUp = 1u << 17, HidNpadButton_StickLRight = 1u << 18, HidNpadButton_StickLDown = 1u << 19,
    HidNpadButton_StickRLeft = 1u << 20, HidNpadButton_StickRUp = 1u << 21, HidNpadButton_StickRRight = 1u << 22, HidNpadButton_StickRDown = 1u << 23,
    HidNpadButton_LeftSL = 1u << 24, HidNpadButton_LeftSR = 1u << 25, HidNpadButton_RightSL = 1u << 26, HidNpadButton_RightSR = 1u << 27,
};
struct HidNpadCommonState { u64 buttons = 0; u32 attributes = 0; };

struct FakePad { u32 style = 0, attributes = 0; u64 keys = 0; };
inline FakePad g_fake[9];                      // 0 - the console, 1-8 - the players
inline u32 g_players = 0;
inline HidNpadHandheldActivationMode g_mode = HidNpadHandheldActivationMode_Dual;
inline FakePad& fake(HidNpadIdType id) { return g_fake[id == HidNpadIdType_Handheld ? 0 : id + 1]; }

// As the system does it: a player is there only among the configured ones, a single attached Joy-Con only in the Single mode,
// and configuring the players brings the mode back to the default one.
inline void padConfigureInput(u32 players, u32) { g_players = players; g_mode = HidNpadHandheldActivationMode_Dual; }
inline Result hidSetNpadHandheldActivationMode(HidNpadHandheldActivationMode mode) { g_mode = mode; return 0; }
inline Result hidSetNpadJoyHoldType(HidNpadJoyHoldType) { return 0; }
inline bool fakeThere(HidNpadIdType id)
{
    const FakePad& pad = fake(id);
    if (!(pad.attributes & HidNpadAttribute_IsConnected)) return false;
    if (id != HidNpadIdType_Handheld) return static_cast<u32>(id) < g_players;
    const u32 both = HidNpadAttribute_IsLeftConnected | HidNpadAttribute_IsRightConnected;
    return g_mode == HidNpadHandheldActivationMode_Single || (pad.attributes & both) == both;
}
inline u32 hidGetNpadStyleSet(HidNpadIdType id) { return fakeThere(id) ? fake(id).style | HidNpadStyleTag_NpadSystemExt : 0; }
inline size_t fakeStates(HidNpadIdType id, u32 style, HidNpadCommonState* out)
{
    const FakePad& pad = fake(id);
    if (!fakeThere(id) || pad.style != style) return 0;
    out->buttons = pad.keys;
    out->attributes = pad.attributes;
    return 1;
}
inline size_t hidGetNpadStatesHandheld(HidNpadIdType id, HidNpadCommonState* out, size_t) { return fakeStates(id, HidNpadStyleTag_NpadHandheld, out); }
inline size_t hidGetNpadStatesFullKey(HidNpadIdType id, HidNpadCommonState* out, size_t) { return fakeStates(id, HidNpadStyleTag_NpadFullKey, out); }
inline size_t hidGetNpadStatesJoyDual(HidNpadIdType id, HidNpadCommonState* out, size_t) { return fakeStates(id, HidNpadStyleTag_NpadJoyDual, out); }
inline size_t hidGetNpadStatesJoyLeft(HidNpadIdType id, HidNpadCommonState* out, size_t) { return fakeStates(id, HidNpadStyleTag_NpadJoyLeft, out); }
inline size_t hidGetNpadStatesJoyRight(HidNpadIdType id, HidNpadCommonState* out, size_t) { return fakeStates(id, HidNpadStyleTag_NpadJoyRight, out); }
