/*
 * Ryazhenka Updater — small helpers of the interface (see base.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "base.hpp"
#include <cstdarg>
#include <cstdio>
#ifndef RYZ_HOST
#include "ryazhenka_logger.hpp"
#endif

namespace base {

Blob ReadFile(const char *path) {
    Blob b;
    FILE *f = fopen(path, "rb");
    if (!f) return b;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0) {
        b.resize((size_t)n);
        if (fread(b.data(), 1, (size_t)n, f) != (size_t)n) b.clear();
    }
    fclose(f);
    return b;
}

bool WriteFile(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    const bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

std::vector<u32> Utf8(const std::string &s) {
    std::vector<u32> out;
    const u8 *p = (const u8 *)s.data(), *e = p + s.size();
    while (p < e) {
        u32 c = *p++;
        if (c >= 0xF0 && p + 2 < e) { c = ((c & 7) << 18) | ((p[0] & 0x3F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3; }
        else if (c >= 0xE0 && p + 1 < e) { c = ((c & 0xF) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
        else if (c >= 0xC0 && p < e) { c = ((c & 0x1F) << 6) | (p[0] & 0x3F); p += 1; }
        out.push_back(c);
    }
    return out;
}

void Log(const char *fmt, ...) {
    char b[512];
    va_list va;
    va_start(va, fmt);
    vsnprintf(b, sizeof(b), fmt, va);
    va_end(va);
#ifdef RYZ_HOST
    fprintf(stderr, "%s\n", b);
#else
    ryazhenka::log::info(b);
#endif
}

}
