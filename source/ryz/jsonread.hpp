/*
 * Ryazhenka Updater — чтение JSON подряд, без дерева.
 * Текст приходит из сети, верить нельзя ничему: вложенность и длина строк ограничены, негодный UTF-8 и половинки суррогатов
 * заменяются на U+FFFD, рекурсии нет. Обрыв или лишний знак — ошибка (Good() станет false), всё после неё читается пустым.
 *     r.Object([&](const std::string &key) { if (key == "name") name = r.Str(64); });      — чего не прочли, пропускается само
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <algorithm>
#include <cstring>
#include <string>

namespace jsonread {

inline void Append(std::string &s, u32 u) {
    if (u < 0x80) { s += (char)u; return; }
    if (u < 0x800) s += (char)(0xC0 | u >> 6);
    else {
        if (u < 0x10000) s += (char)(0xE0 | u >> 12);
        else { s += (char)(0xF0 | u >> 18); s += (char)(0x80 | (u >> 12 & 63)); }
        s += (char)(0x80 | (u >> 6 & 63));
    }
    s += (char)(0x80 | (u & 63));
}

/* следующая буква UTF-8; p < e. Негодное — U+FFFD, p всегда сдвигается хотя бы на байт */
inline u32 Decode(const char *&p, const char *e) {
    const u8 c = (u8)*p++;
    if (c < 0x80) return c;
    const int more = c >= 0xC2 && c <= 0xDF ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c <= 0xF4 ? 3 : 0;
    u32 u = c & (0x3Fu >> more);
    int k = 0;
    for (; k < more && p < e && ((u8)*p & 0xC0) == 0x80; k++) u = u << 6 | ((u8)*p++ & 63u);
    const u32 least = more == 1 ? 0x80 : more == 2 ? 0x800 : 0x10000;
    return !more || k < more || u < least || u > 0x10FFFF || (u >= 0xD800 && u <= 0xDFFF) ? 0xFFFD : u;
}

class Reader {
    static constexpr int kDepth = 64;
    static constexpr size_t kMaxKey = 64;
    const char *p, *const e;
    bool ok = true;

    void Fail() { ok = false; p = e; }
    /* следующий значащий знак; 0 — текст кончился */
    char Peek() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; return p < e ? *p : 0; }

    u32 Hex4() {
        u32 u = 0;
        if (e - p < 4) { Fail(); return 0; }
        for (int i = 0; i < 4; i++) {
            const char c = *p++;
            const int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (d < 0) { Fail(); return 0; }
            u = u << 4 | (u32)d;
        }
        return u;
    }
    /* после «\» */
    u32 Escape() {
        if (p == e) { Fail(); return 0; }
        switch (*p) {
            case 'n': p++; return '\n';
            case 't': p++; return '\t';
            case 'r': p++; return '\r';
            case 'b': case 'f': p++; return ' ';
            case 'u': break;
            default: return Decode(p, e);       /* «"», «\», «/» — сами себя; прочее строгий JSON не знает, а нам не жалко */
        }
        p++;
        const u32 u = Hex4();
        if (u >= 0xD800 && u <= 0xDBFF && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
            const char *was = p;
            p += 2;
            const u32 low = Hex4();
            if (low >= 0xDC00 && low <= 0xDFFF) return 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
            if (ok) p = was;                    /* второй половинки нет: это уже следующая буква */
        }
        return u && (u < 0xD800 || u > 0xDFFF) ? u : 0xFFFD;
    }
    /* от кавычки до кавычки; длиннее max — обрезается по границе буквы, но дочитывается до конца */
    void Text(std::string *out, size_t max) {
        if (Peek() != '"') return Fail();
        p++;
        while (ok && p < e) {
            if (*p == '"') { p++; return; }
            u32 u;
            if (*p == '\\') { p++; u = Escape(); }
            else u = Decode(p, e);
            if (!out || !ok) continue;
            if (out->size() + (u < 0x80 ? 1 : u < 0x800 ? 2 : u < 0x10000 ? 3 : 4) > max) out = nullptr;
            else Append(*out, u ? u : 0xFFFD);
        }
        Fail();
    }
    /* число, true, false, null */
    void Word() {
        const char *from = p;
        while (p < e && ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || *p == '-' || *p == '+' || *p == '.' || *p == 'E')) p++;
        const std::string w(from, std::min<size_t>((size_t)(p - from), 40));
        if (w.empty() || !((w[0] >= '0' && w[0] <= '9') || w[0] == '-' || w == "true" || w == "false" || w == "null")) Fail();
    }
    void Key(std::string *key) {
        Text(key, kMaxKey);
        if (Peek() != ':') return Fail();
        p++;
    }
    template<class F> void Items(char open, char close, F f) {
        if (Peek() != open) return Skip();      /* не то, чего ждали: значение просто пропускаем */
        p++;
        if (Peek() == close) { p++; return; }
        while (ok) {
            f();
            const char c = Peek();
            if (!ok) return;
            if (c != ',' && c != close) return Fail();
            p++;
            if (c == close) return;
        }
    }
    template<class F> void Value(F f) {
        Peek();
        const char *was = p;
        f();
        if (ok && p == was) Skip();
    }

public:
    Reader(const char *s, size_t n) : p(s), e(s + n) {}
    /* без ошибок и до самого конца */
    bool Good() { return ok && !Peek() && p == e; }

    void Skip() {
        char close[kDepth];
        int d = 0;
        while (ok) {
            const char c = Peek();
            if (c == '{' || c == '[') {
                if (d == kDepth) return Fail();
                close[d++] = c == '{' ? '}' : ']';
                p++;
                if (Peek() != close[d - 1]) { if (c == '{') Key(nullptr); continue; }
            } else if (c == '"') Text(nullptr, 0);
            else Word();
            while (ok) {                        /* значение кончилось: закрыть, что закрывается, до запятой */
                if (!d) return;
                const char n = Peek();
                if (n == close[d - 1]) { p++; d--; continue; }
                if (n != ',') return Fail();
                p++;
                if (close[d - 1] == '}') Key(nullptr);
                break;
            }
        }
    }
    template<class F> void Array(F f) { Items('[', ']', [&] { Value(f); }); }
    template<class F> void Object(F f) {
        Items('{', '}', [&] {
            std::string key;
            Key(&key);
            if (ok) Value([&] { f((const std::string &)key); });
        });
    }
    /* строка; число и true/false — как записаны; null, объект и список — пусто */
    std::string Str(size_t max) {
        std::string s;
        const char c = Peek();
        if (c == '"') Text(&s, max);
        else if (c == '{' || c == '[') Skip();
        else {
            const char *from = p;
            Word();
            if (ok && c != 'n') s.assign(from, std::min((size_t)(p - from), max));
        }
        if (!ok) s.clear();
        return s;
    }
    /* целое без знака: числом или строкой; прочее — 0 */
    u64 Uint() {
        u64 v = 0;
        for (char c : Str(24)) {
            if (c < '0' || c > '9' || v > 1000000000000000ull) break;
            v = v * 10 + (u64)(c - '0');
        }
        return v;
    }
};

/* строка внутрь JSON, без кавычек вокруг */
inline std::string Quote(const std::string &s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else if (c == '\t') o += "\\t";
        else if ((u8)c >= 0x20) o += c;
    }
    return o;
}

}
