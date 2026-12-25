/*
 * Ryazhenka Updater — общее у вкладок (см. kit.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#include "kit.hpp"
#include "base.hpp"
#include "look.hpp"
#include "snd.hpp"
#include "text.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"
#pragma GCC diagnostic pop

namespace kit {

/* ---- язык, числа, даты ---- */
namespace { int g_lang = 1; }
void SetLang(int lang) { g_lang = lang >= 0 && lang < 6 ? lang : 1; TextReset(); }
int Lang() { return g_lang; }
const char *T(const char *ru, const char *en, const char *de, const char *fr, const char *es, const char *it) {
    const char *const v[] = { ru, en, de, fr, es, it };
    return v[g_lang];
}
/* знаки кнопок — из системного шрифта NintendoExt */
std::string FKey(const char *k) {
    static const struct { const char *k, *s; } map[] = {
        { "A", "\uE0E0" }, { "B", "\uE0E1" }, { "X", "\uE0E2" }, { "Y", "\uE0E3" }, { "L", "\uE0E4" }, { "R", "\uE0E5" },
        { "ZL", "\uE0E6" }, { "ZR", "\uE0E7" }, { "Plus", "\uE0EF" }, { "Minus", "\uE0F0" } };
    for (auto &m : map) if (!strcmp(m.k, k)) return m.s;
    return "";
}

std::string Dec(double v, int digits) {
    std::string s = F("%.*f", digits, v);
    if (Lang() != 1) for (auto &c : s) if (c == '.') c = ',';
    return s;
}
std::string Size(u64 b) {
    if (b < (1u << 20)) return Dec(std::max(1.0, b / 1024.0), 0) + T(" КБ", " KB", " KB", " Ko", " KB", " KB");
    if (b < (1u << 30)) return Dec(b / 1048576.0, b < 100u << 20 ? 1 : 0) + T(" МБ", " MB", " MB", " Mo", " MB", " MB");
    return Dec(b / 1073741824.0, 1) + T(" ГБ", " GB", " GB", " Go", " GB", " GB");
}
u32 Mb(u64 b) { return (u32)((b + 0xFFFFF) >> 20); }

/* русское число: 1 раз, 2 раза, 5 раз, 11 раз, 21 раз */
const char *Rus(u32 n, const char *one, const char *few, const char *many) {
    const u32 d = n % 10, h = n % 100;
    return d == 1 && h != 11 ? one : d >= 2 && d <= 4 && (h < 12 || h > 14) ? few : many;
}
struct tm Local(u64 t) { time_t v = (time_t)t; struct tm r{}; localtime_r(&v, &r); return r; }
/* номер местного дня: разность двух — дней между датами, а не суток по 24 часа */
int DayNo(u64 t) {
    const struct tm c = Local(t);
    int y = c.tm_year + 1900, m = c.tm_mon + 1;
    y -= m <= 2;
    const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + c.tm_mday - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;
}
std::string Date(u64 t, bool year) {
    static const char *const mon[6][12] = {
        { "января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа", "сентября", "октября", "ноября", "декабря" },
        { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" },
        { "Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember" },
        { "janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre" },
        { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" },
        { "gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre" } };
    const struct tm c = Local(t);
    const int l = Lang(), y = c.tm_year + 1900;
    const char *m = mon[l < 0 || l > 5 ? 1 : l][c.tm_mon < 0 || c.tm_mon > 11 ? 0 : c.tm_mon];
    if (l == 2) return year ? F("%d. %s %d", c.tm_mday, m, y) : F("%d. %s", c.tm_mday, m);
    if (l == 4) return year ? F("%d de %s de %d", c.tm_mday, m, y) : F("%d de %s", c.tm_mday, m);
    return year ? F("%d %s %d", c.tm_mday, m, y) : F("%d %s", c.tm_mday, m);
}
std::string When(u64 t, u64 now) {
    const int d = DayNo(now) - DayNo(t);
    const struct tm c = Local(t);
    const std::string hm = F("%d:%02d", c.tm_hour, c.tm_min);
    if (d <= 0) return F(T("сегодня в %s", "today at %s", "heute um %s", "aujourd'hui à %s", "hoy a las %s", "oggi alle %s"), hm.c_str());
    if (d == 1) return F(T("вчера в %s", "yesterday at %s", "gestern um %s", "hier à %s", "ayer a las %s", "ieri alle %s"), hm.c_str());
    if (d < 7) {
        if (Lang() == 0) return F("%d %s назад", d, Rus((u32)d, "день", "дня", "дней"));
        return F(T("", "%d days ago", "vor %d Tagen", "il y a %d jours", "hace %d días", "%d giorni fa"), d);
    }
    return Date(t, Local(now).tm_year != c.tm_year);
}

/* без учёта регистра, «ё» — как «е»: для поиска */
std::string Fold(std::string s) {
    for (size_t i = 0; i < s.size(); i++) {
        const u8 c = (u8)s[i];
        if (c >= 'A' && c <= 'Z') { s[i] = (char)(c + 32); continue; }
        if (i + 1 >= s.size()) break;
        u8 b = (u8)s[i + 1];
        if (c == 0xC3 && b >= 0x80 && b <= 0x9E && b != 0x97) { s[++i] = (char)(b + 32); continue; }      /* À…Þ */
        if (c != 0xD0 && c != 0xD1) continue;
        if (c == 0xD0 && b >= 0x90 && b <= 0x9F) s[i + 1] = (char)(b + 32);                                /* А…П */
        else if (c == 0xD0 && b >= 0xA0 && b <= 0xAF) { s[i] = (char)0xD1; s[i + 1] = (char)(b - 32); }    /* Р…Я */
        else if ((c == 0xD0 && b == 0x81) || (c == 0xD1 && b == 0x91)) { s[i] = (char)0xD0; s[i + 1] = (char)0xB5; }
        i++;
    }
    return s;
}
std::string FileName(const std::string &path) { const size_t s = path.find_last_of('/'); return s == std::string::npos ? path : path.substr(s + 1); }
std::string Quoted(const std::string &name) { return F(T("«%s»", "“%s”", "„%s“", "« %s »", "«%s»", "«%s»"), name.c_str()); }
const char *Cancel() { return T("Отмена", "Cancel", "Abbrechen", "Annuler", "Cancelar", "Annulla"); }

/* ---- время и движение ---- */
namespace { u64 g_until = 0; bool g_dirty = false; }
u64 Now() { return armGetSystemTick(); }
float Sec(u64 t) { return t ? armTicksToNs(Now() - t) / 1e9f : 1e9f; }
float C01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
float Out(float u) { u = 1.f - C01(u); return 1.f - u * u * u; }
float Smooth(float u) { u = C01(u); return u * u * (3.f - 2.f * u); }
/* точным решением, а не шагами: длинный кадр не раскачает */
void Spring(float &x, float &v, float to, float w, float dt) {
    const float e = expf(-w * dt), d = x - to, k = (v + w * d) * dt;
    x = to + (d + k) * e;
    v = (v - w * k) * e;
    if (fabsf(x - to) < 0.06f && fabsf(v) < 1.5f) { x = to; v = 0.f; }
}
void Keep(float sec) { g_until = std::max(g_until, Now() + armNsToTicks((u64)(sec * 1e9f))); g_dirty = true; }
void Dirty() { g_dirty = true; }
bool Moving() { return g_dirty || Now() < g_until; }
void FrameStart() { g_dirty = Now() < g_until; }       /* кадр застал движение — нужен ещё один, с его концом */

/* ---- простое рисование ---- */
void Quad(gfx::Quad &q, const float c[4]) { for (int i = 0; i < 4; i++) q.mul[i] = c[i]; gfx::Draw(q); }
/* прямоугольник; blur > 0 — край и углы расплываются на столько точек в обе стороны */
void Fill(float x, float y, float w, float h, const float c[4], float rad, float blur) {
    if (c[3] <= 0.002f || w <= 0.f || h <= 0.f) return;
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w + 2 * blur, h + 2 * blur);
    if (blur > 0) for (int i = 0; i < 4; i++) { q.lx[i] -= blur; q.ly[i] -= blur; }
    q.sw = w; q.sh = h; q.rad = rad; q.soft = blur; q.mode = gfx::M_IMAGE;
    Quad(q, c);
}
void Shadow(float cx, float cy, float w, float h, float rad, float soft, const float c[4]) {
    if (c[3] <= 0.002f) return;
    gfx::Quad q = gfx::Rect(cx, cy, w + 2 * soft, h + 2 * soft);
    for (int i = 0; i < 4; i++) { q.lx[i] -= soft; q.ly[i] -= soft; }
    q.sw = w; q.sh = h; q.rad = rad; q.soft = soft; q.mode = gfx::M_SHADOW;
    Quad(q, c);
}
/* светлая кромка, как у плиток игр */
void Rim(float cx, float cy, float w, float rad, float a) {
    if (a <= 0.004f) return;
    gfx::Quad q = gfx::Rect(cx, cy, w, w);
    q.rad = rad; q.mode = gfx::M_GLASS; q.soft = -2.f; q.black[3] = 0.f; q.white[3] = a;
    const float c[4] = { 1, 1, 1, 1 };
    Quad(q, c);
}
/* картинка tex в квадрат size; soft — размытый край; part — доля следующей картинки поверх (см. gfx::M_IMAGE) */
void Picture(int tex, float cx, float cy, float size, float rad, float soft, float part, const float c[4]) {
    gfx::Quad q = gfx::Rect(cx, cy, size + 2 * soft, size + 2 * soft);
    if (soft > 0) {
        const float o = soft / size;
        for (int i = 0; i < 4; i++) {
            q.lx[i] -= soft; q.ly[i] -= soft;
            q.u[i] = q.u[i] > 0.5f ? 1.f + o : -o; q.v[i] = q.v[i] > 0.5f ? 1.f + o : -o;
        }
    }
    q.sw = q.sh = size; q.rad = rad; q.soft = soft; q.thick = part;
    q.mode = gfx::M_IMAGE; q.tex = tex; q.sampler = 0;
    Quad(q, c);
}

void Ring(float cx, float cy, float r, float thick, const float c[4]) {
    if (c[3] <= 0.002f || r <= 0) return;
    gfx::Quad q = gfx::Rect(cx, cy, 2 * r, 2 * r);
    q.mode = gfx::M_BORDER; q.rad = r - thick; q.thick = thick;
    for (int i = 0; i < 4; i++) q.white[i] = q.black[i] = 1.f;
    Quad(q, c);
}
/* дуга — звеньями: у каждого длинные стороны сглажены, а стыки сплошные (форма звена длиннее самого звена) */
void Arc(float cx, float cy, float r, float thick, float part, const float c[4]) {
    part = C01(part);
    if (c[3] <= 0.002f || part <= 0.002f) return;
    const int n = std::max(1, (int)ceilf(part * 56.f));
    const float in = r - thick - 1.f, out = r + 1.f, len = 6.2831853f * r * part / n;
    for (int i = 0; i < n; i++) {
        const float a0 = 6.2831853f * part * i / n - 1.5707963f, a1 = 6.2831853f * part * (i + 1) / n - 1.5707963f;
        const float x0 = cosf(a0), y0 = sinf(a0), x1 = cosf(a1), y1 = sinf(a1);
        gfx::Quad q = gfx::Rect(cx, cy, len, thick + 2);
        q.x[0] = cx + x0 * out; q.y[0] = cy + y0 * out; q.x[1] = cx + x1 * out; q.y[1] = cy + y1 * out;
        q.x[2] = cx + x1 * in; q.y[2] = cy + y1 * in; q.x[3] = cx + x0 * in; q.y[3] = cy + y0 * in;
        const float lx[4] = { 4, 4 + len, 4 + len, 4 }, ly[4] = { -1, -1, thick + 1, thick + 1 };
        for (int k = 0; k < 4; k++) { q.lx[k] = lx[k]; q.ly[k] = ly[k]; }
        q.sw = len + 8; q.sh = thick; q.mode = gfx::M_IMAGE; q.rad = 0.01f;
        Quad(q, c);
    }
}
void Cover(int tex, float x, float y, float w, float h, float tw, float th, float rad, const float c[4]) {
    if (c[3] <= 0.002f || w <= 0 || h <= 0) return;
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);
    if (tw > 0 && th > 0) {
        const float k = std::max(w / tw, h / th), u = w / (tw * k) / 2, v = h / (th * k) / 2;
        for (int i = 0; i < 4; i++) { q.u[i] = q.u[i] > 0.5f ? 0.5f + u : 0.5f - u; q.v[i] = q.v[i] > 0.5f ? 0.5f + v : 0.5f - v; }
    }
    q.sw = w; q.sh = h; q.rad = rad; q.mode = gfx::M_IMAGE; q.tex = tex; q.sampler = 0;
    Quad(q, c);
}

/* Строка по нижней линии букв (base): соседние строки стоят ровно, какие бы буквы в них ни были. Длиннее maxw — сперва
 * сжимается по ширине до minSq, потом «…». Подгонка длинных строк запоминается: название мерить каждый кадр долго */
float Asc(int size) {
    static float a[128];
    if (size < 1 || size > 127) return 0;
    if (a[size] == 0.f) a[size] = text::MeasureUtf8("H", size).y1;
    return a[size];
}
namespace {
struct Fit { std::vector<u32> cps; float x0 = 0, w = 0, sx = 1; };
std::unordered_map<std::string, Fit> g_fit;
const Fit &FitOf(const std::string &s, int size, float maxw, float minSq) {
    const std::string key = F("%d|%d|%d|", size, (int)maxw, (int)(minSq * 100)) + s;
    auto it = g_fit.find(key);
    if (it != g_fit.end()) return it->second;
    if (g_fit.size() > 400) g_fit.clear();
    Fit f;
    f.cps = base::Utf8(s);
    for (auto &c : f.cps) if (c < 32) c = ' ';
    text::Box b{ 0, 0, 0, 0 };
    if (!f.cps.empty()) b = text::Measure(f.cps, size);
    if (maxw > 0 && b.x1 - b.x0 > maxw) {
        f.sx = std::max(minSq, maxw / (b.x1 - b.x0));
        if ((b.x1 - b.x0) * f.sx > maxw + 0.5f) {
            const std::vector<u32> dots(1, 0x2026);
            const float room = maxw / f.sx - text::Length(dots, size);
            while (f.cps.size() > 1 && text::Measure(f.cps, size).x1 > room) f.cps.pop_back();
            while (f.cps.size() > 1 && f.cps.back() == ' ') f.cps.pop_back();
            f.cps.push_back(0x2026);
            b = text::Measure(f.cps, size);
        }
    }
    f.x0 = b.x0; f.w = (b.x1 - b.x0) * f.sx;
    return g_fit[key] = std::move(f);
}
}  // namespace

float Line(const std::string &s, int size, float x, float base, const float c[4], int align, float maxw, float minSq) {
    if (s.empty()) return 0;
    const Fit &f = FitOf(s, size, maxw, minSq);
    const float left = align == 0 ? x : align == 1 ? x - f.w / 2 : x - f.w;
    if (c[3] > 0.004f) text::Draw(f.cps, size, left - f.x0 * f.sx, base - Asc(size), c, gfx::Blend(), f.sx);
    return f.w;
}
float LineW(const std::string &s, int size) { return s.empty() ? 0.f : FitOf(s, size, 0, 1).w; }
void TextReset() { g_fit.clear(); }
/* абзац по словам; строк не больше lines, последняя обрезается; по середине (align 1) строки ровняются — одинокое слово в
 * конце не остаётся. draw = false — только сосчитать строки */
int Para(const std::string &s, int size, float x, float base, float maxw, float step, const float c[4], int lines, bool draw, int align) {
    std::vector<std::string> words;
    std::string w;
    for (char ch : s) { if (ch == ' ') { if (!w.empty()) words.push_back(w); w.clear(); } else w += ch; }
    if (!w.empty()) words.push_back(w);
    if (words.empty()) return 0;
    std::vector<float> ww;
    for (auto &q : words) ww.push_back(LineW(q, size));
    const float space = LineW("н н", size) - 2 * LineW("н", size);
    /* номер первого слова каждой строки при такой ширине */
    auto wrap = [&](float room) {
        std::vector<size_t> at{ 0 };
        float have = ww[0];
        for (size_t i = 1; i < words.size(); i++) {
            if (have + space + ww[i] > room) { at.push_back(i); have = ww[i]; } else have += space + ww[i];
        }
        return at;
    };
    std::vector<size_t> at = wrap(maxw);
    if (draw && align == 1 && at.size() > 1 && (int)at.size() <= lines) {
        float lo = maxw / 2, hi = maxw;
        for (int i = 0; i < 7; i++) { const float m = (lo + hi) / 2; if (wrap(m).size() > at.size()) lo = m; else hi = m; }
        at = wrap(hi);
    }
    const int n = std::min((int)at.size(), lines);
    for (int i = 0; draw && i < n; i++) {
        std::string line;
        for (size_t j = at[i]; j < (i == n - 1 ? words.size() : at[i + 1]); j++) line += (line.empty() ? "" : " ") + words[j];
        Line(line, size, x, base + i * step, c, align, maxw);
    }
    return n;
}

void Set(float o[4], const float c[4], float a) { o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = a; }
bool Dark() { return look::Dark(); }
Ink Inks(float a) {
    Ink k;
    look::Fg(k.fg, a); look::Dim(k.dim, a);
    Set(k.faint, k.fg, a * (Dark() ? 0.34f : 0.36f));
    look::Accent(k.acc, a); look::AccentInk(k.hot, a);
    const float t = Dark() ? 0.24f : 0.82f, tc[3] = { t, t, t };
    for (int i = 0; i < 3; i++) k.tile[i] = tc[i];
    k.tile[3] = a;
    Set(k.line, k.fg, a * (Dark() ? 0.16f : 0.18f));
    return k;
}

/* размытие [1 4 6 4 1] в обе стороны, края повторяются */
void Soften(std::vector<u8> &p, int n) {
    std::vector<u8> t(p.size());
    for (int pass = 0; pass < 2; pass++) {
        const u8 *s = pass ? t.data() : p.data();
        u8 *d = pass ? p.data() : t.data();
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            auto at = [&](int o) {
                const int xx = pass ? x : std::min(n - 1, std::max(0, x + o)), yy = pass ? std::min(n - 1, std::max(0, y + o)) : y;
                return s + ((size_t)yy * n + xx) * 4;
            };
            const u8 *a = at(-2), *b = at(-1), *c = at(0), *e = at(1), *f = at(2);
            u8 *o = d + ((size_t)y * n + x) * 4;
            for (int k = 0; k < 3; k++) o[k] = (u8)((a[k] + 4 * b[k] + 6 * c[k] + 4 * e[k] + f[k] + 8) >> 4);
            o[3] = 255;
        }
    }
}
bool Decode(const std::vector<u8> &file, std::vector<u8> &rgba, int &w, int &h) {
    int n = 0;
    if (file.empty() || !stbi_info_from_memory(file.data(), (int)file.size(), &w, &h, &n) || w < 16 || h < 16 || w > 4096 || h > 4096) return false;
    u8 *px = stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &n, 4);
    if (!px) return false;
    rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

/* ---- картинки ---- */
namespace {
struct Tap { int first = 0; std::vector<int> k; };
/* веса уменьшения side → n треугольным фильтром: без лесенок */
std::vector<Tap> Taps(int side, int n) {
    const float r = std::max(1.f, (float)side / n);
    std::vector<Tap> tap((size_t)n);
    for (int i = 0; i < n; i++) {
        const float c = (i + 0.5f) * side / n - 0.5f;
        const int a = std::max(0, (int)ceilf(c - r)), b = std::min(side - 1, (int)floorf(c + r));
        float sum = 0;
        std::vector<float> f;
        for (int j = a; j <= b; j++) { f.push_back(std::max(0.f, 1.f - fabsf(j - c) / r)); sum += f.back(); }
        tap[i].first = a;
        int left = 4096;
        for (float v : f) { const int k = (int)lrintf(v / sum * 4096.f); tap[i].k.push_back(k); left -= k; }
        tap[i].k[tap[i].k.size() / 2] += left;
    }
    return tap;
}
/* вырезка sw×sh из картинки шириной w (левый верх x0, y0) → dw×dh. Цвет — вместе с прозрачностью: без тёмной каймы у фигур */
void Scale(const u8 *src, int w, int x0, int y0, int sw, int sh, u8 *dst, int dw, int dh) {
    const std::vector<Tap> tx = Taps(sw, dw), ty = Taps(sh, dh);
    std::vector<u8> mid((size_t)dw * sh * 4);
    auto put = [](int v) { return (u8)std::min(255, std::max(0, v) >> 12); };
    for (int y = 0; y < sh; y++) {
        const u8 *row = src + ((size_t)(y + y0) * w + x0) * 4;
        for (int x = 0; x < dw; x++) {
            int s[4] = { 2048, 2048, 2048, 2048 };
            const u8 *p = row + (size_t)tx[x].first * 4;
            for (int k : tx[x].k) {
                const int a = p[3];
                if (a == 255) for (int c = 0; c < 3; c++) s[c] += p[c] * k;
                else for (int c = 0; c < 3; c++) s[c] += p[c] * a / 255 * k;
                s[3] += a * k;
                p += 4;
            }
            u8 *d = &mid[((size_t)y * dw + x) * 4];
            for (int c = 0; c < 4; c++) d[c] = put(s[c]);
        }
    }
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int s[4] = { 2048, 2048, 2048, 2048 };
        const u8 *p = &mid[((size_t)ty[y].first * dw + x) * 4];
        for (int k : ty[y].k) { for (int c = 0; c < 4; c++) s[c] += p[c] * k; p += (size_t)dw * 4; }
        u8 *d = dst + ((size_t)y * dw + x) * 4;
        const int a = put(s[3]);
        for (int c = 0; c < 3; c++) d[c] = a == 255 || !a ? put(s[c]) : (u8)std::min(255, put(s[c]) * 255 / a);
        d[3] = (u8)a;
    }
}
}  // namespace
void Shrink(const u8 *src, int w, int x0, int y0, int side, u8 *dst, int n) { Scale(src, w, x0, y0, side, side, dst, n, n); }
void Resize(const u8 *src, int w, int h, u8 *dst, int dw, int dh) {
    int sw = w, sh = h;
    if ((s64)w * dh > (s64)h * dw) sw = std::max(1, (int)((s64)h * dw / dh)); else sh = std::max(1, (int)((s64)w * dh / dw));
    Scale(src, w, (w - sw) / 2, (h - sh) / 2, sw, sh, dst, dw, dh);
}

/* ---- свои значки: клетка 48×48, расстояние до фигуры → сглаженный край ---- */
namespace {
struct P { float x, y; };
float Len(float x, float y) { return sqrtf(x * x + y * y); }
float Disc(P p, float x, float y, float r) { return Len(p.x - x, p.y - y) - r; }
float Box(P p, float x, float y, float w, float h, float r) {      /* w, h — половины сторон */
    const float dx = fabsf(p.x - x) - (w - r), dy = fabsf(p.y - y) - (h - r);
    return Len(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - r;
}
float Seg(P p, float x0, float y0, float x1, float y1, float r) {
    const float vx = x1 - x0, vy = y1 - y0, t = C01(((p.x - x0) * vx + (p.y - y0) * vy) / (vx * vx + vy * vy));
    return Len(p.x - x0 - vx * t, p.y - y0 - vy * t) - r;
}
float Poly(P p, const P *v, int n) {
    float d = 1e9f; bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        d = std::min(d, Seg(p, v[j].x, v[j].y, v[i].x, v[i].y, 0));
        if ((v[i].y > p.y) != (v[j].y > p.y) && p.x < (v[j].x - v[i].x) * (p.y - v[i].y) / (v[j].y - v[i].y) + v[i].x) in = !in;
    }
    return in ? -d : d;
}
float Curve(P p, float r, float a0, float a1, float t) {           /* дуга вокруг середины клетки, углы по часовой от «вверх» */
    float a = atan2f(p.x - 24, -(p.y - 24));
    while (a < a0) a += 6.2831853f;
    if (a <= a1) return fabsf(Len(p.x - 24, p.y - 24) - r) - t;
    return std::min(Disc(p, 24 + r * sinf(a0), 24 - r * cosf(a0), t), Disc(p, 24 + r * sinf(a1), 24 - r * cosf(a1), t));
}
float Shape(G g, P p) {
    constexpr float k = 1.75f;                 /* половина толщины линии */
    auto line = [&](float d) { return fabsf(d) - k; };
    auto seg = [&](float a, float b, float c, float e) { return Seg(p, a, b, c, e, k); };
    auto any = [](std::initializer_list<float> v) { float m = 1e9f; for (float d : v) m = std::min(m, d); return m; };
    auto star = [&] {
        P v[10];
        for (int i = 0; i < 10; i++) { const float a = i * 0.62831853f, r = i & 1 ? 6.9f : 15.2f; v[i] = { 24 + r * sinf(a), 25 - r * cosf(a) }; }
        return Poly(p, v, 10);
    };
    auto eye = [&] { return std::max(Disc(p, 24, 34.5f, 19), Disc(p, 24, 13.5f, 19)); };
    static const P house[5] = { { 24, 10 }, { 38, 22.5f }, { 38, 38 }, { 10, 38 }, { 10, 22.5f } };
    static const P play[3] = { { 18, 13 }, { 18, 35 }, { 36, 24 } };
    static const P warn[3] = { { 24, 10 }, { 40, 37 }, { 8, 37 } };
    switch (g) {
        case G::Play: return Poly(p, play, 3) - 2.4f;
        case G::Home: return any({ line(Poly(p, house, 5)), seg(20, 37, 20, 29), seg(20, 29, 28, 29), seg(28, 29, 28, 37) });
        case G::HomeOn: return std::max(Poly(p, house, 5) - k, -Box(p, 24, 34, 4.2f, 6, 1));
        case G::Star: return line(star());
        case G::StarOn: return star() - k;
        case G::More: return any({ Disc(p, 12.5f, 24, 3), Disc(p, 24, 24, 3), Disc(p, 35.5f, 24, 3) });
        case G::Download: return any({ seg(24, 9, 24, 28), seg(15.5f, 20, 24, 28.5f), seg(32.5f, 20, 24, 28.5f), seg(10, 31, 10, 38), seg(10, 38, 38, 38), seg(38, 31, 38, 38) });
        case G::Refresh: return any({ Curve(p, 13.5f, 0.9f, 6.1f, k), seg(23, 3.6f, 30.2f, 10.6f), seg(30.2f, 10.6f, 23.2f, 17.4f) });
        case G::Trash: return any({ seg(11, 14, 37, 14), seg(19, 13, 20.5f, 9.5f), seg(20.5f, 9.5f, 27.5f, 9.5f), seg(27.5f, 9.5f, 29, 13), seg(14, 14, 16, 38), seg(16, 38, 32, 38),
                                    seg(32, 38, 34, 14), seg(21, 21, 21.5f, 31), seg(27, 21, 26.5f, 31) });
        case G::Check: return std::min(Seg(p, 11.5f, 25, 20.5f, 34, 2.1f), Seg(p, 20.5f, 34, 37, 15, 2.1f));
        case G::Close: return std::min(seg(14.5f, 14.5f, 33.5f, 33.5f), seg(33.5f, 14.5f, 14.5f, 33.5f));
        case G::Info: return any({ line(Disc(p, 24, 24, 15)), Disc(p, 24, 16.8f, 2.2f), seg(24, 23.5f, 24, 31.5f) });
        case G::Warn: return any({ line(Poly(p, warn, 3) - 1.5f), seg(24, 19.5f, 24, 27), Disc(p, 24, 32, 2.1f) });
        case G::Search: return std::min(line(Disc(p, 21, 21, 11)), Seg(p, 29.4f, 29.4f, 37.5f, 37.5f, 2.2f));
        case G::Sort: return any({ seg(10, 14, 38, 14), seg(10, 24, 30, 24), seg(10, 34, 21, 34) });
        case G::Show: return std::min(line(eye()), Disc(p, 24, 24, 4.4f));
        case G::Hide: return std::min(std::max(std::min(line(eye()), Disc(p, 24, 24, 4.4f)), -Seg(p, 11, 37, 37, 11, 4.4f)), seg(11, 37, 37, 11));
        case G::Memory: {
            float d = std::min(line(Box(p, 24, 24, 11, 11, 3)), line(Box(p, 24, 24, 4.6f, 4.6f, 1)));
            for (float o : { 17.f, 24.f, 31.f }) d = std::min(d, any({ Seg(p, o, 7.5f, o, 11, 1.4f), Seg(p, o, 37, o, 40.5f, 1.4f), Seg(p, 7.5f, o, 11, o, 1.4f), Seg(p, 37, o, 40.5f, o, 1.4f) }));
            return d;
        }
        case G::Bell: return any({ line(std::min(Disc(p, 24, 20, 10), Box(p, 24, 26.5f, 10, 6.5f, 0.1f))), seg(10.5f, 33, 37.5f, 33), Disc(p, 24, 38.5f, 3) });
        case G::Box: return any({ line(Box(p, 24, 24, 14, 13, 3)), seg(10, 19.5f, 38, 19.5f), seg(20.5f, 26.5f, 27.5f, 26.5f) });
        case G::Code: return any({ seg(16.5f, 15, 8, 24), seg(8, 24, 16.5f, 33), seg(31.5f, 15, 40, 24), seg(40, 24, 31.5f, 33), seg(27, 12, 21, 36) });
        case G::Left: return std::min(Seg(p, 28.5f, 13, 17.5f, 24, 2.1f), Seg(p, 17.5f, 24, 28.5f, 35, 2.1f));
        case G::Right: return std::min(Seg(p, 19.5f, 13, 30.5f, 24, 2.1f), Seg(p, 30.5f, 24, 19.5f, 35, 2.1f));
        case G::Clock: return any({ line(Disc(p, 24, 24, 15)), seg(24, 15.5f, 24, 24), seg(24, 24, 30, 28) });
        case G::Globe: return any({ line(Disc(p, 24, 24, 15)), seg(9, 24, 39, 24), fabsf((Len((p.x - 24) / 6.4f, (p.y - 24) / 15) - 1) * 6.4f) - k });
        case G::Stop: return Box(p, 24, 24, 9.5f, 9.5f, 3);
        case G::Plus: return std::min(seg(24, 11.5f, 24, 36.5f), seg(11.5f, 24, 36.5f, 24));
        case G::Power: return std::min(Curve(p, 13.5f, 0.66f, 5.62f, k), seg(24, 8.5f, 24, 22));
        case G::Gear: {
            float d = std::min(line(Disc(p, 24, 24, 10.6f)), line(Disc(p, 24, 24, 4.4f)));
            for (int i = 0; i < 8; i++) { const float a = i * 0.78539816f, sx = sinf(a), cy = cosf(a); d = std::min(d, Seg(p, 24 + 12.6f * sx, 24 - 12.6f * cy, 24 + 15.4f * sx, 24 - 15.4f * cy, 2.5f)); }
            return d;
        }
        case G::Shield: {
            static const P v[8] = { { 24, 9 }, { 37, 14 }, { 37, 24 }, { 33, 32.5f }, { 24, 39 }, { 15, 32.5f }, { 11, 24 }, { 11, 14 } };
            return any({ line(Poly(p, v, 8) - 0.6f), seg(18.5f, 24, 22.6f, 28.2f), seg(22.6f, 28.2f, 30, 19.5f) });
        }
        case G::Bolt: { static const P v[6] = { { 27.5f, 8 }, { 12.5f, 27 }, { 22, 27 }, { 20, 40 }, { 35.5f, 20.5f }, { 25.5f, 20.5f } }; return Poly(p, v, 6) - 1.2f; }
        case G::Key: return any({ line(Disc(p, 16.5f, 31.5f, 7)), seg(21.6f, 26.4f, 37, 11), seg(32.6f, 15.4f, 37.2f, 20), seg(27.4f, 20.6f, 31, 24.2f) });
        case G::Folder: { static const P v[6] = { { 9.5f, 13.5f }, { 19.5f, 13.5f }, { 23.5f, 18 }, { 38.5f, 18 }, { 38.5f, 35.5f }, { 9.5f, 35.5f } }; return line(Poly(p, v, 6) - 1.2f); }
        case G::Layers: { static const P v[4] = { { 24, 9.5f }, { 38.5f, 17.2f }, { 24, 25 }, { 9.5f, 17.2f } };
            return any({ line(Poly(p, v, 4) - 0.4f), seg(9.5f, 24.4f, 24, 32.2f), seg(24, 32.2f, 38.5f, 24.4f), seg(9.5f, 31.4f, 24, 39.2f), seg(24, 39.2f, 38.5f, 31.4f) }); }
        case G::Gauge: return any({ Curve(p, 15, -2.15f, 2.15f, k), seg(24, 26, 31.5f, 16.5f), Disc(p, 24, 26, 3.2f), seg(24, 13.5f, 24, 12), seg(13.4f, 24, 12, 24), seg(34.6f, 24, 36, 24) });
        case G::Drop: { static const P v[3] = { { 24, 8 }, { 33.4f, 24.4f }, { 14.6f, 24.4f } };
            return std::min(line(std::min(Disc(p, 24, 28.6f, 10.8f), Poly(p, v, 3))), std::max(std::fabs(Len(p.x - 24, p.y - 28.6f) - 6.2f) - 1.5f, std::max(-(p.x - 24) - 0.f, -(p.y - 28.6f)))); }
        case G::Save: return any({ line(Box(p, 24, 24, 14, 14, 3.4f)), seg(17.5f, 11, 17.5f, 18.5f), seg(17.5f, 18.5f, 30.5f, 18.5f), seg(30.5f, 18.5f, 30.5f, 11), seg(16, 37, 16, 27.5f), seg(16, 27.5f, 32, 27.5f), seg(32, 27.5f, 32, 37) });
        case G::Film: { static const P v[3] = { { 20.4f, 18.4f }, { 20.4f, 29.6f }, { 30, 24 } }; return std::min(line(Box(p, 24, 24, 15.5f, 11.8f, 4)), Poly(p, v, 3) - 1.4f); }
        case G::Tv: return any({ line(Box(p, 24, 20.5f, 15.5f, 10.5f, 3)), seg(24, 31, 24, 38), seg(16.5f, 38, 31.5f, 38) });
        case G::Music: return any({ Disc(p, 15.8f, 34, 4.6f), Disc(p, 32.6f, 31, 4.6f), seg(18.8f, 33, 18.8f, 13.4f), seg(35.6f, 30, 35.6f, 10.2f), seg(18.8f, 13.4f, 35.6f, 10.2f), seg(18.8f, 19.6f, 35.6f, 16.4f) });
        case G::Puzzle: return line(std::max(std::min({ Box(p, 21.6f, 26.6f, 11.6f, 11.6f, 2), Disc(p, 21.6f, 12.8f, 4.4f), Disc(p, 35.4f, 26.6f, 4.4f) }), -Disc(p, 21.6f, 38.4f, 4.2f)));
        case G::Pad: return any({ line(Box(p, 24, 24, 16, 10, 9)), Seg(p, 13.4f, 24, 20.2f, 24, 1.5f), Seg(p, 16.8f, 20.6f, 16.8f, 27.4f, 1.5f), Disc(p, 29.6f, 26.2f, 2), Disc(p, 33.6f, 21.8f, 2) });
        case G::Cube: { static const P v[6] = { { 24, 8.5f }, { 37.5f, 16.2f }, { 37.5f, 31.8f }, { 24, 39.5f }, { 10.5f, 31.8f }, { 10.5f, 16.2f } };
            return any({ line(Poly(p, v, 6) - 0.4f), seg(24, 24, 10.5f, 16.2f), seg(24, 24, 37.5f, 16.2f), seg(24, 24, 24, 39.5f) }); }
        case G::Chart: return any({ Box(p, 13, 31, 3.2f, 6.5f, 1.6f), Box(p, 24, 24, 3.2f, 13.5f, 1.6f), Box(p, 35, 28, 3.2f, 9.5f, 1.6f) });
        case G::Wrench: return std::min(std::max(line(Disc(p, 30.6f, 17.4f, 7.2f)), -Seg(p, 31.4f, 16.6f, 42, 6, 3.4f)), Seg(p, 12.6f, 35.4f, 24.8f, 23.2f, 2.9f));
        case G::Touch: return std::min(line(std::min(Seg(p, 22, 18, 22, 31, 4.1f), Box(p, 25.6f, 33.4f, 7.8f, 5.6f, 4.6f))), std::max(fabsf(Len(p.x - 22, p.y - 18) - 10.6f) - k, p.y - 19.5f));
        case G::Handheld: return any({ line(Box(p, 24, 24, 17, 9.4f, 8)), line(Box(p, 24, 24, 8.4f, 5.8f, 1)), Disc(p, 11.8f, 24, 1.8f), Disc(p, 36.2f, 24, 1.8f) });
        case G::Spark: case G::Wand: {
            auto spark = [&](float cx, float cy, float r) { P v[8]; for (int i = 0; i < 8; i++) { const float a = i * 0.78539816f, q = i & 1 ? r * 0.30f : r; v[i] = { cx + q * sinf(a), cy - q * cosf(a) }; } return Poly(p, v, 8) - 0.8f; };
            if (g == G::Spark) return std::min(spark(21, 26, 14), spark(35.5f, 12.5f, 6));
            return any({ Seg(p, 11.5f, 36.5f, 26.5f, 21.5f, 2.2f), spark(32.5f, 14.5f, 7.4f), Disc(p, 21, 12.5f, 1.7f), Disc(p, 36.5f, 28, 1.7f) });
        }
        case G::History: return any({ Curve(p, 13.5f, -1.02f, 4.4f, k), seg(12.4f, 17, 12, 9.4f), seg(12.4f, 17, 20, 17), seg(24, 16.6f, 24, 24.4f), seg(24, 24.4f, 29.4f, 27.6f) });
        case G::Broom: { static const P v[4] = { { 20.4f, 19.6f }, { 30.8f, 27.4f }, { 24.6f, 39 }, { 9.6f, 29.4f } };
            return any({ seg(36.5f, 9.5f, 26, 23), line(Poly(p, v, 4) - 0.6f), Seg(p, 17.4f, 33.6f, 21, 28.4f, 1.3f) }); }
        case G::Pulse: return any({ seg(8.5f, 25, 15.5f, 25), seg(15.5f, 25, 20.2f, 13), seg(20.2f, 13, 27, 36), seg(27, 36, 31.4f, 25), seg(31.4f, 25, 39.5f, 25) });
        case G::Doc: return any({ line(Box(p, 24, 24, 11.8f, 15.2f, 3.2f)), seg(18.4f, 17, 29.6f, 17), seg(18.4f, 24, 29.6f, 24), seg(18.4f, 31, 24.6f, 31) });
        case G::Link: return std::min(std::max(fabsf(Seg(p, 16.6f, 31.4f, 22.4f, 25.6f, 5.4f)) - k, -Seg(p, 25.6f, 22.4f, 31.4f, 16.6f, 1.6f)), std::max(fabsf(Seg(p, 25.6f, 22.4f, 31.4f, 16.6f, 5.4f)) - k, -Seg(p, 16.6f, 31.4f, 22.4f, 25.6f, 1.6f)));
        case G::Talk: return any({ std::max(line(Box(p, 24, 21, 15.5f, 11, 6)), -Box(p, 20.4f, 32, 3, 1.2f, 0.1f)), seg(16.4f, 32, 15.6f, 39), seg(15.6f, 39, 24, 32), Disc(p, 17.4f, 21, 1.9f), Disc(p, 24, 21, 1.9f), Disc(p, 30.6f, 21, 1.9f) });
        case G::Copy: { const float a = Box(p, 19.6f, 19.6f, 9.4f, 10.4f, 2.8f), b = Box(p, 28.4f, 28.4f, 9.4f, 10.4f, 2.8f); return std::min(std::max(line(a), -(b - 3.4f)), line(b)); }
        case G::Lan: return any({ line(Box(p, 24, 13.6f, 5.4f, 4.6f, 1.4f)), line(Box(p, 13.4f, 34.4f, 5.4f, 4.6f, 1.4f)), line(Box(p, 34.6f, 34.4f, 5.4f, 4.6f, 1.4f)), seg(24, 18.4f, 24, 24), seg(13.4f, 24, 34.6f, 24), seg(13.4f, 24, 13.4f, 29.6f), seg(34.6f, 24, 34.6f, 29.6f) });
        /* знак сети в строке состояния: сектор и две полосы, середина (24, 43), радиус 38 */
        case G::Wifi0: case G::Wifi1: case G::Wifi2: {
            static const float band[3][2] = { { -9, 12.7f }, { 16.6f, 25.3f }, { 29.2f, 38.f } };
            const int i = (int)g - (int)G::Wifi0;
            const float x = fabsf(p.x - 24), up = 43 - p.y, r = Len(x, up), h = 0.8028515f;
            return std::max({ r - band[i][1], band[i][0] - r, x * cosf(h) - up * sinf(h) });
        }
        default: return 1e9f;
    }
}
constexpr int kCell = 96;
std::vector<u8> g_mask;                       /* прозрачность всех значков: считается один раз */
int g_glyph[(int)G::Count], g_ramp = -1;      /* g_ramp — полоска 8×64: прозрачность от 0 вверху до 1 внизу */
bool g_glyphs = false;
}  // namespace
void GlyphsOpen() {
    const int n = (int)G::Count;
    if (g_mask.empty()) {
        g_mask.assign((size_t)n * kCell * kCell, 0);
        const float u = 48.f / kCell;
        for (int g = 1; g < n; g++) for (int y = 0; y < kCell; y++) for (int x = 0; x < kCell; x++)
            g_mask[((size_t)g * kCell + y) * kCell + x] = (u8)lrintf(255.f * C01(0.5f - Shape((G)g, { (x + 0.5f) * u, (y + 0.5f) * u }) / u / 1.4f));
    }
    std::vector<u8> px((size_t)kCell * kCell * 4, 255);
    for (int g = 0; g < n; g++) {
        g_glyph[g] = g ? gfx::PoolCreate(kCell, kCell) : -1;
        if (g_glyph[g] < 0) continue;
        for (int i = 0; i < kCell * kCell; i++) px[(size_t)i * 4 + 3] = g_mask[(size_t)g * kCell * kCell + i];
        gfx::UpdateRgba(g_glyph[g], px.data());
    }
    static u8 ramp[8 * 64 * 4];
    for (int i = 0; i < 8 * 64; i++) { u8 *p = ramp + i * 4; const float t = (i / 8 + 0.5f) / 64; p[0] = p[1] = p[2] = 255; p[3] = (u8)lrintf(255.f * Smooth(t)); }
    g_ramp = gfx::PoolCreate(8, 64);
    if (g_ramp >= 0) gfx::UpdateRgba(g_ramp, ramp);
    g_glyphs = true;
}
void Fade(float x, float y, float w, float h, const float c[4], float rad, bool left, float part) {
    if (!g_glyphs || g_ramp < 0 || c[3] <= 0.004f || w <= 0 || h <= 0) return;
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);
    if (left) for (int i = 0; i < 4; i++) { q.u[i] = i > 1; q.v[i] = i == 0 || i == 3; }
    for (int i = 0; i < 4; i++) q.v[i] /= part;         /* дальше края картинки — её последняя строка */
    q.sw = w; q.sh = h; q.rad = rad; q.mode = gfx::M_IMAGE; q.tex = g_ramp; q.sampler = 0;
    Quad(q, c);
}
void Glyph(G g, float cx, float cy, float size, const float c[4]) {
    if (!g_glyphs || g == G::None || g >= G::Count || g_glyph[(int)g] < 0 || c[3] <= 0.004f) return;
    gfx::Quad q = gfx::Rect(cx, cy, size, size);
    q.mode = gfx::M_IMAGE; q.tex = g_glyph[(int)g]; q.sampler = 0;
    Quad(q, c);
}

/* ---- мелочи ---- */
namespace {
const float kRed[3] = { 0.93f, 0.33f, 0.29f };
/* знак на цвете темы: тёмный на светлом, белый на тёмном */
void OnAccent(float c[4], float a) {
    float ac[4]; look::Accent(ac, 1);
    const float l = ac[0] * 0.30f + ac[1] * 0.59f + ac[2] * 0.11f;
    c[0] = c[1] = c[2] = l > 0.55f ? 0.08f : 1.f; c[3] = a;
}
}  // namespace
void RoundButton(float cx, float cy, float r, G g, bool focus, bool strong, bool enabled, float alpha) {
    const Ink k = Inks(alpha);
    const float a = enabled ? alpha : alpha * 0.4f;
    float bg[4], fg[4];
    if (strong) { look::Accent(bg, a); OnAccent(fg, a); }
    else { Set(bg, k.fg, a * (Dark() ? 0.10f : 0.07f)); Set(fg, k.fg, a); }
    Fill(cx - r, cy - r, 2 * r, 2 * r, bg, r);
    Glyph(g, cx + (g == G::Play ? r * 0.04f : 0), cy, r * 1.16f, fg);
    if (focus) Aim().Draw(Spot::Button, (u64)lrintf(cx), nullptr, false, cx - r, cy - r, 2 * r, 2 * r, alpha, 4.f, r);
}
float ChipW(const std::string &s, G icon) { return LineW(s, 20) + 44 + (icon == G::None ? 0 : 26); }
void Chip(float x, float cy, const std::string &s, bool on, bool focus, float alpha, G icon, const Scroller *strip, int id) {
    const Ink k = Inks(alpha);
    const float w = ChipW(s, icon);
    float bg[4], fg[4];
    if (on) { look::Accent(bg, alpha); OnAccent(fg, alpha); }
    else { Set(bg, k.fg, alpha * (Dark() ? 0.09f : 0.06f)); Set(fg, k.fg, alpha * 0.82f); }
    Fill(x, cy - 21, w, 42, bg, 21);
    float tx = x + 22;
    if (icon != G::None) { Glyph(icon, tx + 7, cy, 25, fg); tx += 26; }
    Line(s, 20, tx, cy + 7, fg);
    if (focus) Aim().Draw(Spot::Chip, id + 1, strip, false, x, cy - 21, w, 42, alpha, 4.f, 21.f);
}
void Badge(const std::string &s, float cx, float cy, bool hot, float alpha) {
    const float w = LineW(s, 16) + (hot ? 40 : 26), x = cx - w / 2;
    const float bg[4] = { 0.07f, 0.07f, 0.07f, 0.86f * alpha }, fg[4] = { 1, 1, 1, alpha };
    Fill(x, cy - 13, w, 26, bg, 13);
    if (hot) { float ac[4]; look::Accent(ac, alpha); Fill(x + 12, cy - 3.5f, 7, 7, ac, 3.5f); }
    Line(s, 16, x + (hot ? 27 : 13), cy + 6, fg);
}
void Progress(float x, float y, float w, float h, float part, float alpha) {
    float bg[4], ac[4];
    look::Track(bg, alpha); look::Accent(ac, alpha);
    Fill(x, y, w, h, bg, h / 2);
    if (part >= 0.f) { if (part > 0.f) Fill(x, y, std::max(h, w * C01(part)), h, ac, h / 2); return; }
    const float t = fmodf((float)(armTicksToNs(Now()) / 1000000ull % 1500), 1500.f) / 1500.f, a = Smooth(t) * 1.4f - 0.2f, b = a - 0.3f;
    const float x0 = x + w * C01(b), x1 = x + w * C01(a);
    if (x1 - x0 > h) Fill(x0, y, x1 - x0, h, ac, h / 2);
    Dirty();
}
void Spinner(float cx, float cy, float r, float alpha) {
    const float t = (float)(armTicksToNs(Now()) / 1000000ull % 900) / 900.f;
    float c[4]; look::Accent(c, 1);
    for (int i = 0; i < 8; i++) {
        const float a = i * 0.78539816f, d = r * 0.2f, u = fmodf(i / 8.f - t + 1.f, 1.f);
        c[3] = alpha * (0.2f + 0.8f * u * u);
        Fill(cx + r * 0.8f * sinf(a) - d, cy - r * 0.8f * cosf(a) - d, 2 * d, 2 * d, c, d);
    }
    Dirty();
}
void Glow(float cx, float cy, float w, float h, const float rgb[3], float a) {
    const float s = std::min(w, h) / 2, c[4] = { rgb[0], rgb[1], rgb[2], a };
    Shadow(cx, cy, std::max(2.f, w - s), std::max(2.f, h - s), s / 2, s, c);
}

const Zone *Zones::At(float x, float y) const {
    for (size_t i = v.size(); i-- > 0;) if (x >= v[i].x0 && x < v[i].x1 && y >= v[i].y0 && y < v[i].y1) return &v[i];
    return nullptr;
}

/* ---- прокрутка ---- */
void Scroller::Range(float a, float b) { lo = a; hi = std::max(a, b); goal = std::max(lo, std::min(goal, hi)); }
void Scroller::To(float g, float w) {
    g = std::max(lo, std::min(g, hi));
    if (g != goal || held) { omega = w; own = true; }       /* on its way there already: it arrives as it goes */
    goal = g; held = dragging = false;
    if (goal != pos) Dirty();
}
void Scroller::Snap(float p) { pos = goal = std::max(lo, std::min(p, hi)); vel = 0; held = dragging = own = false; }
void Scroller::Step(float dt) {
    if (held || (pos == goal && vel == 0.f)) return;
    Spring(pos, vel, goal, omega, dt);
    Dirty();
}
void Scroller::Press(float along, float across) {
    a0 = a1 = along; c0 = across; p0 = pos; v1 = 0; t1 = kit::Now();
    dragging = cross = false;
    caught = fabsf(vel) > 90.f;
    if (caught) { held = true; vel = 0; goal = pos; own = false; }
}
bool Scroller::Drag(float along, float across) {
    if (cross) return false;
    if (!dragging) {
        const float da = fabsf(along - a0), dc = fabsf(across - c0);
        if (da < 14 && dc < 14) return false;
        if (da < dc) { cross = true; held = false; return false; }
        dragging = held = true; a0 = along; p0 = pos; vel = 0; own = false;
    }
    const float p = p0 - (along - a0);
    pos = goal = p < lo ? lo + (p - lo) * 0.35f : p > hi ? hi + (p - hi) * 0.35f : p;     /* за краем — туже */
    const float dt = armTicksToNs(kit::Now() - t1) / 1e9f;
    if (dt > 0.001f) { v1 = Mix(v1, -(along - a1) / dt, 0.45f); t1 = kit::Now(); a1 = along; }
    Dirty();
    return true;
}
bool Scroller::Release() {
    const bool was = dragging || caught;
    if (held) {
        const bool rest = !dragging || armTicksToNs(kit::Now() - t1) > 80'000'000ull;      /* палец постоял — не бросок */
        float v = rest ? 0.f : std::max(-5200.f, std::min(v1, 5200.f));
        if (fabsf(v) < 130.f) v = 0;
        omega = v != 0.f ? 4.4f : 15.f;
        vel = v;
        goal = std::max(lo, std::min(pos + v / omega, hi));
        if (goal <= lo || goal >= hi) omega = std::max(omega, 8.f);
        Dirty();
    }
    held = dragging = caught = cross = false;
    return was;
}
void Scroller::Bump(int dir) { bumpDir = dir; bumpT = kit::Now(); Keep(0.42f); }
float Scroller::At() const {
    const float t = Sec(bumpT);
    return !bumpDir || t >= 0.4f ? pos : pos + bumpDir * 14.f * sinf(t * 24.166098f) * expf(-t * 9.f);
}
bool Scroller::Moving() const { return held || pos != goal || vel != 0.f; }

/* ---- the selection frame ---- */
void Cursor::Draw(Spot where, u64 k, const Scroller *s, bool down, float x, float y, float w, float h, float alpha, float thick, float rad) {
    float want[7] = { x + w / 2, y + h / 2, w, h, alpha, thick, rad };
    if (s) want[down] -= s->Lead();
    if (ghost) return look::Ring(want[0], want[1], w, h, alpha, thick, rad);
    if (const float b = Sec(bumpT); b < 0.4f) {
        const float d = 11.f * sinf(b * 24.166098f) * expf(-b * 9.f);
        want[0] += bumpX * d; want[1] += bumpY * d;
    }
    /* the page comes from the side, goes away under a list: the place on the screen is what is remembered */
    if (const gfx::Xform f = gfx::XformNow(); f.on) {
        want[0] = f.px + (want[0] - f.px) * f.s + f.tx; want[1] = f.py + (want[1] - f.py) * f.s + f.ty;
        for (int i : { 2, 3, 5, 6 }) want[i] *= f.s;
    }
    const u64 now = gfx::FrameNo();
    const bool run = s && s->own, far = where != spot;
    const float to = s ? s->goal : 0.f;
    if (!frame || frame + 1 < now) { t = 0; whole = late = false; }         /* there was no frame a picture ago: in place at once */
    else if (far || k != key || run != own || (run && to != goal)) {
        whole |= far;
        if (whole && lit >= 0) want[4] = lit;
        for (int i = 0; i < 7; i++) off[i] = at[i] - want[i];
        if (far || !t) span = far ? 0.24f : 0.13f;                          /* another part of the screen is farther */
        late = far || (late && t);
        t = kit::Now();
    }
    if (whole && lit >= 0) want[4] = lit;
    spot = where; key = k; own = run; goal = to; frame = now;
    const float u = t ? C01(Sec(t) / span) : 1.f, left = 1.f - kit::Out(u);
    for (int i = 0; i < 7; i++) at[i] = want[i] + (t ? off[i] * left : 0.f);
    if (u >= 1.f) { t = 0; late = false; } else Dirty();
    if (!late) Paint();
}
void Cursor::Paint() {
    const gfx::Xform keep = gfx::XformNow();
    gfx::XformSet({});
    look::Ring(at[0], at[1], at[2], at[3], at[4], at[5], at[6]);
    gfx::XformSet(keep);
}
void Cursor::Bump(int dx, int dy) { bumpX = dx; bumpY = dy; bumpT = kit::Now(); Keep(0.42f); }
void Cursor::Over() { if (late && frame == gfx::FrameNo()) Paint(); }
Cursor &Aim() { static Cursor c; return c; }
void Wall(int dx, int dy) { Aim().Bump(dx, dy); snd::Play(snd::Wall); }

/* ---- живая капсула ---- */
namespace {
constexpr float kMorph = 0.30f, kHeadH = 92, kAskW = 760;
enum { Z_Out = 1, Z_Body, Z_Row, Z_Less, Z_More, Z_Btn, Z_Action };
float RowH(size_t n) { return n > 7 ? 44.f : n > 6 ? 48.f : 52.f; }
/* форма чуть проскакивает и возвращается: капсула живая, а не картонная */
float Lively(float u) { u = C01(u) - 1.f; return 1.f + 1.75f * u * u * u + 0.75f * u * u; }
void Body(float x, float y, float w, float h, float r, float a) {
    const float sh[4] = { 0, 0, 0, (Dark() ? 0.42f : 0.20f) * a };
    Shadow(x + w / 2, y + h / 2 + 7, w - 6, h - 4, r, 20, sh);
    const float p = Dark() ? 0.135f : 0.96f, bg[4] = { p, p, p, a };
    Fill(x, y, w, h, bg, r);
    gfx::Quad q = gfx::Rect(x + w / 2, y + h / 2, w, h);        /* верх светлее и тонкая кромка — как у нижнего ряда главного экрана */
    q.rad = r; q.mode = gfx::M_GLASS; q.soft = -2.f; q.black[3] = Dark() ? 0.05f : 0.f; q.white[3] = Dark() ? 0.34f : 0.5f;
    const float c[4] = { 1, 1, 1, a };
    Quad(q, c);
}
}  // namespace

void Capsule::Reset() { *this = Capsule(); }
Capsule::Rect Capsule::Want() const {
    if (mode == Mode::Message) {
        float w = 84 + LineW(text, 22) + 46;
        if (!actionKey.empty()) w += 50 + LineW(FKey(actionKey.c_str()), 26) + 8 + LineW(action, 22);
        w = std::max(340.f, std::min(w, kCapW));
        return { 640 - w / 2, kCapY + 13, w, kCapH - 26, (kCapH - 26) / 2 };
    }
    if (mode == Mode::Sheet) {
        bool hint = false;
        for (auto &r : rows) hint |= !r.hint.empty();
        const float h = kHeadH + rows.size() * RowH(rows.size()) + (hint ? 66 : 20);
        return { kCapX, kCapBottom - h, kCapW, h, 34 };
    }
    if (mode == Mode::Ask) {
        const float none[4] = { 0, 0, 0, 0 };
        const int head = Para(title, 25, 0, 0, kAskW - 100, 33, none, 2, false), lines = askText.empty() ? 0 : Para(askText, 20, 0, 0, kAskW - 112, 28, none, 5, false);
        const float h = 46 + (pict ? 76 : askIcon == G::None ? 0 : 46) + head * 33 + (lines ? 8 + lines * 28 : 0) + 20 + 58 + 28;
        return { 640 - kAskW / 2, kCapBottom - h, kAskW, h, 34 };
    }
    return { kCapX, kCapY, kCapW, kCapH, kCapH / 2 };
}
Capsule::Rect Capsule::Shape() const {
    const Rect to = Want();
    if (!t || Sec(t) >= kMorph) return to;
    const float e = Lively(Sec(t) / kMorph);
    auto m = [e](float a, float b) { return a + (b - a) * e; };
    const float bottom = m(from.y + from.h, to.y + to.h), h = std::max(40.f, m(from.h, to.h));
    return { m(from.x, to.x), bottom - h, m(from.w, to.w), h, std::min(h / 2, Mix(from.r, to.r, C01(e))) };
}
void Capsule::Go(Mode m) {
    from = Shape(); was = mode; mode = m; t = kit::Now();
    Keep(kMorph + 0.05f);
}
void Capsule::Message(G i, const std::string &s, float sec) {
    Go(Mode::Message);
    icon = i; text = s; actionKey.clear(); action.clear();
    life = sec; lifeT = kit::Now();
}
void Capsule::Offer(G i, const std::string &s, float sec, const char *key, const std::string &what) {
    Message(i, s, sec);
    actionKey = key; action = what;
}
bool Capsule::Expired() {
    if (mode != Mode::Message || Sec(lifeT) < life) return false;
    const bool had = !actionKey.empty();
    Go(Mode::Info);
    return had;
}
void Capsule::Sheet(std::vector<Row> r, int f) {
    Go(Mode::Sheet);
    rows = std::move(r);
    knob.clear(); knobT = 0;
    focus = std::max(0, std::min(f, (int)rows.size() - 1));
}
void Capsule::Rows(std::vector<Row> r) {
    if (mode != Mode::Sheet) return;
    if (r.size() != rows.size()) { from = Shape(); was = mode; t = kit::Now(); Keep(kMorph + 0.05f); }
    rows = std::move(r);
    focus = std::max(0, std::min(focus, (int)rows.size() - 1));
    Dirty();
}
void Capsule::Ask(G i, const std::string &tt, const std::string &s, std::vector<std::string> b, int f, int dangerous, Pict p) {
    Go(Mode::Ask);
    askIcon = i; pict = std::move(p); title = tt; askText = s; buttons = std::move(b); danger = dangerous;
    askFocus = std::max(0, std::min(f, (int)buttons.size() - 1));
}
void Capsule::Close() { if (mode != Mode::Info) Go(Mode::Info); }

Capsule::Out Capsule::Key(u64 down, bool left, bool right, bool up, bool dn) {
    Out o;
    if (!Modal()) return o;
    if (down & (HidNpadButton_B | (mode == Mode::Sheet ? HidNpadButton_Plus | HidNpadButton_Minus : 0))) {
        snd::Play(snd::Back);
        o.k = K::Back;
        return o;
    }
    if (mode == Mode::Ask) {
        if (left || right) {
            const int f = askFocus + (right ? 1 : -1);
            if (f < 0 || f >= (int)buttons.size()) { if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) Wall(right ? 1 : -1, 0); }
            else { askFocus = f; Keep(0.2f); snd::Play(snd::Btn); }
        }
        if (down & HidNpadButton_A) { snd::Play(askFocus || buttons.size() == 1 ? snd::Ok : snd::Back); o.k = K::Button; o.i = askFocus; }
        return o;
    }
    if (rows.empty()) return o;
    if (up || dn) {
        const int f = focus + (dn ? 1 : -1);
        if (f < 0 || f >= (int)rows.size()) { if (down & (HidNpadButton_AnyUp | HidNpadButton_AnyDown)) Wall(0, dn ? 1 : -1); }
        else { focus = f; Keep(0.2f); snd::Play(snd::Row); }
        return o;
    }
    const Row &r = rows[focus];
    const bool side = r.side && (left || right), press = down & HidNpadButton_A;
    if (!side && !press) return o;
    if (!r.enabled) { if (press) snd::Play(snd::Bad); return o; }
    o.i = focus;
    if (r.side) { o.k = K::Side; o.dir = side && left ? -1 : 1; snd::Play(snd::Ok); }
    else { o.k = K::Row; snd::Play(snd::Ok); }
    return o;
}

bool Capsule::Touch(bool down, float x, float y, Out &out) {
    out = Out{};
    auto &f = finger;
    const bool start = down && !f.seen;       /* список открылся под пальцем (долгое нажатие) — это касание не ему */
    f.seen = down;
    if (start) {
        f.was = true; f.moved = false; f.x0 = x; f.y0 = y;
        const Zone *z = zones.At(x, y);
        f.hit = z != nullptr;
        if (z) f.z = *z;
        f.mine = Modal() || (z && z->id == Z_Action);
        if (Modal() && z && (z->id == Z_Row || z->id == Z_Less || z->id == Z_More) && focus != z->arg) { focus = z->arg; Keep(0.2f); }
        if (Modal() && z && z->id == Z_Btn && askFocus != z->arg) { askFocus = z->arg; Keep(0.2f); }
        return f.mine;
    }
    if (down) {
        if (f.was && (fabsf(x - f.x0) > 16 || fabsf(y - f.y0) > 16)) f.moved = true;
        return Modal() || (f.was && f.mine);
    }
    if (!f.was) return Modal();
    f.was = false;
    if (!f.mine) return Modal();
    const Zone *z = zones.At(x, y);
    if (f.moved || !f.hit || !z || z->id != f.z.id || z->arg != f.z.arg) return true;
    switch (z->id) {
        case Z_Out: snd::Play(snd::Back); out.k = K::Back; break;
        case Z_Action: out.k = K::Action; break;
        case Z_Btn: snd::Play(z->arg || buttons.size() == 1 ? snd::Ok : snd::Back); out.k = K::Button; out.i = z->arg; break;
        case Z_Row: case Z_Less: case Z_More: {
            if (z->arg >= (int)rows.size()) break;
            const Row &r = rows[z->arg];
            if (!r.enabled) { snd::Play(snd::Bad); break; }
            out.i = z->arg;
            if (r.side) { out.k = K::Side; out.dir = z->id == Z_Less ? -1 : 1; snd::Play(snd::Ok); }
            else { out.k = K::Row; snd::Play(snd::Ok); }
            break;
        }
        default: break;
    }
    return true;
}

/* live — нынешнее содержимое: только оно нажимается и держит рамку выбора */
void Capsule::Content(Mode m, const Rect &r, float a, const Head &head, bool live) {
    if (a <= 0.01f) return;
    const Ink k = Inks(a);
    const float bottom = r.y + r.h, mid = r.y + r.h / 2;
    if (m == Mode::Info) { if (head) head(kCapX, mid - kCapH / 2, kCapW, a, true); return; }
    if (m == Mode::Message) {
        const float part = life > 0 ? C01(1.f - Sec(lifeT) / life) : 0.f, ix = r.x + 44;
        float ac[4]; look::AccentInk(ac, a);
        Glyph(icon, ix, mid, 32, ac);
        float right = r.x + r.w - 32;
        if (!actionKey.empty()) {
            float track[4]; Set(track, k.fg, a * 0.14f);
            Ring(ix, mid, 25, 2.5f, track);
            Arc(ix, mid, 25, 2.5f, part, ac);
            right -= Line(action, 22, right, mid + 8, ac, 2) + 8;
            right -= Line(FKey(actionKey.c_str()), 26, right, mid + 10, ac, 2) + 24;
            float ln[4]; Set(ln, k.fg, a * 0.18f);
            Fill(right, mid - 17, 1, 34, ln);
            right -= 20;
            if (live) zones.Add(Z_Action, r.x, r.y - 6, r.w, r.h + 12);
        }
        Line(text, 22, r.x + 84, mid + 8, k.fg, 0, std::max(60.f, right - r.x - 84));
        return;
    }
    if (m == Mode::Sheet) {
        const float rh = RowH(rows.size()), list = rows.size() * rh;
        bool hint = false;
        for (auto &q : rows) hint |= !q.hint.empty();
        const float top = bottom - (hint ? 66 : 20) - list;
        if (live) {                           /* ползунки доезжают */
            const float dt = knobT ? std::min(0.05f, Sec(knobT)) : 0.f;
            knobT = kit::Now();
            for (size_t i = knob.size(); i < rows.size(); i++) knob.push_back((float)std::max(0, rows[i].toggle));
            knob.resize(rows.size());
            for (size_t i = 0; i < rows.size(); i++) if (const float to = (float)std::max(0, rows[i].toggle); knob[i] != to) { knob[i] = to > knob[i] ? std::min(to, knob[i] + dt / 0.16f) : std::max(to, knob[i] - dt / 0.16f); Dirty(); }
        }
        /* пока капсула растёт, видно то, что в неё уже помещается */
        auto fits = [&](float y) { return C01((y - r.y) / 26.f); };
        const float ha = a * fits(top - kHeadH + 20);
        if (head) head(kCapX, top - kHeadH + (kHeadH - kCapH) / 2 + 1, kCapW, ha, false);
        float ln[4]; Set(ln, k.fg, ha * 0.13f);
        Fill(r.x + 34, top - 6, r.w - 68, 1, ln);
        struct { float x, y, w, h; } frame{};
        for (int i = 0; i < (int)rows.size(); i++) {
            const Row &q = rows[i];
            const float y = top + i * rh, cy = y + rh / 2, ra = a * fits(y + 10);
            const bool on = live && i == focus;
            if (on) frame = { r.x + 26, y + 2, r.w - 52, rh - 4 };
            if (ra <= 0.01f) continue;
            const Ink n = Inks(ra);
            float c[4]; Set(c, q.enabled ? n.fg : n.faint, q.enabled ? n.fg[3] : n.faint[3]);
            if (q.danger && q.enabled) for (int j = 0; j < 3; j++) c[j] = kRed[j];
            const float x = r.x + 26, w = r.w - 52;
            if (on) { float bg[4]; Set(bg, n.fg, ra * (Dark() ? 0.07f : 0.05f)); Fill(x, y + 2, w, rh - 4, bg, 15); }
            Glyph(q.icon, x + 32, cy, 29, c);
            const float lw = Line(q.label, 22, x + 62, cy + 8, c, 0, q.toggle >= 0 ? w - 160 : q.value.empty() ? w - 90 : w * 0.55f);
            if (q.toggle >= 0) look::Toggle(x + w - 22, cy, Smooth(i < (int)knob.size() ? knob[i] : (float)q.toggle), ra, q.enabled);
            if (!q.value.empty() || q.side) {
                const float right = x + w - 24, room = w - 62 - lw - 60;
                float v[4]; Set(v, q.enabled ? (on ? n.hot : n.dim) : n.faint, q.enabled ? n.dim[3] : n.faint[3]);
                if (on && q.enabled) v[3] = ra;
                if (q.side) {
                    const float vw = std::min(LineW(q.value, 21), room - 60);
                    Glyph(G::Right, right - 4, cy, 24, v);
                    Line(q.value, 21, right - 24, cy + 7, v, 2, room - 60);
                    Glyph(G::Left, right - 24 - vw - 20, cy, 24, v);
                    if (live) { zones.Add(Z_Row, x, y, w, rh, i); zones.Add(Z_More, right - 30, y, 60, rh, i); zones.Add(Z_Less, right - 24 - vw - 50, y, 56, rh, i); }
                } else Line(q.value, 21, right, cy + 7, v, 2, room);
            }
            if (live && !q.side) zones.Add(Z_Row, x, y, w, rh, i);
        }
        /* on its way here before the row itself can be seen */
        if (frame.w > 0) Aim().Draw(Spot::Row, rows.size() * 100 + focus + 1, nullptr, false, frame.x, frame.y, frame.w, frame.h, a * fits(frame.y + 8), 4.f, 15.f);
        if (hint && focus < (int)rows.size()) Para(rows[focus].hint, 17, r.x + 88, bottom - 40, r.w - 150, 22, k.dim, 2);
        return;
    }
    const float none[4] = { 0, 0, 0, 0 };
    const int hl = Para(title, 25, 0, 0, kAskW - 100, 33, none, 2, false);
    float y = r.y + 46;
    const float c = r.x + r.w / 2;
    if (pict) { pict(c, y + 12, 72, a); y += 76; }
    else if (askIcon != G::None) { float ac[4]; look::AccentInk(ac, a); Glyph(askIcon, c, y - 2, 46, ac); y += 46; }
    Para(title, 25, c, y + 9, kAskW - 100, 33, k.fg, 2, true, 1);
    y += hl * 33 + 8;
    if (!askText.empty()) Para(askText, 20, c, y + 7, kAskW - 112, 28, k.dim, 5, true, 1);
    const int n = (int)buttons.size();
    if (!n) return;
    float w = 0;
    for (auto &s : buttons) w = std::max(w, LineW(s, 21) + 56);
    w = std::max(n == 1 ? 250.f : 190.f, std::min(w, (kAskW - 60 - (n - 1) * 18) / n));
    float x = c - (w * n + 18 * (n - 1)) / 2;
    const float by = bottom - 28 - 58;
    for (int i = 0; i < n; i++, x += w + 18) {
        float bg[4], fg[4];
        Set(bg, k.fg, a * (Dark() ? 0.12f : 0.08f)); Set(fg, k.fg, a);
        if (i == danger) for (int j = 0; j < 3; j++) fg[j] = kRed[j];
        Fill(x, by, w, 58, bg, 29);
        Line(buttons[i], 21, x + w / 2, by + 37, fg, 1, w - 30);
        if (live && i == askFocus) Aim().Draw(Spot::Answer, (u64)i + 1, nullptr, false, x, by, w, 58, a, 4.f, 29.f);
        if (live) zones.Add(Z_Btn, x, by, w, 58, i);
    }
}
void Capsule::Draw(float alpha, const Head &head) {
    zones.Clear();
    const float u = t ? C01(Sec(t) / kMorph) : 1.f;
    const Rect r = Shape();
    if (Modal()) { zones.Add(Z_Out, 0, 0, 1280, 720); zones.Add(Z_Body, r.x, r.y, r.w, r.h); }
    Body(r.x, r.y, r.w, r.h, r.r, alpha);
    Aim().lit = alpha;
    if (u < 1.f && was != mode) Content(was, r, alpha * (1.f - Smooth(u / 0.38f)), head, false);
    Content(mode, r, alpha * (was == mode ? 1.f : Smooth((u - 0.28f) / 0.6f)), head, true);
    Aim().lit = -1;
}
bool Capsule::Busy() const { return mode == Mode::Message || (t && Sec(t) < kMorph + 0.05f); }
std::string Capsule::Debug() const {
    static const char *const name[] = { "Info", "Message", "Sheet", "Ask" };
    return F("cap=%s capRows=%d capFocus=%d capOffer=%d", name[(int)mode], mode == Mode::Sheet ? (int)rows.size() : mode == Mode::Ask ? (int)buttons.size() : 0,
             mode == Mode::Ask ? askFocus : mode == Mode::Sheet ? focus : 0, Offers() ? 1 : 0);
}

}  // namespace kit
