/*
 * Ryazhenka Updater — a shelf of cards (see shelf.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "shelf.hpp"
#include "emblem.hpp"
#include "jobs.hpp"
#include "look.hpp"
#include "notes.hpp"
#include "pages.hpp"
#include "snd.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

namespace shelf {
using namespace kit;
using deck::Act;
using deck::kBottom;
using deck::kLeft;
using deck::kRoom;
using deck::kTop;
namespace {

constexpr float kCardW = 232, kCardH = 136, kGap = 16, kStep = kCardW + kGap, kGridY = kBottom - 2 * kCardH - kGap, kChipY = kTop + 19, kGrow = 0.34f, kFullH = 344;
/* the picture of a card and of the open one; the focus comes and goes; how long a pressed card is seen before it does its work */
constexpr float kPictY = 55, kIcon = 110, kOpen = 250, kFillIn = 0.24f, kFillOut = 0.20f, kLead = 0.15f;
constexpr float kTextX = kLeft + 38, kTextW = 560, kTextY = kTop + 112, kTextH = kBottom - 20 - kTextY;
enum { Z_Card = 1, Z_Chip, Z_Btn };
enum class At : u8 { Cards, Chips, Caps };

/* a card of the colour a with a disc of the colour b on it, its middle at (cx, cy) */
void Spread(float x, float y, float w, float h, float rad, const float a[4], const float b[4], float cx, float cy, float r) {
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);
    for (int i = 0; i < 4; i++) { q.u[i] = q.x[i] - cx; q.v[i] = q.y[i] - cy; q.black[i] = a[i]; q.white[i] = b[i]; }
    q.mode = gfx::M_FILL; q.rad = rad; q.thick = r; q.soft = 1.2f;
    gfx::Draw(q);
}
float Since(u64 t) { const u64 n = Now(); return !t || n < t ? -1.f : armTicksToNs(n - t) / 1e9f; }
float Dip(float t, float len) { if (t < 0 || t >= len) return 0; const float s = sinf(3.14159265f * t / len); return s * s; }
/* what a card remembers: since when the focus is on it and since when it is pressed, how much of the focus, the finger on it */
struct Life { u64 hover = 0, press = 0; float lit = 0, held = 0; };
/* a small round sign in the corner; hot — in the colour of the theme */
void Mark(float cx, float cy, G g, bool hot, float alpha) {
    const float bg[4] = { 0.05f, 0.05f, 0.05f, 0.78f * alpha }, fg[4] = { 1, 1, 1, alpha }, dark[4] = { 0.08f, 0.08f, 0.08f, alpha };
    float ac[4]; look::Accent(ac, alpha);
    const bool light = ac[0] * 0.30f + ac[1] * 0.59f + ac[2] * 0.11f > 0.55f;
    Fill(cx - 14, cy - 14, 28, 28, hot ? ac : bg, 14);
    Glyph(g, cx, cy, 22, hot && light ? dark : fg);
}

/* a card without its words. hover, press — seconds since then, a negative one — at rest; still — the picture as one piece */
void Poster(const Item &i, float x, float y, float w, float h, float rad, float alpha, float lit, float hover = -1, float press = -1, bool still = false) {
    if (alpha <= 0.004f) return;
    emblem::Cover(i.pict, i.colour, { x, y, w, h, rad }, x + w / 2, y + kPictY, kIcon, lit, alpha, hover, press, still);
    if (press >= 0 && press < 0.5f) {         /* a light runs over it from under the finger */
        const float no[4] = { 1, 1, 1, 0 }, light[4] = { 1, 1, 1, 0.24f * alpha * (1 - Smooth(press / 0.5f)) };
        Spread(x, y, w, h, rad, no, light, x + w / 2, y + kPictY, (hypotf(w / 2, h - kPictY) + 3) * Out(press / 0.42f));
    }
}
/* over the picture: the name, the sign or the ring of the work. sharp — how well the words are seen */
void CardInk(const Item &i, float x, float y, float w, float h, float rad, float alpha, float sharp) {
    if (alpha <= 0.004f) return;
    const jobs::State *runs = jobs::Of(i.id);
    const float d[4] = { 0, 0, 0, 0.86f * alpha }, t[4] = { 1, 1, 1, sharp }, cx = x + w / 2, cy = y + h / 2 - 9;
    Fade(x, y + h * 0.40f, w, h * 0.60f, d, rad, false, 0.66f);           /* even under the name, whatever the picture has there */
    if (runs) {
        const auto &j = *runs;
        const float c[4] = { 0, 0, 0, 0.56f * alpha }, disc[4] = { 0, 0, 0, 0.74f * sharp }, track[4] = { 1, 1, 1, 0.25f * sharp };
        float ac[4]; look::Accent(ac, sharp);
        Fill(x, y, w, h, c, rad);
        Fill(cx - 30, cy - 30, 60, 60, disc, 30);              /* the sign does not show through the number */
        if (j.wait) Glyph(G::Clock, cx, cy, 30, t);
        else {
            Ring(cx, cy, 30, 4.5f, track);
            Arc(cx, cy, 30, 4.5f, std::max(0.02f, j.Whole()), ac);
            Line(F("%d", (int)(C01(j.Whole()) * 100)), 20, cx, cy + 7, t, 1);
        }
    }
    Line(i.title, 19, x + 15, y + h - 15, t, 0, w - 30, 0.80f);
    if (!runs && i.mark != Item::Mark::None) Mark(x + w - 22, y + 22, i.mark == Item::Mark::New ? G::Refresh : G::Check, i.mark == Item::Mark::New, sharp);
}

struct TextLine { std::string s; int size; float y; bool dim; };

class ShelfPage final : public deck::Page {
    std::unique_ptr<Model> m;
    std::vector<Item> all;
    std::vector<int> list;                    /* numbers in all */
    std::vector<std::string> groups;
    std::vector<int> count;                   /* in each group; [0] — all */
    u32 gen = 0;
    int pick = 0, sel = 0, btn = 0;
    std::string selId;
    At at = At::Cards;
    bool full = false, started = false;
    u64 fullT = 0, inT = 0;
    Scroller scroll, chip, read;
    Zones zone;
    std::vector<TextLine> text; std::string textFor; int textLang = -1; float textH = 0;
    std::map<std::string, Life> life;
    struct { std::function<void()> f; u64 t = 0; } later;     /* what the pressed card will do */
    struct { bool was = false, moved = false, hit = false; int kind = 0; float x0 = 0, y0 = 0; Zone z; } f;     /* kind: 1 — the shelf, 2 — the chips, 3 — the story */

    const Item *ItemOf(int i) const { return i >= 0 && i < (int)list.size() ? &all[list[i]] : nullptr; }
    const Item *Sel() const { return ItemOf(sel); }
    int Last() const { return (int)list.size() - 1; }
    bool Modal() const { return deck::Cap().Modal(); }

    static void Place(int i, float &x, float &y) { x = (i / 2) * kStep; y = (i % 2) * (kCardH + kGap); }
    void Reveal(bool snap = false) {
        if (list.empty()) return;
        float x, y; Place(sel, x, y);
        float to = scroll.goal;
        if (x < to) to = x; else if (x + kCardW > to + kRoom) to = x + kCardW - kRoom;
        if (snap) scroll.Snap(to); else scroll.To(to);
    }
    /* the picture of the chosen card comes alive; one that still moves goes on */
    void Wake(float in = 0) {
        const Item *it = Sel();
        if (!it) return;
        Life &l = life[it->id];
        if (const float h = Since(l.hover); h < 0 || h >= emblem::kHover) l.hover = Now() + armNsToTicks((u64)(in * 1e9f));
        Keep(in + emblem::kHover + 0.05f);
    }
    /* the card is pressed: its picture answers at once, the work begins when that has been seen */
    void Hit(const Item &i, std::function<void()> f) {
        life[i.id].press = Now();
        later.f = std::move(f); later.t = Now();
        Keep(emblem::kPress + 0.05f);
    }
    void Choose(int i, bool reveal = true) {
        const int was = sel;
        sel = std::max(0, std::min(i, Last()));
        const Item *it = Sel();
        selId = it ? it->id : "";
        if (sel != was) Wake();
        if (reveal) Reveal();
        Keep(0.3f);
    }
    bool Offered(int p) const { return !p || (p < (int)count.size() && count[p] > 0); }
    void Relayout(bool filter) {
        gen = m->Generation();
        all = m->Items();
        groups = m->Groups();
        groups.insert(groups.begin(), T("Все", "All", "Alle", "Tous", "Todos", "Tutti"));
        count.assign(groups.size(), 0);
        if (pick >= (int)groups.size()) pick = 0;
        list.clear();
        for (size_t i = 0; i < all.size(); i++) {
            count[0]++;
            for (int g = 1; g < (int)count.size(); g++) if (all[i].chips & In(g - 1)) count[g]++;
        }
        if (pick && !count[pick]) pick = 0;   /* the last one of them has been updated or removed */
        for (size_t i = 0; i < all.size(); i++) if (!pick || (all[i].chips & In(pick - 1))) list.push_back((int)i);
        if (const int n = m->Counted() + 1; n > 0 && n < (int)groups.size()) groups[n] += "  " + std::to_string(count[n]);
        int s = -1;
        if (!filter) for (int i = 0; i <= Last(); i++) if (ItemOf(i)->id == selId) s = i;
        if (filter) { s = 0; inT = Now(); Keep(0.6f); life.clear(); }
        else if (s < 0) s = std::min(sel, Last());
        sel = std::max(0, s);
        const Item *it = Sel();
        if (full && (!it || it->id != selId)) { full = false; fullT = Now(); Keep(kGrow); }
        selId = it ? it->id : "";
        scroll.Range(0, list.empty() ? 0.f : std::max(0.f, (Last() / 2 + 1) * kStep - kGap - kRoom));
        if (filter) scroll.Snap(0);
        Reveal(filter);
        if (filter) Wake(0.30f);
        textFor.clear();
        Dirty();
    }
    void SetPick(int p) { if (p == pick) return; pick = p; Relayout(true); }
    void SetFull(bool on) {
        if (full == on) return;
        full = on; fullT = Now();
        at = on ? At::Caps : At::Cards; btn = 0;
        read.Snap(0);
        Keep(kGrow + 0.1f);
        if (const Item *it = Sel(); on && it) { const Item cur = *it; m->Opened(cur); }
    }
    float Open01() const { const float u = fullT ? C01(Sec(fullT) / kGrow) : 1.f; return full ? u : 1.f - u; }

    /* the buttons of the chosen card: of the model and «Details» while it is closed */
    static constexpr int kMore = -1;
    std::vector<Button> Buttons(const Item &i) {
        std::vector<Button> b = m->Buttons(i);
        if (!full && !i.about.empty()) b.push_back({ kMore, { G::Info, T("Подробнее", "Details", "Details", "Détails", "Detalles", "Dettagli") } });
        return b;
    }
    void Press(const Item &i, const Button &b) {
        if (!b.look.enabled) { snd::Play(snd::Bad); return; }
        snd::Play(snd::Ok);
        const Item cur = i;                   /* the model may change the list */
        const int id = b.id;
        if (jobs::For(i.id) || jobs::Queued(i.id)) { m->Press(cur, id); return; }     /* «Stop» does not wait */
        Hit(cur, [this, cur, id] { if (id == kMore) SetFull(true); else m->Press(cur, id); });
    }

    void Layout(const Item &it) {
        if (textFor == it.id && textLang == kit::Lang()) return;
        textFor = it.id; textLang = kit::Lang(); text.clear();
        float y = 0;
        auto block = [&](const std::string &t, int size, float step, bool dim) {
            std::string line, word;
            auto flush = [&] { if (!line.empty()) { text.push_back({ line, size, y, dim }); y += step; } line.clear(); };
            auto take = [&] {
                if (word.empty()) return;
                const std::string next = line.empty() ? word : line + " " + word;
                if (!line.empty() && LineW(next, size) > kTextW) { flush(); line = word; } else line = next;
                word.clear();
            };
            for (char c : t) {
                if (c == '\n') { take(); if (line.empty()) y += step * 0.5f; flush(); }
                else if (c == ' ') take();
                else word += c;
            }
            take(); flush();
        };
        block(it.about, 21, 28, false);
        if (!it.facts.empty()) y += 10;
        for (auto &s : it.facts) block(s, 18, 26, true);
        for (size_t n = 0; n < it.news.size(); n++) {
            const auto &[line, head] = it.news[n];
            if (head) y += n ? 8 : 16;
            block(line, n ? 18 : 21, n ? 26 : 30, n && !head);
        }
        textH = y;
        read.Range(0, std::max(0.f, textH - kTextH));
    }

    /* ---- drawing ---- */
    static void Step(float &v, float to, float d) { v = to > v ? std::min(to, v + d) : std::max(to, v - d); }
    void DrawCard(const Item &i, float x, float y, float alpha, float dt, bool chosen, bool frame) {
        if (alpha <= 0.004f) return;
        Life &l = life[i.id];
        const bool finger = f.was && f.hit && !f.moved && f.z.id == Z_Card && ItemOf(f.z.arg) == &i;
        if (l.lit != (chosen ? 1.f : 0.f) || l.held != (finger ? 1.f : 0.f)) Dirty();
        Step(l.lit, chosen, dt / (chosen ? kFillIn : kFillOut));
        Step(l.held, finger, dt / 0.09f);
        const float hover = Since(l.hover), press = Since(l.press);
        if ((l.hover && hover < emblem::kHover) || (press >= 0 && press < emblem::kPress)) Dirty();
        const float away = deck::Away(x, kCardW), sharp = alpha * (1.f - C01(away * 1.5f)), cx = x + kCardW / 2, cy = y + kCardH / 2;
        const gfx::Xform keep = gfx::XformNow();
        gfx::XformScale(1.f - deck::kAwayStep * away - 0.035f * Smooth(l.held) - 0.05f * Dip(press, 0.20f), cx, cy);      /* gives under the finger and under the button */
        const float sh[4] = { 0, 0, 0, (Dark() ? 0.42f : 0.20f) * alpha };
        Shadow(cx, cy + 5, kCardW - 10, kCardH - 10, 16, 14, sh);
        const bool calm = l.lit <= 0.f && !(hover >= 0 && hover < emblem::kHover) && !(press >= 0 && press < emblem::kPress);
        Poster(i, x, y, kCardW, kCardH, 16, alpha, l.lit, hover, press, calm && (away > 0.f || alpha < 0.97f));
        if (away > 0.f) for (int n = 1; n < 9; n++) {        /* out of focus: the average of copies laid out in two rings */
            const float r = (n < 5 ? 5.f : 11.f) * away, turn = (n + (n < 5 ? 0.f : 0.5f)) * 1.5707963f;
            Poster(i, x + r * cosf(turn), y + r * sinf(turn), kCardW, kCardH, 16, alpha / (n + 1), l.lit, -1, -1, calm);
        }
        CardInk(i, x, y, kCardW, kCardH, 16, alpha, sharp);
        notes::Edge(x, y, kCardW, kCardH, 16, 0.22f * sharp);
        if (frame) Aim().Draw(Spot::Card, sel + 1, &scroll, false, x, y, kCardW, kCardH, alpha, 5.f, 16.f);
        gfx::XformSet(keep);
    }
    /* the open card: u — from its place on the shelf (0) to the full width (1). The picture goes to the right, the left side darkens for
     * the text */
    void DrawFull(const Item &i, float u, float alpha) {
        float gx, gy; Place(sel, gx, gy);
        gx += kLeft - scroll.At(); gy += kGridY;
        const float e = Out(u), x = Mix(gx, kLeft, e), y = Mix(gy, kTop, e), w = Mix(kCardW, kRoom, e), h = Mix(kCardH, kFullH, e), rad = Mix(16, 26, e);
        const float in = alpha * Smooth((u - 0.35f) / 0.65f), out = alpha * (1.f - Smooth(u / 0.35f));
        const float sh[4] = { 0, 0, 0, (Dark() ? 0.5f : 0.26f) * alpha };
        Shadow(x + w / 2, y + h / 2 + 8, w - 12, h - 12, rad, 24, sh);
        const Life &l = life[i.id];
        emblem::Cover(i.pict, i.colour, { x, y, w, h, rad }, x + Mix(kCardW / 2, w - 214, e), y + Mix(kPictY, h / 2, e), Mix(kIcon, kOpen, e), 1, alpha, Since(l.hover), Since(l.press));
        const u32 deep = emblem::Deep(i.pict, i.colour);
        const float side[4] = { (deep >> 16 & 255) / 255.f, (deep >> 8 & 255) / 255.f, (deep & 255) / 255.f, alpha * Smooth(u / 0.7f) };
        Fade(x, y, w * 0.74f, h, side, rad, true, 0.34f);
        if (out > 0.f) CardInk(i, x, y, w, h, rad, out, out);
        if (in > 0.f) {
            if (i.mark != Item::Mark::None) notes::Pill(i.mark == Item::Mark::New ? T("Есть обновление", "Update available", "Update verfügbar", "Mise à jour disponible", "Hay actualización", "Aggiornamento disponibile")
                                                                                 : T("На карте", "On the card", "Auf der Karte", "Sur la carte", "En la tarjeta", "Sulla scheda"),
                                                        i.mark == Item::Mark::New ? G::Refresh : G::Check, x + w - 20, y + 36, i.mark == Item::Mark::New, in);
            const float t[4] = { 1, 1, 1, in }, d[4] = { 1, 1, 1, 0.72f * in };
            Line(i.title, 34, kTextX, kTop + 60, t, 0, kTextW, 0.82f);
            Line(i.by.empty() ? i.sub : i.by + (i.ver.empty() ? "" : "  ·  " + i.ver), 19, kTextX, kTop + 90, d, 0, kTextW);
            gfx::PushClip((int)kTextY - 4, (int)(kTextY + kTextH + 6));
            const float off = read.At(), head = 1.f - C01(off / 12.f), tail = 1.f - C01((read.hi - off) / 12.f);      /* at both ends the text is whole */
            for (auto &q : text) {
                const float b = kTextY + 20 + q.y - off;
                if (b < kTextY - 24 || b > kTextY + kTextH + 30) continue;
                const float edge = std::max(head, C01((b - q.size * 0.78f - kTextY + 4) / 14.f)) * std::max(tail, C01((kTextY + kTextH + 10 - b) / 22.f));
                const float ink[4] = { 1, 1, 1, (q.dim ? 0.74f : 0.97f) * in * edge };
                Line(q.s, q.size, kTextX, b, ink, 0, kTextW);
            }
            gfx::PopClip();
            if (read.hi > 1) {
                const float th = std::max(34.f, kTextH * kTextH / (read.hi + kTextH)), ty = kTextY + (kTextH - th) * C01(off / read.hi), bar[4] = { 1, 1, 1, 0.34f * in };
                Fill(kLeft + 18, ty, 4, th, bar, 2);
            }
        }
        notes::Edge(x, y, w, h, rad, 0.22f * alpha);
    }
    float ChipX(int to) const { float x = 0; for (int p = 0; p < to; p++) if (Offered(p)) x += ChipW(groups[p]) + 10; return x; }
    void DrawChips(float alpha, float dt) {
        const int n = (int)groups.size();
        const float whole = ChipX(n) - 10, cx = ChipX(pick), w = ChipW(groups[pick]);
        chip.Range(0, std::max(0.f, whole - kRoom));
        if (!chip.Held()) {
            float to = chip.goal;
            if (cx < to + 40) to = cx - 40; else if (cx + w > to + kRoom - 40) to = cx + w - kRoom + 40;
            chip.To(to);
        }
        chip.Step(dt);
        float x = kLeft - chip.At();
        for (int p = 0; p < n; p++) {
            if (!Offered(p)) continue;
            const float cw = ChipW(groups[p]);
            Chip(x, kChipY, groups[p], p == pick, p == pick && at == At::Chips && !full && !Modal(), alpha, G::None, &chip, p);
            zone.Add(Z_Chip, x - 5, kChipY - 28, cw + 10, 54, p);
            x += cw + 10;
        }
    }
    int Nearest() const {                     /* scrolled by a finger: the nearest of those that stay on the screen */
        const float to = scroll.goal;
        float x, y; Place(sel, x, y);
        if (x >= to - 2 && x + kCardW <= to + kRoom + 2) return sel;
        const int col = std::max(0, (int)ceilf((x < to ? to - 2 : to + kRoom - kCardW + 2 - kStep) / kStep));
        return std::max(0, std::min(col * 2 + sel % 2, Last()));
    }

public:
    explicit ShelfPage(std::unique_ptr<Model> q) : m(std::move(q)) {}
    std::string Name() override { return m->Name(); }
    void Open() override { Relayout(true); }
    void Close() override { zone.Clear(); }
    void Enter() override { if (!started) { started = true; m->Start(); } if (at == At::Caps) at = At::Cards; inT = Now(); Keep(0.7f); for (auto &[id, l] : life) l.lit = 0; Wake(0.42f); }
    bool Inside() override { return full; }
    void Leave() override { full = false; fullT = 0; f.was = false; later.f = nullptr; if (at == At::Caps) at = At::Cards; }
    void Sync() override {
        if (m->Generation() != gen) Relayout(false);
        if (later.f && Since(later.t) >= kLead) { const auto go = std::move(later.f); later.f = nullptr; go(); }
        if (const Item *it = Sel(); it && at == At::Caps) btn = std::max(0, std::min(btn, (int)Buttons(*it).size() - 1));
    }
    int Count() override { return m->Count(); }
    float Progress() override {
        float most = -1.f;                    /* of the one that is being done; those behind it only wait */
        for (auto &i : all) if (const auto *j = jobs::Of(i.id)) most = std::max(most, j->Whole());
        return most;
    }

    Act Keys(u64 down, bool left, bool right, bool up, bool dn) override {
        if (later.f) return Act::None;        /* the pressed card is about to open */
        if (down & HidNpadButton_B) {
            if (full) { SetFull(false); snd::Play(snd::Back); return Act::None; }
            return Act::Back;
        }
        if ((down & HidNpadButton_Y) && !full && !m->Other().empty()) { snd::Play(snd::Ok); m->DoOther(); return Act::None; }
        if (at == At::Chips) {
            if (left || right) {
                int p = pick;
                for (int i = pick + (right ? 1 : -1); i >= 0 && i < (int)groups.size(); i += right ? 1 : -1) if (Offered(i)) { p = i; break; }
                if (p != pick) { SetPick(p); snd::Play(snd::Row); }
                else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) Wall(right ? 1 : -1, 0);
            } else if (dn || (down & HidNpadButton_A)) { at = At::Cards; snd::Play(snd::Card); Keep(0.2f); }
            else if (down & HidNpadButton_AnyUp) Wall(0, -1);
            return Act::None;
        }
        const Item *it = Sel();
        if (!it) { if (up) { at = At::Chips; snd::Play(snd::Row); Dirty(); } return Act::None; }
        const Item cur = *it;
        const auto b = Buttons(cur);
        if ((down & HidNpadButton_X) && !b.empty()) { Press(cur, b[0]); return Act::None; }
        if (at == At::Caps) {
            if (left || right) {
                const int n = btn + (right ? 1 : -1);
                if (n >= 0 && n < (int)b.size()) { btn = n; snd::Play(snd::Btn); Keep(0.2f); }
                else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) Wall(right ? 1 : -1, 0);
            } else if (full && (up || dn)) {
                if ((dn && read.goal < read.hi) || (up && read.goal > 0)) read.To(read.goal + (dn ? 75.f : -75.f));
                else if (down & (HidNpadButton_AnyUp | HidNpadButton_AnyDown)) { read.Bump(dn ? 1 : -1); snd::Play(snd::Wall); }
            } else if (up) { at = At::Cards; snd::Play(snd::Card); Keep(0.2f); }
            else if (dn) { if (down & HidNpadButton_AnyDown) Wall(0, 1); }
            else if ((down & HidNpadButton_A) && btn < (int)b.size()) Press(cur, b[btn]);
            return Act::None;
        }
        if (left || right) {
            int i = sel + (right ? 2 : -2);
            if (i > Last() && i / 2 == Last() / 2) i = Last();
            if (i >= 0 && i <= Last()) { Choose(i); snd::Play(snd::Card); }
            else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) { scroll.Bump(right ? 1 : -1); snd::Play(snd::Edge); }
        } else if (up || dn) {
            if (dn && sel % 2 == 0 && sel < Last()) { Choose(sel + 1); snd::Play(snd::Card); }
            else if (up && sel % 2) { Choose(sel - 1); snd::Play(snd::Card); }
            else if (dn && (down & HidNpadButton_AnyDown)) { at = At::Caps; btn = 0; Reveal(); snd::Play(snd::Btn); Keep(0.25f); }
            else if (up && (down & HidNpadButton_AnyUp)) { at = At::Chips; snd::Play(snd::Row); Keep(0.25f); }
        } else if (down & (HidNpadButton_ZL | HidNpadButton_ZR)) {
            const int to = std::max(0, std::min(Last(), sel + (down & HidNpadButton_ZR ? 8 : -8)));
            if (to != sel) { Choose(to); snd::Play(snd::Card); } else { scroll.Bump(down & HidNpadButton_ZR ? 1 : -1); snd::Play(snd::Edge); }
        } else if (down & HidNpadButton_A) {
            if (!cur.about.empty()) { snd::Play(snd::Ok); Hit(cur, [this] { SetFull(true); }); }
            else if (!b.empty()) Press(cur, b[0]);
        }
        return Act::None;
    }
    u64 Touch(bool down, float x, float y) override {
        if (down && !f.was) {
            f = {};
            f.was = true; f.x0 = x; f.y0 = y;
            if (const Zone *z = zone.At(x, y)) { f.hit = true; f.z = *z; }
            f.kind = full ? (y > kTop && y < kBottom ? 3 : 0) : y > kChipY - 28 && y < kChipY + 26 ? 2 : !list.empty() && y > kGridY - 8 && y < 486 ? 1 : 0;
            if (f.kind == 3) read.Press(y, x); else if (f.kind == 2) chip.Press(x, y); else if (f.kind == 1) scroll.Press(x, y);
            return 0;
        }
        Scroller *s = f.kind == 3 ? &read : f.kind == 2 ? &chip : f.kind == 1 ? &scroll : nullptr;
        if (down) {
            if (s && (f.kind == 3 ? s->Drag(y, x) : s->Drag(x, y))) f.moved = true;
            if (fabsf(x - f.x0) > 14 || fabsf(y - f.y0) > 14) f.moved = true;
            return 0;
        }
        if (!f.was) return 0;
        f.was = false;
        if (s && s->Release()) { if (f.kind == 1 && Nearest() != sel) Choose(Nearest(), false); return 0; }
        const Zone *z = zone.At(x, y);
        if (f.moved || !f.hit || !z || z->id != f.z.id || z->arg != f.z.arg) return 0;
        switch (z->id) {
            case Z_Chip: at = At::Chips; if (z->arg != pick) { SetPick(z->arg); snd::Play(snd::Row); } Dirty(); return 0;
            case Z_Card: {
                if (z->arg > Last()) return 0;
                const bool again = z->arg == sel && at == At::Cards;
                at = At::Cards;
                if (again) return HidNpadButton_A;
                Choose(z->arg); snd::Play(snd::Card);
                return 0;
            }
            default: at = At::Caps; btn = z->arg; Keep(0.2f); return HidNpadButton_A;
        }
    }

    void Draw(float alpha, float dt) override {
        zone.Clear();
        scroll.Step(dt); read.Step(dt);
        const float u = Open01(), away = 1.f - Smooth(u / 0.6f), a = alpha * away;
        if (u > 0.f && u < 1.f) Dirty();
        const Item *s = Sel();
        if (a > 0.f) {
            DrawChips(a, dt);
            const float ox = kLeft - scroll.At();
            const int first = std::max(0, (int)floorf((scroll.pos - kLeft - 20) / kStep)) * 2;
            for (int pass = 0; pass < 2; pass++) for (int i = first; i <= std::min(Last(), first + 13); i++) {
                if ((i == sel) != (pass == 1)) continue;
                float x, y; Place(i, x, y);
                x += ox;
                if (x > 1310 || x + kCardW < -30) continue;
                const float k = inT ? Out(C01((Sec(inT) - 0.06f - 0.035f * std::max(0.f, (x - kLeft) / kStep) - 0.03f * (i % 2)) / 0.32f)) : 1.f;
                if (k < 1.f) Dirty();
                y += kGridY + 26.f * (1.f - k);
                if (i == sel && u > 0.f) continue;
                const bool own = i == sel;
                DrawCard(*ItemOf(i), x, y, a * k, dt, own && k > 0.7f, own && at == At::Cards && !full && !Modal() && deck::Top(this));
                if (!full) zone.Add(Z_Card, x, y, kCardW, kCardH, i);
            }
        }
        if (s && u > 0.f) { Layout(*s); DrawFull(*s, u, alpha); }
        if (list.empty()) deck::Nothing(m->Icon(), T("Здесь пусто", "Nothing here", "Hier ist nichts", "Rien ici", "Aquí no hay nada", "Qui non c'è nulla"), "", "", a, nullptr, 0);
    }
    void Head(float x, float y, float w, float alpha, bool whole) override {
        const Item *it = Sel();
        if (!it) { deck::CapLine(x, y, w, alpha, pages::Plate(m->Icon()), Name(), "", {}, -1, nullptr, 0); return; }
        const jobs::State *runs = jobs::Of(it->id);
        std::vector<deck::CapButton> b;
        if (whole) for (auto &q : Buttons(*it)) b.push_back(q.look);
        const Life &l = life[it->id];
        const std::string line = runs ? pages::JobLine(*runs) : it->sub + (it->ver.empty() ? "" : "  ·  " + it->ver);
        deck::CapLine(x, y, w, alpha, [&](float cx, float cy, float s, float al) { emblem::Draw(it->pict, cx, cy, s, 0, al, Since(l.hover), Since(l.press), it->colour); }, it->title, line, b,
                      whole && at == At::Caps && !Modal() ? btn : -1, whole ? &zone : nullptr, Z_Btn);
        if (runs && whole && !runs->wait) {
            const float right = b.empty() ? x + w - 44 : deck::ButtonX(0, (int)b.size()) - deck::kBtnR - 22;
            kit::Progress(x + 104, y + 84, right - x - 104, 4, runs->Whole(), alpha);
        }
    }
    void Footer(deck::Hints &h) override {
        const Item *it = Sel();
        if (!it) return;
        const auto b = Buttons(*it);
        const char *more = T("Подробнее", "Details", "Details", "Détails", "Detalles", "Dettagli");
        if (at == At::Chips) h.push_back({ "A", T("К карточкам", "To the cards", "Zu den Karten", "Voir les cartes", "Ver las tarjetas", "Alle schede") });
        else if (at == At::Caps) { if (btn < (int)b.size()) h.push_back({ "A", b[btn].look.label }); }
        else {
            if (!it->about.empty()) h.push_back({ "A", more });
            if (!b.empty() && b[0].look.enabled && b[0].id != kMore) h.push_back({ it->about.empty() ? "A" : "X", b[0].look.label });
        }
        if (const std::string all = m->Other(); !all.empty() && !full) h.push_back({ "Y", all });
    }
    bool Busy() override { return scroll.Moving() || read.Moving() || chip.Moving() || jobs::Now().on; }
};

}  // namespace

deck::Thumb Picture(emblem::E e, u32 tint) {
    return [e, tint, t0 = Now()](float cx, float cy, float s, float a) {
        const float t = Since(t0) - 0.22f;
        if (t < emblem::kHover) Dirty();
        emblem::Draw(e, cx, cy, s, 0, a, t, -1, tint);
    };
}
std::unique_ptr<deck::Page> Open(std::unique_ptr<Model> m) { return std::make_unique<ShelfPage>(std::move(m)); }

}
