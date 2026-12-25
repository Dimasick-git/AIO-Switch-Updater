// Any mix of controllers leads the program: attached Joy-Con, single and paired ones over Bluetooth, other controllers.
#include "pads.hpp"

#include <iostream>
#include <string>

static int g_bad = 0, g_all = 0;
static void must(bool ok, const std::string& what) { ++g_all; if (!ok) { ++g_bad; std::cout << "BAD  " << what << "\n"; } }

static constexpr u32 ON = HidNpadAttribute_IsConnected, LEFT = HidNpadAttribute_IsLeftConnected, RIGHT = HidNpadAttribute_IsRightConnected;
static constexpr FakePad HAND{HidNpadStyleTag_NpadHandheld, ON | LEFT | RIGHT}, HAND_L{HidNpadStyleTag_NpadHandheld, ON | LEFT}, HAND_R{HidNpadStyleTag_NpadHandheld, ON | RIGHT};
static constexpr FakePad DUAL{HidNpadStyleTag_NpadJoyDual, ON | LEFT | RIGHT}, JOY_L{HidNpadStyleTag_NpadJoyLeft, ON | LEFT}, JOY_R{HidNpadStyleTag_NpadJoyRight, ON | RIGHT};
static constexpr FakePad PRO{HidNpadStyleTag_NpadFullKey, ON};

static u64 g_ms = 1000;
static pads::Reader g_reader;

static void set(const FakePad& hand, const FakePad& one = {}, const FakePad& two = {}, const FakePad& three = {})
{
    for (auto& pad : g_fake) pad = {};
    g_fake[0] = hand; g_fake[1] = one; g_fake[2] = two; g_fake[3] = three;
}
static pads::Out turn(u64 ms = 16) { g_ms += ms; return g_reader.Turn(pads::Read(), g_ms); }
static void rest(u64 ms = 600) { for (u64 t = 0; t < ms; t += 16) turn(); }
static void fresh(const FakePad& hand, const FakePad& one = {}, const FakePad& two = {}, const FakePad& three = {}) { g_reader = {}; set(hand, one, two, three); rest(); }

// Presses `key` on the controller `who` and wants exactly one press of `want` from it, held as long as the finger is there
static void press(int who, u64 key, u64 want, const std::string& what)
{
    g_fake[who].keys = key;
    const pads::Out first = turn(), second = turn();
    g_fake[who].keys = 0;
    const pads::Out off = turn();
    must(first.down == want && first.who == who, what + ": one press");
    must(first.held == want && second.held == want && !second.down, what + ": held");
    must(!off.held && !off.down, what + ": let go");
}

int main()
{
    // Without the Single mode the system hides a single attached Joy-Con: what every program does until it asks
    padConfigureInput(8, HidNpadStyleSet_NpadStandard);
    fresh(HAND_L);
    g_fake[0].keys = HidNpadButton_Up;
    must(!turn().down, "the default mode gives nothing of a single attached Joy-Con");

    pads::Setup();
    fresh(HAND);
    press(0, HidNpadButton_A, HidNpadButton_A, "1. both attached, A");
    press(0, HidNpadButton_StickLDown, HidNpadButton_StickLDown, "1. both attached, the stick");

    fresh(HAND_L, JOY_R);
    press(0, HidNpadButton_Up, HidNpadButton_Up, "2. the left one attached: upright");
    press(0, HidNpadButton_L, HidNpadButton_L, "2. the left one attached: L");
    press(1, HidNpadButton_X, HidNpadButton_A, "2. the right one over Bluetooth: X lies where A is");
    press(1, HidNpadButton_A, HidNpadButton_B, "2. the right one over Bluetooth: B");
    press(1, HidNpadButton_StickRUp, HidNpadButton_StickLRight, "2. the right one over Bluetooth: the stick");
    press(1, HidNpadButton_StickRRight, HidNpadButton_StickLDown, "2. the right one over Bluetooth: the stick down");

    fresh(HAND_R, JOY_L);
    press(0, HidNpadButton_A, HidNpadButton_A, "3. the right one attached: upright");
    press(0, HidNpadButton_StickRDown, HidNpadButton_StickRDown, "3. the right one attached: its stick");
    press(1, HidNpadButton_Down, HidNpadButton_A, "3. the left one over Bluetooth: A");
    press(1, HidNpadButton_Left, HidNpadButton_B, "3. the left one over Bluetooth: B");
    press(1, HidNpadButton_Minus, HidNpadButton_Plus, "3. the left one over Bluetooth: the menu");
    press(1, HidNpadButton_StickLRight, HidNpadButton_StickLUp, "3. the left one over Bluetooth: the stick up");
    press(1, HidNpadButton_StickLUp, HidNpadButton_StickLLeft, "3. the left one over Bluetooth: the stick to the left");

    fresh(HAND_L);
    press(0, HidNpadButton_Down, HidNpadButton_Down, "4. only the left one attached");
    fresh(HAND_R);
    press(0, HidNpadButton_A, HidNpadButton_A, "4. only the right one attached");

    fresh({}, DUAL);
    press(1, HidNpadButton_A, HidNpadButton_A, "5. a pair over Bluetooth");
    press(1, HidNpadButton_Down, HidNpadButton_Down, "5. a pair over Bluetooth: down");

    fresh({}, JOY_L, JOY_R);
    press(1, HidNpadButton_LeftSL, HidNpadButton_L, "6. two on their own: SL of the left one");
    press(1, HidNpadButton_LeftSR, HidNpadButton_R, "6. two on their own: SR of the left one");
    press(2, HidNpadButton_RightSL, HidNpadButton_L, "6. two on their own: SL of the right one");
    press(2, HidNpadButton_X, HidNpadButton_A, "6. two on their own: A of the right one");

    fresh({}, JOY_R);
    press(1, HidNpadButton_RightSR, HidNpadButton_R, "7. one alone: SR");
    press(1, HidNpadButton_Plus, HidNpadButton_Plus, "7. one alone: the menu");

    for (const FakePad& hand : {FakePad{}, HAND_L, HAND}) {
        fresh(hand, PRO);
        press(1, HidNpadButton_B, HidNpadButton_B, "8. a Pro Controller");
        if (hand.style) press(0, HidNpadButton_Up, HidNpadButton_Up, "8. and what is attached");
    }
    fresh({}, {}, {}, PRO);
    press(3, HidNpadButton_A, HidNpadButton_A, "9. the only controller is the third player");

    // 10, 11. attached, taken off, asleep: what is held meanwhile is not a press, and nothing sticks
    fresh(HAND);
    g_fake[0].keys = HidNpadButton_A;
    must(turn().down == HidNpadButton_A, "10. A of the right half");
    set(HAND_L);
    for (int i = 0; i < 20; i++) { const auto o = turn(); must(!o.down && !o.held, "10. the right half is taken off: A sticks"); }
    set(HAND_L, JOY_R);
    g_fake[1].keys = HidNpadButton_X | HidNpadButton_RightSL;
    for (int i = 0; i < 40; i++) must(!turn().down, "10. held while it connects over Bluetooth");
    g_fake[1].keys = 0; turn();
    press(1, HidNpadButton_X, HidNpadButton_A, "10. pressed anew after that");
    set(HAND);
    g_fake[0].keys = HidNpadButton_Down;
    for (int i = 0; i < 40; i++) must(!turn().down, "10. attached again with a held button");
    g_fake[0].keys = 0; turn();
    press(0, HidNpadButton_Down, HidNpadButton_Down, "10. pressed anew after that");

    fresh(HAND_R, JOY_L);
    g_fake[0].keys = HidNpadButton_ZR;
    must(turn().down == HidNpadButton_ZR, "10. held on one controller");
    g_fake[1] = {};
    must(turn().held == HidNpadButton_ZR, "10. another one leaves: the first is still held");
    g_fake[1] = JOY_L;
    must(turn().held == HidNpadButton_ZR && !turn().down, "10. another one comes: the first is still held");

    set({}); rest(5000);                      // the console sleeps
    set(HAND_L, JOY_R);
    g_fake[1].keys = HidNpadButton_X;         // woken by a button
    for (int i = 0; i < 30; i++) must(!turn().down, "11. the button that woke it");
    g_fake[1].keys = 0; turn();
    press(0, HidNpadButton_Up, HidNpadButton_Up, "11. after sleep, the attached one");
    press(1, HidNpadButton_X, HidNpadButton_A, "11. after sleep, the other one");

    // The button that started the program is still held when it opens
    g_reader = {}; set(HAND);
    g_fake[0].keys = HidNpadButton_A;
    for (int i = 0; i < 60; i++) must(!turn().down, "the button that started the program");
    g_fake[0].keys = 0; turn();
    press(0, HidNpadButton_A, HidNpadButton_A, "pressed anew in the program");

    // Two people at once
    fresh({}, PRO, PRO);
    g_fake[1].keys = HidNpadButton_A;
    turn();
    g_fake[2].keys = HidNpadButton_A;
    const pads::Out both = turn();
    must(both.down == HidNpadButton_A && both.who == 2, "the same button on another controller is a press of its own");

    std::cout << g_all << " checks, " << (g_bad ? std::to_string(g_bad) + " BAD\n" : "all right\n");
    return g_bad != 0;
}
