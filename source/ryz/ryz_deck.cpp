/*
 * Ryazhenka Updater — the frame of the interface (see deck.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "emblem.hpp"
#include "deck.hpp"
#include "look.hpp"
#include "snd.hpp"
#include "status.hpp"
#include "text.hpp"
#include <cmath>

namespace deck {
using namespace kit;
namespace {

constexpr float kHeadY = 65, kBadgeX = 90, kBadgeR = 30;      /* the header: its middle; the badge is where the avatar of HOME is */
constexpr float kSwap = 0.24f, kFar = 0.04f;                  /* changing the page; how far it goes behind an open capsule */
constexpr float kFootLine = 647, kFootY = 684;
enum { Z_Tab = 1, Z_L, Z_R, Z_Back, Z_Hint };

bool g_open = false, g_ready = false;
Setup g_set;
Capsule g_cap;
int g_tab = 0;
std::vector<std::unique_ptr<Page>> g_stack;   /* pages over the tabs */
std::unique_ptr<Page> g_gone;                 /* closed, still fading */
Page *g_from = nullptr;                       /* what goes away now */
u64 g_moveT = 0, g_pageT = 0, g_drawT = 0, g_quitT = 0;
float g_side = 1;                             /* the new page comes from: 1 — the right, −1 — the left */
float g_lift = 0;                             /* 0 — the tabs in the header, 1 — the title of the page over them */
Page *g_titled = nullptr;                     /* whose title it is: stays while it fades */
float g_depth = 0;                            /* how far the page is behind the open capsule, continuous */
int g_soft = 0;                               /* the blurred picture of the page: 0 — there is none, 1 — the page is drawn into it, 2…7 — so many passes less one have softened it */
float g_rest = 1;                             /* 0 — the capsule is away: the page in front does without it (Page::Quiet) */
struct { float x = 0, vx = 0, w = 0, vw = 0; bool on = false; } g_pill;
Zones g_zone;
struct { bool was = false, moved = false, hit = false, page = false; float x0 = 0, y0 = 0; Zone z; } g_f;
Capsule::Out g_out;                           /* the capsule was answered by a finger: handled together with the keys */
std::function<void(int)> g_askThen;
/* questions that come by themselves (Itself): they wait for the open one, and a press meant for something else does not answer them */
struct Late { G icon; std::string title, text; std::vector<std::string> buttons; std::function<void(int)> then; int focus, danger; Thumb pict; };
std::vector<Late> g_late;
int g_itself = 0;
u64 g_selfT = 0;                              /* when the open question came by itself */
std::function<void(int, int)> g_menuThen;
std::function<void()> g_menuBack;
int g_far[2] = { -1, -1 };                    /* small pictures of the page for the blur */

int Tabs() { return (int)g_set.tabs.size(); }
Page &Front() { return g_stack.empty() ? *g_set.tabs[g_tab] : *g_stack.back(); }
template <class Fn> void Each(Fn f) {
    for (Page *p : g_set.tabs) f(*p);
    for (size_t i = 0; i < g_stack.size(); i++) f(*g_stack[i]);
}

void Settle() {                               /* the animation is over: the closed page is not needed */
    g_from = nullptr;
    if (g_gone) { g_gone->Close(); if (g_titled == g_gone.get()) g_titled = nullptr; g_gone.reset(); }
}
void Move(Page *from, float side) {
    if (g_from != from) g_from = from;
    g_side = side;
    g_moveT = Now();
    Aim().Cut();
    Front().Enter();
    Keep(kSwap + 0.1f);
}
void Turn(int i) {
    if (i == g_tab || i < 0 || i >= Tabs() || !g_stack.empty()) return;
    Settle();
    Page *was = &Front();
    was->Leave();
    const float side = i > g_tab ? 1.f : -1.f;
    g_tab = i;
    Move(was, side);
}

/* ---- the answers of the capsule ---- */
Act Route(const Capsule::Out &o) {
    using K = Capsule::K;
    if (o.k == K::None) return Act::None;
    if (g_cap.tag >= kTagPage) return Front().Answer(o);
    if (g_cap.tag == kTagMenu) {
        if (o.k == K::Back) { auto back = std::move(g_menuBack); g_menuBack = nullptr; g_menuThen = nullptr; if (back) back(); else g_cap.Close(); return Act::None; }
        if (auto f = g_menuThen) f(o.i, o.dir);          /* a copy: it may open another list */
        return Act::None;
    }
    auto f = std::move(g_askThen);
    g_askThen = nullptr;
    g_cap.Close();
    if (f) f(o.k == K::Button ? o.i : -1);
    return Act::None;
}
/* leaving breaks something off: the user decides */
bool Stops() {
    const std::string s = g_set.stops ? g_set.stops() : "";
    if (s.empty()) return false;
    Ask(G::Power, T("Выйти из программы?", "Quit the program?", "Programm beenden?", "Quitter le programme ?", "¿Salir del programa?", "Uscire dal programma?"), s,
        { T("Остаться", "Stay", "Bleiben", "Rester", "Quedarse", "Resta"), T("Выйти", "Quit", "Beenden", "Quitter", "Salir", "Esci") }, [](int i) { if (i == 1 && g_set.quit) g_set.quit(); }, 1);
    return true;
}
void Leave() {
    if (g_set.stay && g_set.stay()) {
        Say(G::Warn, T("Идёт запись на карту — дождитесь конца", "Writing to the card — wait until it ends", "Schreibvorgang läuft — bitte warten", "Écriture sur la carte — patientez", "Se está escribiendo en la tarjeta: espera", "Scrittura sulla scheda: attendi la fine"));
        snd::Play(snd::Bad);
        return;
    }
    if (Stops()) return;
    if (g_set.guest || (g_quitT && Sec(g_quitT) < 2.6f)) { g_quitT = 0; if (g_set.quit) g_set.quit(); return; }
    g_quitT = Now();
    Say(G::Power, T("Ещё раз B — выйти из программы", "Press B again to quit", "Zum Beenden nochmals B drücken", "Appuyez encore sur B pour quitter", "Pulsa B otra vez para salir", "Premi di nuovo B per uscire"));
}

/* ---- the header ---- */
struct Strip { float x = 0, all = 0, w[kMaxPages] = {}; int count[kMaxPages] = {}; };
/* the width of each tab, where they start and how much room they take; long words get less padding and the strip moves to the left: the clock,
 * the network and the battery at the right need room from x = 935 */
Strip Measure() {
    Strip s;
    const int n = Tabs();
    for (int i = 0; i < n; i++) {
        s.count[i] = g_set.tabs[i]->Count();
        s.w[i] = LineW(g_set.tabs[i]->Name(), 21) + (s.count[i] ? 30 : 0);
        s.all += s.w[i];
    }
    const float pad = std::max(12.f, std::min(26.f, (540.f - s.all) / (2 * n)));
    for (int i = 0; i < n; i++) s.w[i] += 2 * pad;
    s.all += 2 * pad * n;
    s.x = std::min(640 - s.all / 2, 888 - s.all);
    return s;
}
void Badge(G g, float alpha, float in) {
    if (alpha <= 0.f) return;
    Glyph(g, kBadgeX, kHeadY, kBadgeR * 1.42f * Mix(0.8f, 1.f, in), Inks(alpha).hot);
}
void DrawTabs(float alpha, bool live) {
    if (alpha <= 0.004f) return;
    const Ink k = Inks(alpha);
    const Strip s = Measure();
    const std::string note = g_set.note ? g_set.note() : "";
    const float room = std::min(210.f, s.x - 60 - 138);
    Line(g_set.title, 26, 138, note.empty() ? 74 : 63, k.fg, 0, room, 0.8f);
    Line(note, 18, 138, 89, k.dim, 0, room);
    float bg[4];
    constexpr float kH = 52;
    const float x0 = s.x, all = s.all, y = kHeadY - kH / 2;
    Set(bg, k.fg, alpha * (Dark() ? 0.075f : 0.055f));
    Fill(x0 - 4, y, all + 8, kH, bg, kH / 2);
    Set(bg, k.fg, alpha * (Dark() ? 0.15f : 0.10f));
    Fill(x0 + g_pill.x, y + 4, g_pill.w, kH - 8, bg, kH / 2 - 4);
    float x = x0;
    for (int i = 0; i < Tabs(); i++) {
        const float cx = x + s.w[i] / 2 - (s.count[i] ? 15 : 0);
        const float tw = Line(g_set.tabs[i]->Name(), 21, cx, kHeadY + 8, i == g_tab ? k.hot : k.dim, 1);
        if (s.count[i]) {
            const std::string n = s.count[i] > 99 ? "99" : std::to_string(s.count[i]);
            const float bw = std::max(24.f, LineW(n, 15) + 14), nx = cx + tw / 2 + 10;
            float ac[4], ink[4]; look::Accent(ac, alpha);
            const float d = ac[0] * 0.30f + ac[1] * 0.59f + ac[2] * 0.11f > 0.55f ? 0.08f : 1.f;
            ink[0] = ink[1] = ink[2] = d; ink[3] = alpha;
            Fill(nx, kHeadY - 12, bw, 24, ac, 12);
            Line(n, 15, nx + bw / 2, kHeadY + 6, ink, 1);
        }
        const float part = g_set.tabs[i]->Progress();
        if (part >= 0.f) Progress(cx - tw / 2, y + kH - 11, tw, 3, part, alpha);
        if (live) g_zone.Add(Z_Tab, x, y - 8, s.w[i], kH + 16, i);
        x += s.w[i];
    }
    Line(FKey("L"), 26, x0 - 34, kHeadY + 10, k.faint, 1);
    Line(FKey("R"), 26, x0 + all + 34, kHeadY + 10, k.faint, 1);
    if (!live) return;
    g_zone.Add(Z_L, x0 - 66, y - 8, 60, kH + 16);
    g_zone.Add(Z_R, x0 + all + 6, y - 8, 60, kH + 16);
}
void DrawHeader(float alpha) {
    const float lift = Smooth(g_lift), shift = 26.f;
    float bg[4]; Set(bg, Inks(alpha).fg, alpha * (Dark() ? 0.12f : 0.08f));
    Fill(kBadgeX - kBadgeR, kHeadY - kBadgeR, 2 * kBadgeR, 2 * kBadgeR, bg, kBadgeR);
    const G own = g_titled && g_titled->Icon() != G::None ? g_titled->Icon() : g_set.badge;
    if (own == g_set.badge) Badge(g_set.badge, alpha, 1);
    else { Badge(g_set.badge, alpha * (1 - lift), 1 - lift); Badge(own, alpha * lift, lift); }
    const gfx::Xform keep = gfx::XformNow();
    if (lift < 1.f) { gfx::XformShift(-shift * lift, 0); DrawTabs(alpha * (1 - C01(lift * 1.6f)), g_stack.empty()); gfx::XformSet(keep); }
    if (lift > 0.f && g_titled) {
        const Ink k = Inks(alpha * C01(lift * 1.6f - 0.6f));
        gfx::XformShift(shift * (1 - lift), 0);
        const std::string note = g_titled->Note();
        Line(g_titled->Name(), 26, 138, note.empty() ? 74 : 63, k.fg, 0, 760, 0.8f);
        Line(note, 18, 138, 89, k.dim, 0, 760);
        gfx::XformSet(keep);
    }
    if (!g_stack.empty()) g_zone.Add(Z_Back, kBadgeX - 46, kHeadY - 44, 300, 88);
}
/* where the plate of the chosen tab goes: the widths depend on the language and on the numbers on the tabs */
void StepPill(float dt) {
    const Strip s = Measure();
    float x = 0;
    for (int i = 0; i < g_tab; i++) x += s.w[i];
    const float w = s.w[g_tab];
    if (!g_pill.on) { g_pill.x = x; g_pill.w = w; g_pill.vx = g_pill.vw = 0; g_pill.on = true; return; }
    if (g_pill.x == x && g_pill.w == w && g_pill.vx == 0.f) return;
    Spring(g_pill.x, g_pill.vx, x, 22, dt);
    Spring(g_pill.w, g_pill.vw, w, 22, dt);
    Dirty();
}

/* ---- the footer ---- */
void DrawFooter(float alpha) {
    const Ink k = Inks(alpha);
    const float ink = Dark() ? 1.f : 0.176f, line[4] = { ink, ink, ink, alpha };
    Fill(30, kFootLine, 1220, 1, line);
    const float from = status::Pads(43, kFootY, alpha);
    Hints f;
    const char *ok = T("Выбрать", "Select", "Auswählen", "Choisir", "Elegir", "Scegli");
    if (g_cap.Now() == Capsule::Mode::Ask) f.push_back({ "A", g_cap.tag == kTagTell ? "OK" : ok });
    else if (g_cap.Now() == Capsule::Mode::Sheet) f.push_back({ "A", ok });
    else Front().Footer(f);
    const bool root = g_stack.empty() && !g_cap.Modal() && !Front().Inside();
    if (root) f.push_back({ "Plus", T("Меню", "Menu", "Menü", "Menu", "Menú", "Menu") });
    f.push_back({ "B", root && !g_set.guest ? T("Выход", "Quit", "Beenden", "Quitter", "Salir", "Esci") : T("Назад", "Back", "Zurück", "Retour", "Atrás", "Indietro") });
    /* all at their usual size, or everything a little smaller: a long language, many controllers */
    float need = 0;
    for (auto &[key, what] : f) need += LineW(what, 22) + 32 + 38;
    const float sq = std::min(1.f, (1216 - from - 10) / std::max(1.f, need));
    const int size = std::max(16, (int)(22 * sq));
    float x = 1216;
    static const struct { const char *k; u64 b; } keys[] = { { "A", HidNpadButton_A }, { "B", HidNpadButton_B }, { "X", HidNpadButton_X }, { "Y", HidNpadButton_Y }, { "Plus", HidNpadButton_Plus }, { "Minus", HidNpadButton_Minus } };
    for (auto &[key, what] : f) {
        const float w = LineW(what, size), end = x;
        Line(what, size, x, kFootY + size * 0.36f, k.fg, 2);
        x -= w + 5;
        Line(FKey(key.c_str()), size + 5, x, kFootY + (size + 5) * 0.40f, k.fg, 2);
        x -= size + 5;
        int b = 0;
        for (int i = 0; i < 6; i++) if (key == keys[i].k) b = (int)keys[i].b;
        if (b) g_zone.Add(Z_Hint, x - 14, kFootLine + 2, end - x + 28, 70, b);
        x -= 38 * sq;
    }
}

float Swap() { return g_moveT ? C01(Sec(g_moveT) / kSwap) : 1.f; }
float Come(float u) { return !g_from ? 1.f : C01((u - 0.3f) / 0.7f); }
float Since(u64 &t) {
    const float dt = t ? std::min(1 / 30.f, armTicksToNs(Now() - t) / 1e9f) : 0.f;
    t = Now();
    return dt;
}
/* everything but the capsule and the footer */
void DrawPage(float alpha) {
    const float dt = Since(g_pageT);
    kit::FrameStart();
    g_zone.Clear();
    StepPill(dt);
    /* the old page leaves to its side and fades, the new one comes from the other */
    const float u = Swap(), in = Come(u);
    const gfx::Xform keep = gfx::XformNow();
    if (u < 0.5f && g_from) {
        const float q = u / 0.5f;
        gfx::XformShift(-g_side * 46.f * q * q, 0);
        const bool ghost = Aim().ghost;
        Aim().ghost = true;
        g_from->Draw(alpha * (1.f - Smooth(q)), dt);
        Aim().ghost = ghost;
        gfx::XformSet(keep);
    }
    if (in > 0.f) {
        gfx::XformShift(g_side * 46.f * (1.f - Out(in)), 0);
        Front().Draw(alpha * Smooth(in), dt);
        gfx::XformSet(keep);
    }
    DrawHeader(alpha);
    status::Line(1216, kHeadY, alpha);
}
void Backdrop() {
    float c[4]; look::Clear(c); c[3] = 1;
    Fill(0, 0, 1280, 720, c);
}
/* the page in a small picture, softened: what is seen behind an open capsule. −1 — not available, then it is just darker. One frame draws the
 * page into it, the next three soften it by two passes each: it has hardly begun to show through by then, and no frame does much. Then it
 * stays as it is, under such a blur the page does not change; only another theme or language asks for a new one, made at once */
int Blurred() {
    if (g_far[0] < 0) return -1;
    static int as = -1;
    const int now = Dark() + 2 * Lang();
    const bool again = g_soft && now != as;
    if (!g_soft || again) {
        if (!gfx::BeginTarget(g_far[0])) return -1;
        Backdrop();
        Aim().ghost = true;
        DrawPage(1.f);
        Aim().ghost = false;
        gfx::End();
        as = now; g_soft = 1;
        if (!again) return g_far[0];
    }
    for (int n = again ? 6 : 2; n && g_soft < 7; n--, g_soft++) {
        const int pass = g_soft - 1, from = g_far[pass & 1], to = g_far[1 - (pass & 1)];
        if (!gfx::BeginTarget(to)) return -1;
        gfx::Quad q = gfx::Rect(640, 360, 1280, 720);
        q.tex = from; q.sampler = 0; q.mode = gfx::M_BLUR;
        q.thick = pass & 1 ? 0 : 1.6f / 320; q.soft = pass & 1 ? 1.6f / 180 : 0;
        gfx::Draw(q);
        gfx::End();
    }
    return g_far[(g_soft - 1) & 1];
}

}  // namespace

/* ---- the life ---- */
bool Open(const Setup &s, int tab) {
    if (g_open || s.tabs.empty() || (int)s.tabs.size() > kMaxPages) return false;
    if (!g_ready) {
        if (!text::Ready()) return false;
        g_far[0] = gfx::CreateTarget(320, 180);
        g_far[1] = g_far[0] < 0 ? -1 : gfx::CreateTarget(320, 180);
        if (g_far[1] < 0) g_far[0] = -1;
        g_ready = true;
    }
    GlyphsOpen();
    g_open = true;
    g_set = s;
    g_tab = tab >= 0 && tab < Tabs() ? tab : 0;
    g_moveT = g_pageT = g_drawT = g_quitT = 0;
    g_from = g_titled = nullptr;
    g_lift = g_depth = 0; g_rest = 1; g_soft = 0;
    g_pill.on = false;
    g_f = {}; g_out = {};
    g_late.clear(); g_selfT = 0;
    g_cap.Reset();
    Each([](Page &p) { p.Open(); });
    Front().Enter();
    Keep(0.6f);
    return true;
}
void Close() {
    if (!g_open) return;
    Front().Leave();
    Settle();
    while (!g_stack.empty()) { g_stack.back()->Close(); g_stack.pop_back(); }
    Each([](Page &p) { p.Close(); });
    g_open = false;
    g_titled = nullptr;
    g_askThen = nullptr; g_menuThen = nullptr; g_menuBack = nullptr;
    g_late.clear();
    g_cap.Reset();
    g_zone.Clear();
    TextReset();
}
void Push(std::unique_ptr<Page> p) {
    if (!g_open || !p) return;
    Settle();
    Page *was = &Front();
    was->Leave();
    p->Open();
    g_titled = p.get();
    g_stack.push_back(std::move(p));
    Move(was, 1);
}
void Pop() {
    if (!g_open || g_stack.empty()) return;
    Settle();
    g_gone = std::move(g_stack.back());
    g_stack.pop_back();
    g_gone->Leave();
    g_titled = g_stack.empty() ? g_gone.get() : g_stack.back().get();
    Move(g_gone.get(), -1);
}
bool Top(const Page *p) { return g_open && &Front() == p; }
const Page *Shown() { return g_open ? &Front() : nullptr; }
void Show(int tab) { if (g_open) Turn(tab); }
int Tab() { return g_tab; }
void OpenMenu() { snd::Play(snd::Open); if (g_set.menu) g_set.menu(); }
void Quit() { if (!Stops() && g_set.quit) g_set.quit(); }

void Update(u64 down, bool left, bool right, bool up, bool dn) {
    if (!g_open) return;
    Each([](Page &p) { p.Sync(); });
    if (g_from && Swap() >= 1.f) { Settle(); Dirty(); }
    if (g_cap.Expired()) Dirty();
    if (!g_late.empty() && !g_cap.Modal()) {
        Late q = std::move(g_late.front());
        g_late.erase(g_late.begin());
        const Itself by;
        Ask(q.icon, q.title, q.text, std::move(q.buttons), std::move(q.then), q.focus, q.danger, std::move(q.pict));
    }
    if (g_selfT && g_cap.Modal() && Sec(g_selfT) < 0.5f) { down = 0; left = right = up = dn = false; }
    Act act = Act::None;
    if (g_out.k != Capsule::K::None || g_cap.Modal()) {
        const Capsule::Out o = g_out.k != Capsule::K::None ? g_out : g_cap.Key(down, left, right, up, dn);
        g_out = {};
        act = Route(o);
    } else if (g_cap.Offers() && (down & HidNpadButton_X)) {
        Capsule::Out o; o.k = Capsule::K::Action;
        act = Route(o);
    } else if (g_stack.empty() && (down & (HidNpadButton_L | HidNpadButton_R))) {
        const int t = g_tab + (down & HidNpadButton_R ? 1 : -1);
        if (t >= 0 && t < Tabs()) { Turn(t); snd::Play(snd::Row); }
        else { g_pill.vx = t < 0 ? -420.f : 420.f; Dirty(); snd::Play(snd::Wall); }      /* the plate jumps towards the end and comes back */
    } else if (g_stack.empty() && !Front().Inside() && (down & HidNpadButton_Plus)) OpenMenu();
    else act = Front().Keys(down, left, right, up, dn);
    if (act != Act::Back) return;
    if (g_stack.empty()) Leave();
    else { snd::Play(snd::Back); Pop(); }
}

u64 Touch(bool down, float x, float y) {
    if (!g_open) return 0;
    auto &f = g_f;
    Capsule::Out o;
    if (g_cap.Touch(down, x, y, o)) {
        if (o.k != Capsule::K::None) g_out = o;
        if (f.page) { f.page = false; Front().Touch(false, -1e4f, -1e4f); }     /* a list opened under the finger */
        f.was = false;
        return 0;
    }
    if (down && !f.was) {
        f.was = true; f.moved = false; f.x0 = x; f.y0 = y;
        const Zone *z = g_zone.At(x, y);
        f.hit = z != nullptr;
        if (z) f.z = *z;
        f.page = !f.hit;
    }
    if (f.page) {
        if (!down) f.was = f.page = false;
        return Front().Touch(down, x, y);
    }
    if (down) { if (fabsf(x - f.x0) > 20 || fabsf(y - f.y0) > 20) f.moved = true; return 0; }
    if (!f.was) return 0;
    f.was = false;
    const Zone *z = g_zone.At(x, y);
    if (f.moved || !z || z->id != f.z.id || z->arg != f.z.arg) return 0;
    switch (z->id) {
        case Z_L: return HidNpadButton_L;
        case Z_R: return HidNpadButton_R;
        case Z_Back: return HidNpadButton_B;
        case Z_Hint: return (u64)z->arg;
        default: if (z->arg != g_tab) { Turn(z->arg); snd::Play(snd::Row); } return 0;
    }
}

void Frame(float alpha) {
    if (!g_open) return;
    look::FrameStart();
    text::FrameStart();
    emblem::Bake();
    const bool over = g_cap.Modal() || g_depth > 0.f;
    if (!over) g_soft = 0;
    const int behind = over ? Blurred() : -1;
    float bg[3]; look::Clear(bg);
    gfx::SetClear(bg[0], bg[1], bg[2]);
    if (!gfx::Begin()) return;
    const float outer = gfx::AlphaMul();
    gfx::SetAlphaMul(outer * alpha);
    Backdrop();
    const float far = Smooth(g_depth);
    const gfx::Xform keep = gfx::XformNow();
    if (far > 0.f) gfx::XformScale(1.f - kFar * far, 640, 360);
    if (far < 1.f || behind < 0) DrawPage(1.f);
    else g_zone.Clear();                      /* the picture covers the page: nothing to draw, nothing to touch */
    gfx::XformSet(keep);
    const float dt = Since(g_drawT);
    if (far > 0.f) {
        if (behind >= 0) {
            /* goes away together with the page: the coordinates of the picture are stretched, beyond its edge the last points continue */
            gfx::Quad q = gfx::Rect(640, 360, 1280, 720);
            const float k = 1.f - kFar * far;
            for (int i = 0; i < 4; i++) { q.u[i] = 0.5f + (q.u[i] - 0.5f) / k; q.v[i] = 0.5f + (q.v[i] - 0.5f) / k; }
            q.tex = behind; q.sampler = 0; q.mode = gfx::M_IMAGE; q.mul[3] = far;
            gfx::Draw(q);
        }
        const float c[4] = { 0.025f, 0.04f, 0.065f, (Dark() ? 0.28f : 0.215f) * (behind >= 0 ? 1.f : 1.8f) * far };
        Fill(0, 0, 1280, 720, c);
    }
    if (const float to = g_cap.Modal() ? 1.f : 0.f; g_depth != to) {
        g_depth = to > g_depth ? std::min(to, g_depth + dt / 0.26f) : std::max(to, g_depth - dt / 0.24f);
        Dirty();
    }
    if (const float to = g_stack.empty() ? 0.f : 1.f; g_lift != to) {
        g_lift = to > g_lift ? std::min(to, g_lift + dt / 0.26f) : std::max(to, g_lift - dt / 0.26f);
        if (to <= 0.f && g_lift <= 0.f) g_titled = nullptr;           /* in the very first frame no time has passed yet */
        Dirty();
    }
    const float u = Swap(), in = Come(u);
    DrawFooter(1.f);
    if (const float to = g_cap.Now() == Capsule::Mode::Info && Front().Quiet() ? 0.f : 1.f; g_rest != to) {
        g_rest = to > g_rest ? std::min(to, g_rest + dt / 0.18f) : std::max(to, g_rest - dt / 0.22f);
        Dirty();
    }
    if (g_rest > 0.f) {                       /* where it does not rest it comes from below and goes back there */
        const gfx::Xform stay = gfx::XformNow();
        gfx::XformShift(0, 44.f * (1.f - Out(g_rest)));
        g_cap.Draw(Smooth(g_rest), [&](float x, float y, float w, float a, bool full) {
            if (u < 0.5f && g_from) { Aim().ghost = true; g_from->Head(x, y, w, a * (1.f - Smooth(u / 0.5f)), full); Aim().ghost = false; }
            Front().Head(x, y, w, a * Smooth(in), full);
        });
        gfx::XformSet(stay);
    }
    Aim().Over();
    status::Streak(1.f);
    gfx::SetAlphaMul(outer);
    gfx::End();
}
bool Busy() {
    if (!g_open) return false;
    bool busy = kit::Moving() || g_cap.Busy() || g_from || status::Busy();
    Each([&](Page &p) { busy = busy || p.Busy(); });
    return busy;
}

/* ---- for the pages ---- */
Capsule &Cap() { return g_cap; }
Itself::Itself() { g_itself++; }
Itself::~Itself() { g_itself--; }
void Say(G icon, const std::string &text) {
    if (g_cap.Modal()) return;                /* a list or a question is more important */
    g_cap.tag = 0;
    g_cap.Message(icon, text);
}
void Ask(G icon, const std::string &title, const std::string &text, std::vector<std::string> buttons, std::function<void(int)> then, int focus, int danger, Thumb pict) {
    if (g_itself && g_cap.Modal()) { g_late.push_back({ icon, title, text, std::move(buttons), std::move(then), focus, danger, std::move(pict) }); return; }
    g_selfT = g_itself ? Now() : 0;
    g_askThen = std::move(then);
    g_cap.Ask(icon, title, text, std::move(buttons), focus, danger, std::move(pict));
    g_cap.tag = g_askThen ? kTagQuit : kTagTell;
    snd::Play(snd::Open);
}
void Tell(G icon, const std::string &title, const std::string &text) { Ask(icon, title, text, { "OK" }, nullptr); }
void Menu(std::vector<Row> rows, std::function<void(int, int)> then, int focus) {
    g_menuThen = std::move(then);
    g_menuBack = nullptr;
    g_cap.Sheet(std::move(rows), focus);
    g_cap.tag = kTagMenu;
}

void CapLine(float x, float y, float w, float alpha, const Thumb &thumb, const std::string &title, const std::string &sub, const std::vector<CapButton> &buttons, int focus, Zones *zones, int id) {
    const Ink k = Inks(alpha);
    const int n = (int)buttons.size();
    const float cy = y + kCapH / 2, tx = x + (thumb ? 104 : 44), right = n ? ButtonX(0, n) - kBtnR - 22 : x + w - 44;
    if (thumb) thumb(x + 54, cy, 62, alpha);
    Line(title, 25, tx, sub.empty() ? cy + 9 : cy - 4, k.fg, 0, right - tx, 0.82f);
    Line(sub, 18, tx, cy + 25, k.dim, 0, right - tx, 0.84f);
    for (int i = 0; i < n; i++) {
        const CapButton &b = buttons[i];
        const float bx = ButtonX(i, n);
        RoundButton(bx, cy, kBtnR, b.icon, i == focus, b.strong, b.enabled, alpha);
        if (zones) zones->Add(id, bx - kBtnStep / 2, y, kBtnStep, kCapH, i);
        if (i != focus) continue;
        const float lw = LineW(b.label, 23);
        Line(b.label, 23, std::min(bx, 1280 - 60 - lw / 2), kCapBottom + 31, k.hot, 1);
    }
}
void Nothing(G icon, const std::string &title, const std::string &text, const std::string &button, float alpha, Zones *zones, int id, float mid) {
    const Ink k = Inks(alpha);
    const float cx = 640;
    const int lines = text.empty() ? 0 : Para(text, 20, 0, 0, 700, 28, k.dim, 4, false);
    float y = mid - (72 + 44 + lines * 28 + (button.empty() ? 0 : 84)) / 2.f;
    float bg[4]; Set(bg, k.fg, alpha * (Dark() ? 0.07f : 0.05f));
    Fill(cx - 38, y, 76, 76, bg, 38);
    Glyph(icon, cx, y + 38, 46, k.dim);
    y += 76 + 40;
    Line(title, 27, cx, y, k.fg, 1, 900);
    if (lines) Para(text, 20, cx, y + 36, 700, 28, k.dim, 4, true, 1);
    y += 36 + lines * 28 - 4;
    if (button.empty()) return;
    const float w = std::max(230.f, LineW(button, 21) + 64);
    Fill(cx - w / 2, y, w, 56, k.tile, 28);
    Line(button, 21, cx, y + 36, k.fg, 1);
    if (!g_cap.Modal()) Aim().Draw(Spot::Empty, 1, nullptr, false, cx - w / 2, y, w, 56, alpha, 4.f, 28.f);
    if (zones) zones->Add(id, cx - w / 2, y - 4, w, 64);
}

}  // namespace deck
