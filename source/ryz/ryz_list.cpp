/*
 * Ryazhenka Updater — a list of rows (see list.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "list.hpp"
#include "base.hpp"
#include "jobs.hpp"
#include "look.hpp"
#include "pages.hpp"
#include "snd.hpp"
#include "sys.hpp"
#include <cmath>
#include <map>

namespace list {
using namespace kit;
using deck::Act;
using deck::kLeft;
using deck::kRoom;
using deck::kTop;
namespace {

constexpr float kPad = 24, kOne = 60, kShown = 70, kGap = 8, kHead = 54, kFirst = 34, kRad = 18, kPict = 48, kText = 17, kLine = 23;
constexpr float kFree = deck::kEnd - kTop, kLess = deck::kBottom + 14 - kTop;      /* the room for the rows: without the capsule and with it */
constexpr float kBad[2][4] = { { 0.78f, 0.16f, 0.13f, 1 }, { 0.93f, 0.33f, 0.29f, 1 } };       /* light, dark */
enum { Z_Row = 1, Z_Retry };
u32 g_epoch = 1;

class ListPage final : public deck::Page {
    struct Place { float y = 0, h = 0, x = 0, right = 0, value = 0; int lines = 0; };      /* where a row and its words are */
    list::Page p;
    std::vector<Row> rows;
    std::vector<Place> at;
    float all = 0, room = kFree;
    int sel = 0;
    u32 epoch = 0;
    u64 inT = 0;
    bool filled = false;                      /* opened a moment ago: the rows are new */
    Scroller scroll;
    Zones zone;
    std::map<std::string, float> knob;        /* the switches slide */
    struct { bool was = false, moved = false, hit = false, list = false; float x0 = 0, y0 = 0; Zone z; } f;

    bool Offers() const { return rows.empty() && p.retry && !(p.wait && p.wait()); }
    bool Can(int i) const { return i >= 0 && i < (int)rows.size() && !rows[i].head; }
    static const jobs::State *Runs(const Row &r) { return r.job.empty() ? nullptr : jobs::Of(r.job); }
    int Next(int from, int dir) const { for (int i = from + dir; i >= 0 && i < (int)rows.size(); i += dir) if (Can(i)) return i; return from; }
    Place Lay(const Row &r) const {
        Place q;
        if (r.head) return q;
        q.x = kLeft + kPad + (r.game || r.pict ? kPict + 18 : 0);
        q.right = kLeft + kRoom - kPad - (r.toggle >= 0 ? 72 : 0) - (r.chosen || r.mark >= 0 ? 50 : 0) - (r.goes ? 30 : 0);
        q.value = r.value.empty() ? 0 : std::min(420.f, LineW(r.value, 20));
        if (q.value > 0) q.right -= q.value + 28;
        const float none[4] = {};
        q.lines = !r.hint.empty() ? std::min(2, Para(r.hint, (int)kText, 0, 0, q.right - q.x, kLine, none, 2, false)) : 0;
        q.h = q.lines == 0 ? r.game || r.pict ? kShown : kOne : q.lines == 1 ? 82 : 82 + kLine;
        return q;
    }
    void Fit() {
        const float now = Quiet() ? kFree : kLess;
        room = now;
        scroll.Range(0, std::max(0.f, all - room));
    }
    void Reload() {
        epoch = g_epoch;
        const std::string was = Can(sel) ? rows[sel].label : "";
        const u64 t = Now();
        rows = p.fill ? p.fill() : std::vector<Row>();
        if (const float s = Sec(t); s > 0.008f) base::Log("[list] %s: %d rows in %.0f ms", p.name.c_str(), (int)rows.size(), s * 1000);
        at.clear();
        float y = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            Place q = Lay(rows[i]);
            if (rows[i].head) q.h = i ? kHead : kFirst;
            q.y = y;
            y += q.h + (rows[i].head ? 4 : kGap);
            at.push_back(q);
        }
        all = std::max(0.f, y - kGap);
        Fit();
        if (!was.empty() && !(Can(sel) && rows[sel].label == was)) for (int i = 0; i < (int)rows.size(); i++) if (Can(i) && rows[i].label == was) { sel = i; break; }
        if (sel >= (int)rows.size()) sel = (int)rows.size() - 1;
        if (!Can(sel)) sel = Next(sel, 1);
        if (!Can(sel)) sel = Next((int)rows.size(), -1);
        Dirty();
    }
    void Reveal(bool snap = false) {
        if (!Can(sel)) return;
        float to = scroll.goal;
        /* the caption above the first row of a group comes along */
        const float a = sel && rows[sel - 1].head ? at[sel - 1].y : at[sel].y, b = at[sel].y + at[sel].h;
        if (a < to) to = a; else if (b > to + room) to = b - room;
        if (snap) scroll.Snap(to); else scroll.To(to);
    }
    int Nearest() const {                     /* scrolled by a finger: the choice goes along, to the nearest row that stays on the screen */
        const float lo = scroll.goal - 2, hi = scroll.goal + room + 2;
        auto seen = [&](int i) { return Can(i) && at[i].y >= lo && at[i].y + at[i].h <= hi; };
        if (!Can(sel) || seen(sel)) return sel;
        const bool above = at[sel].y < lo;
        for (int i = above ? 0 : (int)rows.size() - 1; i >= 0 && i < (int)rows.size(); i += above ? 1 : -1) if (seen(i)) return i;
        return sel;
    }
    void Choose(int i) { if (Can(i) && i != sel) { sel = i; Reveal(); snd::Play(snd::Row); Keep(0.3f); } }
    void Do(const std::function<void()> &fn, bool enabled, int toggle = -1) {      /* toggle: a switch, how it stands now */
        if (!fn || !enabled) { snd::Play(snd::Bad); return; }
        snd::Play(toggle < 0 ? snd::Ok : toggle ? snd::Off : snd::On);
        const auto copy = fn;                 /* the row may go away */
        copy();
        g_epoch++;
        Keep(0.4f);
    }
public:
    explicit ListPage(list::Page q) : p(std::move(q)) {}
    std::string Name() override { return p.name; }
    std::string Note() override { return p.note ? p.note() : ""; }
    G Icon() override { return p.icon; }
    void Open() override { sel = p.focus; Reload(); Reveal(true); filled = true; }
    void Enter() override { inT = Now(); if (!filled) g_epoch++; filled = false; Keep(0.6f); }
    void Leave() override { f.was = false; }
    /* the rows tell everything themselves; a work that none of them shows takes the capsule */
    bool Quiet() override {
        if (!jobs::Now().on || (rows.empty() && p.wait && p.wait())) return true;
        for (auto &r : rows) if (!r.job.empty() && jobs::For(r.job)) return true;
        return false;
    }
    void Sync() override {
        if (!deck::Top(this)) return;
        const bool more = p.poll && p.poll();
        if (more || epoch != g_epoch) Reload();
        if (room != (Quiet() ? kFree : kLess)) { Fit(); Reveal(); Dirty(); }
    }
    Act Keys(u64 down, bool, bool, bool up, bool dn) override {
        if (down & HidNpadButton_B) return Act::Back;
        if (Offers() && (down & HidNpadButton_A)) { snd::Play(snd::Look); p.retry(); g_epoch++; }
        if (!Can(sel)) return Act::None;
        const Row &r = rows[sel];
        if (up || dn) {
            const int i = Next(sel, dn ? 1 : -1);
            if (i != sel) Choose(i);
            else if (down & (HidNpadButton_AnyUp | HidNpadButton_AnyDown)) { scroll.Bump(dn ? 1 : -1); snd::Play(snd::Wall); }
        } else if (down & (HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_L | HidNpadButton_R)) {
            const int dir = down & (HidNpadButton_ZR | HidNpadButton_R) ? 1 : -1;
            int i = sel;
            for (int n = 0; n < 5; n++) i = Next(i, dir);
            if (i != sel) Choose(i); else { scroll.Bump(dir); snd::Play(snd::Wall); }
        } else if (down & HidNpadButton_A) {
            if (const auto *j = Runs(r)) { snd::Play(j->stop ? snd::Halt : snd::Bad); jobs::Stop(r.job); }
            else Do(r.run, r.enabled, r.mark >= 0 ? r.mark : r.toggle);
        }
        else if ((down & HidNpadButton_X) && r.more) Do(r.more, r.enabled);
        else if ((down & HidNpadButton_Y) && r.other) Do(r.other, r.enabled);
        return Act::None;
    }
    u64 Touch(bool down, float x, float y) override {
        if (down && !f.was) {
            f = {}; f.was = true; f.x0 = x; f.y0 = y;
            f.list = y > 100 && y < kTop + room + 14;
            if (const Zone *z = zone.At(x, y); z && f.list) { f.hit = true; f.z = *z; }
            if (f.list) scroll.Press(y, x);
            return 0;
        }
        if (down) { if (f.list && scroll.Drag(y, x)) f.moved = true; if (fabsf(x - f.x0) > 14 || fabsf(y - f.y0) > 14) f.moved = true; return 0; }
        if (!f.was) return 0;
        f.was = false;
        if (f.list && scroll.Release()) { sel = Nearest(); Keep(0.2f); return 0; }
        const Zone *z = zone.At(x, y);
        if (f.moved || !f.hit || !z || z->id != f.z.id || z->arg != f.z.arg) return 0;
        if (z->id == Z_Retry) return HidNpadButton_A;
        if (!Can(z->arg)) return 0;
        if (z->arg == sel) return HidNpadButton_A;
        sel = z->arg; snd::Play(snd::Row); Keep(0.2f);
        /* a switch answers the first touch: there is nothing to read before it */
        return rows[sel].toggle >= 0 || rows[sel].mark >= 0 ? (u64)HidNpadButton_A : 0;
    }
    void Draw(float alpha, float dt) override {
        zone.Clear();
        scroll.Step(dt);
        if (rows.empty()) {
            const float mid = kTop + room / 2;
            if (p.wait && p.wait()) { if (Sec(inT) < 0.2f) return; const Ink k = Inks(alpha); Spinner(640, mid - 26, 26, alpha); Line(T("Загружаем список…", "Loading the list…", "Liste wird geladen…", "Chargement de la liste…", "Cargando la lista…", "Caricamento dell'elenco…"), 21, 640, mid + 40, k.dim, 1); }
            else deck::Nothing(p.icon, p.empty.empty() ? T("Здесь пусто", "Nothing here", "Hier ist nichts", "Rien ici", "Aquí no hay nada", "Qui non c'è nulla") : p.empty, p.emptyText, Offers() ? T("Повторить", "Try again", "Erneut versuchen", "Réessayer", "Reintentar", "Riprova") : "", alpha, &zone, Z_Retry, mid);
            return;
        }
        const float off = scroll.At(), end = kTop + room;
        gfx::PushClip(108, end + 10);
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < (int)rows.size(); i++) {
            if ((i == sel) != (pass == 1)) continue;
            const Row &r = rows[i];
            const Place &q = at[i];
            const float in = Out(C01((Sec(inT) - 0.03f * std::max(0.f, (q.y - off) / 80)) / 0.3f)), y = kTop + q.y - off + 18.f * (1.f - in);
            if (in < 1.f) Dirty();
            if (y > end + 14 || y + q.h < 104) continue;
            /* going under the header or the footer a row fades as a whole */
            const float seen = Smooth(C01((std::min(y + q.h - 116, end + 8 - y) / q.h - 0.30f) / 0.62f)), a = alpha * in * seen;
            if (a <= 0.01f) continue;
            const Ink k = Inks(a * (r.enabled || r.head ? 1.f : 0.45f));
            if (r.head) { Line(r.label, 18, kLeft + 6, y + q.h - 10, k.dim, 0, kRoom - 12); continue; }
            One(r, q, i, y, a, k, dt);
            zone.Add(Z_Row, kLeft, y - 4, kRoom, q.h + 8, i);
            if (i == sel && !deck::Cap().Modal() && deck::Top(this)) {
                gfx::PopClip();
                Aim().Draw(Spot::Card, i + 1, &scroll, true, kLeft, y, kRoom, q.h, a, 4.f, kRad);
                gfx::PushClip(108, end + 10);
            }
        }
        gfx::PopClip();
        if (all <= room + 1) return;
        const Ink k = Inks(alpha);
        const float th = std::max(44.f, room * room / all), ty = kTop + (room - th) * C01(off / (all - room));
        float c[4]; Set(c, k.fg, alpha * 0.22f);
        Fill(kLeft + kRoom + 22, ty, 5, th, c, 2.5f);
    }
    void Head(float x, float y, float w, float alpha, bool full) override {
        const auto &j = jobs::Now();
        if (!full) { if (Can(sel)) deck::CapLine(x, y, w, alpha, pages::Plate(p.icon), rows[sel].label, rows[sel].moreAct, {}, -1, nullptr, 0); return; }      /* the caption of a list of actions */
        if (!j.on || Quiet()) return;
        deck::CapLine(x, y, w, alpha, pages::Plate(p.icon), pages::JobTitle(), pages::JobLine(), {}, -1, nullptr, 0);
        kit::Progress(x + 104, y + 84, w - 104 - 44, 4, j.part < 0 && j.of < 2 ? -1.f : j.Whole(), alpha);
    }
    void Footer(deck::Hints &h) override {
        if (Offers()) { h.push_back({ "A", T("Повторить", "Try again", "Erneut versuchen", "Réessayer", "Reintentar", "Riprova") }); return; }
        if (!Can(sel)) return;
        const Row &r = rows[sel];
        if (const auto *j = Runs(r)) { if (j->stop) h.push_back({ "A", T("Остановить", "Stop", "Anhalten", "Arrêter", "Detener", "Ferma") }); return; }
        if (r.run && r.enabled) h.push_back({ "A", !r.act.empty() ? r.act : r.mark >= 0 ? std::string(r.mark ? T("Снять", "Unmark", "Abwählen", "Décocher", "Desmarcar", "Deseleziona") : T("Отметить", "Mark", "Markieren", "Cocher", "Marcar", "Seleziona")) : r.toggle < 0 ? std::string(T("Выбрать", "Select", "Auswählen", "Choisir", "Elegir", "Scegli")) : r.toggle ? T("Выключить", "Turn off", "Ausschalten", "Désactiver", "Desactivar", "Disattiva") : T("Включить", "Turn on", "Einschalten", "Activer", "Activar", "Attiva") });
        if (r.more && r.enabled) h.push_back({ "X", r.moreAct });
        if (r.other && r.enabled) h.push_back({ "Y", r.otherAct });
    }
    bool Busy() override { return scroll.Moving() || jobs::Now().on; }
private:
    void One(const Row &r, const Place &q, int i, float y, float a, const Ink &k, float dt) {
        const float mid = y + q.h / 2;
        float bg[4]; Set(bg, k.fg, a * (Dark() ? i == sel ? 0.085f : 0.062f : i == sel ? 0.07f : 0.05f));
        Fill(kLeft, y, kRoom, q.h, bg, kRad);
        if (r.game) { if (const int pic = sys::GameIcon(r.game); pic >= 0) Shot(pic, kLeft + kPad + kPict / 2, mid, kPict, a); else { Fill(kLeft + kPad, mid - kPict / 2, kPict, kPict, bg, kPict * 0.2f); Glyph(G::Pad, kLeft + kPad + kPict / 2, mid, 30, k.faint); } }
        else if (r.pict) r.pict(kLeft + kPad + kPict / 2, mid, kPict, a * (r.enabled ? 1.f : 0.45f));
        float right = kLeft + kRoom - kPad;
        if (r.goes) { Glyph(G::Right, right - 5, mid, 26, k.dim); right -= 30; }
        if (r.toggle >= 0) {
            auto it = knob.emplace(r.label, (float)r.toggle).first;
            const float to = (float)r.toggle;
            if (it->second != to) { it->second = to > it->second ? std::min(to, it->second + dt / 0.16f) : std::max(to, it->second - dt / 0.16f); Dirty(); }
            look::Toggle(right, mid, Smooth(it->second), a, r.enabled);
            right -= 72;
        }
        if (r.chosen) { Glyph(G::Check, right - 14, mid, 34, k.hot); right -= 50; }
        if (r.mark >= 0) {                    /* taken: a disc with a check mark, not taken: a circle */
            const float cx = right - 15;
            if (r.mark) { float c[4], ink[4]; look::Accent(c, a); const float d = c[0] * 0.30f + c[1] * 0.59f + c[2] * 0.11f > 0.55f ? 0.08f : 1.f; ink[0] = ink[1] = ink[2] = d; ink[3] = a; Fill(cx - 15, mid - 15, 30, 30, c, 15); Glyph(G::Check, cx, mid, 24, ink); }
            else Ring(cx, mid, 14, 2, k.faint);
            right -= 50;
        }
        if (const auto *run = Runs(r)) {      /* how far the work is, instead of the explanation */
            const auto &j = *run;
            const bool known = j.part >= 0 || j.of > 1;
            if (q.h < 80) { Line(r.label, 22, q.x, mid + 4, k.fg, 0, right - q.x - 340, 0.82f); Line(pages::JobLine(j), (int)kText, right, mid + 3, k.dim, 2, 320); }
            else {
                Line(r.label, 22, q.x, y + 31, k.fg, 0, right - q.x - 90, 0.82f);
                if (known) Line(F("%d %%", (int)(C01(j.Whole()) * 100)), 20, right, y + 31, k.hot, 2);
                Line(pages::JobLine(j, !known), (int)kText, q.x, y + 54, k.dim, 0, right - q.x);
            }
            kit::Progress(q.x, y + q.h - (q.h < 80 ? 14 : 16), right - q.x, 4, known ? j.Whole() : -1.f, a);
            return;
        }
        if (q.value > 0) {
            float c[4]; Set(c, r.tone == Tone::Hot ? k.hot : k.dim, r.tone == Tone::Hot ? k.hot[3] : k.dim[3]);
            if (r.tone == Tone::Bad) Set(c, kBad[kit::Dark()], k.fg[3]);
            Line(r.value, 20, right, mid + 7, c, 2, 420);
        }
        if (r.hint.empty()) { Line(r.label, 22, q.x, mid + 8, k.fg, 0, q.right - q.x, 0.82f); return; }
        Line(r.label, 22, q.x, y + 34, k.fg, 0, q.right - q.x, 0.82f);
        if (q.lines < 2) Line(r.hint, (int)kText, q.x, y + 60, k.dim, 0, q.right - q.x);
        else Para(r.hint, (int)kText, q.x, y + 60, q.right - q.x, kLine, k.dim, 2);
    }
    static void Shot(int pic, float cx, float cy, float s, float a) {
        gfx::Quad q = gfx::Rect(cx, cy, s, s);
        q.tex = pic; q.sampler = 0; q.rad = s * 0.2f; q.mode = gfx::M_IMAGE;
        const float c[4] = { 1, 1, 1, a };
        Quad(q, c);
        Rim(cx, cy, s, s * 0.2f, 0.2f * a);
    }
};

}  // namespace

std::unique_ptr<deck::Page> Open(Page p) { return std::make_unique<ListPage>(std::move(p)); }
void Refresh() { g_epoch++; }

}
