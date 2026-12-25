/*
 * Ryazhenka Updater — the console behind the pages, the part about games (see sys.hpp): their list with pictures, cheats, newer
 * versions; the system firmware. A thread reads the list and the pictures: one game takes the console tens of milliseconds.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "sys.hpp"
#include "base.hpp"
#include "gfx.hpp"
#include "jobs.hpp"
#include "kit.hpp"
#include "rel_core.hpp"
#include "unpacked.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <deque>
#include <filesystem>
#include <json.hpp>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <zlib.h>
#include "constants.hpp"
#include "download.hpp"
#include "extract.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_catalog.hpp"
#include "ryazhenka_config.hpp"
#include "ryazhenka_later.hpp"
#include "ryazhenka_leftovers.hpp"
#include "utils.hpp"

namespace sys {
using kit::F;
using kit::T;
using Json = nlohmann::ordered_json;
namespace disk = std::filesystem;
namespace {

void Status(long code, const std::string &why = "") {
    if (!why.empty()) jobs::Why(why);
    ProgressEvent::instance().setStatusCode(code);
}
std::string Id(u64 id) { return F("%016llX", (unsigned long long)id); }
std::string CheatsOf(u64 id) { return util::getContentsPath() + Id(id) + "/cheats"; }

/* ---- what the console knows about a game ---- */
bool Ids(std::vector<u64> &out) {
    NsApplicationRecord page[64];
    for (s32 at = 0;;) {
        s32 n = 0;
        if (R_FAILED(nsListApplicationRecord(page, 64, at, &n))) return false;
        for (s32 i = 0; i < n; i++) out.push_back(page[i].application_id);
        if (n < 64) return true;
        at += n;
    }
}
u32 VersionOf(u64 id) {
    std::vector<NsApplicationContentMetaStatus> list(100);
    s32 n = 0;
    u32 v = 0;
    if (R_SUCCEEDED(nsListApplicationContentMetaStatus(id, 0, list.data(), list.size(), &n))) for (s32 i = 0; i < n; i++) v = std::max(v, list[i].version);
    return v;
}
/* the control data: the names and the picture. The cache of the console first, it is quicker; 0 — nothing came */
size_t Control(u64 id, NsApplicationControlData &c) {
    u64 size = 0;
    for (auto from : { NsApplicationControlSource_CacheOnly, NsApplicationControlSource_Storage })
        if (R_SUCCEEDED(nsGetApplicationControlData(from, id, &c, sizeof(c), &size)) && size > sizeof(c.nacp)) return size;
    return 0;
}
/* the number of the entry with this language, the order is of the control data */
int Entry() {
    u64 code = 0;
    ::SetLanguage l = SetLanguage_ENUS;
    if (R_FAILED(setGetSystemLanguage(&code)) || R_FAILED(setMakeLanguage(code, &l))) return 0;
    static constexpr struct { ::SetLanguage l; int at; } all[] = { { SetLanguage_ENGB, 1 }, { SetLanguage_JA, 2 }, { SetLanguage_FR, 3 }, { SetLanguage_DE, 4 }, { SetLanguage_ES419, 5 }, { SetLanguage_ES, 6 }, { SetLanguage_IT, 7 }, { SetLanguage_NL, 8 },
        { SetLanguage_FRCA, 9 }, { SetLanguage_PT, 10 }, { SetLanguage_RU, 11 }, { SetLanguage_KO, 12 }, { SetLanguage_ZHTW, 13 }, { SetLanguage_ZHHANT, 13 }, { SetLanguage_ZHCN, 14 }, { SetLanguage_ZHHANS, 14 }, { SetLanguage_PTBR, 15 } };
    for (auto &q : all) if (q.l == l) return q.at;
    return 0;
}
std::string NameOf(const NacpStruct &nacp) {
    constexpr size_t kFormat = 0x3215;        /* [21.0.0+] 1 — the names are packed: their size, then deflate without a header, 32 entries inside */
    const u8 *raw = (const u8 *)&nacp;
    std::vector<NacpLanguageEntry> all(32);
    if (raw[kFormat] == 1) {
        u16 size; memcpy(&size, raw, 2);
        z_stream z{};
        if (!size || size > 0x2FFE || inflateInit2(&z, -15) != Z_OK) return "";
        z.next_in = (Bytef *)raw + 2; z.avail_in = size;
        z.next_out = (Bytef *)all.data(); z.avail_out = all.size() * sizeof(NacpLanguageEntry);
        inflate(&z, Z_FINISH);
        inflateEnd(&z);
    } else memcpy(all.data(), raw, 16 * sizeof(NacpLanguageEntry));
    auto text = [&](int i) { std::string s(all[i].name, strnlen(all[i].name, sizeof(all[i].name))); return s.size() > 1 && (u8)s[0] >= 0x20 ? s : std::string(); };
    static const int own = Entry();
    for (int i : { own, 0, 1 }) if (std::string s = text(i); !s.empty()) return s;
    for (int i = 0; i < 32; i++) if (std::string s = text(i); !s.empty()) return s;
    return "";
}
/* folders of the games with codes; the databases bring thousands of them */
std::set<u64> WithCheats() {
    std::set<u64> o;
    std::error_code ec, no;
    for (disk::directory_iterator i(util::getContentsPath(), ec), end; !ec && i != end; i.increment(ec))
        if (const u64 id = extract::parseId(i->path().filename().string()); id && disk::is_directory(i->path() / "cheats", no)) o.insert(id);
    return o;
}

/* ---- the thread ---- */
constexpr int kSide = 128, kKeep = kIconBytes / (kSide * kSide * 4 + 256);
Thread g_th;
UEvent g_wake;
std::atomic<bool> g_run{false}, g_list{false}, g_fresh{false};
std::mutex g_mx;                              /* everything below, down to the pictures */
bool g_listed = false;
std::vector<Game> g_games;
std::set<u64> g_with;
std::map<u64, std::string> g_names;
std::deque<u64> g_want;                       /* the pictures asked for, the last one is read first: it is on the screen now */
std::map<u64, std::vector<u8>> g_read;        /* decoded; empty — the game has none */
struct Icon { int tex = -1; u64 seen = 0; bool asked = false, none = false; };
std::map<u64, Icon> g_icons;                  /* these two — only the main thread */
std::vector<int> g_made;

void ReadList(NsApplicationControlData &c) {
    std::vector<u64> ids;
    std::vector<Game> games;
    if (!Ids(ids)) base::Log("[games] the console gave no list");
    for (u64 id : ids) {
        if (!g_run) return;
        std::string name;
        { std::lock_guard<std::mutex> l(g_mx); if (auto i = g_names.find(id); i != g_names.end()) name = i->second; }
        if (name.empty()) {
            if (Control(id, c)) name = NameOf(c.nacp);
            if (!name.empty()) { std::lock_guard<std::mutex> l(g_mx); g_names[id] = name; }
        }
        games.push_back({ id, name.empty() ? Id(id) : name });
    }
    auto with = WithCheats();
    base::Log("[games] %zu, with cheats %zu", games.size(), with.size());
    std::lock_guard<std::mutex> l(g_mx);
    g_games = std::move(games); g_with = std::move(with);
    g_listed = true;
}
std::vector<u8> ReadIcon(u64 id, NsApplicationControlData &c) {
    std::vector<u8> px, src;
    int w = 0, h = 0;
    const size_t size = Control(id, c);
    if (size && kit::Decode(std::vector<u8>(c.icon, c.icon + (size - sizeof(c.nacp))), src, w, h)) { px.resize(kSide * kSide * 4); kit::Resize(src.data(), w, h, px.data(), kSide, kSide); }
    return px;
}
void Reader(void *) {
    const auto c = std::make_unique<NsApplicationControlData>();
    while (g_run) {
        if (g_list.exchange(false)) ReadList(*c);
        u64 id = 0;
        { std::lock_guard<std::mutex> l(g_mx); if (!g_want.empty()) { id = g_want.back(); g_want.pop_back(); } }
        if (id) {
            auto px = ReadIcon(id, *c);
            { std::lock_guard<std::mutex> l(g_mx); g_read[id] = std::move(px); }
            g_fresh = true;
        } else if (!g_list && g_run) waitSingle(waiterForUEvent(&g_wake), UINT64_MAX);
    }
}
void Wake() {
    if (!g_run) {
        ueventCreate(&g_wake, true);
        g_run = true;
        /* away from the interface: core 1, or the default one when it is not allowed */
        if (R_FAILED(threadCreate(&g_th, Reader, nullptr, nullptr, 0x20000, 0x2D, 1)) && R_FAILED(threadCreate(&g_th, Reader, nullptr, nullptr, 0x20000, 0x2D, -2))) { g_run = false; base::Log("[games] no thread"); return; }
        if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); g_run = false; return; }
    }
    ueventSignal(&g_wake);
}

ryazhenka::Later<std::vector<Firmware>> g_firmware;

}  // namespace

void Stop() {
    g_firmware.stop();
    if (g_run.exchange(false)) { ueventSignal(&g_wake); threadWaitForExit(&g_th); threadClose(&g_th); }
    g_icons.clear(); g_made.clear();
}
bool Fresh() { return g_fresh.exchange(false); }

int GameIcon(u64 id) {
    Icon &i = g_icons[id];
    i.seen = kit::Now();
    if (i.tex >= 0 || i.none) return i.tex;
    std::vector<u8> px;
    {
        std::lock_guard<std::mutex> l(g_mx);
        const auto r = g_read.find(id);
        if (r == g_read.end()) { if (!i.asked) { i.asked = true; g_want.push_back(id); Wake(); } return -1; }
        px = std::move(r->second);
        g_read.erase(r);
    }
    i.asked = false;
    if (px.empty()) { i.none = true; return -1; }
    int tex = (int)g_made.size() < kKeep ? gfx::PoolCreate(kSide, kSide) : -1;
    if (tex >= 0) g_made.push_back(tex);
    else {                                    /* the one not seen for the longest gives its place */
        Icon *old = nullptr;
        for (auto &q : g_icons) if (q.second.tex >= 0 && (!old || q.second.seen < old->seen)) old = &q.second;
        if (!old) { i.none = true; return -1; }
        std::swap(tex, old->tex);
    }
    gfx::UpdateRgba(tex, px.data());
    i.tex = tex;
    kit::Dirty();                             /* the chip sees the new points from the next frame on */
    return -1;
}

void GamesStart() { { std::lock_guard<std::mutex> l(g_mx); g_listed = false; } g_list = true; Wake(); }
bool Games(std::vector<Game> &out) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!g_listed && g_run) return false;
    out = g_games;
    return true;
}
std::vector<u64> GamesWithCheats() { std::lock_guard<std::mutex> l(g_mx); return { g_with.begin(), g_with.end() }; }

/* ---- cheats: the whole databases ---- */
std::string CheatsLink(Base b) { return b == Base::Ours ? ryazhenka::kNxCheatCodeUrl : b == Base::All ? CHEATS_URL_CONTENTS : GFX_CHEATS_URL_CONTENTS; }
bool CheatsGames(std::string &ids) {
    std::vector<u64> all;
    if (!Ids(all)) return false;
    std::set<u64> leave;
    for (u64 id : Skipped()) leave.insert(id >> 12);
    ids.clear();
    for (u64 id : all) if (!leave.count(id >> 12)) ids += (ids.empty() ? "" : ",") + F("%016llX", (unsigned long long)id);
    return !ids.empty();
}
void CheatsCame(Base b) {
    if (b != Base::All) return;
    const struct tm t = kit::Local((u64)time(nullptr));
    fs::writeFile(CHEATS_VERSION, F("%02d.%02d.%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900));
}
void GetCheats(Base b, int step) {
    if (step == 0) { util::downloadArchive(CheatsLink(b), contentType::cheats); return; }
    /* a database has codes for two thousand games: the folders of those that are not here only slow down the start of the console */
    std::vector<u64> ids;
    std::set<u64> here, leave;
    const bool known = Ids(ids);
    for (u64 id : ids) here.insert(id >> 12);
    for (u64 id : Skipped()) leave.insert(id >> 12);
    const int n = extract::extractCheats(CHEATS_FILENAME, util::getContentsPath(), [&](u64 id) { return (!known || here.count(id >> 12)) && !leave.count(id >> 12); });
    base::Log("[cheats] %d files, games %zu", n, ids.size());
    if (n < 0) return;
    remove(CHEATS_FILENAME);
    CheatsCame(b);
    if (!n) Status(500, T("В этой базе нет кодов для ваших игр.", "This database has no codes for your games.", "Diese Datenbank hat keine Codes für deine Spiele.", "Cette base n'a pas de codes pour vos jeux.", "Esta base no tiene códigos para tus juegos.", "Questo archivio non ha codici per i tuoi giochi."));
}
std::string CheatsWhen() {
    const std::string s = ryazhenka::leftovers::readSome(CHEATS_VERSION, 32);
    int d = 0, m = 0, y = 0;
    return sscanf(s.c_str(), "%2d.%2d.%4d", &d, &m, &y) == 3 ? F("%02d.%02d.%04d", d, m, y) : "";      /* older versions wrote «latest» */
}
void DropAllCheats(bool orphans) {
    std::vector<u64> ids;
    if (orphans && !Ids(ids)) { Status(500, T("Консоль не отдала список игр.", "The console gave no list of games.", "Die Konsole hat keine Spieleliste geliefert.", "La console n'a pas donné la liste des jeux.", "La consola no dio la lista de juegos.", "La console non ha dato l'elenco dei giochi.")); return; }
    std::set<u64> stay;
    for (u64 id : orphans ? ids : Skipped()) stay.insert(id >> 12);
    const auto all = WithCheats();
    ProgressEvent::instance().setTotalSteps((int)all.size() + 1);
    bool ok = true;
    for (u64 id : all) { if (!stay.count(id >> 12)) ok = DropCheats(id) && ok; ProgressEvent::instance().incrementStep(1); }
    if (!orphans) remove(CHEATS_VERSION);
    Status(ok ? 200 : 500);
}

/* ---- cheats of one game ---- */
std::vector<CheatFile> CheatFiles(u64 game) {
    std::vector<CheatFile> o;
    std::error_code ec;
    for (disk::directory_iterator i(CheatsOf(game), ec), end; !ec && i != end; i.increment(ec)) {
        CheatFile f;
        f.build = i->path().stem().string();
        if (i->path().extension() != ".txt" || !extract::parseId(f.build)) continue;
        const std::string s = ryazhenka::leftovers::readSome(i->path().string(), 1 << 20);
        for (size_t at = 0; at < s.size();) {
            const size_t nl = std::min(s.find('\n', at), s.size()), a = s.find_first_not_of(" \t", at), b = s.find_last_not_of(" \t\r", nl - (nl > at));
            if (a < nl && b != s.npos && b > a && ((s[a] == '[' && s[b] == ']') || (s[a] == '{' && s[b] == '}'))) f.names.push_back(s.substr(a, b - a + 1));
            at = nl + 1;
        }
        o.push_back(std::move(f));
    }
    std::sort(o.begin(), o.end(), [](const CheatFile &a, const CheatFile &b) { return a.build < b.build; });
    return o;
}
bool DropCheats(u64 game) {
    const std::string dir = CheatsOf(game);
    if (!fs::removeDir(dir)) return false;
    std::error_code ec;
    disk::remove(disk::path(dir).parent_path(), ec);      /* only when nothing else is in it */
    std::lock_guard<std::mutex> l(g_mx);
    g_with.erase(game);
    return true;
}
bool DropCheatFile(u64 game, const std::string &build) {
    std::error_code ec, no;
    if (!disk::remove(CheatsOf(game) + "/" + build + ".txt", ec)) return false;
    if (disk::is_empty(CheatsOf(game), no) && !no) DropCheats(game);
    return true;
}
bool PutCheats(u64 game, const std::string &build, const std::string &text) {
    const std::string path = CheatsOf(game) + "/" + build + ".txt";
    std::string s = ryazhenka::leftovers::readSome(path, 4 << 20);
    if (!s.empty()) s += "\n\n";
    fs::createTree(path);
    return fs::writeFile(path, s + text + "\n");
}
namespace {
std::vector<u64> &Marked() {
    static std::vector<u64> v = [] { std::vector<u64> o; for (auto &line : fs::readLineByLine(CHEATS_EXCLUDE)) if (const u64 id = extract::parseId(line)) o.push_back(id); return o; }();
    return v;
}
/* the build of the game: of the running one — from the console itself, else by its version from the table of the database */
std::string Build(u64 game, long &code) {
    code = 200;
    u64 pid = 0, id = 0;
    if (Applet() && R_SUCCEEDED(pmdmntGetApplicationProcessId(&pid)) && R_SUCCEEDED(pminfoGetProgramId(&id, pid)) && id == game && R_SUCCEEDED(ldrDmntInitialize())) {
        LoaderModuleInfo m[2] = {};
        s32 n = 0;
        const Result rc = ldrDmntGetProcessModuleInfo(pid, m, 2, &n);
        ldrDmntExit();
        if (R_SUCCEEDED(rc) && n > 0 && n <= 2) { u64 b; memcpy(&b, m[n - 1].build_id, 8); return Id(__builtin_bswap64(b)); }
    }
    Json v;
    code = download::getRequest(VERSIONS_DIRECTORY + Id(game) + ".json", v);
    const std::string key = std::to_string(VersionOf(game));
    return v.is_object() && v.contains(key) && v[key].is_string() ? v[key].get<std::string>() : "";
}
const char *Silent() { return T("База не ответила. Проверьте подключение к интернету.", "The database did not answer. Check the internet connection.", "Die Datenbank antwortet nicht. Prüfe die Internetverbindung.", "La base ne répond pas. Vérifiez la connexion Internet.", "La base no responde. Comprueba la conexión a internet.", "L'archivio non risponde. Controlla la connessione a internet."); }
bool Answered(long code) { return code >= 200 && code < 495; }     /* also «there is no such page» */
}
std::vector<u64> Skipped() { return Marked(); }
void SetSkipped(const std::vector<u64> &ids) {
    Marked() = ids;
    std::string s;
    for (u64 id : ids) s += Id(id) + "\n";
    fs::createTree(CHEATS_EXCLUDE);
    fs::writeFile(CHEATS_EXCLUDE, s);
}
CheatPage FindCheats(Site site, u64 game) {
    CheatPage p;
    p.ready = true;
    long code = 0;
    p.build = Build(game, code);
    if (p.build.empty()) {
        p.why = !Answered(code) ? Silent() : T("Сборка игры неизвестна базе. Запустите игру, откройте программу через альбом и повторите поиск.", "The database doesn't know this build of the game. Start the game, open the program from the album and search again.",
            "Die Datenbank kennt diesen Build nicht. Starte das Spiel, öffne das Programm über das Album und suche erneut.", "La base ne connaît pas cette version. Lancez le jeu, ouvrez le programme depuis l'album et réessayez.",
            "La base no conoce esta versión del juego. Inicia el juego, abre el programa desde el álbum y busca otra vez.", "L'archivio non conosce questa build. Avvia il gioco, apri il programma dall'album e cerca di nuovo.");
        return p;
    }
    Json j;
    std::string others;
    if (site == Site::CheatSlips) {
        code = download::getRequest(CHEATSLIPS_CHEATS_URL + Id(game) + "/" + p.build, j, { "accept: application/json" });
        if (j.is_object() && j.contains("cheats") && j["cheats"].is_array())
            for (auto &c : j["cheats"]) {
                if (!c.is_object() || !c.contains("id") || !c["id"].is_number_integer()) continue;
                std::string name;
                if (c.contains("titles") && c["titles"].is_array()) for (auto &t : c["titles"]) if (t.is_string()) name += (name.empty() ? "" : ", ") + t.get<std::string>();
                p.cheats.push_back({ name.empty() ? "#" + std::to_string(c["id"].get<int>()) : name, "", c["id"].get<int>() });
            }
    } else {
        code = download::getRequest((site == Site::Graphics ? CHEATS_DIRECTORY_GFX : CHEATS_DIRECTORY_GBATEMP) + Id(game) + ".json", j);
        if (j.is_object()) for (auto it = j.begin(); it != j.end(); ++it) {
            if (it.key() == p.build && it->is_object()) { for (auto c = it->begin(); c != it->end(); ++c) if (c->is_string()) p.cheats.push_back({ c.key(), c->get<std::string>(), -1 }); }
            else if (extract::parseId(it.key()) && others.size() < 70) others += (others.empty() ? "" : ", ") + it.key();
        }
    }
    if (!p.cheats.empty()) return p;
    p.why = !Answered(code) ? std::string(Silent()) : F(T("Для сборки %s кодов в базе нет.", "The database has no codes for the build %s.", "Für den Build %s gibt es keine Codes.", "La base n'a pas de codes pour la version %s.", "La base no tiene códigos para la versión %s.", "L'archivio non ha codici per la build %s."), p.build.c_str());
    if (!others.empty()) p.why += " " + F(T("Есть для других: %s.", "There are some for others: %s.", "Für andere schon: %s.", "Il y en a pour d'autres : %s.", "Hay para otras: %s.", "Ci sono per altre: %s."), others.c_str());
    return p;
}

/* ---- cheatslips.com ---- */
namespace { std::string Token() { const Json j = fs::parseJsonFile(TOKEN_PATH); return j.contains("token") && j["token"].is_string() ? j["token"].get<std::string>() : ""; } }
bool SlipsKnown() { return !Token().empty(); }
bool SlipsLogin(const std::string &mail, const std::string &password) {
    Json j;
    download::getRequest(CHEATSLIPS_TOKEN_URL, j, { "Accept: application/json", "Content-Type: application/json" }, Json{ { "email", mail }, { "password", password } }.dump());
    return j.is_object() && j.contains("token") && j["token"].is_string() && fs::writeJsonToFile(Json{ { "token", j["token"] } }, TOKEN_PATH);
}
void SlipsForget() { remove(TOKEN_PATH); }
bool FetchSlips(u64 game, const std::string &build, const std::vector<int> &ids, std::string &why) {
    Json j;
    const long code = download::getRequest(CHEATSLIPS_CHEATS_URL + Id(game) + "/" + build, j, { "accept: application/json", "X-API-TOKEN: " + Token() });
    int put = 0;
    if (j.is_object() && j.contains("cheats") && j["cheats"].is_array())
        for (auto &c : j["cheats"]) {
            if (!c.is_object() || !c.contains("id") || !c["id"].is_number_integer() || std::find(ids.begin(), ids.end(), c["id"].get<int>()) == ids.end() || !c.contains("content") || !c["content"].is_string()) continue;
            const std::string text = c["content"].get<std::string>();
            if (text.compare(0, 14, "Quota exceeded") == 0) {
                why = T("На сегодня cheatslips.com больше кодов не даёт.", "cheatslips.com gives no more codes today.", "cheatslips.com gibt heute keine Codes mehr.", "cheatslips.com ne donne plus de codes aujourd'hui.", "cheatslips.com no da más códigos hoy.", "cheatslips.com non dà altri codici oggi.");
                return false;
            }
            if (!PutCheats(game, build, text)) { why = T("Карта памяти не приняла файл.", "The memory card did not take the file.", "Die Speicherkarte hat die Datei nicht angenommen.", "La carte mémoire a refusé le fichier.", "La tarjeta no aceptó el archivo.", "La scheda di memoria non ha accettato il file."); return false; }
            put++;
        }
    if (put) return true;
    why = code == 401 || code == 403 ? T("cheatslips.com просит войти заново.", "cheatslips.com asks to sign in again.", "cheatslips.com verlangt eine neue Anmeldung.", "cheatslips.com demande de se reconnecter.", "cheatslips.com pide iniciar sesión otra vez.", "cheatslips.com chiede di accedere di nuovo.") : Silent();
    return false;
}

/* ---- newer versions of the games ---- */
bool OutdatedGames(const std::vector<Game> &games, std::vector<Outdated> &out) {
    Json all;
    if (download::getRequest(LOOKUP_TABLE_URL, all) != 200 || !all.is_object() || all.empty()) return false;
    std::map<std::string, u32> latest;
    for (auto i = all.begin(); i != all.end(); ++i) if (i->is_object() && i->contains("latest") && (*i)["latest"].is_number_unsigned()) latest[i.key()] = (*i)["latest"].get<u32>();
    for (auto &g : games) {
        const auto i = latest.find(Id(g.id));
        const u32 have = VersionOf(g.id);
        if (i != latest.end() && i->second > have) out.push_back({ g.id, g.name, have, i->second });
    }
    return true;
}

/* ---- the system firmware ---- */
namespace {
std::vector<Firmware> ReadFirmware() {
    std::vector<Firmware> out;
    Json all;
    if (download::getRequest(std::string("https://api.github.com/repos/") + ryazhenka::catalog::kReleaseRepo + "/releases?per_page=50", all) != 200) all = Json();
    const auto data = ryazhenka::catalog::releaseData(all);
    for (auto &[tag, url] : ryazhenka::catalog::releaseLinks(data, ryazhenka::catalog::kReleaseRepo)) {
        Firmware f;
        f.tag = tag; f.url = url;
        for (auto &r : data) {                /* when it came out and how large it is */
            if (!r.is_object() || r.value("tag_name", Json()) != tag) continue;
            if (const auto w = r.value("published_at", Json()); w.is_string()) f.at = rel::ParseIso(w.get<std::string>());
            if (r.contains("assets")) for (auto &a : r["assets"]) if (a.is_object() && a.value("browser_download_url", Json()) == url) {
                if (a.value("size", Json()).is_number_unsigned()) f.bytes = a["size"].get<u64>();
                if (const auto d = a.value("digest", Json()); d.is_string() && d.get<std::string>().compare(0, 7, "sha256:") == 0) f.sha = d.get<std::string>().substr(7);
            }
            break;
        }
        out.push_back(std::move(f));
    }
    return out;
}
}
void FirmwareStart() { if (!g_firmware.busy()) g_firmware.start(ReadFirmware); }       /* the page left and opened again: the same answer */
bool FirmwareList(std::vector<Firmware> &out) { return g_firmware.take(out); }
namespace {
constexpr char kCame[] = "/config/aio-switch-updater/firmware.txt";     /* which one is in /firmware */
unpacked::Names InFolder() {
    unpacked::Names n;
    std::error_code ec;
    for (disk::directory_iterator i(FIRMWARE_PATH, ec), end; !ec && i != end; i.increment(ec)) n.Add(i->path().filename().string());
    return n;
}
}
bool FirmwareReady(std::string &tag) {
    const auto n = InFolder();
    tag.clear();
    if (!n.count) return false;
    const auto was = base::ReadFile(("sdmc:" + std::string(kCame)).c_str());
    tag = unpacked::Tag({ was.begin(), was.end() }, n);
    return true;
}
void FirmwareCame(const std::string &tag) { fs::createTree(kCame); fs::writeFile(kCame, unpacked::Note(tag, InFolder())); }
void GetFirmware(const std::string &url, int step) {
    if (step == 0) { util::downloadArchive(url, contentType::fw); return; }
    util::extractFirmware(FIRMWARE_FILENAME);
    remove(FIRMWARE_FILENAME);
}
void UnpackFirmware(const std::string &file) { util::extractFirmware(file); }
bool Daybreak() {
    std::error_code ec;
    if (!disk::is_regular_file(DAYBREAK_PATH, ec)) return false;
    return Next(std::string("sdmc:") + DAYBREAK_PATH, " \"/firmware\"");
}
std::string SupportedSystem() {
    static const std::string top = [] {
        u64 v = 0;                            /* 65011 — the newest system this Atmosphère knows; what runs now is above it for sure */
        if (R_FAILED(splGetConfig((SplConfigItem)65011, &v)) || !v) return std::string();
        const u32 now = hosversionGet(), max = std::max<u32>((u32)(v >> 8), now & 0xFFFFFF);
        return F("%u.%u.%u", max >> 16 & 0xFF, max >> 8 & 0xFF, max & 0xFF);
    }();
    return top;
}

}
