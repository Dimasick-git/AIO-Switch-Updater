/*
 * Ryazhenka Updater — the pictures of the tiles (see emblem.hpp): those made for the program, and what is common to all of them.
 * A picture is a thing cut out of its black ground, so on the tile it moves over the same ground, some of them in pieces. To give a
 * tile its picture put <file>_62.png, <file>_168.png and <file>_236.png into resources/avatars; nothing has to be changed here.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "base.hpp"
#include "emblem_stage.hpp"
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace emblem {
using kit::G;
namespace {

struct Tile { const char *file; G sign; u32 tint; };          /* sign, tint — shown until the picture is there */
constexpr Tile kTiles[(int)kOwn] = {
    { "", G::None, 0 },
    { "firmware", G::Download, 0xE8343C }, { "hekate", G::Bolt, 0x1E9DEB }, { "lockpick", G::Key, 0xC99700 }, { "explorer", G::Folder, 0x2FB344 }, { "tuner", G::Wrench, 0xF5741D },
    { "reversenx", G::Tv, 0x7C5CF0 }, { "ryazhatune", G::Music, 0xEC3D7B }, { "sysmodules", G::Puzzle, 0x14A37F }, { "missioncontrol", G::Pad, 0x2F7BF0 }, { "monitor", G::Chart, 0x6FAE1A },
    { "fpslocker", G::Gauge, 0xE8343C }, { "cheats", G::Wand, 0xC13FD0 }, { "add", G::Plus, 0x5B7186 }, { "link", G::Link, 0x4F6D8F }, { "archive", G::Box, 0x4F6D8F },
    { "modules", G::Layers, 0x14A37F }, { "backups", G::Copy, 0x2F7BF0 }, { "health", G::Pulse, 0xE8343C }, { "cleanup", G::Broom, 0xEE9200 }, { "updates", G::Clock, 0x2FB344 },
    { "joycon", G::Drop, 0xF0532D }, { "procon", G::Pad, 0x5B7186 }, { "payload", G::Play, 0x8E4EE8 }, { "network", G::Lan, 0x1E9DEB }, { "browser", G::Globe, 0x4A53C9 },
    { "copy", G::Doc, 0xC99700 }, { "language", G::Talk, 0x2FB344 }, { "hide", G::Show, 0x00A9C9 }, { "changelog", G::History, 0xEC3D7B }, { "about", G::Info, 0x8E4EE8 },
};
/* the own icons on a card. ground — goes on to the edges of the card; 0 — the icon takes all of its square and lies on itself, out of
 * focus. deep — carries letters beside the picture; size — how large it is among the others */
struct Under { u32 ground, deep; float size; };
constexpr Under kUnder[(int)E::Count - (int)kOwn] = {
    { 0, 0x0B0A12, 0.80f }, { 0x373A4D, 0x1B1D28, 1.f }, { 0, 0x1D0E07, 0.80f }, { 0x040102, 0x0B0405, 0.98f }, { 0, 0x140B18, 0.84f }, { 0xF4F4F4, 0x18222B, 0.96f },
    { 0x5D4F4E, 0x292221, 0.96f }, { 0, 0x101A26, 0.80f }, { 0x191919, 0x101113, 1.05f }, { 0xFFFFFF, 0x14242C, 0.86f }, { 0, 0x190F2A, 0.80f }, { 0, 0x170D06, 0.80f },
};
constexpr int kSizes = 3, kSides[kSizes] = { 62, 168, 236 };         /* a question, a card (twice its size: the focus brings it closer), the open card */
constexpr u32 kGround = 0x0A0A0A;             /* the black of the pictures */
int g_pic[(int)kOwn][kSizes];
bool g_there[(int)kOwn];                      /* it has a picture */
u8 g_read[(int)kOwn];                         /* so many of its files are read */
int g_fields[(int)E::Count - (int)kOwn];      /* the shapes of the own icons */
bool g_drawn[(int)E::Count - (int)kOwn];
int g_rest = -1;                              /* all of them at rest, see Bake */
int g_soft = -1;                              /* the own icons out of focus */
bool g_all = false;                           /* nothing is left to prepare */

std::string File(int e, int i) { return std::string("romfs:/avatars/") + kTiles[e].file + "_" + std::to_string(kSides[i]) + ".png"; }
constexpr u32 Room(int side) { return (u32)((side * 4 + 255) & ~255) * side + 512; }
int Fit(float size) { return size <= 70 ? 0 : size <= 140 ? 1 : 2; }

/* a piece of a picture: its box in units */
struct Piece { float l, t, r, b; };
struct Cut {
    const Stage &s; int tex; float light, at;
    void operator()(const Piece &c, const Pose &q, float more = 0) const {
        const float from[4] = { c.l / kCell, c.t / kCell, c.r / kCell, c.b / kCell };
        s.Image(tex, (c.l + c.r) / 2, (c.t + c.b) / 2, c.r - c.l, c.b - c.t, q, std::max(light, more), at, false, from);
    }
};

u32 Shade(u32 c, float k, float add = 0) {
    u32 o = 0;
    for (int i = 16; i >= 0; i -= 8) o |= (u32)lrintf(255 * C01((c >> i & 255) / 255.f * k + add)) << i;
    return o;
}
/* h — since the focus came, p — since the press; −1 — nothing goes on */
void Act(const Stage &s, float h, float p) {
    const int e = (int)s.e;
    const int tex = g_there[e] && g_read[e] == kSizes ? g_pic[e][Fit(kCell * s.k)] : -1;
    if (g_there[e]) {
        s.Chip(kRound, kGround);
        if (tex < 0) return;                  /* not read yet */
    } else {                                  /* the sign of the item: it comes closer, pressed — it gives and springs back */
        const u32 tint = s.tint ? s.tint : kTiles[e].tint;
        s.Chip(kRound, Shade(tint, 0.46f), { Shade(tint, 0.86f), 48, -14, 6, 128, 1 });
        const float size = 50 * s.k * (1 + 0.05f * s.lit + 0.14f * Hump(h, 0, 0.5f) - 0.18f * Hump(p, 0, 0.18f) + 0.12f * Hump(p, 0.14f, 0.46f)), white[4] = { 1, 1, 1, 0.94f * s.alpha };
        kit::Glyph(kTiles[e].sign, s.cx, s.cy - 2.5f * s.k * Hump(h, 0, 0.5f), size, white);
        return;
    }
    Stage in = s; in.k *= 1 + 0.05f * s.lit;
    const Cut cut{ in, tex, 0.20f * Hump(h, 0.10f, 0.90f), Ramp(h, 0.10f, 0.90f) };
    constexpr Piece whole{ 0, 0, 96, 96 };
    if (h < 0 && p < 0) { cut(whole, {}); return; }
    switch (s.e) {
        case E::JoyCon: {                     /* they come apart and click together again; pressed — first one is pulled off and put back, then the other */
            const float off = Ramp(h, 0.02f, 0.24f) - Back(h, 0.42f, 0.62f), pull[2] = { Fast(p, 0.02f, 0.15f) - Back(p, 0.17f, 0.31f), Fast(p, 0.20f, 0.33f) - Back(p, 0.35f, 0.49f) };
            for (int i = 0; i < 2; i++) {
                const float way = i ? 1 : -1, d = 6 * off + 9 * pull[i];
                Pose q; q.px = 48 + way * 19; q.dx = way * d; q.turn = way * (0.07f * off + 0.11f * pull[i]); q.dy = way * -1.2f * off - 2 * pull[i];
                cut(i ? Piece{ 48, 0, 96, 96 } : Piece{ 0, 0, 48, 96 }, q);
            }
            break;
        }
        case E::Firmware: {                   /* a wave goes through the letters; pressed — they sit down and jump one after another */
            static constexpr float edge[4] = { 0, 34.6f, 62.26f, 96 };
            for (int i = 0; i < 3; i++) {
                const float d = 0.04f * i, up = Hump(p, 0.14f + d, 0.50f + d), sit = Hump(p, 0, 0.20f) + 0.6f * Hump(p, 0.48f + d, 0.66f + d);
                Pose q; q.px = (edge[i] + edge[i + 1]) / 2; q.py = 61.4f; q.dy = -8 * Hump(h, 0.03f + 0.13f * i, 0.41f + 0.13f * i) - 10 * up; q.sy = 1 - 0.24f * sit + 0.10f * up; q.sx = 1 - 0.04f * up;
                cut({ edge[i], 0, edge[i + 1], 96 }, q);
            }
            break;
        }
        case E::Explorer: {                   /* the light goes down the tree from folder to file; pressed — the tree folds into its name and opens again */
            static constexpr Piece item[6] = { { 26.9f, 14, 40, 25.2f }, { 32.8f, 25.2f, 46, 34.6f }, { 32.8f, 34.6f, 46, 42.9f }, { 41, 53.4f, 49, 62.2f }, { 41, 62.2f, 49, 71.2f }, { 41, 71.2f, 54, 81 } },
                                   stem[3] = { { 18, 14, 26.9f, 44.8f }, { 26.9f, 25.2f, 32.8f, 42.9f }, { 32.5f, 52.5f, 41, 78 } },
                                   name[5] = { { 0, 42.9f, 18, 54.6f }, { 18, 44.8f, 26.9f, 54.6f }, { 26.9f, 42.9f, 32.5f, 54.6f }, { 32.5f, 42.9f, 52.2f, 52.5f }, { 52.2f, 42.9f, 96, 54.6f } };
            const float fold = Fast(p, 0, 0.18f) - Back(p, 0.24f, 0.64f);
            Pose half[2];
            for (int i = 0; i < 2; i++) { half[i].py = i ? 53 : 44; half[i].sy = 1 - 0.86f * fold; half[i].a = 1 - 0.7f * C01(fold); }
            for (int i = 0; i < 3; i++) cut(stem[i], half[i == 2]);
            for (int i = 0; i < 6; i++) {
                const Piece &c = item[i];
                const float on = Hump(h, 0.03f + 0.11f * i, 0.37f + 0.11f * i);
                Pose q = half[i > 2];
                if (on > 0) { q.px = (c.l + c.r) / 2; q.py = (c.t + c.b) / 2; q.sx = q.sy = 1 + 0.26f * on; q.dx = 2.4f * on; }
                cut(c, q);
            }
            Pose n; n.sx = n.sy = 1 + 0.05f * Hump(p, 0.04f, 0.36f);
            for (auto &c : name) cut(c, n);
            break;
        }
        default: {                            /* it comes closer with a light over it; pressed — it sits down and jumps */
            const float up = Hump(p, 0.14f, 0.52f), sit = Hump(p, 0, 0.20f) + 0.5f * Hump(p, 0.50f, 0.70f);
            Pose q; q.py = 80; q.sx = 1 + 0.06f * Hump(h, 0, 0.7f) + 0.05f * sit; q.sy = 1 + 0.06f * Hump(h, 0, 0.7f) - 0.12f * sit + 0.04f * up; q.dy = -5 * up; q.turn = 0.05f * Wob(h, 1.4f, 3);
            cut(whole, q);
        }
    }
}

}  // namespace

u32 Bytes() {
    u32 n = kOwnBytes, one = 0;
    for (int side : kSides) one += Room(side);
    for (int e = 1; e < (int)kOwn; e++) { FILE *f = fopen(File(e, 0).c_str(), "rb"); g_there[e] = f; if (f) { n += one; fclose(f); } }
    for (int e = (int)kOwn; e < (int)E::Count; e++) if (OwnShapes((E)e)) n += Room(kCell);
    return n;
}

namespace {
/* ---- getting ready ---- a thread reads the files and works out the shapes: one of them takes 10 to 50 ms, and the program has only just come to
 * the screen. Between two frames they are only handed to the video chip */
enum Kind : u8 { K_Tile, K_Shape, K_Part };   /* a file of a tile, the shapes of an own icon, a part of one (ryz_brand.cpp) */
struct Step { Kind kind; int at, size; };
struct Made { Step s; std::vector<u8> px; };  /* no dots — the file is not right, or there is nothing to be made */

std::vector<Step> Steps() {
    std::vector<Step> v;
    for (int e = 1; e < (int)kOwn; e++) if (g_there[e]) for (int i = 0; i < kSizes; i++) v.push_back({ K_Tile, e, i });
    for (int i = 0; i < (int)E::Count - (int)kOwn; i++) v.push_back({ K_Shape, i, 0 });
    for (int i = 0; i < OwnFiles(); i++) v.push_back({ K_Part, i, 0 });
    return v;
}
/* any thread */
void Cook(const Step &s, std::vector<u8> &px) {
    if (s.kind == K_Part) { OwnRead(s.at, px); return; }
    if (s.kind == K_Tile) {
        const std::string file = File(s.at, s.size);
        int w = 0, h = 0;
        if (kit::Decode(base::ReadFile(file.c_str()), px, w, h) && w == kSides[s.size] && h == w) return;
        base::Log("tiles: %s is not right (%d x %d)", file.c_str(), w, h);
        px.clear();
        return;
    }
    const E e = (E)((int)kOwn + s.at);
    const int n = OwnShapes(e);
    if (!n) return;
    px.assign((size_t)kCell * kCell * 4, 0);
    for (int k = 0; k < n; k++) for (int y = 0; y < kCell; y++) for (int x = 0; x < kCell; x++)
        px[((size_t)y * kCell + x) * 4 + k] = (u8)lrintf(255.f * C01(0.5f - OwnField(e, k, { x + 0.5f, y + 0.5f }) / (2 * kRange)));
}
int Hand(int side, const std::vector<u8> &px) { const int id = gfx::PoolCreate(side, side); if (id >= 0) gfx::UpdateRgba(id, px.data()); return id; }
/* outside of a frame */
void Take(const Made &m) {
    const int at = m.s.at;
    if (m.s.kind == K_Part) OwnTake(at, m.px);
    else if (m.s.kind == K_Shape) { g_drawn[at] = true; g_fields[at] = m.px.empty() ? -1 : Hand(kCell, m.px); }
    else if (m.px.empty()) g_there[at] = false;                           /* the sign stays */
    else if (g_there[at]) { g_pic[at][m.s.size] = Hand(kSides[m.s.size], m.px); g_read[at] = (u8)(m.s.size + 1); }
}

std::vector<Step> g_steps;
bool g_begun = false;
size_t g_next = 0;                            /* without the thread: the one to be made now */
#ifndef RYZ_HOST
Thread g_th;
bool g_open = false;
std::mutex g_mx;
std::deque<Made> g_made;
std::atomic<bool> g_run{ true }, g_cooks{ false };
void Worker(void *) {
    for (const Step &s : g_steps) {
        if (!g_run) break;
        Made m{ s, {} };
        Cook(s, m.px);
        std::lock_guard<std::mutex> l(g_mx);
        g_made.push_back(std::move(m));
    }
    g_cooks = false;
}
void Begin() {
    g_cooks = true;
    if (R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2D, 1)) && R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2D, -2))) return;
    if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); return; }
    g_open = true;
}
#endif
}  // namespace

bool Make() {
    if (g_all) return false;
    if (!g_begun) {
        g_begun = true; g_steps = Steps();
#ifndef RYZ_HOST
        Begin();
#endif
    }
#ifndef RYZ_HOST
    if (g_open) {
        for (const u64 t = armGetSystemTick(); armTicksToNs(armGetSystemTick() - t) < 3'000'000;) {
            const bool more = g_cooks;        /* asked before the look into the row: what came last is not left there */
            Made m;
            {
                std::lock_guard<std::mutex> l(g_mx);
                if (!g_made.empty()) { m = std::move(g_made.front()); g_made.pop_front(); }
                else if (more) return true;
                else { g_all = true; break; }
            }
            Take(m);
            kit::Dirty();
        }
        if (g_all) Stop();
        return !g_all;
    }
#endif
    while (g_next < g_steps.size()) {
        Made m{ g_steps[g_next++], {} };
        Cook(m.s, m.px);
        Take(m);
        if (!m.px.empty() || m.s.kind == K_Part) return true;
    }
    g_all = true;
    return false;
}
void Stop() {
#ifndef RYZ_HOST
    g_run = false;
    if (g_open) { threadWaitForExit(&g_th); threadClose(&g_th); g_open = false; }
#endif
}

namespace {
void Play(Stage &s, float hover, float press) {
    if (s.e < kOwn) { Act(s, hover, press); return; }
    const int i = (int)s.e - (int)kOwn;
    if (!g_drawn[i]) return;
    s.fields = g_fields[i];
    OwnAct(s, hover, press);
}
/* the sheet of all at rest; a target always holds the whole frame of 1280 x 720 */
constexpr int kCols = 8, kRows = 6;
constexpr float kCellW = 1280.f / kCols, kCellH = 720.f / kRows, kPut = 117;
static_assert((int)E::Count - 1 <= kCols * kRows);
/* the sheet of the own icons out of focus: only the middle of a cell is used, its edges are mixed with the neighbours */
constexpr int kFarCols = 4, kFarRows = 3;
constexpr float kFarW = 1280.f / kFarCols, kFarH = 720.f / kFarRows, kFarUse = 0.66f * kFarW;
static_assert((int)E::Count - (int)kOwn <= kFarCols * kFarRows);

void Blot(E e, const Card &c, float alpha, float zoom) {
    const int i = (int)e - (int)kOwn;
    const float w = kFarUse / zoom, h = w * c.h / c.w;
    gfx::Quad q = gfx::Rect(c.x + c.w / 2, c.y + c.h / 2, c.w, c.h);
    q.mul[3] = alpha; q.rad = c.rad; q.sw = c.w; q.sh = c.h;
    if (g_soft < 0) {
        const C d(kUnder[i].deep);
        const float dark[4] = { d.v[0], d.v[1], d.v[2], alpha };
        kit::Fill(c.x, c.y, c.w, c.h, dark, c.rad);
        return;
    }
    for (int n = 0; n < 4; n++) {
        q.u[n] = ((i % kFarCols + 0.5f) * kFarW + (q.u[n] - 0.5f) * w) / 1280;
        q.v[n] = ((i / kFarCols + 0.5f) * kFarH + (q.v[n] - 0.5f) * h) / 720;
    }
    q.tex = g_soft; q.sampler = 0; q.mode = gfx::M_IMAGE;
    gfx::Draw(q);
}
void BakeSoft() {
    const int to = gfx::CreateTarget(512, 288), other = to < 0 ? -1 : gfx::CreateTarget(512, 288);
    if (other < 0 || !gfx::BeginTarget(to)) return;
    for (int i = 0; i < (int)E::Count - (int)kOwn; i++) {
        const int row = i / kFarCols;
        gfx::PushClip((int)(row * kFarH), (int)((row + 1) * kFarH));
        Stage s{ (E)((int)kOwn + i), (i % kFarCols + 0.5f) * kFarW, (row + 0.5f) * kFarH, kFarW / kCell, 1, 0, kFarW / kCell, true };
        Play(s, -1, -1);
        gfx::PopClip();
    }
    gfx::End();
    for (int pass = 0; pass < 6; pass++) {
        if (!gfx::BeginTarget(pass & 1 ? to : other)) return;
        gfx::Quad q = gfx::Rect(640, 360, 1280, 720);
        q.tex = pass & 1 ? other : to; q.sampler = 0; q.mode = gfx::M_BLUR;
        q.thick = pass & 1 ? 0 : 2.1f / 512; q.soft = pass & 1 ? 2.1f / 288 : 0;
        gfx::Draw(q);
        gfx::End();
    }
    g_soft = to;
}
}  // namespace

namespace {
void Show(E e, float cx, float cy, float size, float lit, float alpha, float hover, float press, u32 tint, const Card *card) {
    if (e == E::None || e >= E::Count || alpha <= 0.004f) return;
    if (hover >= kHover) hover = -1;
    if (press >= kPress) press = -1;
    /* every picture gives a little under the finger and springs back */
    const float k = size / kCell, give = 1 + 0.07f * Hump(hover, 0, 0.32f) - 0.15f * Hump(press, 0, 0.18f) + 0.08f * Hump(press, 0.14f, 0.42f);
    Stage s{ e, cx, cy, k * give, alpha, lit, k };
    s.tint = tint; s.card = card;
    Play(s, hover, press);
}
}  // namespace
void Draw(E e, float cx, float cy, float size, float lit, float alpha, float hover, float press, u32 tint) { Show(e, cx, cy, size, lit, alpha, hover, press, tint, nullptr); }
void Cover(E e, u32 tint, const Card &c, float cx, float cy, float size, float lit, float alpha, float hover, float press, bool still) {
    if (e == E::None || e >= E::Count || alpha <= 0.004f) return;
    const bool own = e >= kOwn;
    const Under u = own ? kUnder[(int)e - (int)kOwn] : Under{ kGround, kGround, 1.06f };
    if (own && !u.ground) {
        const float veil[4] = { 0, 0, 0, 0.26f * alpha };
        Blot(e, c, alpha, 1 + 0.08f * lit);
        kit::Fill(c.x, c.y, c.w, c.h, veil, c.rad);
        if (still) Rest(e, cx, cy, size * u.size, alpha); else Draw(e, cx, cy, size * u.size, lit, alpha, hover, press);
    } else if (still && (own || g_there[(int)e])) {
        const C g(u.ground);
        const float ground[4] = { g.v[0], g.v[1], g.v[2], alpha };
        kit::Fill(c.x, c.y, c.w, c.h, ground, c.rad);
        Rest(e, cx, cy, size * u.size, alpha);
    } else Show(e, cx, cy, size * u.size, lit, alpha, still ? -1 : hover, still ? -1 : press, tint, &c);
}
u32 Deep(E e, u32 tint) {
    if (e >= kOwn && e < E::Count) return kUnder[(int)e - (int)kOwn].deep;
    if (e == E::None || e >= E::Count) return 0x202020;
    return g_there[(int)e] ? kGround : Shade(tint ? tint : kTiles[(int)e].tint, 0.20f, 0.03f);
}
void Bake() {
    static bool done = false;
    if (done || !g_all) return;
    done = true;
    const int id = gfx::CreateTarget(1024, 576);
    if (id < 0) return;
    gfx::SetClear(0, 0, 0);
    if (!gfx::BeginTarget(id)) return;
    for (int i = 0; i < (int)E::Count - 1; i++) {
        Stage s{ (E)(i + 1), (i % kCols + 0.5f) * kCellW, (i / kCols + 0.5f) * kCellH, kPut / kCell, 1, 0, kPut / kCell, true };
        Play(s, -1, -1);
    }
    gfx::End();
    g_rest = id;
    BakeSoft();
}
void Rest(E e, float cx, float cy, float size, float alpha) {
    if (e == E::None || e >= E::Count || g_rest < 0) { Draw(e, cx, cy, size, 0, alpha); return; }
    const int i = (int)e - 1;
    gfx::Quad q = gfx::Rect(cx, cy, size, size);
    for (int n = 0; n < 4; n++) {             /* half a point inside: the neighbours stay out */
        q.u[n] = ((i % kCols + 0.5f) * kCellW + (q.u[n] - 0.5f) * (kPut - 1)) / 1280;
        q.v[n] = ((i / kCols + 0.5f) * kCellH + (q.v[n] - 0.5f) * (kPut - 1)) / 720;
    }
    q.tex = g_rest; q.sampler = 0; q.mode = gfx::M_IMAGE; q.mul[3] = alpha;
    q.rad = (e == E::Ryz ? 9 : kRound) / kCell * size;
    gfx::Draw(q);
}

}
