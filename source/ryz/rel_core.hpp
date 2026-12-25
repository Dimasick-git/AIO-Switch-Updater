/*
 * Ryazhenka Updater — релиз Ryazhenka: логика без сети, карты и экрана. Версии, ответ GitHub о последнем релизе, описание
 * релиза из markdown в строки экрана, когда проверять в следующий раз. Проверяется на ПК: tests/rel_test.cpp.
 * Ответ приходит из сети: длины и вложенность ограничены, адрес архива — только github.com, сумма — только sha256.
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include "jsonread.hpp"

namespace rel {

constexpr char kFeed[] = "https://api.github.com/repos/Dimasick-git/Ryzhenka/releases/latest";
constexpr char kPack[] = "Ryazhenkabestcfw.zip";
constexpr size_t kMaxBody = 64 << 10;         /* описание релиза; длиннее — обрезается по границе буквы */

/* ---- версии ---- */
struct Version {
    u32 n[3] = {};
    bool ok = false;                          /* хотя бы одно число */
};
/* «v8.1.5», «8.1.5», «8.1»; хвост («-beta») не читается */
inline Version ParseVersion(const std::string &s) {
    Version v;
    size_t i = 0;
    if (i < s.size() && (s[i] == 'v' || s[i] == 'V')) i++;
    for (int k = 0; k < 3; k++) {
        if (i >= s.size() || s[i] < '0' || s[i] > '9') return v;
        u32 x = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9' && x < 100000000) x = x * 10 + (u32)(s[i++] - '0');
        v.n[k] = x;
        v.ok = true;
        if (k == 2 || i >= s.size() || s[i] != '.') return v;
        i++;
    }
    return v;
}
inline int Compare(const Version &a, const Version &b) {
    for (int k = 0; k < 3; k++) if (a.n[k] != b.n[k]) return a.n[k] < b.n[k] ? -1 : 1;
    return 0;
}

/* что загружено сейчас. setsysGetFirmwareVersion().display_version — «23.6.0», а меню HOME слышит «23.6.0|RYZ v8.1.5|E»: свою версию
 * Atmosphère говорит только ему. Остальным программам её отдаёт файл на карте (ryazhenka_version.hpp) */
struct Running {
    std::string system;                       /* «23.6.0» */
    std::string tag;                          /* «v8.1.5»; пусто — загружена не Ryazhenka или строка незнакомая */
};
inline Running ParseRunning(const char *display, size_t max = 0x18) {
    Running r;
    const std::string s(display, strnlen(display, max));
    for (size_t at = 0, part = 0; at <= s.size(); part++) {
        const size_t end = std::min(s.find('|', at), s.size());
        std::string p = s.substr(at, end - at);
        while (!p.empty() && p.back() == ' ') p.pop_back();
        while (!p.empty() && p.front() == ' ') p.erase(0, 1);
        if (!part) r.system = p;
        else if (p.compare(0, 3, "RYZ") == 0) {
            std::string v = p.substr(3);
            while (!v.empty() && v.front() == ' ') v.erase(0, 1);
            if (ParseVersion(v).ok) r.tag = v.front() == 'v' || v.front() == 'V' ? v : "v" + v;
        }
        at = end + 1;
    }
    return r;
}

/* ---- релиз ---- */
struct Release {
    std::string tag, title, body;
    std::string url, sha256;                  /* архив пака; пусто — ставить нечего */
    std::string picture;                      /* картинка релиза, PNG или JPEG */
    u64 size = 0, pictureSize = 0, published = 0;
    bool ok = false;                          /* ответ разобран до конца и это готовый релиз */
};

/* «2026-12-20T17:28:50Z» → POSIX; 0 — не та запись */
inline u64 ParseIso(const std::string &s) {
    static const int kAt[] = { 0, 4, 5, 7, 8, 10, 11, 13, 14, 16, 17, 19 };
    if (s.size() < 19) return 0;
    int v[6];
    for (int k = 0; k < 6; k++) {
        v[k] = 0;
        for (int i = kAt[2 * k]; i < kAt[2 * k + 1]; i++) {
            if (s[i] < '0' || s[i] > '9') return 0;
            v[k] = v[k] * 10 + (s[i] - '0');
        }
    }
    if (s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':' || v[0] < 1970 || v[1] < 1 || v[1] > 12 ||
        v[2] < 1 || v[2] > 31 || v[3] > 23 || v[4] > 59 || v[5] > 60) return 0;
    /* дней от 1970-01-01 по григорианскому календарю (Howard Hinnant, days_from_civil, public domain) */
    const int y = v[0] - (v[1] <= 2);
    const int era = y / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153u * (unsigned)(v[1] + (v[1] > 2 ? -3 : 9)) + 2) / 5 + (unsigned)v[2] - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const s64 days = (s64)era * 146097 + (s64)doe - 719468;
    return (u64)(days * 86400 + v[3] * 3600 + v[4] * 60 + v[5]);
}

inline bool Https(const std::string &url, const char *host) {
    const std::string h = std::string("https://") + host + "/";
    return url.size() < 400 && url.compare(0, h.size(), h) == 0 &&
           std::all_of(url.begin(), url.end(), [](char c) { return (u8)c > 0x20 && (u8)c < 0x7F && c != '"' && c != '\\'; });
}
/* «sha256:85bd…» → 64 знака строчными; пусто — не та запись */
inline std::string Sha(const std::string &digest) {
    if (digest.size() != 71 || digest.compare(0, 7, "sha256:") != 0) return "";
    std::string h = digest.substr(7);
    for (char &c : h) {
        if (c >= 'A' && c <= 'F') c = (char)(c + 32);
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return "";
    }
    return h;
}
inline bool SameName(const std::string &a, const char *b) {
    const size_t n = strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; i++) if ((a[i] | 32) != (b[i] | 32)) return false;
    return true;
}
inline bool Ends(const std::string &s, const char *end) {
    const size_t n = strlen(end);
    return s.size() >= n && SameName(s.substr(s.size() - n), end);
}

/* ответ GitHub «releases/latest». Черновик и предрелиз — не готовый релиз (ok = false) */
inline Release ParseRelease(const char *p, size_t n) {
    Release r;
    bool draft = false, pre = false;
    jsonread::Reader j(p, n);
    j.Object([&](const std::string &key) {
        if (key == "tag_name") r.tag = j.Str(32);
        else if (key == "name") r.title = j.Str(200);
        else if (key == "body") r.body = j.Str(kMaxBody);
        else if (key == "published_at") r.published = ParseIso(j.Str(32));
        else if (key == "draft") draft = j.Str(8) == "true";
        else if (key == "prerelease") pre = j.Str(8) == "true";
        else if (key == "assets") j.Array([&] {
            std::string name, url, digest;
            u64 size = 0;
            j.Object([&](const std::string &k) {
                if (k == "name") name = j.Str(200);
                else if (k == "size") size = j.Uint();
                else if (k == "digest") digest = j.Str(80);
                else if (k == "browser_download_url") url = j.Str(400);
            });
            if (!Https(url, "github.com")) return;
            if (SameName(name, kPack)) { r.url = url; r.size = size; r.sha256 = Sha(digest); }
            else if (r.picture.empty() && (Ends(name, ".png") || Ends(name, ".jpg")) && size && size < (8u << 20)) { r.picture = url; r.pictureSize = size; }
        });
    });
    r.ok = j.Good() && !draft && !pre && ParseVersion(r.tag).ok;
    return r;
}

/* ---- «Что нового» ---- */
enum class LineKind : u8 { Title, Heading, Sub, Bullet, Quote, Text, Rule, Gap };
struct NoteLine {
    LineKind kind = LineKind::Text;
    std::string text;
    u8 level = 0;                             /* у пунктов — вложенность 0…3 */
};

namespace note {
inline bool Space(char c) { return c == ' ' || c == '\t'; }
inline std::string Trim(std::string s) {
    while (!s.empty() && (Space(s.back()) || s.back() == '\r')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && Space(s[i])) i++;
    return s.substr(i);
}
/* внутри строки: картинки прочь, ссылки — текстом, жирный и курсив — без звёздочек, `код` — без кавычек, теги и сущности */
inline std::string Inline(const std::string &s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        const char c = s[i];
        if (c == '\\' && i + 1 < s.size() && ispunct((u8)s[i + 1])) { o += s[i + 1]; i += 2; continue; }
        if (c == '[' || (c == '!' && i + 1 < s.size() && s[i + 1] == '[')) {
            const bool image = c == '!';
            const size_t open = i + (image ? 1 : 0);
            int depth = 0;
            size_t close = open;
            for (; close < s.size(); close++) {
                if (s[close] == '[') depth++;
                else if (s[close] == ']' && !--depth) break;
            }
            if (close + 1 < s.size() && s[close + 1] == '(') {
                const size_t end = s.find(')', close + 2);
                if (end != std::string::npos) {
                    if (!image) o += Inline(s.substr(open + 1, close - open - 1));
                    i = end + 1;
                    continue;
                }
            }
        }
        if (c == '`') { i++; continue; }
        if (c == '*' || c == '_') {
            size_t run = 0;
            while (i + run < s.size() && s[i + run] == c) run++;
            const bool left = i > 0 && !Space(s[i - 1]), right = i + run < s.size() && !Space(s[i + run]);
            /* «snake_case» и «2 * 3» — не выделение */
            const bool word = c == '_' && left && right && isalnum((u8)s[i - 1]) && isalnum((u8)s[i + run]);
            if ((left || right) && !word) { i += run; continue; }
            o.append(run, c);
            i += run;
            continue;
        }
        if (c == '<' && i + 1 < s.size() && (isalpha((u8)s[i + 1]) || s[i + 1] == '/' || s[i + 1] == '!')) {
            const size_t end = s.find('>', i);
            if (end != std::string::npos) {
                const std::string tag = s.substr(i + 1, 2);
                if ((tag[0] | 32) == 'b' && tag.size() > 1 && (tag[1] | 32) == 'r') o += '\n';
                i = end + 1;
                continue;
            }
        }
        if (c == '&') {
            static const struct { const char *name; const char *is; } kNames[] = {
                { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#39;", "'" }, { "&nbsp;", " " }, { "&mdash;", "—" }, { "&laquo;", "«" }, { "&raquo;", "»" } };
            bool hit = false;
            for (const auto &e : kNames) if (s.compare(i, strlen(e.name), e.name) == 0) { o += e.is; i += strlen(e.name); hit = true; break; }
            if (hit) continue;
        }
        o += c;
        i++;
    }
    return o;
}
/* «| a | b |» → «a — b»; строка черточек — пусто */
inline std::string Table(const std::string &s) {
    std::string o;
    bool only = true;
    size_t at = s.front() == '|' ? 1 : 0;
    while (at < s.size()) {
        const size_t end = std::min(s.find('|', at), s.size());
        const std::string cell = Trim(s.substr(at, end - at));
        for (char c : cell) if (c != '-' && c != ':' && c != ' ') only = false;
        if (!cell.empty()) { if (!o.empty()) o += " — "; o += cell; }
        at = end + 1;
    }
    return only ? "" : o;
}
}

inline std::vector<NoteLine> Notes(const std::string &md, size_t maxLines = 600) {
    using namespace note;
    std::vector<NoteLine> out;
    bool code = false;
    auto put = [&](LineKind k, const std::string &t, u8 level = 0) {
        for (size_t at = 0; at <= t.size() && out.size() < maxLines;) {
            const size_t nl = std::min(t.find('\n', at), t.size());
            const std::string one = Trim(t.substr(at, nl - at));
            if (!one.empty()) out.push_back({ k, one, level });
            at = nl + 1;
        }
    };
    auto gap = [&] { if (!out.empty() && out.back().kind != LineKind::Gap && out.size() < maxLines) out.push_back({ LineKind::Gap, "" }); };
    for (size_t at = 0; at < md.size() && out.size() < maxLines;) {
        const size_t nl = std::min(md.find('\n', at), md.size());
        std::string raw = md.substr(at, nl - at);
        at = nl + 1;
        while (!raw.empty() && (raw.back() == '\r' || Space(raw.back()))) raw.pop_back();
        size_t indent = 0;
        for (char c : raw) { if (c == ' ') indent++; else if (c == '\t') indent += 4; else break; }
        std::string s = Trim(raw);
        if (s.compare(0, 3, "```") == 0) { code = !code; continue; }
        if (code) { put(LineKind::Text, raw); continue; }
        if (s.empty()) { gap(); continue; }
        size_t hashes = 0;
        while (hashes < s.size() && s[hashes] == '#') hashes++;
        if (hashes && hashes <= 6 && hashes < s.size() && Space(s[hashes])) {
            std::string t = Trim(s.substr(hashes));
            while (!t.empty() && t.back() == '#') t.pop_back();
            gap();
            put(hashes == 1 ? LineKind::Title : hashes == 2 ? LineKind::Heading : LineKind::Sub, Inline(Trim(t)));
            continue;
        }
        if (s.size() >= 3 && s.find_first_not_of(std::string(1, s[0]) + " ") == std::string::npos && (s[0] == '-' || s[0] == '*' || s[0] == '_')) {
            if (!out.empty() && out.back().kind != LineKind::Rule) out.push_back({ LineKind::Rule, "" });
            continue;
        }
        const u8 level = (u8)std::min<size_t>(3, indent / 2);
        if (s.size() > 1 && (s[0] == '-' || s[0] == '*' || s[0] == '+') && Space(s[1])) {
            std::string t = Trim(s.substr(1));
            if (t.size() >= 3 && t[0] == '[' && (t[1] == ' ' || (t[1] | 32) == 'x') && t[2] == ']') t = Trim(t.substr(3));
            put(LineKind::Bullet, Inline(t), level);
            continue;
        }
        size_t digits = 0;
        while (digits < s.size() && isdigit((u8)s[digits])) digits++;
        if (digits && digits < 4 && digits + 1 < s.size() && (s[digits] == '.' || s[digits] == ')') && Space(s[digits + 1])) {
            put(LineKind::Bullet, s.substr(0, digits) + ". " + Inline(Trim(s.substr(digits + 1))), level);
            continue;
        }
        if (s[0] == '>') {
            std::string t = s;
            while (!t.empty() && t[0] == '>') t = Trim(t.substr(1));
            put(LineKind::Quote, Inline(t));
            continue;
        }
        if (s[0] == '|') { put(LineKind::Text, Inline(Table(s))); continue; }
        put(LineKind::Text, Inline(s));
    }
    while (!out.empty() && (out.back().kind == LineKind::Gap || out.back().kind == LineKind::Rule)) out.pop_back();
    size_t first = 0;
    while (first < out.size() && (out[first].kind == LineKind::Gap || out[first].kind == LineKind::Rule)) first++;
    out.erase(out.begin(), out.begin() + (long)first);
    return out;
}

/* ---- когда проверять ---- */
constexpr u64 kFirstSec = 180;                /* первая проверка — через столько после старта HOME */
constexpr u64 kEverySec = 6 * 3600, kSpreadSec = 20 * 60;
/* секунд до следующей проверки; last — POSIX прошлой удачной (0 — не было), seed — случайное число: консоли не бьют в GitHub
 * одновременно. Часы перевели назад — проверка сразу */
inline u64 UntilNext(u64 now, u64 last, u32 seed) {
    if (!last || now < last) return 0;
    const u64 every = kEverySec - kSpreadSec + seed % (2 * kSpreadSec + 1);
    const u64 past = now - last;
    return past >= every ? 0 : every - past;
}

}
