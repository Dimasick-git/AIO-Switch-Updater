/*
 * Ryazhenka Updater — текст системными шрифтами консоли.
 * Значки кнопок (частная зона Unicode U+E000–F8FF) — из nintendo_ext2_003, затем nintendo_ext_003, как у HOME.
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop
#include "text.hpp"
#include "base.hpp"
#include <unordered_map>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <cstdio>

namespace text {

namespace {

struct FontFace {
    stbtt_fontinfo info{};
    bool ok = false;
    base::Blob own;              /* расшифрованный файл (ext2) */
};

/* F_CN…F_KO — запасные системные шрифты для иероглифов и хангыля (B93: в основном их нет — были квадраты) */
enum { F_STD = 0, F_EXT2 = 1, F_EXT = 2, F_CN = 3, F_CNEXT = 4, F_TW = 5, F_KO = 6, F_COUNT = 7 };
FontFace g_font[F_COUNT];

struct Glyph { s16 ax, ay; u16 w, h; s16 xoff, yoff; float adv; bool inAtlas; };
std::unordered_map<u64, Glyph> g_glyphs;
int g_penX = 1, g_penY = 1, g_rowH = 0;
bool g_full = false;

bool IsPua(u32 c) { return c >= 0xE000 && c <= 0xF8FF; }

bool InitFace(FontFace &f, const u8 *data) {
    int off = stbtt_GetFontOffsetForIndex(data, 0);
    f.ok = off >= 0 && stbtt_InitFont(&f.info, data, off);
    return f.ok;
}

/* BFTTF: файл xor 4-байтовым ключом после заголовка 8 байт; ключ = первое слово ^ сигнатура TTF 00 01 00 00. */
bool LoadBfttf(FontFace &f, const char *path) {
    base::Blob b = base::ReadFile(path);
    if (b.size() < 16) return false;
    u8 kb[4] = { (u8)(b[8] ^ 0x00), (u8)(b[9] ^ 0x01), (u8)(b[10] ^ 0x00), (u8)(b[11] ^ 0x00) };
    // Decode in place. A second copy of a CJK face can crowd out the video ring.
    for (size_t i = 0; i < b.size() - 8; i++) b[i] = b[8 + i] ^ kb[i & 3];
    b.resize(b.size() - 8);
    f.own.swap(b);
    return InitFace(f, f.own.data());
}

}  // namespace
void LoadFromArchive(u64 id, std::initializer_list<std::pair<int, const char *>> files);   /* ниже, вне безымянного */
namespace {

/* Запасной шрифт — прямо из системного архива шрифтов (pl на раннем старте HOME их не отдаёт: 0x4B59), по
 * требованию: только когда встретился знак, которого нет в уже открытых. Один раз на шрифт. */
bool g_cjkTried[F_COUNT] = {};
void LoadCjk(int fi) {
    if (g_cjkTried[fi]) return;
    g_cjkTried[fi] = true;
    switch (fi) {
        case F_TW: LoadFromArchive(0x0100000000000813ULL, { { F_TW, "nintendo_udjxh-db_zh-tw_003.bfttf" } }); break;
        case F_CN: LoadFromArchive(0x0100000000000814ULL, { { F_CN, "nintendo_udsg-r_org_zh-cn_003.bfttf" } }); break;
        case F_CNEXT: LoadFromArchive(0x0100000000000814ULL, { { F_CNEXT, "nintendo_udsg-r_ext_zh-cn_003.bfttf" } }); break;
        case F_KO: LoadFromArchive(0x0100000000000812ULL, { { F_KO, "nintendo_udsg-r_ko_003.bfttf" } }); break;
        default: return;
    }
    base::Log("[text] запасной шрифт %d: %d (%u KiB)", fi, (int)g_font[fi].ok, (unsigned)(g_font[fi].own.size() >> 10));
}

int PickFont(u32 c) {
    if (IsPua(c)) {
        for (int fi : { F_EXT2, F_EXT })
            if (g_font[fi].ok && stbtt_FindGlyphIndex(&g_font[fi].info, (int)c)) return fi;
        return g_font[F_EXT].ok ? F_EXT : F_STD;
    }
    if (c < 0x2E80 || !g_font[F_STD].ok || stbtt_FindGlyphIndex(&g_font[F_STD].info, (int)c)) return F_STD;
    /* иероглиф или хангыль, которого нет в основном шрифте: традиционный, упрощённый, его расширение, корейский */
    for (int fi : { F_TW, F_CN, F_CNEXT, F_KO }) {
        if (!g_font[fi].ok) LoadCjk(fi);
        if (g_font[fi].ok && stbtt_FindGlyphIndex(&g_font[fi].info, (int)c)) return fi;
    }
    return F_STD;
}

float Scale(int fi, int size) { return stbtt_ScaleForMappingEmToPixels(&g_font[fi].info, (float)size); }

/* как FreeType с хинтингом: верх строки — потолок, продвижения и кернинг — до целых точек */
float Ascent(int fi, int size) {
    int a, d, l; stbtt_GetFontVMetrics(&g_font[fi].info, &a, &d, &l);
    return ceilf(a * Scale(fi, size) - 1e-4f);
}

Glyph &Get(int fi, int size, u32 cp, bool raster) {
    u64 key = ((u64)fi << 40) | ((u64)size << 24) | cp;
    auto it = g_glyphs.find(key);
    if (it != g_glyphs.end() && (!raster || it->second.inAtlas || it->second.w == 0)) return it->second;
    Glyph g{};
    if (it != g_glyphs.end()) g = it->second;
    const stbtt_fontinfo *fo = &g_font[fi].info;
    float sc = Scale(fi, size);
    int gi = stbtt_FindGlyphIndex(fo, (int)cp);
    int adv, lsb; stbtt_GetGlyphHMetrics(fo, gi, &adv, &lsb);
    g.adv = floorf(adv * sc + 0.5f);
    int x0, y0, x1, y1; stbtt_GetGlyphBitmapBox(fo, gi, sc, sc, &x0, &y0, &x1, &y1);
    g.xoff = (s16)x0; g.yoff = (s16)y0; g.w = (u16)std::max(0, x1 - x0); g.h = (u16)std::max(0, y1 - y0);
    if (raster && g.w && g.h && !g.inAtlas) {
        int stride, aw, ah;
        u8 *px = gfx::AtlasPixels(&stride, &aw, &ah);
        if (g_penX + g.w + 1 >= aw) { g_penX = 1; g_penY += g_rowH + 1; g_rowH = 0; }
        if (g_penY + g.h + 1 >= ah) { g_full = true; }
        else {
            stbtt_MakeGlyphBitmap(fo, px + g_penY * stride + g_penX, g.w, g.h, stride, sc, sc, gi);
            g.ax = (s16)g_penX; g.ay = (s16)g_penY; g.inAtlas = true;
            g_penX += g.w + 1; if (g.h > g_rowH) g_rowH = g.h;
            gfx::AtlasDirty();
        }
    }
    return g_glyphs[key] = g;
}

/* FT_Get_Kerning у PIL читает только таблицу kern (не GPOS) и округляет */
float Kern(int fi, int size, u32 a, u32 b) {
    if (!a) return 0.f;
    const stbtt_fontinfo *fo = &g_font[fi].info;
    int k = stbtt__GetGlyphKernInfoAdvance(fo, stbtt_FindGlyphIndex(fo, (int)a), stbtt_FindGlyphIndex(fo, (int)b));
    return floorf(k * Scale(fi, size) + 0.5f);
}

/* Мерки как у эталона: он рисует в 2 раза крупнее (SS=2) и уменьшает. */
constexpr int kSS = 2;

/* Сдвиг значка по вертикали: центр значка = центр «O» основного шрифта. */
float PuaDy(int fi, int size, u32 cp) {
    Glyph &o = Get(F_STD, size, 'O', false);
    Glyph &g = Get(fi, size, cp, false);
    float ao = Ascent(F_STD, size), ag = Ascent(fi, size);
    float co = ao + o.yoff + o.h / 2.f, cg = ag + g.yoff + g.h / 2.f;
    return co - cg;
}

} // namespace

/* Системный архив шрифтов: смонтировать, прочитать нужные .bfttf, снять. */
void LoadFromArchive(u64 id, std::initializer_list<std::pair<int, const char *>> files) {
    FsStorage st;
    if (R_FAILED(fsOpenDataStorageByDataId(&st, id, NcmStorageId_BuiltInSystem))) return;
    if (R_FAILED(romfsMountFromStorage(st, 0, "fontsys"))) { fsStorageClose(&st); return; }
    for (auto &f : files) {
        if (g_font[f.first].ok) continue;
        char path[96]; snprintf(path, sizeof(path), "fontsys:/%s", f.second);
        LoadBfttf(g_font[f.first], path);
    }
    romfsUnmount("fontsys");
}

bool Init() {
    PlFontData fd;
    Result r1 = plGetSharedFontByType(&fd, PlSharedFontType_Standard);
    if (R_SUCCEEDED(r1)) InitFace(g_font[F_STD], (const u8 *)fd.address);
    Result r2 = plGetSharedFontByType(&fd, PlSharedFontType_NintendoExt);
    if (R_SUCCEEDED(r2)) InitFace(g_font[F_EXT], (const u8 *)fd.address);
    /* HOME стартует раньше, чем pl подгружает шрифты: тогда берём их прямо из системных архивов */
    LoadFromArchive(0x0100000000000810ULL, { { F_EXT2, "nintendo_ext2_003.bfttf" }, { F_EXT, "nintendo_ext_003.bfttf" } });
    LoadFromArchive(0x0100000000000811ULL, { { F_STD, "nintendo_udsg-r_std_003.bfttf" } });
    base::Log("[text] шрифты: std %d ext2 %d ext %d (pl 0x%X 0x%X); иероглифы и хангыль — по требованию", g_font[F_STD].ok,
            g_font[F_EXT2].ok, g_font[F_EXT].ok, r1, r2);
    return g_font[F_STD].ok;
}

bool Ready() { return g_font[F_STD].ok; }

#ifdef RYZ_HOST
static std::vector<HostText> g_hostTexts;
const std::vector<HostText> &HostTexts() { return g_hostTexts; }
static std::string HostUtf8(const std::vector<u32> &s) {
    std::string o;
    for (u32 c : s) {
        if (c == '\n') break;
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
        else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 0x3F)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    }
    return o;
}
#endif

void FrameStart() {
#ifdef RYZ_HOST
    g_hostTexts.clear();
#endif
    if (!g_full) return;
    gfx::AtlasWait();
    int stride, aw, ah;
    u8 *px = gfx::AtlasPixels(&stride, &aw, &ah);
    memset(px, 0, (size_t)stride * ah);
    g_glyphs.clear();
    g_penX = g_penY = 1; g_rowH = 0; g_full = false;
    gfx::AtlasDirty();
}

static float LengthRaw(const std::vector<u32> &s, int size) {
    if (!g_font[F_STD].ok) return 0.f;
    float x = 0; u32 prev = 0; int pf = -1;
    for (u32 c : s) {
        if (c == '\n') break;
        int fi = PickFont(c);
        if (fi == pf) x += Kern(fi, size, prev, c);
        x += Get(fi, size, c, false).adv;
        prev = c; pf = fi;
    }
    return x;
}

static Box MeasureRaw(const std::vector<u32> &s, int size) {
    if (!g_font[F_STD].ok) return Box{ 0, 0, 0, 0 };
    Box b{ 0, 1e9f, 0, -1e9f };
    float x = 0; u32 prev = 0; int pf = -1; bool any = false;
    float asc = Ascent(F_STD, size);
    for (u32 c : s) {
        if (c == '\n') break;
        int fi = PickFont(c);
        if (fi == pf) x += Kern(fi, size, prev, c);
        /* как у ПК: значки меряются шириной, высота строки — по основному шрифту («O») */
        u32 mc = IsPua(c) ? 'O' : c;
        Glyph &g = Get(IsPua(c) ? F_STD : fi, size, mc, false);
        if (g.w && g.h) {
            if (!any) b.x0 = x + g.xoff;
            any = true;
            b.x0 = std::min(b.x0, x + g.xoff);
            b.y0 = std::min(b.y0, asc + g.yoff);
            b.y1 = std::max(b.y1, asc + g.yoff + g.h);
        }
        x += IsPua(c) ? Get(fi, size, c, false).adv : g.adv;
        prev = c; pf = fi;
    }
    if (!any) { b.x0 = 0; b.y0 = 0; b.y1 = 0; }
    b.x1 = std::max(x, b.x0);
    if (b.x0 > 0) b.x0 = 0;
    return b;
}

float Length(const std::vector<u32> &s, int size) { return LengthRaw(s, size * kSS) / kSS; }
Box Measure(const std::vector<u32> &s, int size) {
    Box b = MeasureRaw(s, size * kSS);
    return { b.x0 / kSS, b.y0 / kSS, b.x1 / kSS, b.y1 / kSS };
}
Box MeasureUtf8(const std::string &s, int size) { return Measure(base::Utf8(s), size); }

float LineStep(int size) {
    Box a = MeasureRaw(base::Utf8("A"), size * kSS);
    return (a.y1 + 4) / kSS;
}

static bool g_bold = false;
void SetBold(bool on) { g_bold = on; }
bool Bold() { return g_bold; }

void Draw(const std::vector<u32> &s, int size, float x, float y, const float rgba[4], const gfx::Blend &blend, float sx) {
    if (!g_font[F_STD].ok) return;
    const float boldDx = g_bold ? std::max(0.6f, size / 32.f) : 0.f;
#ifdef RYZ_HOST
    g_hostTexts.push_back({ HostUtf8(s), x, y, size, rgba[3] });
#endif
    float pen = x; u32 prev = 0; int pf = -1;
    int atlas = gfx::AtlasTex();
    int stride, aw, ah; gfx::AtlasPixels(&stride, &aw, &ah);
    const bool sq = fabsf(sx - 1.f) > 0.001f;     /* сжатая (или растянутая) строка: знаки уже/шире, без округления до точки */
    for (u32 c : s) {
        if (c == '\n') break;
        int fi = PickFont(c);
        if (fi == pf) pen += Kern(fi, size * kSS, prev, c) / kSS * sx;
        float adv2 = Get(fi, size * kSS, c, false).adv / kSS * sx;
        Glyph &g = Get(fi, size, c, true);
        float dy = fi != F_STD ? PuaDy(fi, size, c) : 0.f;
        if (g.inAtlas && g.w && g.h) {
            float gw = sq ? g.w * sx : (float)g.w;
            float gx = (sq ? pen : roundf(pen)) + g.xoff * (sq ? sx : 1.f), gy = roundf(y + Ascent(fi, size * kSS) / kSS + dy) + g.yoff;
            gfx::Quad q = gfx::Rect(gx + gw / 2.f, gy + g.h / 2.f, gw, g.h);
            float u0 = (float)g.ax / aw, v0 = (float)g.ay / ah, u1 = (float)(g.ax + g.w) / aw, v1 = (float)(g.ay + g.h) / ah;
            q.u[0] = u0; q.v[0] = v0; q.u[1] = u1; q.v[1] = v0; q.u[2] = u1; q.v[2] = v1; q.u[3] = u0; q.v[3] = v1;
            q.mode = gfx::M_TEXT; q.tex = atlas; q.sampler = 0;
            for (int k = 0; k < 4; k++) q.mul[k] = rgba[k];
            q.blend = blend;
            gfx::Draw(q);
            if (boldDx > 0.f) { gfx::Quad b = q; for (int k = 0; k < 4; k++) b.x[k] += boldDx; gfx::Draw(b); }
        }
        pen += adv2;
        prev = c; pf = fi;
    }
}

}
