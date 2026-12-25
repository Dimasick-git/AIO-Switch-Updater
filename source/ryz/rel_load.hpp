/*
 * Ryazhenka Updater — скачать файл с докачкой и сверить sha256. Откуда байты, решает Source: на консоли — curl (ryz_rel.cpp), в проверке —
 * поддельный сервер (tests/load.cpp). Недокачанное лежит в <файл>.part и дочитывается с того же места; сервер отдал
 * файл с начала или сменил его — начинаем заново. Готовым файл становится только после сверки суммы и размера.
 * Copyright (c) 2026 Dimasick-git (RCU). Лицензия GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace rel {

/* SHA-256 (FIPS 180-4) */
class Sha256 {
    u32 h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    u64 total = 0;
    u8 buf[64];
    size_t have = 0;
    static u32 Rot(u32 x, int n) { return x >> n | x << (32 - n); }
    void Block(const u8 *p) {
        static const u32 k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
        u32 w[64];
        for (int i = 0; i < 16; i++) w[i] = (u32)p[i * 4] << 24 | (u32)p[i * 4 + 1] << 16 | (u32)p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (Rot(w[i - 15], 7) ^ Rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (Rot(w[i - 2], 17) ^ Rot(w[i - 2], 19) ^ w[i - 2] >> 10);
        u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], q = h[7];
        for (int i = 0; i < 64; i++) {
            const u32 t1 = q + (Rot(e, 6) ^ Rot(e, 11) ^ Rot(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const u32 t2 = (Rot(a, 2) ^ Rot(a, 13) ^ Rot(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            q = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += q;
    }
public:
    void Add(const u8 *p, size_t n) {
        total += n;
        if (have) { const size_t k = std::min(n, 64 - have); memcpy(buf + have, p, k); have += k; p += k; n -= k; if (have < 64) return; Block(buf); have = 0; }
        for (; n >= 64; p += 64, n -= 64) Block(p);
        if (n) { memcpy(buf, p, n); have = n; }
    }
    std::string Hex() {
        const u64 bits = total * 8;
        const u8 one = 0x80, zero = 0;
        Add(&one, 1);
        while (have != 56) Add(&zero, 1);
        u8 len[8];
        for (int i = 0; i < 8; i++) len[i] = (u8)(bits >> (56 - 8 * i));
        Add(len, 8);
        std::string o;
        char b[9];
        for (u32 x : h) { snprintf(b, sizeof(b), "%08x", x); o += b; }
        return o;
    }
};

/* ответ сервера: известен до первого байта. from — с какого места он на самом деле отдаёт; whole — ответ пришёл целиком */
struct Reply { int code = 0; u64 from = 0; bool whole = false; };
using Sink = std::function<bool(const Reply &r, const u8 *p, size_t n)>;      /* false — больше не надо */
using Source = std::function<Reply(u64 from, const Sink &sink)>;
using Halt = std::function<bool()>;
using Step = std::function<void(u64 have)>;   /* сколько уже на карте */

enum class Got : u8 { Ok, Stopped, Net, Server, Disk, Bad };       /* Server — ответил отказом (code); Bad — дважды не сошлась сумма */
struct Outcome { Got got = Got::Net; int code = 0; };

namespace load {
#ifdef RYZ_HOST
inline std::string Path(const std::string &p) { return HostPath(p.c_str()); }
#else
inline std::string Path(const std::string &p) { return p; }
#endif
inline s64 SizeOf(const std::string &p) {
    FILE *f = (fopen)(Path(p).c_str(), "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    const s64 n = ftell(f);
    fclose(f);
    return n;
}
inline void Remove(const std::string &p) { (remove)(Path(p).c_str()); }
inline bool Rename(const std::string &a, const std::string &b) { Remove(b); return !(rename)(Path(a).c_str(), Path(b).c_str()); }
inline std::string ShaOf(const std::string &p, const Halt &stop) {
    FILE *f = (fopen)(Path(p).c_str(), "rb");
    if (!f) return "";
    std::vector<u8> b(256 << 10);
    Sha256 s;
    size_t n = 0;
    while ((n = fread(b.data(), 1, b.size(), f)) > 0) { s.Add(b.data(), n); if (stop()) { fclose(f); return ""; } }
    const bool bad = ferror(f);
    fclose(f);
    return bad ? "" : s.Hex();
}
}

/* с какой скоростью идёт: заново каждые две секунды */
class Pace {
    u64 t0 = armGetSystemTick(), b0, shown = 0;
public:
    u64 rate = 0;                             /* байт в секунду, 0 — ещё не известно */
    explicit Pace(u64 have) : b0(have) {}
    bool Step(u64 have, bool last) {          /* true — пора показать */
        const u64 now = armGetSystemTick();
        if (have < b0) { b0 = have; t0 = now; }
        const u64 ns = armTicksToNs(now - t0);
        if (ns > 2000000000ull) { rate = (have - b0) * 1000000000ull / ns; b0 = have; t0 = now; }
        if (!last && armTicksToNs(now - shown) <= 200000000ull) return false;
        shown = now;
        return true;
    }
};

/* size и sha — из релиза; у старых релизов GitHub суммы нет: тогда сверяем только размер. wait(секунд) — пауза между попытками: не вышло — сервер, сеть или кончилась связь. false — остановлено */
inline Outcome Download(const Source &src, const std::string &path, u64 size, const std::string &sha, const Halt &stop, const Step &step, const std::function<bool(int)> &wait, int tries = 6) {
    using namespace load;
    const std::string part = path + ".part";
    constexpr size_t kChunk = 1 << 20;
    Outcome o;
    if (!size || (!sha.empty() && sha.size() != 64)) return { Got::Bad, 0 };
    std::vector<u8> buf;
    buf.reserve(kChunk);
    int net = 0, bad = 0;
    for (;;) {
        s64 have = std::max<s64>(0, SizeOf(part));
        if ((u64)have > size) { Remove(part); have = 0; }
        step((u64)have);
        if ((u64)have < size) {
            const u64 from = (u64)have;
            u64 at = from;                    /* сколько на карте, если всё из буфера запишется */
            FILE *f = nullptr;
            bool disk = true, again = false, refused = false;
            buf.clear();
            auto flush = [&] {
                if (buf.empty()) return true;
                if (!f) f = (fopen)(Path(part).c_str(), again || !from ? "wb" : "ab");
                if (!f || fwrite(buf.data(), 1, buf.size(), f) != buf.size()) return disk = false;
                buf.clear();
                step(at);
                return true;
            };
            const Reply r = src(from, [&](const Reply &r, const u8 *p, size_t n) {
                if (r.code != 200 && r.code != 206) { refused = true; return false; }
                if (r.code == 206 && r.from != from) { refused = true; return false; }
                if (r.code == 200 && from && !again) { again = true; at = 0; }      /* докачки нет или файл сменился: с начала */
                if (at + n > size) { refused = true; return false; }                 /* длиннее обещанного — не тот файл */
                while (n) {
                    const size_t k = std::min(n, kChunk - buf.size());
                    buf.insert(buf.end(), p, p + k);
                    p += k; n -= k; at += k;
                    if (buf.size() == kChunk && !flush()) return false;
                }
                return !stop();
            });
            flush();
            if (f && fclose(f)) disk = false;
            o.code = r.code;
            if (!disk) return { Got::Disk, o.code };
            if (stop()) return { Got::Stopped, o.code };
            if (r.code == 404 || r.code == 410 || r.code == 416) {      /* 416 — на карте больше, чем у сервера: файл сменился */
                if (r.code == 416 && from && bad < 1) { Remove(part); bad++; continue; }
                return { Got::Server, o.code };
            }
            if (refused || !r.whole || SizeOf(part) < (s64)size) {
                if (refused && (r.code < 200 || r.code > 299) && r.code && r.code < 500 && r.code != 408 && r.code != 429) return { Got::Server, o.code };
                if (++net >= tries) return { refused && r.code ? Got::Server : Got::Net, o.code };
                if (!wait(net < 6 ? 2 << net : 64)) return { Got::Stopped, o.code };
                continue;
            }
        }
        const std::string is = sha.empty() ? "" : ShaOf(part, stop);
        if (stop()) return { Got::Stopped, o.code };
        if (is == sha && SizeOf(part) == (s64)size) return Rename(part, path) ? Outcome{ Got::Ok, o.code } : Outcome{ Got::Disk, o.code };
        Remove(part);                          /* целиком, а сумма не та: один раз — заново, дальше — отказ */
        if (++bad >= 2) return { Got::Bad, o.code };
    }
}

}
