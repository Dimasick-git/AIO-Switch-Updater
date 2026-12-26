/*
 * Ryazhenka Updater — the status line and the controllers (see status.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "status.hpp"
#include "kit.hpp"
#include "pad_pict.hpp"
#include "rails.hpp"
#include "signs.hpp"
#include "text.hpp"
#include "base.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace status {
using namespace kit;
using signs::S;
namespace {

constexpr float kSlide = 0.2f, kFade = 0.2f, kGap = 10.f;

/* a value that travels to the new one in 0.2 s and stops exactly on it; the first one is taken at once */
struct Glide {
    float from = 0, to = 0; u64 t = 0; bool known = false;
    float Get() const { const float r = 1.f - (t ? std::min(1.f, Sec(t) / kFade) : 1.f); return to + (from - to) * r * r * r; }
    void Go(float v, u64 now) { if (known && v == to) return; from = known ? Get() : v; t = known ? now : 0; to = v; known = true; }
    bool Moving() const { return t && Sec(t) < kFade + 0.05f; }
};
struct View { Pad pad; u64 in = 0, out = 0; Glide x, num; };      /* x — the place in the row, num — is the number shown */
struct Rail { bool on = false; u64 t = 0; Colours look{ { 0.04f, 0.73f, 0.90f } }; };      /* look — of the last Joy-Con on it */

Console g_console;
Info g_info;
std::vector<View> g_views;
Rail g_rails[2];
rails::Watch g_watch;
bool g_slept = false;
u64 g_powerT = 0, g_padsT = 0;

/* the ink of the header: white on black, dark grey on white */
float InkOf() { return Dark() ? 1.f : 0.176f; }
Rgb Blend(Rgb a, Rgb b, float t) { return { Mix(a.r, b.r, t), Mix(a.g, b.g, t), Mix(a.b, b.b, t) }; }
void Layer(S s, float cx, float cy, Rgb c, float a, float turn = 0) { const float col[4] = { c.r, c.g, c.b, a }; signs::Put(s, cx, cy, col, turn); }
Rgb Rim(Rgb c) { const float i = InkOf(); return Blend(c, { i, i, i }, 0.5f); }

void JoyCon(float cx, float cy, bool right, const Colours &c, float a, float turn = 0) {
    Layer(right ? S::RightRim : S::LeftRim, cx, cy, Rim(c.body), a, turn);
    Layer(right ? S::RightBody : S::LeftBody, cx, cy, c.body, a, turn);
    Layer(right ? S::RightKeys : S::LeftKeys, cx, cy, c.button, a, turn);
}
constexpr Rgb kBlack{ 0, 0, 0 }, kScreen{ 0.2275f, 0.2275f, 0.2275f };
void Box(float cx, float cy, float a) {
    const bool oled = g_console.model == Model::Oled;
    Layer(S::BoxRim, cx, cy, Rim(g_console.shell), a);
    Layer(S::BoxShell, cx, cy, g_console.shell, a);
    Layer(oled ? S::OledBlack : S::PlainBlack, cx, cy, kBlack, a);
    Layer(oled ? S::OledScreen : S::PlainScreen, cx, cy, kScreen, a);
}
void Lite(float cx, float cy, Rgb keys, float a) {
    Layer(S::LiteRim, cx, cy, Rim(g_console.shell), a);
    Layer(S::LiteShell, cx, cy, g_console.shell, a);
    Layer(S::LiteBlack, cx, cy, kBlack, a);
    Layer(S::LiteScreen, cx, cy, kScreen, a);
    Layer(S::LiteKeys, cx, cy, keys, a);
}

/* the width of a picture in the row and its middle from the left edge: whole points, so that the edges stay sharp */
struct Place { float w, mid; };
Place PlaceOf(Style s) {
    switch (s) {
        case Style::Handheld: return g_console.model == Model::Lite ? Place{ 72.32f, 36 } : Place{ 82.56f, 41 };
        case Style::Dual: return { 36.48f, 18 };                  /* the same with one half: the neighbours do not jump */
        case Style::Left: case Style::Right: return { 35.84f, 18 };
        default: return { pad_pict::kProW, pad_pict::kProW / 2 };
    }
}
/* how a Joy-Con on a rail looks now */
struct Slide { bool shown = true; float gap = 0, alpha = 1; };
Slide SlideOf(int side) {
    const Rail &r = g_rails[side];
    Slide s;
    s.shown = r.on;
    if (!r.t) return s;
    const float u = Sec(r.t) / kSlide;
    if (u >= 1.f) return s;
    const float e = Out(u);
    s.shown = true;
    s.gap = kGap * (r.on ? 1.f - e : e);
    s.alpha = r.on ? std::min(1.f, 0.4f + e) : 1.f - e;
    return s;
}
void Picture(const Pad &pad, float cx, float cy, float a) {
    constexpr float kQuarter = 1.5707963f;
    switch (pad.style) {
        case Style::Handheld:
            if (g_console.model == Model::Lite) { Lite(cx, cy, pad.left.button, a); break; }
            for (int side = 0; side < 2; side++) {
                const Slide s = SlideOf(side);
                if (s.shown) JoyCon(side ? cx + 34 + s.gap : cx - 33 - s.gap, cy, side, side ? pad.right : pad.left, a * s.alpha);
            }
            Box(cx, cy, a);
            break;
        case Style::Dual: {
            const bool both = pad.hasLeft && pad.hasRight;
            if (pad.hasLeft) JoyCon(both ? cx - 10 : cx, cy, false, pad.left, a);
            if (pad.hasRight) JoyCon(both ? cx + 11 : cx, cy, true, pad.right, a);
            break;
        }
        case Style::Left: JoyCon(cx, cy, false, pad.left, a, -kQuarter); break;      /* held sideways, the rail up */
        case Style::Right: JoyCon(cx, cy, true, pad.right, a, kQuarter); break;
        default: {
            const float body[3] = { pad.left.body.r, pad.left.body.g, pad.left.body.b }, btn[3] = { pad.left.button.r, pad.left.button.g, pad.left.button.b };
            pad_pict::Pro(cx, cy, 1.f, body, btn, Dark(), a);
            break;
        }
    }
}
/* the player number, as the lights on the controller itself show it */
void Lights(float x, float cy, int player, float alpha) {
    static constexpr u8 kPattern[8] = { 0x1, 0x3, 0x7, 0xF, 0x9, 0x5, 0xD, 0x6 };
    const u32 on = kPattern[std::clamp(player, 1, 8) - 1];
    for (int i = 0; i < 4; i++) {
        const float lit[4] = { .38f, .82f, .30f, alpha }, d = Dark() ? .42f : .62f, off[4] = { d, d, Dark() ? .45f : .64f, alpha };
        Fill(x, cy - 21.f + i * 10.5f, 7, 7, on >> i & 1 ? lit : off, 1.5f);
    }
}
int Order(const Pad &p) { return p.id == 8 ? -1 : p.id; }

/* compares the rails with what the system says and adds the Joy-Con it has lost by itself */
void Rails(std::vector<Pad> &cur, u64 now) {
    rails::Seen seen;
    seen.dock = Docked();
    for (const Pad &p : cur) {
        const bool l = p.style == Style::Left || (p.style != Style::Right && p.hasLeft), r = p.style == Style::Right || (p.style != Style::Left && p.hasRight);
        if (p.id == 8) {
            seen.on[0] = l; seen.on[1] = r;
            /* only a Joy-Con on the rail gives its colour; taken off, the rail keeps the last one */
            if (l) g_rails[0].look = p.left;
            if (r) g_rails[1].look = p.right;
        } else if (p.style != Style::Other) { seen.air[0] += l; seen.air[1] += r; }
    }
    const auto step = g_watch.Turn(seen, armTicksToNs(now) / 1e9, g_slept);
    g_slept = false;
    for (int i = 0; i < 2; i++) {
        g_rails[i].on = g_watch.On(i);
        if (step[i] == rails::Step::Slid) { g_rails[i].t = now; Keep(0.75f); }
        else if (step[i] == rails::Step::Undo) { g_rails[i].t = 0; Dirty(); }
        if (!g_watch.Kept(i)) continue;
        auto hand = std::find_if(cur.begin(), cur.end(), [](const Pad &p) { return p.id == 8; });
        if (hand == cur.end()) { hand = cur.insert(cur.begin(), Pad{}); hand->id = 8; }
        (i ? hand->hasRight : hand->hasLeft) = true;
        (i ? hand->right : hand->left) = g_rails[i].look;
    }
}
void Take() {
    const bool first = !g_padsT;
    if (!first && Sec(g_padsT) < 0.05f) return;
    const u64 now = g_padsT = Now();
    std::vector<Pad> cur = ReadPads(g_console.model);
    if (g_console.model != Model::Lite) Rails(cur, now);
    if (std::any_of(cur.begin(), cur.end(), [](const Pad &p) { return p.style == Style::Other; })) pad_pict::Prepare();
    for (View &v : g_views) {
        const auto it = std::find_if(cur.begin(), cur.end(), [&](const Pad &p) { return p.id == v.pad.id; });
        if (it == cur.end()) { if (!v.out) { v.out = now; Keep(0.5f); } continue; }
        if (v.out || it->style != v.pad.style) { v.in = now; Keep(0.5f); }
        v.out = 0;
        v.pad = *it;
    }
    for (const Pad &p : cur)
        if (std::none_of(g_views.begin(), g_views.end(), [&](const View &v) { return v.pad.id == p.id; })) {
            View v; v.pad = p;
            if (!first) { v.in = now; Keep(0.5f); }
            g_views.push_back(v);
        }
    std::stable_sort(g_views.begin(), g_views.end(), [](const View &a, const View &b) { return Order(a.pad) < Order(b.pad); });
}

/* a line of the header with its right edge at right and the feet of the digits at bottom */
float Digits(const std::string &t, int size, float right, float bottom, const float c[4]) {
    const text::Box b = text::MeasureUtf8(t, size), zero = text::MeasureUtf8("0", size);
    text::Draw(base::Utf8(t), size, right - b.x1, bottom - zero.y1, c, gfx::Blend());
    return b.x1 - b.x0;
}
float FeetOf(int size, float cy) { const text::Box zero = text::MeasureUtf8("0", size); return cy + (zero.y1 - zero.y0) / 2; }

}  // namespace

void Start() {
    signs::Open();
    g_console = ReadConsole();
    ReadPower(g_info);
    g_powerT = Now();
    Take();
}
void Poll() {
    static int minute = -1;                   /* the clock goes on when nothing else moves */
    g_slept |= Slept();
    if (const int m = (int)(time(nullptr) / 60); m != minute) { minute = m; Dirty(); }
    const Info was = g_info;
    if (Sec(g_powerT) >= 1.f) { g_powerT = Now(); ReadPower(g_info); }
    if (!(was == g_info)) Dirty();
    Take();
}
Info Net() { static Info net; ReadNet(net); return net; }
void TakeNet(const Info &net) {
    const Info was = g_info;
    g_info.wifi = net.wifi; g_info.cable = net.cable; g_info.linked = net.linked; g_info.plane = net.plane;
    if (!(was == g_info)) Dirty();
}
bool Busy() {
    for (auto &r : g_rails) if (r.t && Sec(r.t) < 0.75f) return true;
    for (auto &v : g_views) if ((v.in && Sec(v.in) < kFade + 0.05f) || v.out || v.x.Moving() || v.num.Moving()) return true;
    return false;
}

void Sample(const std::vector<int> &rgb, float cx, float cy, float scale, float alpha) {
    auto of = [&](size_t i) { const int v = i < rgb.size() ? rgb[i] : 0; return Rgb{ (v >> 16 & 255) / 255.f, (v >> 8 & 255) / 255.f, (v & 255) / 255.f }; };
    if (rgb.size() == 2) {
        const Rgb b = of(0), k = of(1);
        const float body[3] = { b.r, b.g, b.b }, keys[3] = { k.r, k.g, k.b };
        pad_pict::Pro(cx, cy, scale, body, keys, Dark(), alpha);
        return;
    }
    const gfx::Xform keep = gfx::XformNow();
    gfx::XformScale(scale, cx, cy);
    JoyCon(cx - 10, cy, false, { of(0), of(1) }, alpha);
    JoyCon(cx + 11, cy, true, { of(2), of(3) }, alpha);
    gfx::XformSet(keep);
}
float Pads(float x, float cy, float alpha) {
    const u64 now = Now();
    g_views.erase(std::remove_if(g_views.begin(), g_views.end(), [](const View &v) { return v.out && Sec(v.out) >= kFade; }), g_views.end());
    /* the console in hands and the first controller are the same player 1: the number is on the one whose own lights are on */
    const bool first = std::any_of(g_views.begin(), g_views.end(), [](const View &v) { return v.pad.id == 0 && !v.out; });
    float end = x;
    for (View &v : g_views) {
        float a = alpha;
        if (v.in) { const float u = std::min(1.f, Sec(v.in) / kFade); a *= 1.f - (1.f - u) * (1.f - u); }
        if (v.out) a *= std::max(0.f, 1.f - Sec(v.out) / kFade);
        const bool num = v.pad.id != 8 || !first;
        const Place p = PlaceOf(v.pad.style);
        v.x.Go(x, now);                                           /* a neighbour is gone or a number went out: the row moves smoothly */
        v.num.Go(num ? 1.f : 0.f, now);
        const float px = v.x.Get(), led = v.num.Get();
        if (led > 0.01f) Lights(px, cy, v.pad.id == 8 ? 1 : v.pad.id + 1, a * led);
        if (a > 0.01f) Picture(v.pad, px + 12.f * led + p.mid, cy, a);
        end = px + 12.f * led + p.w;
        x = roundf(x + (num ? 12.f : 0.f) + p.w + 18.f);
    }
    return end + 18.f;
}

/* a Joy-Con slides on: a line in its colour runs down the edge in 0.22 s, holds and fades out by 0.7 s; slid off — the full line draws back up */
void Streak(float alpha) {
    constexpr float kDraw = 0.22f, kHold = 0.32f, kTotal = 0.7f, kWidth = 8.f;
    for (int i = 0; i < 2; i++) {
        const Rail &r = g_rails[i];
        const float t = r.t ? Sec(r.t) : kTotal;
        if (t >= kTotal) continue;
        Rgb c = r.look.body;
        if (0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b < 0.25f) c = Blend(c, { 1, 1, 1 }, 0.35f);      /* a dark Joy-Con: lighter, or the line is lost */
        const float p = Out(std::min(1.f, t / kDraw)), fade = alpha * (t < kHold ? 1.f : std::max(0.f, 1.f - (t - kHold) / (kTotal - kHold)));
        const float end = r.on ? 720 * p : 720 * (1.f - p), x = i ? 1280 - kWidth : 0.f;
        if (end < 1.f) continue;
        const float glow[4] = { c.r, c.g, c.b, 0.7f * fade }, line[4] = { c.r, c.g, c.b, 0.95f * fade };
        Shadow(x + kWidth / 2, end / 2, kWidth, end, kWidth / 2, 26, glow);
        Fill(x, 0, kWidth, end, line);
        if (p < 1.f && end < 719) {
            const Rgb h = Blend(c, { 1, 1, 1 }, 0.3f);
            const float hot[4] = { h.r, h.g, h.b, 0.9f * fade };
            Shadow(x + kWidth / 2, end, kWidth, 36, kWidth / 2, 20, hot);
        }
    }
}

void Line(float right, float cy, float alpha) {
    const float i = InkOf(), ink[4] = { i, i, i, alpha }, dim[4] = { i, i, i, alpha * 0.25f };
    float num = 0;
    if (g_info.battery >= 0) {
        /* the frame 3 points thick, the cap, the charge in whole points: green on a charger, orange at 15 % and below */
        const float x = roundf(right - 36), y = roundf(cy - 10);
        const float empty[4] = { 0.176f, 0.176f, 0.176f, alpha }, green[4] = { 0.353f, 1.f, 0.047f, alpha }, low[4] = { 1.f, 0.333f, 0.f, alpha };
        if (Dark()) Fill(x + 3, y + 3, 27, 14, empty);
        Fill(x, y, 33, 3, ink); Fill(x, y + 17, 33, 3, ink);
        Fill(x, y + 3, 3, 14, ink); Fill(x + 30, y + 3, 3, 14, ink);
        Fill(x + 33, y + 7, 3, 6, ink);
        Fill(x + 5, y + 5, floorf(1.4f + 0.22f * g_info.battery), 10, g_info.charge == 1 ? green : g_info.battery <= 15 ? low : ink);
        if (g_info.charge == 1) signs::Put(S::Bolt, right + 8, cy, ink);
        else if (g_info.charge == 2) signs::Put(S::Cross, right + 11, cy, ink);
        if (g_info.percent) {
            const float feet = FeetOf(23, cy), per = Digits("%", 17, right - 46, feet, ink) + 2;
            num = Digits(std::to_string(g_info.battery), 23, right - 46 - per, feet, ink) + per + 8;
        }
    }
    /* the network, its middle on the axis; in the airplane mode a plane instead of it, or to the left of a network that works */
    const float axis = roundf(right - 74 - num);
    const bool up = g_info.cable || g_info.wifi >= 0, beside = g_info.plane && up;
    if (g_info.plane) signs::Put(S::Plane, beside ? axis - 30 : axis, cy, ink);
    if (g_info.cable) signs::Put(S::Lan, axis, cy, g_info.linked ? ink : dim);
    else if (up) for (int n = 0; n < 3; n++) signs::Put((S)((int)S::Wave0 + n), axis, cy, n < g_info.wifi ? ink : dim);
    else if (!g_info.plane) signs::Put(S::NoNet, axis, cy, dim);
    const struct tm t = Local((u64)time(nullptr));
    Digits(F("%d:%02d", t.tm_hour, t.tm_min), 25, axis - 34 - (beside ? 28 : 0), FeetOf(25, cy), ink);
}

}  // namespace status

#ifndef RYZ_HOST
/* ---- the console ---- */
extern "C" void __libnx_init_time(void);
namespace status {
namespace {
bool g_psm = false, g_nifm = false;
Rgb Colour(u32 c) { return { (c & 0xFF) / 255.f, (c >> 8 & 0xFF) / 255.f, (c >> 16 & 0xFF) / 255.f }; }
void Put(Colours &to, const HidNpadControllerColor &c) { if (c.main) { to.body = Colour(c.main); to.button = Colour(c.sub); } }
void Pair(Pad &p, HidNpadIdType id) {
    HidNpadControllerColor l{}, r{};
    if (R_SUCCEEDED(hidGetNpadControllerColorSplit(id, &l, &r))) { Put(p.left, l); Put(p.right, r); }
}
}
Console ReadConsole() {
    g_psm = R_SUCCEEDED(psmInitialize());
    g_nifm = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
    Console c;
    SetSysProductModel model = SetSysProductModel_Invalid;
    SetSysHomeMenuScheme scheme{};
    setsysGetProductModel(&model);
    c.model = model == SetSysProductModel_Aula ? Model::Oled : model == SetSysProductModel_Hoag ? Model::Lite : Model::Standard;
    c.shell = Colour(R_SUCCEEDED(setsysGetHomeMenuScheme(&scheme)) && scheme.main_color ? scheme.main_color : 0x323232);
    return c;
}
void Stop() {
    if (g_nifm) nifmExit();
    if (g_psm) psmExit();
    g_nifm = g_psm = false;
}
void ReadPower(Info &i) {
    if (!g_psm) return;
    u32 pct = 0;
    if (R_SUCCEEDED(psmGetBatteryChargePercentage(&pct))) i.battery = (int)std::min<u32>(pct, 100);
    PsmChargerType c = PsmChargerType_Unconnected;
    if (R_FAILED(psmGetChargerType(&c))) c = PsmChargerType_Unconnected;
    i.charge = c == PsmChargerType_NotSupported ? 2 : c != PsmChargerType_Unconnected;
    bool shown = true;
    i.percent = R_FAILED(setsysGetBatteryPercentageFlag(&shown)) || shown;
}
void ReadNet(Info &i) {
    static int fails = 0;
    bool wireless = true;
    const bool off = g_nifm && R_SUCCEEDED(nifmIsWirelessCommunicationEnabled(&wireless)) && !wireless;
    /* RyazhaHome keeps its airplane mode in a file: Wi-Fi may be on inside it */
    FsDirEntryType kind;
    FsFileSystem *sd = fsdevGetDeviceFileSystem("sdmc");
    static const char kFlag[FS_MAX_PATH] = "/config/ryazha-home/flight.flag";
    i.plane = off || (sd && R_SUCCEEDED(fsFsGetEntryType(sd, kFlag, &kind)));
    NifmInternetConnectionType type{};
    NifmInternetConnectionStatus st{};
    u32 bars = 0;
    const bool up = g_nifm && R_SUCCEEDED(nifmGetInternetConnectionStatus(&type, &bars, &st));
    /* one failure is let pass: while it roams nifm answers with an error, the sign must not blink */
    if (!up && (i.cable || i.wifi >= 0) && !i.plane && ++fails < 2) return;
    fails = 0;
    i.cable = up && type == NifmInternetConnectionType_Ethernet;
    i.linked = i.cable && st == NifmInternetConnectionStatus_Connected;
    i.wifi = up && !i.cable ? (int)std::min<u32>(bars, 3) : -1;
}
bool Docked() { return appletGetOperationMode() == AppletOperationMode_Console; }
/* libnx counts time() by the ticks from the start of the program, and they stand still while the console sleeps: after an hour of
 * sleep the clock is an hour late. The time service knows better; when the two part, the count starts anew */
bool Slept() {
    u64 real = 0;
    if (R_FAILED(timeGetCurrentTime(TimeType_Default, &real))) return false;
    const s64 late = (s64)real - (s64)time(nullptr);
    if (late > -2 && late < 2) return false;
    __libnx_init_time();
    base::Log("[app] the clock went on by %lld s without the program", (long long)late);
    return true;
}
std::vector<Pad> ReadPads(Model model) {
    std::vector<Pad> pads;
    const u32 type = hidGetNpadDeviceType(HidNpadIdType_Handheld);
    const bool whole = model == Model::Lite;
    const bool left = whole || (type & HidDeviceTypeBits_HandheldLeft), right = whole || (type & HidDeviceTypeBits_HandheldRight);
    if ((hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld) && (left || right)) {
        Pad p;
        p.id = 8; p.hasLeft = left; p.hasRight = right;
        Pair(p, HidNpadIdType_Handheld);
        pads.push_back(p);
    }
    for (int i = 0; i < 8; i++) {
        const auto id = (HidNpadIdType)(HidNpadIdType_No1 + i);
        const u32 styles = hidGetNpadStyleSet(id);
        if (!styles) continue;
        Pad p;
        p.id = i;
        if (styles & HidNpadStyleTag_NpadJoyDual) {
            p.style = Style::Dual;
            const u32 half = hidGetNpadDeviceType(id);
            p.hasLeft = half & HidDeviceTypeBits_JoyLeft;
            p.hasRight = half & HidDeviceTypeBits_JoyRight;
            if (!p.hasLeft && !p.hasRight) p.hasLeft = p.hasRight = true;      /* not known: both */
            Pair(p, id);
        } else {
            HidNpadControllerColor c{};
            const bool known = R_SUCCEEDED(hidGetNpadControllerColorSingle(id, &c));
            p.style = styles & HidNpadStyleTag_NpadJoyLeft ? Style::Left : styles & HidNpadStyleTag_NpadJoyRight ? Style::Right : Style::Other;
            if (known) Put(p.style == Style::Right ? p.right : p.left, c);
        }
        pads.push_back(p);
    }
    return pads;
}
}
#endif
