#include "ryazhenka_haptics.hpp"

#include <switch.h>

namespace ryazhenka::haptics {

namespace {

constexpr float STRENGTH = 0.68f;

bool g_on = true, g_buttons = true, g_touch = true, g_byTouch = false;
int g_pad = 0;                     // whose press it was: 0 - the console, 1-8 - a player
u64 g_stopAt = 0, g_againAt = 0;   // ms; 0 - nothing waits

// What vibrates now. A Joy-Con on its own has one motor, everything else has two.
HidVibrationDeviceHandle g_handles[2];
int g_count = 0, g_of = -1;
u32 g_style = 0;

u64 now() { return armTicksToNs(armGetSystemTick()) / 1000000; }

void send(float amp)
{
    if (!g_count) return;
    const HidVibrationValue v{amp, 160.f, amp, 320.f}, both[2] = {v, v};
    hidSendVibrationValues(g_handles, both, g_count);
}

// The controller of the last press, as it is connected now: a Joy-Con may have been attached or taken off since
bool aim()
{
    const HidNpadIdType id = g_pad ? static_cast<HidNpadIdType>(HidNpadIdType_No1 + g_pad - 1) : HidNpadIdType_Handheld;
    const u32 style = hidGetNpadStyleSet(id) & HidNpadStyleSet_NpadStandard;
    if (g_count && g_of == g_pad && g_style == style) return true;
    send(0.f);
    g_count = 0;
    if (!style) return false;
    const int count = style & (HidNpadStyleTag_NpadJoyLeft | HidNpadStyleTag_NpadJoyRight) ? 1 : 2;
    if (R_FAILED(hidInitializeVibrationDevices(g_handles, count, id, static_cast<HidNpadStyleTag>(style)))) return false;
    g_count = count;
    g_of = g_pad;
    g_style = style;
    return true;
}

void pulse(float strength, int ms)
{
    if (!g_on || !(g_byTouch ? g_touch : g_buttons) || !aim()) return;
    send(strength * STRENGTH);
    g_stopAt = now() + ms;
}

}  // namespace

void configure(bool on, bool buttons, bool touch)
{
    if (g_on && !on) exit();
    g_on = on;
    g_buttons = buttons;
    g_touch = touch;
}

void from(int pad, bool touch)
{
    g_pad = pad;
    g_byTouch = touch;
}

void tick()
{
    const u64 t = now();
    if (g_stopAt && t >= g_stopAt) {
        send(0.f);
        g_stopAt = 0;
    }
    if (g_againAt && t >= g_againAt) {
        g_againAt = 0;
        pulse(0.55f, 40);
    }
}

void exit()
{
    if (g_stopAt) send(0.f);
    g_stopAt = g_againAt = 0;
}

void focus() { pulse(0.48f, 36); }
void click() { pulse(0.60f, 50); }
void success() { pulse(0.85f, 100); }

void error()
{
    pulse(0.55f, 50);
    g_againAt = g_stopAt ? now() + 110 : 0;
}

}  // namespace ryazhenka::haptics
