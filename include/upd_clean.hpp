/*
 * Ryazhenka — что убрать с карты после обновления. Прошлые выпуски ставили файлы, которых в новом нет: оверлеи и модули, которым
 * нашли замену, переехавшие программы, старые языки и темы. Пак только кладёт своё, и всё это копилось.
 * Список — config/ryazhenka/obsolete.txt внутри пака: путь, размер и CRC32 каждой вышедшей версии файла (делает
 * scripts/pack_check.py по всем выпускам).
 *
 * Убираем только своё: файл на карте должен до байта совпасть с тем, что мы ставили. Изменённое пользователем остаётся.
 * Целиком, вместе с изменёнными настройками внутри, убираются лишь системный модуль и пакет Ryzhand, у которых сам модуль или
 * package.ini — наш: без них настройки ничего не значат. Если сам модуль на карте другой — это чужой, и не трогаем ничего.
 * Флаг модуля (flags/boot2.flag) пуст у всех и ни о чём не говорит: он уходит только вместе со своим модулем.
 * Сохранения, кипы, настройки разгона и HOME, патчи системы и FPSLocker не убираются никогда, что бы ни было в списке.
 *
 * Отдельно — второй загрузчик в atmosphere/kips, рядом с rcu.kip. Запустится только один: hekate берёт последний по имени, fusee —
 * первый записанный на карту, то есть обычно старый. Прежний loader.kip (мы ставили его до v7.2.1) убирается всегда, даже
 * перенастроенный: его заменил rcu.kip (решение от 23.12.2026). Под другим именем — чужой или копия: о нём сообщает loaders.
 *
 * Программы, которые пак больше не ставит, но которые обновляют себя сами (Retired: прежнее меню homebrew, Sphaira), по списку не узнать:
 * их узнаём по имени внутри .nro, любую версию, и убираем вместе с настройками. Один раз: кто поставит такую снова, у того она останется.
 *
 * Пак могли положить на карту и без уборки: Ryazhenka Updater до 1.25 включительно и ПК только пишут файлы поверх. Поэтому списки
 * приезжают в самом паке (config/ryazhenka), а отметка cleaned.txt рядом говорит, какой из них уже разобран: Waits.
 *
 * Без зависимостей: этим же файлом пользуется Ryazhenka Updater.
 * Copyright (c) 2026 Dimasick-git (RCU). SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace upd {

struct Shipped { uint32_t crc; uint64_t size; };              /* одна вышедшая версия файла */
struct Obsolete {
    struct File { std::string path; std::vector<Shipped> was; };
    std::map<std::string, File> files;                        /* по пути строчными: FAT не различает регистр */
};
struct Cleanup {
    std::vector<std::string> drop;                            /* убрать; пути без «sdmc:/» */
    std::vector<std::string> mine;                            /* были наши, пользователь изменил или мог включить сам — остаются */
    std::vector<std::string> loaders;                         /* второй загрузчик рядом с rcu.kip, не loader.kip: остаётся */
    std::vector<std::string> whole;                           /* папки, которые уходят целиком: программы из Retired */
    std::vector<std::string> gone;                            /* имена программ из Retired, с которыми разобрались: в отметку */
    std::vector<std::string> programs;                        /* те из них, что правда были на карте */
    bool loader = false;                                      /* среди drop — прежний loader.kip */
    uint64_t bytes = 0;
};
/* карта: размер (−1 — файла нет), CRC32 содержимого, имена в папке */
struct CardView {
    std::function<int64_t(const std::string &)> size;
    std::function<uint32_t(const std::string &)> crc;
    std::function<std::vector<std::string>(const std::string &)> names;
    std::function<std::string(const std::string &, size_t)> head;     /* первые n байт */
    std::function<std::string(const std::string &, uint64_t, size_t)> part;     /* n байт с этого места; нет — программы не узнаём */
};

namespace clean {
inline std::string Low(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
inline bool Under(const std::string &low, const char *dir) { return low.compare(0, strlen(dir), dir) == 0; }
/* не убирается никогда, даже если окажется в списке */
inline bool Kept(const std::string &low) {
    static const char *const kDirs[] = { "atmosphere/kips/", "atmosphere/config/", "atmosphere/automatic_backups/", "atmosphere/exefs_patches/", "atmosphere/kip_patches/", "atmosphere/nro_patches/", "config/ryazha-clk/", "config/ryazha-home/", "config/ryazhenka/", "saltysd/plugins/",
                                         "saltysd/patches/", "nintendo/", "emummc/", "jksv/", "switch/checkpoint/", "switch/jksv/", "switch/dbi/", "backup/", "ryazhenka-backups/", "ryazhahome/" };
    static const char *const kFiles[] = { "atmosphere/package3", "atmosphere/stratosphere.romfs", "payload.bin", "boot.dat", "bootloader/hekate_ipl.ini", "bootloader/nyx.ini", "bootloader/update.bin" };
    for (const char *d : kDirs) if (Under(low, d)) return true;
    for (const char *f : kFiles) if (low == f) return true;
    if (low == "hbmenu.nro") return false;                    /* меню homebrew: в списке, только если пак его больше не ставит */
    return low.empty() || low[0] == '/' || low.find("..") != std::string::npos || low.find('/') == std::string::npos;     /* файлы в корне карты — тоже нет */
}
/* к чему относится: папка системного модуля или пакета; пусто — сам по себе */
inline std::string Unit(const std::string &low) {
    for (const char *d : { "atmosphere/contents/", "switch/.packages/" })
        if (Under(low, d)) { const size_t e = low.find('/', strlen(d)); return e == std::string::npos ? "" : low.substr(0, e + 1); }
    return "";
}
/* сам модуль или пакет, а не его настройки */
inline bool Heart(const std::string &low, const std::string &unit) {
    const std::string in = low.substr(unit.size());
    return in == "exefs.nsp" || Under(in, "exefs/") || in == "package.ini";
}
/* папки файла снизу вверх, которые можно убрать, если опустели: до общей для всех */
inline std::vector<std::string> Folders(const std::string &path) {
    static const std::set<std::string> kShared{ "atmosphere", "atmosphere/contents", "atmosphere/exefs_patches", "atmosphere/kips", "bootloader", "config", "saltysd", "switch", "switch/.overlays", "switch/.packages" };
    std::vector<std::string> o;
    for (size_t i = path.find_last_of('/'); i != std::string::npos && i; i = path.find_last_of('/', i - 1)) {
        const std::string dir = path.substr(0, i);
        if (kShared.count(Low(dir))) break;
        o.push_back(dir);
    }
    return o;
}
inline uint32_t Crc(const void *data, size_t n, uint32_t c = 0) {
    static const std::vector<uint32_t> t = [] {
        std::vector<uint32_t> v(256);
        for (uint32_t i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = x & 1 ? 0xEDB88320u ^ x >> 1 : x >> 1; v[i] = x; }
        return v;
    }();
    c = ~c;
    for (const uint8_t *p = (const uint8_t *)data, *e = p + n; p < e; p++) c = t[(c ^ *p) & 0xFF] ^ c >> 8;
    return ~c;
}
/* имя программы из её .nro, строчными; пусто — не программа */
inline std::string Name(const CardView &card, const std::string &path) {
    const auto num = [](const std::string &s, size_t at, int n) { uint64_t v = 0; for (int i = n; i--;) v = v << 8 | (uint8_t)s[at + i]; return v; };
    if (!card.part) return "";
    const std::string h = card.part(path, 0, 0x20);
    if (h.size() != 0x20 || h.compare(0x10, 4, "NRO0")) return "";
    const uint64_t at = num(h, 0x18, 4);
    const std::string a = card.part(path, at, 0x28);
    if (a.size() != 0x28 || a.compare(0, 4, "ASET") || num(a, 0x20, 8) < 0x3000) return "";
    const std::string t = card.part(path, at + num(a, 0x18, 8), 0x3000);
    for (size_t i = 0; i + 0x300 <= t.size(); i += 0x300) if (t[i]) return Low(std::string(t.c_str() + i));
    return "";
}
/* программа, которую пак больше не ставит: имя, где лежит она сама и её папки */
struct Retired { const char *name; std::vector<const char *> files, dirs; };
inline const std::vector<Retired> &Programs() {
    static const std::vector<Retired> k{ { "sphaira", { "hbmenu.nro", "switch/sphaira/sphaira.nro", "switch/sphaira.nro" }, { "switch/sphaira", "config/sphaira" } } };
    return k;
}
/* списки пака начинаются одинаково: «ryazhenka-<что> 1», затем «# v8.1.6: …» — чей это список */
inline std::string Tag(const std::string &text) {
    const size_t nl = text.find('\n'), c = nl == std::string::npos ? nl : text.find(':', nl);
    return c != std::string::npos && c < nl + 40 && text.compare(nl + 1, 2, "# ") == 0 ? text.substr(nl + 3, c - nl - 3) : "";
}
}

/* отметка cleaned.txt: какой список разобран последним и какие программы уже убирали */
struct Marks {
    std::string list;
    std::set<std::string> gone;
    static std::string Id(const std::string &list) { char b[12]; snprintf(b, sizeof b, "%08x", (unsigned)clean::Crc(list.data(), list.size())); return b; }
    static Marks Parse(const std::string &text) {
        Marks m;
        for (size_t at = 0; at < text.size();) {
            const size_t nl = std::min(text.find('\n', at), text.size());
            std::string l = text.substr(at, nl - at);
            at = nl + 1;
            if (!l.empty() && l.back() == '\r') l.pop_back();
            if (l.compare(0, 5, "list ") == 0) m.list = l.substr(5);
            else if (l.compare(0, 5, "gone ") == 0) m.gone.insert(l.substr(5));
        }
        return m;
    }
    std::string Text() const { std::string s = "ryazhenka-cleaned 1\nlist " + list + "\n"; for (const std::string &g : gone) s += "gone " + g + "\n"; return s; }
};
/* файлы самого пака, config/ryazhenka/files.txt: «crc32 размер путь»; пути строчными, как их ждёт Clean */
inline std::set<std::string> Names(const std::string &text) {
    std::set<std::string> o;
    if (text.compare(0, 18, "ryazhenka-files 1\n")) return o;
    for (size_t at = 18; at < text.size();) {
        const size_t nl = std::min(text.find('\n', at), text.size());
        std::string l = text.substr(at, nl - at);
        at = nl + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t a = l.find(' '), b = a == std::string::npos ? a : l.find(' ', a + 1);
        if (a == 8 && b != std::string::npos && b + 1 < l.size()) o.insert(clean::Low(l.substr(b + 1)));
    }
    return o;
}
/* пак на карте, а уборки после него не было. list и files — его списки с карты, runs — версия, которая сейчас работает: списки другого пака
 * об этом ничего не говорят, а новый до перезагрузки ещё не работает */
inline bool Waits(const std::string &list, const std::string &files, const std::string &marks, const std::string &runs) {
    return !runs.empty() && clean::Tag(list) == runs && clean::Tag(files) == runs && Marks::Parse(marks).list != Marks::Id(list);
}

/* Настройки загрузчика homebrew (hbl) — override_config.ini. Загрузчик открывает /hbmenu.nro: вместо Альбома и вместо игры, если зажата R. Когда
 * этого файла на карте больше нет, там была бы ошибка 2347-0003. Новые настройки приносит сам пак, но прежние могут остаться: Ryazhenka Updater
 * до 1.25 спрашивает «перезаписать .ini?», а изменённое пользователем не заменяет и новый. */
inline constexpr char kLoaderIni[] = "atmosphere/config/override_config.ini", kSettings[] = "config/ryazhenka/settings.txt";
inline constexpr char kLoaderNew[] = "config/ryazhenka/override_config.txt";      /* вторая копия из пака: не .ini, поэтому ложится всегда */
/* такой файл ставили мы: все вышедшие версии — в списке пака */
inline bool Ours(const char *path, const std::string &data, const std::string &settings) {
    char key[160];
    snprintf(key, sizeof key, "\n%08x %u %s", (unsigned)clean::Crc(data.data(), data.size()), (unsigned)data.size(), path);
    const size_t at = settings.find(key), end = at + strlen(key);
    return at != std::string::npos && (end >= settings.size() || settings[end] == '\n' || settings[end] == '\r');
}
/* Открывает ли Atmosphère с такими настройками /hbmenu.nro. Читаем, как она (util/ini.c, cfg_override): строка с отступом продолжает прошлую, « ;»
 * начинает заметку, длинная рвётся на 1151 знаке, а без ключей включены и Альбом, и R. В path назван другой загрузчик — это не наше меню */
inline bool OpensMenu(const std::string &ini) {
    bool any = true, id[8] = { true };
    std::string section, name, path = "atmosphere/hbl.nsp";
    const auto space = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };
    const auto trim = [&space](std::string s) {
        while (!s.empty() && space(s.back())) s.pop_back();
        size_t n = 0;
        while (n < s.size() && space(s[n])) n++;
        return s.substr(n);
    };
    const auto find = [&space](const std::string &s, size_t i, const char *stop) {
        for (bool was = false; i < s.size() && !strchr(stop, s[i]) && !(was && s[i] == ';'); i++) was = space(s[i]);
        return i;
    };
    const auto set = [&](const std::string &value) {
        const std::string key = clean::Low(name), v = clean::Low(value);
        if (clean::Low(section) != "hbl_config") return;
        if (key == "override_any_app") any = v == "true" || v == "1" || (any && v != "false" && v != "0");
        else if (key == "path") { path = v; for (char &c : path) if (c == '\\') c = '/'; path.erase(0, path.find_first_not_of('/')); }
        else if (key == "program_id") id[0] = strtoull(v.c_str(), nullptr, 16) != 0;
        else if (key.size() == 12 && !key.compare(0, 11, "program_id_") && key[11] >= '0' && key[11] <= '7') id[key[11] - '0'] = strtoull(v.c_str(), nullptr, 16) != 0;
    };
    for (size_t at = 0, end; at < ini.size(); at = end) {
        end = std::min(at + 1151, ini.size());
        if (const size_t n = ini.find('\n', at); n < end) end = n + 1;
        std::string line = ini.substr(at, end - at);
        if (!at && !line.compare(0, 3, "\xEF\xBB\xBF")) line.erase(0, 3);
        const std::string s = trim(line);
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        if (!name.empty() && space(line[0])) { set(s); continue; }
        const bool head = s[0] == '[';
        const size_t e = find(s, head, head ? "]" : "=:");
        if (e == s.size() || s[e] == ';') continue;
        if (head) { section = s.substr(1, e - 1); name.clear(); continue; }
        name = trim(s.substr(0, e));
        const std::string v = s.substr(e + 1);
        set(trim(v.substr(0, find(v, 0, ""))));
    }
    return path == "atmosphere/hbl.nsp" && (any || std::any_of(id, id + 8, [](bool b) { return b; }));
}
/* те же настройки, но вместо Альбома и игр ничего не открывается. Строки пользователя не трогаем: последнее значение важнее, поэтому блок в конце.
 * Нули — всем номерам: Atmosphère не сбрасывает прочитанное раньше, просто убранная строка действовала бы до перезагрузки. Пусто — и так выключено */
inline std::string LoaderOff(const std::string &ini) {
    if (!OpensMenu(ini)) return "";
    const std::string nl = ini.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string o = ini;
    if (!o.empty()) o += (o.back() == '\n' ? "" : nl) + nl;
    o += "; /hbmenu.nro is gone from the card: these lines stop the Album and R from opening it, they win over the ones above" + nl + "[hbl_config]" + nl + "override_any_app=false" + nl;
    for (char n = '0'; n < '8'; n++) o += std::string("program_id_") + n + "=0000000000000000" + nl;
    return o;
}
/* что записать в kLoaderIni, когда hbmenu.nro на карте нет; пусто — ничего. there — файл есть; mine — его менял пользователь */
inline std::string NewLoader(bool there, const std::string &now, const std::string &fresh, const std::string &settings, bool &mine) {
    mine = false;
    if (!there) return fresh;
    if (now == fresh) return "";
    std::string off = LoaderOff(now);
    if (off.empty() || (!fresh.empty() && Ours(kLoaderIni, now, settings))) return off.empty() ? off : fresh;
    mine = true;
    return off;
}
inline bool ParseObsolete(const std::string &text, Obsolete &out) {
    using namespace clean;
    out.files.clear();
    size_t at = 0;
    bool first = true;
    while (at < text.size()) {
        const size_t nl = std::min(text.find('\n', at), text.size());
        std::string l = text.substr(at, nl - at);
        at = nl + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (first) { if (l != "ryazhenka-obsolete 1") return false; first = false; continue; }
        if (l.empty() || l[0] == '#') continue;
        char *e = nullptr;
        const unsigned long crc = strtoul(l.c_str(), &e, 16);
        if (e != l.c_str() + 8 || *e != ' ') return false;
        const unsigned long long size = strtoull(e + 1, &e, 10);
        if (*e != ' ' || !e[1]) return false;
        const std::string path = e + 1, low = Low(path);
        if (Kept(low)) continue;
        auto &f = out.files[low];
        f.path = path;
        f.was.push_back({ (uint32_t)crc, (uint64_t)size });
    }
    return !first;
}

/* fresh — файлы нового пака (строчными): их не убираем ни при каких условиях; gone — программы, которые уже убирали */
inline Cleanup Clean(const Obsolete &o, const CardView &card, const std::set<std::string> &fresh, const std::set<std::string> &gone = {}) {
    using namespace clean;
    enum class Is { Absent, Ours, Changed };
    Cleanup r;
    std::map<std::string, Is> is;
    std::map<std::string, int> unit;                          /* 1 — сам модуль наш, −1 — чужой, 0 — его нет на карте */
    std::map<std::string, uint64_t> bytes;
    std::set<std::string> seen, alive;                        /* папки модулей, где на карте лежит что-то из списка; модули нового пака */
    for (const auto &kv : o.files) {
        if (fresh.count(kv.first)) continue;
        const int64_t size = card.size(kv.second.path);
        Is now = Is::Absent;
        if (size >= 0) {
            now = Is::Changed;
            bool same = false;
            for (const Shipped &s : kv.second.was) same = same || s.size == (uint64_t)size;
            if (same) { const uint32_t crc = card.crc(kv.second.path); for (const Shipped &s : kv.second.was) if (s.size == (uint64_t)size && s.crc == crc) now = Is::Ours; }
            bytes[kv.first] = (uint64_t)size;
        }
        is[kv.first] = now;
        const std::string u = Unit(kv.first);
        if (u.empty() || now == Is::Absent) continue;
        seen.insert(u);
        if (!Heart(kv.first, u)) continue;
        int &k = unit[u];
        if (now == Is::Changed) k = -1; else if (k == 0) k = 1;
    }
    /* сам модуль — в новом паке, под тем же номером: из его папки убирается только совпавшее до байта */
    for (const std::string &f : fresh) { const std::string u = Unit(f); if (!u.empty() && Heart(f, u)) alive.insert(u); }
    for (const std::string &u : seen) {
        if (alive.count(u)) { if (unit.count(u) && unit[u] == 1) unit[u] = 0; continue; }
        if (unit.count(u)) continue;
        /* нашего модуля в папке нет, но какой-то есть: папка чужая */
        for (const std::string &n : card.names(u.substr(0, u.size() - 1))) { const std::string l = Low(n); if (l == "exefs.nsp" || l == "exefs" || l == "package.ini") unit[u] = -1; }
    }
    for (const Retired &p : Programs()) {
        if (!card.part || gone.count(p.name)) continue;
        bool stays = false;                                   /* пак ставит её сам или под этим именем лежит другая */
        std::vector<std::string> own;
        for (const char *f : p.files) {
            if (card.size(f) < 0) continue;
            const bool she = Name(card, f) == p.name, root = !strchr(f, '/');
            if (she && !fresh.count(f)) own.push_back(f);
            else if (she || !root) stays = true;
        }
        if (stays) continue;
        r.gone.push_back(p.name);
        const size_t had = r.whole.size();
        for (const char *d : p.dirs) if (!card.names(d).empty()) r.whole.push_back(d);
        if (!own.empty() || r.whole.size() > had) r.programs.push_back(p.name);
        for (const std::string &f : own) if (std::none_of(r.whole.begin(), r.whole.end(), [&](const std::string &d) { return Under(f, (d + "/").c_str()); })) {
            r.drop.push_back(f);
            r.bytes += (uint64_t)std::max<int64_t>(card.size(f), 0);
            is.erase(f);
        }
    }
    for (const auto &kv : is) {
        if (kv.second == Is::Absent || std::any_of(r.whole.begin(), r.whole.end(), [&](const std::string &d) { return Under(kv.first, (d + "/").c_str()); })) continue;
        const std::string u = Unit(kv.first);
        const int k = u.empty() || !unit.count(u) ? 0 : unit[u];
        const bool flag = !u.empty() && !kv.first.compare(u.size(), 6, "flags/");
        const bool go = k > 0 || (!k && !flag && kv.second == Is::Ours);
        (go ? r.drop : r.mine).push_back(o.files.at(kv.first).path);
        if (go) r.bytes += bytes[kv.first];
    }
    if (fresh.count("atmosphere/kips/rcu.kip") || card.size("atmosphere/kips/rcu.kip") >= 0)
        for (const std::string &n : card.names("atmosphere/kips")) {
            const std::string low = Low(n), path = "atmosphere/kips/" + n;
            if (low == "rcu.kip" || low.find(".kip") == std::string::npos) continue;     /* hekate грузит всё, где в имени есть .kip: и rcu.kip.bak */
            const std::string h = card.head(path, 24);                                   /* KIP1, имя (12), номер программы (8) */
            if (h.size() != 24 || h.compare(0, 4, "KIP1") || memcmp(h.data() + 16, "\x01\0\0\0\0\0\0\x01", 8)) continue;
            if (low != "loader.kip" || fresh.count("atmosphere/kips/loader.kip")) { r.loaders.push_back(path); continue; }
            r.drop.push_back(path);
            r.loader = true;
            r.bytes += (uint64_t)std::max<int64_t>(card.size(path), 0);
        }
    return r;
}

}
