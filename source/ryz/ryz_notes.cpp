/*
 * Ryazhenka Updater — long texts (see notes.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "notes.hpp"
#include "look.hpp"
#include "snd.hpp"
#include <cmath>

namespace notes {
using namespace kit;
using rel::LineKind;
using rel::NoteLine;
namespace {

constexpr float kCol = 208, kColW = 864;

/* sizes of the lines; small — on the card */
struct Face { int size; float step, before, after; bool head; };
Face FaceOf(LineKind k, bool small) {
    switch (k) {
        case LineKind::Title: return small ? Face{ 23, 30, 4, 10, true } : Face{ 32, 42, 10, 16, true };
        case LineKind::Heading: return small ? Face{ 20, 27, 8, 8, true } : Face{ 26, 35, 22, 12, true };
        case LineKind::Sub: return small ? Face{ 18, 25, 6, 6, true } : Face{ 22, 31, 14, 8, true };
        case LineKind::Quote: return small ? Face{ 16, 22, 2, 8, false } : Face{ 19, 27, 8, 14, false };
        default: return small ? Face{ 17, 24, 0, 8, false } : Face{ 20, 29, 0, 11, false };
    }
}
float NoteLeft(LineKind k, u8 level, bool small) {
    return k == LineKind::Bullet ? (small ? 18.f + level * 16.f : 24.f + level * 24.f) : k == LineKind::Quote ? (small ? 14.f : 20.f) : 0.f;
}
/* words in lines not wider than w; a word longer than the line stays whole */
std::vector<std::string> Wrap(const std::string &s, int size, float w) {
    std::vector<std::string> o;
    std::string line, word;
    const float space = LineW("н н", size) - 2 * LineW("н", size);
    float have = 0;
    auto put = [&] {
        if (word.empty()) return;
        const float ww = LineW(word, size);
        if (!line.empty() && have + space + ww > w) { o.push_back(line); line.clear(); have = 0; }
        if (!line.empty()) { line += ' '; have += space; }
        line += word; have += ww;
        word.clear();
    };
    for (char c : s) if (c == ' ') put(); else word += c;
    put();
    if (!line.empty()) o.push_back(line);
    return o;
}
/* «3. …» of a numbered list: the number stands in place of the dot. Cuts it off the text; empty — a plain item */
std::string Number(LineKind k, std::string &s) {
    size_t d = 0;
    while (d < 3 && d < s.size() && s[d] >= '0' && s[d] <= '9') d++;
    if (k != LineKind::Bullet || !d || s.compare(d, 2, ". ")) return "";
    const std::string n = s.substr(0, d + 1);
    s.erase(0, d + 2);
    return n;
}
/* a text laid out in lines of the screen: y — the baseline, first — the first line of a paragraph (it has the dot, the number or the bar) */
struct Laid { std::string s, num; LineKind kind = LineKind::Text; u8 level = 0; bool first = true; int size = 0; float y = 0; };

std::vector<Laid> Rows(const NoteLine &n, float w, bool small) {
    Laid l;
    l.kind = n.kind; l.level = n.level; l.size = FaceOf(n.kind, small).size;
    if (n.kind == LineKind::Rule) return { l };
    std::string text = n.text;
    l.num = Number(n.kind, text);
    std::vector<Laid> o;
    for (auto &s : Wrap(text, l.size, w - NoteLeft(n.kind, n.level, small))) { l.s = s; o.push_back(l); l.first = false; }
    return o;
}
void Write(const Laid &l, float x, float base, float w, float alpha, bool small) {
    const Ink k = Inks(alpha);
    const float left = NoteLeft(l.kind, l.level, small);
    float c[4];
    if (l.kind == LineKind::Rule) { Set(c, k.fg, alpha * 0.16f); Fill(x, base - 8, w, 1.5f, c); return; }
    if (l.kind == LineKind::Bullet && l.first) {
        const float dot = small ? 6.f : 7.f;
        if (l.num.empty()) { look::Accent(c, alpha); Fill(x + left - (small ? 14.f : 18.5f), base - l.size * 0.33f - dot / 2, dot, dot, c, dot / 2); }
        else { look::AccentInk(c, alpha); Line(l.num, l.size, x + left - 6, base, c, 2); }
    }
    if (l.kind == LineKind::Quote) { Set(c, k.fg, alpha * 0.22f); Fill(x, base - l.size * 0.94f, 3, FaceOf(l.kind, small).step, c, 1.5f); }
    if (l.kind == LineKind::Heading && l.first && !small) { look::Accent(c, alpha); Fill(x - 20, base - l.size * 0.80f, 5, l.size * 0.88f, c, 2.5f); }
    if (FaceOf(l.kind, small).head) Set(c, k.fg, alpha); else if (l.kind == LineKind::Quote) Set(c, k.dim, k.dim[3]); else Set(c, k.fg, alpha * 0.86f);
    Line(l.s, l.size, x + left, base, c, 0, w - left);
}

class NotesPage final : public deck::Page {
    notes::Page p;
    std::vector<Laid> laid;
    float all = 0;
    int lang = -1;
    const float kH;                           /* the height of the text: down to the capsule or, without it, to the footer */
    Scroller scroll;
    Zones zones;
    struct { bool was = false, moved = false, list = false; float x0 = 0, y0 = 0; } f;

    void Lay() {
        if (lang == kit::Lang()) return;
        lang = kit::Lang();
        laid.clear();
        float y = 0;
        for (const NoteLine &n : p.lines) {
            const Face a = FaceOf(n.kind, false);
            if (n.kind == LineKind::Gap) { y += 10; continue; }
            if (!laid.empty()) y += a.before;
            const bool rule = n.kind == LineKind::Rule;
            for (Laid &l : Rows(n, kColW, false)) {
                l.y = y + (rule ? 13.f : a.size * 0.82f);
                laid.push_back(std::move(l));
                y += rule ? 26.f : a.step;
            }
            if (!rule) y += a.after;
        }
        all = y;
        scroll.Range(0, std::max(0.f, all - kH));
    }
public:
    explicit NotesPage(notes::Page q) : p(std::move(q)), kH((p.head ? deck::kBottom : deck::kEnd) - deck::kTop) {}
    bool Quiet() override { return !p.head; }
    std::string Name() override { return p.name; }
    G Icon() override { return p.icon; }
    std::string Note() override { return p.note; }
    void Enter() override { Keep(0.4f); }
    deck::Act Keys(u64 down, bool, bool, bool up, bool dn) override {
        if (down & HidNpadButton_B) return deck::Act::Back;
        const bool page = down & (HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_L | HidNpadButton_R);
        const bool pressed = page || (down & (HidNpadButton_AnyUp | HidNpadButton_AnyDown));
        if (up || dn || page) {
            const int dir = page ? (down & (HidNpadButton_ZR | HidNpadButton_R) ? 1 : -1) : dn ? 1 : -1;
            const float to = std::max(scroll.lo, std::min(scroll.hi, scroll.goal + dir * (page ? kH - 60 : 96.f)));
            if (to != scroll.goal) { scroll.To(to); if (pressed) snd::Play(snd::Row); }
            else if (pressed) { scroll.Bump(dir); snd::Play(snd::Wall); }
        } else if ((down & HidNpadButton_A) && p.run) p.run();
        return deck::Act::None;
    }
    u64 Touch(bool down, float x, float y) override {
        if (down && !f.was) { f = {}; f.was = true; f.x0 = x; f.y0 = y; f.list = y > 100 && y < deck::kTop + kH + 20; if (f.list) scroll.Press(y, x); return 0; }
        if (down) { if (f.list) scroll.Drag(y, x); if (fabsf(x - f.x0) > 14 || fabsf(y - f.y0) > 14) f.moved = true; return 0; }
        if (!f.was) return 0;
        f.was = false;
        if (f.list && scroll.Release()) return 0;
        const Zone *z = zones.At(x, y);
        return !f.moved && z && !z->arg ? (u64)HidNpadButton_A : 0;
    }
    void Draw(float alpha, float dt) override {
        zones.Clear();
        scroll.Step(dt);
        Lay();
        if (laid.empty()) { deck::Nothing(p.icon, T("Здесь пока пусто", "Nothing here yet", "Hier ist noch nichts", "Rien ici pour l'instant", "Aquí no hay nada todavía", "Ancora niente qui"), "", "", alpha, nullptr, 0, deck::kTop + kH / 2); return; }
        const float off = scroll.At();
        gfx::PushClip(100, deck::kTop + kH + 14);
        for (const Laid &l : laid) {
            const float base = deck::kTop + l.y - off;
            if (base - l.size > deck::kTop + kH + 24 || base < 96) continue;
            const float seen = alpha * Smooth(C01(std::min(base - deck::kTop + 4, deck::kTop + kH + 6 - base) / 26.f));      /* each line fades by itself near the edges */
            if (seen <= 0.01f) continue;
            Write(l, kCol, base, kColW, seen, false);
        }
        gfx::PopClip();
        if (all <= kH + 1) return;
        const Ink k = Inks(alpha);
        const float h = std::max(44.f, kH * kH / all), y = deck::kTop + (kH - h) * C01(off / (all - kH));
        float c[4]; Set(c, k.fg, alpha * 0.22f);
        Fill(kCol + kColW + 34, y, 5, h, c, 2.5f);
    }
    void Head(float x, float y, float w, float alpha, bool full) override { if (p.head) p.head(x, y, w, alpha, -1, &zones, full); }
    void Footer(deck::Hints &h) override { if (p.act) if (const std::string s = p.act(); !s.empty()) h.push_back({ "A", s }); }
    bool Busy() override { return scroll.Moving(); }
};

}  // namespace

void Preview(const Lines &n, float x, float top, float w, float bottom, float alpha) {
    std::vector<Laid> o;
    float y = top + 16;
    bool more = false;                        /* the box is full: the rest is on the page */
    size_t i = 0;
    while (i < n.size() && (n[i].kind == LineKind::Title || n[i].kind == LineKind::Gap)) i++;       /* the version is on the tile already */
    for (; i < n.size() && !more; i++) {
        const Face a = FaceOf(n[i].kind, true);
        if (n[i].kind == LineKind::Gap) { y += 6; continue; }
        y += a.before;
        for (Laid &l : Rows(n[i], w, true)) {
            if ((more = y + a.size * 0.3f > bottom)) break;
            l.y = y;
            o.push_back(std::move(l));
            y += n[i].kind == LineKind::Rule ? 16.f : a.step;
        }
        y += a.after;
    }
    while (more && o.size() > 1 && (o.back().kind == LineKind::Rule || FaceOf(o.back().kind, true).head)) o.pop_back();     /* a heading without its text */
    for (const Laid &l : o) Write(l, x, l.y, w, more && &l == &o.back() ? alpha * 0.45f : alpha, true);
}
std::unique_ptr<deck::Page> Open(Page p) { return std::make_unique<NotesPage>(std::move(p)); }

void Edge(float x, float y, float w, float h, float rad, float a) {
    if (a <= 0.004f) return;
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);
    q.sw = w; q.sh = h; q.rad = rad; q.mode = gfx::M_GLASS; q.soft = -2.f; q.black[3] = 0.f; q.white[3] = a;
    const float c[4] = { 1, 1, 1, 1 };
    Quad(q, c);
}
void Pill(const std::string &s, G icon, float right, float cy, bool hot, float alpha) {
    const float w = LineW(s, 18) + (icon != G::None ? 52 : 30), x = right - w;
    float bg[4], ink[4];
    if (hot) { look::Accent(bg, alpha); ink[0] = ink[1] = ink[2] = bg[0] * 0.30f + bg[1] * 0.59f + bg[2] * 0.11f > 0.55f ? 0.08f : 1.f; ink[3] = alpha; }
    else { bg[0] = bg[1] = bg[2] = 0.07f; bg[3] = 0.74f * alpha; ink[0] = ink[1] = ink[2] = 1.f; ink[3] = alpha; }
    Fill(x, cy - 17, w, 34, bg, 17);
    if (icon != G::None) Glyph(icon, x + 24, cy, 20, ink);
    Line(s, 18, x + (icon != G::None ? 40 : 15), cy + 6.5f, ink);
}

}
