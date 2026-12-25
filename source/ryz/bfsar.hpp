/*
 * Ryazhenka Updater — reads the sound archive of the console's own HOME menu (romfs:/sound/qlaunch.bfsar of qlaunch): the same
 * sounds Homebrew Menu and RyazhaHome play. The program carries none of them, they are taken from the console it runs on.
 * A name (STRG) → a sound (INFO) → its BFWSD in a group → the table of waves → a BFWAR → a BFWAV, PCM or DSP-ADPCM.
 * Platform-free; every offset is checked, a broken archive only means silence.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace bfsar {

struct Wave { std::vector<s16> pcm; int rate = 0; float volume = 1; };        ///< two channels, one after the other in a frame

class Archive {
    std::vector<u8> d;
    struct Entry { u32 wave; u8 volume; };
    std::map<std::string, Entry> sounds;

    bool Has(u64 at, u64 n) const { return at <= d.size() && n <= d.size() - at; }
    u16 U16(u32 o) const { u16 v = 0; if (Has(o, 2)) memcpy(&v, &d[o], 2); return v; }
    u32 U32(u32 o) const { u32 v = 0; if (Has(o, 4)) memcpy(&v, &d[o], 4); return v; }
    bool Is(u32 o, const char *magic) const { return Has(o, 0x20) && !memcmp(&d[o], magic, 4); }
    /* a table of references: how many, then (kind, offset from the table) */
    std::vector<u32> Table(u32 at) const {
        std::vector<u32> o;
        const u32 n = U32(at);
        if (n <= 4096 && Has(at, 4 + n * 8ull)) for (u32 i = 0; i < n; i++) o.push_back(at + U32(at + 8 + i * 8));
        return o;
    }
    /* the body of a section of the file that begins at f; 0 — there is none */
    u32 Section(u32 f, u16 id) const {
        for (u32 i = 0, n = std::min<u32>(U16(f + 0x10), 8); i < n; i++) if (U16(f + 0x14 + i * 12) == id) return f + U32(f + 0x18 + i * 12) + 8;
        return 0;
    }

public:
    size_t Count() const { return sounds.size(); }
    bool Open(std::vector<u8> file) {
        d = std::move(file); sounds.clear();
        if (!Is(0, "FSAR")) return false;
        const u32 strg = Section(0, 0x2000), info = Section(0, 0x2001), body = Section(0, 0x2002);
        if (!strg || !info || !body) return false;
        u32 kSounds = 0, kArchives = 0, kGroups = 0, kFiles = 0;
        for (u32 i = 0; i < 8; i++) {
            const u32 at = info + U32(info + i * 8 + 4);
            switch (U16(info + i * 8)) { case 0x2100: kSounds = at; break; case 0x2103: kArchives = at; break; case 0x2105: kGroups = at; break; case 0x2106: kFiles = at; break; }
        }
        if (!kSounds || !kArchives || !kGroups || !kFiles) return false;
        /* where the files lie: those of the groups inside of them */
        const std::vector<u32> files = Table(kFiles), archives = Table(kArchives);
        std::map<u32, u32> inside;
        for (u32 g : Table(kGroups)) {
            const u32 id = U32(g);
            if (id >= files.size() || U16(files[id]) != 0x220C) continue;
            const u32 off = U32(files[id] + U32(files[id] + 4) + 4), at = body + off;
            if (off == 0xFFFFFFFF || !Is(at, "FGRP")) continue;
            const u32 list = Section(at, 0x7800), data = Section(at, 0x7801);
            if (list && data) for (u32 e : Table(list)) if (U32(e + 8) != 0xFFFFFFFF) inside[U32(e)] = data + U32(e + 8);
        }
        const u32 names = strg + U32(strg + 4), count = U32(names);
        for (u32 s : Table(kSounds)) {
            const auto wsd = inside.find(U32(s));
            if (U16(s + 12) != 0x2202 || wsd == inside.end() || !(U32(s + 20) & 1) || !Is(wsd->second, "FWSD")) continue;
            const u32 id = U32(s + 24), n = names + 4 + id * 12, len = U32(n + 8);
            if (id >= count || !len || len > 128 || !Has(names + (u64)U32(n + 4), len)) continue;
            const u32 in = Section(wsd->second, 0x6800);
            if (!in) continue;
            const u32 waves = in + U32(in + 4);
            const std::vector<u32> data = Table(in + U32(in + 12));
            const u32 which = U32(s + U32(s + 16));
            if (which >= data.size()) continue;
            const std::vector<u32> notes = Table(data[which] + U32(data[which] + 20));
            const u32 w = notes.empty() ? 0xFFFFFFFF : U32(notes[0]);
            if (w >= U32(waves)) continue;
            const u32 ar = U32(waves + 4 + w * 8) & 0xFFFFFF, wave = U32(waves + 8 + w * 8);
            const auto war = ar < archives.size() ? inside.find(U32(archives[ar])) : inside.end();
            if (war == inside.end() || !Is(war->second, "FWAR")) continue;
            const u32 table = Section(war->second, 0x6800), bodies = Section(war->second, 0x6801);
            if (!table || !bodies || wave >= U32(table)) continue;
            const u32 at = bodies + U32(table + 4 + wave * 12 + 4);
            if (Is(at, "FWAV") && Has(s, 9)) sounds[std::string((const char *)&d[names + U32(n + 4)], len - 1)] = { at, d[s + 8] };
        }
        return !sounds.empty();
    }
    bool Read(const char *name, Wave &out) const {
        const auto it = sounds.find(name);
        if (it == sounds.end()) return false;
        const u32 in = Section(it->second.wave, 0x7000), data = Section(it->second.wave, 0x7001);
        if (!in || !data || !Has(in, 0x14)) return false;
        const u32 rate = U32(in + 4), n = U32(in + 12);
        const std::vector<u32> ch = Table(in + 0x14);
        if (ch.empty() || rate < 8000 || rate > 96000 || !n || n > rate * 5) return false;
        out.pcm.assign((size_t)n * 2, 0); out.rate = (int)rate; out.volume = it->second.volume / 127.f;
        for (u32 c = 0; c < 2; c++) {
            const u32 info = ch[std::min<u32>(c, (u32)ch.size() - 1)], at = data + U32(info + 4);
            s16 *o = &out.pcm[c];
            if (d[in] == 0) { if (!Has(at, n)) return false; for (u32 i = 0; i < n; i++) o[i * 2] = (s16)((s8)d[at + i] * 256); }
            else if (d[in] == 1) { if (!Has(at, n * 2ull)) return false; for (u32 i = 0; i < n; i++) o[i * 2] = (s16)U16(at + i * 2); }
            else if (d[in] == 2) {
                const u32 k = info + U32(info + 12);
                if (!Has(at, (n + 13) / 14 * 8ull) || !Has(k, 32)) return false;
                int h1 = 0, h2 = 0;
                for (u32 i = 0; i < n; i++) {
                    const u32 b = at + i / 14 * 8, j = i % 14;
                    const int head = d[b], c1 = (s16)U16(k + (head >> 4 & 7) * 4), c2 = (s16)U16(k + (head >> 4 & 7) * 4 + 2);
                    int v = j & 1 ? d[b + 1 + j / 2] & 15 : d[b + 1 + j / 2] >> 4;
                    if (v > 7) v -= 16;
                    v = std::clamp((int)(((s64)v * (1 << (head & 15)) * 2048 + 1024 + (s64)c1 * h1 + (s64)c2 * h2) >> 11), -32768, 32767);
                    h2 = h1; h1 = v; o[i * 2] = (s16)v;
                }
            } else return false;
        }
        return true;
    }
};

}
