/*
 * Ryazhenka Updater — the console behind the pages (see sys.hpp): the program with its settings, modules, copies, diagnostics,
 * colours, payloads, the network, files. Games, cheats and the system firmware are in ryz_sys_games.cpp.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "sys.hpp"
#include "base.hpp"
#include "fw.hpp"
#include "jobs.hpp"
#include "kit.hpp"
#include "pack.hpp"
#include "rel.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <cstring>
#include <filesystem>
#include <json.hpp>
#include <mutex>
#include <sys/socket.h>
#include <sys/stat.h>
#include "constants.hpp"
#include "current_cfw.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_backup.hpp"
#include "ryazhenka_later.hpp"
#include "ryazhenka_logger.hpp"
#include "ryazhenka_sysmodule_manager.hpp"
#include "ryazhenka_update.hpp"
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
bool Is(const std::string &path) { std::error_code ec; return disk::exists(path, ec); }

/* ---- config.json: the switches of the menu ---- */
Json &Config() {
    static Json j = fs::parseJsonFile(CONFIG_FILE);
    if (!j.is_object()) j = Json::object();
    return j;
}
bool Option(const char *key) {                /* all of them are on until they are turned off */
    const Json &j = Config();
    const auto i = j.find(key);
    return i == j.end() || !i->is_boolean() || i->get<bool>();
}
void SetOption(const char *key, bool on) { Config()[key] = on; fs::writeJsonToFile(Config(), CONFIG_FILE); }

std::string &Code() {
    static std::string code = [] { const Json j = fs::parseJsonFile(LANGUAGE_JSON); return j.contains("language") && j["language"].is_string() ? j["language"].get<std::string>() : std::string(); }();
    return code;
}
Json &HiddenKeys() {
    static Json j = fs::parseJsonFile(HIDE_TABS_JSON);
    if (!j.is_object()) j = Json::object();
    return j;
}

/* how much a folder takes: the list of a folder has the sizes, no file is opened */
u64 Weight(FsFileSystem *sd, const std::string &path) {
    FsDir d;
    char name[FS_MAX_PATH] = "";
    snprintf(name, sizeof(name), "%s", path.c_str());
    if (R_FAILED(fsFsOpenDirectory(sd, name, FsDirOpenMode_ReadDirs | FsDirOpenMode_ReadFiles, &d))) return 0;
    std::vector<FsDirectoryEntry> e(32);
    u64 sum = 0;
    for (s64 n = 0; R_SUCCEEDED(fsDirRead(&d, &n, e.size(), e.data())) && n > 0;)
        for (s64 i = 0; i < n; i++) sum += e[i].type == FsDirEntryType_Dir ? Weight(sd, path + "/" + e[i].name) : (u64)e[i].file_size;
    fsDirClose(&d);
    return sum;
}

}  // namespace

/* ---- the console and the program ---- */
bool Erista() { static const bool is = util::isErista(); return is; }
bool Applet() { static const bool is = util::isApplet(); return is; }
std::string Version() { return APP_VERSION; }
std::string LatestVersion() {
    Json j;
    download::getRequest(TAGS_INFO, j);
    std::string v = j.is_object() && j.contains("tag_name") && j["tag_name"].is_string() ? j["tag_name"].get<std::string>() : "";
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    return v;
}
void LatestTags(const std::vector<std::string> &repos, const std::function<bool(const std::string &, const std::string &)> &got) { download::latestTags(repos, got); }
bool LatestNotes(const std::string &repo, std::string &tag, u64 &at, std::string &markdown) {
    std::string s;
    if (download::downloadPage("https://api.github.com/repos/" + repo + "/releases/latest", s) != 200) return false;
    rel::Release r = rel::ParseRelease(s.data(), s.size());
    tag = r.tag; at = r.published; markdown = std::move(r.body);
    return !tag.empty();
}
bool Newer(const std::string &a, const std::string &b) { return ryazhenka::update::newer(a, b); }
void InstallSelf(int step) {
    if (step == 0) util::downloadArchive(APP_URL, contentType::app);
    else util::extractArchive(contentType::app);
}
namespace { bool g_guest = false, g_next = false; }
void Guest(bool on) { g_guest = on; }
bool Next(const std::string &path, const std::string &args) { return R_SUCCEEDED(envSetNextLoad(path.c_str(), ("\"" + path + "\"" + args).c_str())) && (g_next = true); }
void Relaunch() { Next("sdmc:" + util::getAppPath(), g_guest ? " --tab=tools" : ""); }
bool LoaderLost() {
    const char *who = envGetLoaderInfo();
    struct stat st;
    return !g_next && who && !strncmp(who, "nx-hbloader", 11) && stat("sdmc:/hbmenu.nro", &st);
}
void Awake(bool on) {
    static std::mutex mx;
    static int all = 0;
    std::lock_guard<std::mutex> l(mx);
    all += on ? 1 : -1;
    if (all == (on ? 1 : 0)) appletSetMediaPlaybackState(on);
}
void PowerOff(bool restart) { util::shutDown(restart); }
void StartPayload(const std::string &path) { util::rebootToPayload(path); }
bool Browser(const std::string &url) { return util::openWebBrowser(url); }
bool Type(const std::string &title, std::string &text, int max, const std::string &hint, bool secret) {
    SwkbdConfig k;
    if (R_FAILED(swkbdCreate(&k, 0))) return false;
    if (secret) swkbdConfigMakePresetPassword(&k); else swkbdConfigMakePresetDefault(&k);
    swkbdConfigSetHeaderText(&k, title.c_str());
    if (!hint.empty()) swkbdConfigSetGuideText(&k, hint.c_str());
    if (!text.empty()) swkbdConfigSetInitialText(&k, text.c_str());
    swkbdConfigSetStringLenMax(&k, max);
    std::vector<char> out(max * 4 + 1);
    const Result rc = swkbdShow(&k, out.data(), out.size());
    swkbdClose(&k);
    if (R_FAILED(rc)) return false;
    text = out.data();
    return true;
}
u64 FreeSpace() {                             /* the pages ask in every frame */
    static u64 t = 0, bytes = 0;
    if (!t || kit::Sec(t) > 2.f) {
        s64 n = 0;
        bytes = R_SUCCEEDED(fs::getFreeStorageSD(n)) && n > 0 ? (u64)n : 0;
        t = kit::Now();
    }
    return bytes;
}
bool BackupFirst() { return Option("auto_backup_before_pack"); }
void SetBackupFirst(bool on) { SetOption("auto_backup_before_pack", on); }
bool KeepSettings() { return Option("keep_my_settings"); }
void SetKeepSettings(bool on) { SetOption("keep_my_settings", on); }
bool Touch() { return Option("ryazhenka_touch_enabled"); }
void SetTouch(bool on) { SetOption("ryazhenka_touch_enabled", on); }

/* ---- the language ---- */
std::vector<Lang> Languages() { return { { "ru", "Русский" }, { "en-US", "English" }, { "de", "Deutsch" }, { "fr", "Français" }, { "es", "Español" }, { "it", "Italiano" } }; }
std::string Language() { return Code(); }
void SetLanguage(const std::string &code) {
    Code() = code;
    if (code.empty()) remove(LANGUAGE_JSON); else fs::writeJsonToFile(Json{ { "language", code } }, LANGUAGE_JSON);
}

/* ---- hidden sections ---- */
bool Hidden(const std::string &key) { const Json &j = HiddenKeys(); const auto i = j.find(key); return i != j.end() && i->is_boolean() && i->get<bool>(); }
void SetHidden(const std::string &key, bool on) { HiddenKeys()[key] = on; fs::writeJsonToFile(HiddenKeys(), HIDE_TABS_JSON); }

/* ---- system modules: the page fills again after every switch, the card is read once in a while ---- */
namespace {
std::vector<ryazhenka::sysmodule::Entry> g_modules;
ryazhenka::Later<std::vector<ryazhenka::sysmodule::Entry>> g_modulesNew;
}
void ModulesRead() { if (!g_modulesNew.busy()) g_modulesNew.start(ryazhenka::sysmodule::list); }
bool ModulesCame() { return g_modulesNew.take(g_modules); }
std::vector<Module> Modules() {
    std::vector<Module> o;
    for (auto &e : g_modules) o.push_back({ e.title_id, e.display_name, e.enabled, e.critical });
    return o;
}
bool SetModule(const Module &m, bool on) {
    for (auto &e : g_modules) {
        if (e.title_id != m.id) continue;
        if (!ryazhenka::sysmodule::setEnabled(e, on)) return false;
        e.enabled = on;
        g_modulesNew.stop();                  /* what was read before this change is out of date */
        return true;
    }
    return false;
}

/* ---- copies of the atmosphere folder ---- */
std::vector<Backup> Backups() {
    std::vector<Backup> o;
    const s64 now = time(nullptr);
    for (auto &e : ryazhenka::backup::list()) {
        Backup b;
        b.path = e.path; b.bytes = e.bytes;
        const struct tm t = kit::Local((u64)e.when);
        b.name = e.when ? kit::Date((u64)e.when, now - e.when > 300 * 86400) + F(", %d:%02d", t.tm_hour, t.tm_min) : kit::FileName(e.path);
        o.push_back(std::move(b));
    }
    return o;
}
void MakeBackup() {
    std::string bad;
    if (ryazhenka::backup::snapshot(&bad).empty()) jobs::Why(T("Копия не сохранилась. Освободите место на карте и попробуйте ещё раз.", "The copy was not saved. Free some space on the card and try again.", "Die Kopie wurde nicht gespeichert. Schaffe Platz auf der Karte und versuche es erneut.", "La copie n'a pas été enregistrée. Libérez de la place sur la carte et réessayez.", "La copia no se guardó. Libera espacio en la tarjeta e inténtalo de nuevo.", "La copia non è stata salvata. Libera spazio sulla scheda e riprova."));
}
void Restore(const std::string &path) {
    std::string bad;
    if (!ryazhenka::backup::restore(path, &bad) && !bad.empty())
        jobs::Why(F(T("Не скопировался файл %s.", "The file %s was not copied.", "Die Datei %s wurde nicht kopiert.", "Le fichier %s n'a pas été copié.", "El archivo %s no se copió.", "Il file %s non è stato copiato."), bad.c_str()));
}
int DropOldBackups(int days) { return ryazhenka::backup::pruneOlderThan(days); }

/* ---- diagnostics ---- */
std::vector<Probe> ProbeNetwork() {
    static constexpr const char *all[][2] = { { "api.github.com", "/rate_limit" }, { "github.com", "/robots.txt" }, { "raw.githubusercontent.com", "/Dimasick-git/AIO-Switch-Updater/main/.gitignore" }, { "www.cheatslips.com", "/robots.txt" } };
    std::vector<Probe> o;
    auto &pe = ProgressEvent::instance();
    pe.setTotalSteps(std::size(all));
    for (auto &[host, path] : all) {
        Probe q;
        std::string page;
        const u64 t = kit::Now();
        q.host = host;
        q.code = (int)download::downloadPage(std::string("https://") + host + path, page);
        q.ms = (int)(kit::Sec(t) * 1000);
        /* an answer that nothing more will be given within this hour is no good either */
        if (o.empty()) if (const Json j = Json::parse(page, nullptr, false); j.is_object() && j.contains("rate") && j["rate"].is_object() && j["rate"].value("remaining", 1) == 0) q.code = 403;
        q.ok = q.code >= 200 && q.code < 300;
        base::Log("[net] %s: %d, %d ms", host, q.code, q.ms);
        o.push_back(std::move(q));
        pe.incrementStep(1);
    }
    return o;
}
std::vector<std::string> LogTail(int lines) {
    auto all = ryazhenka::log::tail();
    if ((int)all.size() > lines) all.erase(all.begin(), all.end() - lines);
    return all;
}
/* for the developer: in English, nothing about the person, no numbers of the console */
std::string WriteReport() {
    const auto run = rel::Get().run;
    const time_t now = time(nullptr);
    const struct tm t = kit::Local((u64)now);
    static constexpr const char *models[] = { "?", "Switch (Erista)", "Switch (Copper)", "Switch Lite", "Switch (Mariko)", "Calcio", "Switch OLED" };
    SetSysProductModel m = SetSysProductModel_Invalid;
    setsysGetProductModel(&m);
    std::string s = F("Ryazhenka Updater %s, %04d-%02d-%02d %02d:%02d\n", APP_VERSION, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
    s += F("%s, system %s, %s, Atmosphere %s\n", m > 0 && m < (int)std::size(models) ? models[m] : models[0], run.system.c_str(), run.tag.empty() ? "not Ryazhenka" : run.tag.c_str(), CurrentCfw::getAmsInfo().c_str());
    s += F("%s, language %s, free %s\n", Applet() ? "over the album" : "as an application", Code().empty() ? "of the console" : Code().c_str(), kit::Size(FreeSpace()).c_str());
    s += F("settings stay %d, copy first %d, waiting for a restart %d, installation interrupted %d\n", KeepSettings(), BackupFirst(), pack::Waiting(), pack::Broken());
    s += "\nModules\n";
    for (auto &e : ryazhenka::sysmodule::list()) s += F("  %s %s %s\n", e.enabled ? "on " : "off", e.title_id.c_str(), e.display_name.c_str());
    s += "\nFiles\n";
    std::error_code ec;
    for (const char *f : { "/hbmenu.nro", MARIKO_PAYLOAD_PATH, MARIKO_PAYLOAD_PATH_TEMP, UPDATE_BIN_PATH, HEKATE_IPL_PATH, REBOOT_PAYLOAD_PATH, "/atmosphere/package3", "/atmosphere/package3.aio", "/atmosphere/stratosphere.romfs", "/atmosphere/stratosphere.romfs.aio", "/atmosphere/config/system_settings.ini" }) {
        const auto n = disk::file_size(f, ec);
        s += ec ? F("  %s: none\n", f) : F("  %s: %llu\n", f, (unsigned long long)n);
    }
    for (disk::directory_iterator i("/atmosphere/kips", ec), end; !ec && i != end; i.increment(ec)) { std::error_code no; s += F("  %s: %llu\n", i->path().c_str(), (unsigned long long)i->file_size(no)); }
    s += "\nLog\n";
    for (auto &l : LogTail(200)) s += "  " + l + "\n";
    const std::string path = F("%sreport-%04d%02d%02d-%02d%02d.txt", CONFIG_PATH, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
    fs::createTree(path);
    return fs::writeFile(path, s) ? path : "";
}

/* ---- colours of the controllers: in files RRGGBB, for the controller the other way round ---- */
namespace {
constexpr char kSaved[] = "_backup";
constexpr const char *kJoy[] = { "L_JC", "L_BTN", "R_JC", "R_BTN" }, *kPro[] = { "BODY", "BTN" };
int Swap(int v) { return (v & 0xFF) << 16 | (v & 0xFF00) | (v >> 16 & 0xFF); }
std::string NoPad(bool pro) {
    return pro ? T("Pro-контроллер не ответил. Подключите его первым и попробуйте ещё раз.", "The Pro Controller did not answer. Connect it as the first one and try again.", "Der Pro Controller antwortet nicht. Verbinde ihn als ersten und versuche es erneut.",
                   "La manette Pro ne répond pas. Connectez-la en premier et réessayez.", "El mando Pro no responde. Conéctalo como primero e inténtalo de nuevo.", "Il Pro Controller non risponde. Collegalo per primo e riprova.")
               : T("Joy-Con не ответили. Присоедините оба к консоли и попробуйте ещё раз.", "The Joy-Con did not answer. Attach both to the console and try again.", "Die Joy-Con antworten nicht. Stecke beide an die Konsole und versuche es erneut.",
                   "Les Joy-Con ne répondent pas. Fixez les deux à la console et réessayez.", "Los Joy-Con no responden. Acopla los dos a la consola e inténtalo de nuevo.", "I Joy-Con non rispondono. Aggancia entrambi alla console e riprova.");
}
/* the built-in colours by name; what is named after a game keeps the name of the game, and a set of the user the one they gave */
std::string ColourName(const std::string &name) {
    const struct { const char *file, *shown; } all[] = {
        { "Gray", T("Серый", "Grey", "Grau", "Gris", "Gris", "Grigio") },
        { "White (OLED)", T("Белый (OLED)", "White (OLED)", "Weiß (OLED)", "Blanc (OLED)", "Blanco (OLED)", "Bianco (OLED)") },
        { "Black (devkit)", T("Чёрный (devkit)", "Black (devkit)", "Schwarz (Devkit)", "Noir (devkit)", "Negro (devkit)", "Nero (devkit)") },
        { "Neon Blue (L) & Neon Red (R)", T("Неоновый синий и красный", "Neon Blue and Neon Red", "Neon-Blau und Neon-Rot", "Bleu néon et rouge néon", "Azul neón y rojo neón", "Blu neon e rosso neon") },
        { "Neon Red (L) & Neon Blue (R)", T("Неоновый красный и синий", "Neon Red and Neon Blue", "Neon-Rot und Neon-Blau", "Rouge néon et bleu néon", "Rojo neón y azul neón", "Rosso neon e blu neon") },
        { "Neon Blue", T("Неоновый синий", "Neon Blue", "Neon-Blau", "Bleu néon", "Azul neón", "Blu neon") },
        { "Neon Red", T("Неоновый красный", "Neon Red", "Neon-Rot", "Rouge néon", "Rojo neón", "Rosso neon") },
        { "Neon Yellow", T("Неоновый жёлтый", "Neon Yellow", "Neon-Gelb", "Jaune néon", "Amarillo neón", "Giallo neon") },
        { "Neon Pink", T("Неоновый розовый", "Neon Pink", "Neon-Pink", "Rose néon", "Rosa neón", "Rosa neon") },
        { "Neon Green", T("Неоновый зелёный", "Neon Green", "Neon-Grün", "Vert néon", "Verde neón", "Verde neon") },
        { "Neon Purple", T("Неоновый фиолетовый", "Neon Purple", "Neon-Lila", "Violet néon", "Morado neón", "Viola neon") },
        { "Neon Orange", T("Неоновый оранжевый", "Neon Orange", "Neon-Orange", "Orange néon", "Naranja neón", "Arancione neon") },
        { "Red", T("Красный", "Red", "Rot", "Rouge", "Rojo", "Rosso") },
        { "Blue", T("Синий", "Blue", "Blau", "Bleu", "Azul", "Blu") },
        { "Pastel Pink", T("Пастельный розовый", "Pastel Pink", "Pastellrosa", "Rose pastel", "Rosa pastel", "Rosa pastello") },
        { "Ряженка (кремовый + красно-коричневый)", T("Ряженка", "Ryazhenka", "Ryazhenka", "Ryazhenka", "Ryazhenka", "Ryazhenka") },
        { "Чёрный (стоковый)", T("Чёрный", "Black", "Schwarz", "Noir", "Negro", "Nero") },
        { "Зелёный", T("Зелёный", "Green", "Grün", "Vert", "Verde", "Verde") },
    };
    for (auto &c : all) if (name == c.file) return c.shown;
    return name;
}
}
std::vector<Colours> ColourSets(bool pro) {
    std::vector<Colours> o;
    for (const char *file : { pro ? PC_COLOR_PATH : JC_COLOR_PATH, pro ? "romfs:/pc_profiles.json" : "romfs:/jc_profiles.json" }) {
        const Json all = fs::parseJsonFile(file);
        if (!all.is_array()) continue;
        for (auto &p : all) {
            if (!p.is_object() || !p.contains("name") || !p["name"].is_string()) continue;
            Colours c;
            bool good = true;
            auto take = [&](const char *key) {
                const std::string v = p.contains(key) && p[key].is_string() ? p[key].get<std::string>() : "";
                good = good && v.size() == 6 && v.find_first_not_of("0123456789abcdefABCDEF") == v.npos;
                c.value.push_back(good ? Swap((int)strtol(v.c_str(), nullptr, 16)) : 0);
            };
            if (pro) for (auto k : kPro) take(k); else for (auto k : kJoy) take(k);
            if (!good) continue;
            for (int v : c.value) c.rgb.push_back(Swap(v));
            c.name = ColourName(p["name"].get<std::string>());
            const bool saved = c.name == kSaved;
            if (saved) c.name = T("Прежние цвета", "The previous colours", "Bisherige Farben", "Couleurs précédentes", "Colores anteriores", "Colori precedenti");
            o.insert(saved ? o.begin() : o.end(), std::move(c));
        }
    }
    return o;
}
void SetColours(bool pro, const std::vector<int> &value) {
    const s32 pads = pro ? 1 : 2;
    HidsysUniquePadId id[2] = {};
    s32 n = 0;
    bool ok = (s32)value.size() == pads * 2 && R_SUCCEEDED(hidsysInitialize());
    if (ok) {
        ok = R_SUCCEEDED(hiddbgInitialize());
        if (ok) {
            ok = R_SUCCEEDED(hidsysGetUniquePadsFromNpad(pro ? HidNpadIdType_No1 : HidNpadIdType_Handheld, id, pads, &n)) && n == pads;
            for (s32 i = 0; ok && i < pads; i++) ok = R_SUCCEEDED(hiddbgUpdateControllerColor(value[i * 2], value[i * 2 + 1], id[i]));
            hiddbgExit();
        }
        hidsysExit();
    }
    if (ok) Status(200); else Status(500, NoPad(pro));
}
void SaveColours(bool pro) {
    HidNpadControllerColor a{}, b{};
    if (R_FAILED(pro ? hidGetNpadControllerColorSingle(HidNpadIdType_No1, &a) : hidGetNpadControllerColorSplit(HidNpadIdType_Handheld, &a, &b))) { Status(500, NoPad(pro)); return; }
    const char *file = pro ? PC_COLOR_PATH : JC_COLOR_PATH;
    Json all = Json::array(), set{ { "name", kSaved } };
    const Json old = fs::parseJsonFile(file);
    if (old.is_array()) for (auto &p : old) if (!p.is_object() || !p.contains("name") || p["name"] != kSaved) all.push_back(p);
    const u32 v[] = { a.main, a.sub, b.main, b.sub };
    for (int i = 0; i < (pro ? 2 : 4); i++) set[pro ? kPro[i] : kJoy[i]] = F("%06X", Swap((int)(v[i] & 0xFFFFFF)));
    all.push_back(set);
    Status(fs::writeJsonToFile(all, file) ? 200 : 500);
}

/* ---- payloads ---- */
std::vector<std::string> Payloads() { return util::fetchPayloads(); }
bool PayloadFits(const std::string &path) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    return ec || size <= 0x24000;             /* IramPayloadMaxSize of bpc.mitm, for a start as well as for reboot_payload.bin */
}
bool CopyPayload(const std::string &from, bool update) { return fs::copyFile(from, update ? UPDATE_BIN_PATH : REBOOT_PAYLOAD_PATH); }

/* ---- the network ---- */
namespace {
struct Set { std::string name; Json data; };
std::vector<Set> Sets() {
    std::vector<Set> o;
    const Json own = fs::parseJsonFile(INTERNET_JSON);
    if (own.is_array()) for (auto &p : own) if (p.is_object()) o.push_back({ p.contains("name") && p["name"].is_string() ? p["name"].get<std::string>() : std::string("internet.json"), p });
    o.push_back({ "LAN play", { { "ip_addr", "10.13.37.2" }, { "subnet_mask", "255.255.0.0" }, { "gateway", "10.13.37.1" } } });
    o.push_back({ T("Адрес автоматически", "Automatic address", "Adresse automatisch", "Adresse automatique", "Dirección automática", "Indirizzo automatico"), { { "ip_auto", true } } });
    o.push_back({ T("DNS автоматически", "Automatic DNS", "DNS automatisch", "DNS automatique", "DNS automático", "DNS automatico"), { { "dns_auto", true } } });
    o.push_back({ T("90DNS, Европа", "90DNS, Europe", "90DNS, Europa", "90DNS, Europe", "90DNS, Europa", "90DNS, Europa"), { { "dns1", "163.172.141.219" }, { "dns2", "207.246.121.77" } } });
    o.push_back({ T("90DNS, США", "90DNS, USA", "90DNS, USA", "90DNS, États-Unis", "90DNS, EE. UU.", "90DNS, USA"), { { "dns1", "207.246.121.77" }, { "dns2", "163.172.141.219" } } });
    o.push_back({ "Google DNS", { { "dns1", "8.8.8.8" }, { "dns2", "8.8.4.4" } } });
    o.push_back({ "MTU 1500", { { "mtu", 1500 } } });
    return o;
}
/* an address out of the set; false — there is none or it is broken */
bool Address(const Json &d, const char *key, u8 *to) {
    in_addr a{};
    const auto i = d.find(key);
    if (i == d.end() || !i->is_string() || inet_pton(AF_INET, i->get<std::string>().c_str(), &a) != 1) return false;
    if (to) memcpy(to, &a, 4);
    return true;
}
std::string Dots(const u8 *a) { return F("%d.%d.%d.%d", a[0], a[1], a[2], a[3]); }
u64 g_netT = 0;
}
Net Network() {                               /* the page asks in every frame */
    static Net n;
    if (g_netT && kit::Sec(g_netT) < 1.5f) return n;
    g_netT = kit::Now();
    n = Net();
    NifmNetworkProfileData p{};
    u32 ip = 0;
    if (R_FAILED(nifmGetCurrentIpAddress(&ip)) || !ip || R_FAILED(nifmGetCurrentNetworkProfile(&p))) return n;
    n.on = true;
    const auto &s = p.ip_setting_data;
    const char *router = T("от роутера", "from the router", "vom Router", "du routeur", "del router", "dal router"), *hand = T("задан вручную", "set by hand", "manuell", "fixée à la main", "manual", "manuale");
    char name[sizeof(p.network_name) + 1] = {};
    memcpy(name, p.network_name, sizeof(p.network_name));
    n.name = *name ? std::string(name) : std::string(T("Подключено", "Connected", "Verbunden", "Connecté", "Conectado", "Connesso"));
    n.facts.push_back({ T("Адрес", "Address", "Adresse", "Adresse", "Dirección", "Indirizzo"), Dots((const u8 *)&ip) + " · " + (s.ip_address_setting.is_automatic ? router : hand) });
    if (!s.ip_address_setting.is_automatic) n.facts.push_back({ T("Шлюз", "Gateway", "Gateway", "Passerelle", "Puerta de enlace", "Gateway"), Dots(s.ip_address_setting.gateway.addr) });
    n.facts.push_back({ "DNS", s.dns_setting.is_automatic ? std::string(router) : Dots(s.dns_setting.primary_dns_server.addr) + ", " + Dots(s.dns_setting.secondary_dns_server.addr) });
    n.facts.push_back({ "MTU", F("%u", (unsigned)s.mtu) });
    return n;
}
std::vector<NetSet> NetSets() {
    std::vector<NetSet> o;
    int id = 0;
    for (auto &s : Sets()) {
        std::string text;
        for (const char *key : { "ip_addr", "subnet_mask", "gateway", "dns1", "dns2" }) if (Address(s.data, key, nullptr)) text += (text.empty() ? "" : ", ") + s.data[key].get<std::string>();
        o.push_back({ s.name, text, id++ });
    }
    return o;
}
void SetNetwork(int id) {
    const auto all = Sets();
    if (id < 0 || id >= (int)all.size()) { Status(500); return; }
    const Json &d = all[id].data;
    NifmNetworkProfileData p{};
    Result rc = nifmGetCurrentNetworkProfile(&p);
    if (R_SUCCEEDED(rc)) {
        auto &s = p.ip_setting_data;
        if (Address(d, "ip_addr", s.ip_address_setting.current_addr.addr)) s.ip_address_setting.is_automatic = 0;
        Address(d, "subnet_mask", s.ip_address_setting.subnet_mask.addr);
        Address(d, "gateway", s.ip_address_setting.gateway.addr);
        if (Address(d, "dns1", s.dns_setting.primary_dns_server.addr)) s.dns_setting.is_automatic = 0;
        if (Address(d, "dns2", s.dns_setting.secondary_dns_server.addr)) s.dns_setting.is_automatic = 0;
        if (d.contains("mtu") && d["mtu"].is_number_unsigned()) s.mtu = (u16)std::clamp(d["mtu"].get<unsigned>(), 576u, 1500u);
        if (d.contains("ip_auto") && d["ip_auto"].is_boolean()) s.ip_address_setting.is_automatic = d["ip_auto"].get<bool>();
        if (d.contains("dns_auto") && d["dns_auto"].is_boolean()) s.dns_setting.is_automatic = d["dns_auto"].get<bool>();
        Uuid uuid = p.uuid;
        rc = nifmSetNetworkProfile(&p, &uuid);
        bool on = false;                      /* the connection starts again with the new settings */
        if (R_SUCCEEDED(rc) && R_SUCCEEDED(nifmIsWirelessCommunicationEnabled(&on)) && on) nifmSetWirelessCommunicationEnabled(true);
    }
    base::Log("[net] the set %s: 0x%X", all[id].name.c_str(), rc);
    if (R_FAILED(rc)) { Status(500, T("Консоль не приняла настройки сети.", "The console did not take the network settings.", "Die Konsole hat die Netzwerkeinstellungen abgelehnt.", "La console a refusé les réglages réseau.", "La consola no aceptó los ajustes de red.", "La console non ha accettato le impostazioni di rete.")); return; }
    svcSleepThread(2500000000ll);
    u32 ip = 0;
    for (int i = 0; i < 24 && (R_FAILED(nifmGetCurrentIpAddress(&ip)) || !ip); i++) svcSleepThread(250000000ll);
    g_netT = 0;
    Status(200);
}

/* ---- files ---- */
namespace {
constexpr const char *kArchives[] = { AMS_FILENAME, APP_FILENAME, FIRMWARE_FILENAME, CHEATS_FILENAME, BOOTLOADER_FILENAME, CUSTOM_FILENAME };
constexpr const char *kFolders[] = { AMS_DIRECTORY_PATH, SEPT_DIRECTORY_PATH, FW_DIRECTORY_PATH };
}
u64 Litter() {
    u64 sum = 0;
    std::error_code ec;
    for (const std::string f : kArchives)
        for (const std::string &p : { f, f + ".aio-part" }) if (const auto n = disk::file_size(p, ec); !ec) sum += n;
    if (FsFileSystem *sd = fsdevGetDeviceFileSystem("sdmc")) for (const std::string f : kFolders) sum += Weight(sd, f.substr(0, f.size() - 1));
    const auto st = rel::Get();
    const auto fw = fw::Get();
    return sum + (st.load == rel::Load::Ready || st.load == rel::Load::Paused ? st.got : 0) + (fw.load == rel::Load::Ready || fw.load == rel::Load::Paused ? fw.got : 0);
}
void Sweep() {
    for (const std::string f : kArchives) { remove(f.c_str()); remove((f + ".aio-part").c_str()); }
    for (const char *f : kFolders) fs::removeDir(f);
    Status(200);
}
std::string CopyByList(bool &ok) {
    ok = false;
    if (!Is(COPY_FILES_TXT))
        return T("На карте нет списка config/aio-switch-updater/copy_files.txt. В нём по строке на файл: откуда|куда.", "There is no config/aio-switch-updater/copy_files.txt on the card. It has a line per file: from|to.",
                 "Auf der Karte fehlt config/aio-switch-updater/copy_files.txt. Je Datei eine Zeile: von|nach.", "La carte ne contient pas config/aio-switch-updater/copy_files.txt. Une ligne par fichier : source|cible.",
                 "No hay config/aio-switch-updater/copy_files.txt en la tarjeta. Una línea por archivo: origen|destino.", "Sulla scheda manca config/aio-switch-updater/copy_files.txt. Una riga per file: da|a.");
    const std::string bad = fs::copyFiles(COPY_FILES_TXT);
    ok = bad.empty();
    return ok ? T("Все файлы из списка скопированы.", "All files of the list are copied.", "Alle Dateien der Liste sind kopiert.", "Tous les fichiers de la liste sont copiés.", "Todos los archivos de la lista están copiados.", "Tutti i file dell'elenco sono copiati.")
              : T("Не скопировались: ", "Not copied: ", "Nicht kopiert: ", "Non copiés : ", "No se copiaron: ", "Non copiati: ") + bad;
}

}
