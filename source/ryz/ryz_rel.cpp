/*
 * Ryazhenka Updater — the release thread (see rel.hpp).
 * On the card, /config/aio-switch-updater/pack/: feed.json — the last answer, picture — of that release, state.ini — time of the
 * check and the ETag, Ryazhenka-<version>.zip — a verified archive, .part — an unfinished one. Small files are written next to
 * the old ones and renamed, so a power cut does not spoil them.
 * RyazhaHome downloads the same archive in the background, to /RyazhaHome/Update/, and gives it this name only after its checksum
 * matched. It is installed from there; RyazhaHome removes it after the restart.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "rel.hpp"
#include "rel_load.hpp"
#include "base.hpp"
#include "errand.hpp"
#include "kit.hpp"
#include "ryazhenka_version.hpp"
#include "sys.hpp"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <dirent.h>
#include <sys/stat.h>
#ifdef RYZ_HOST
#include <direct.h>
#else
#include <curl/curl.h>
#include "wire.hpp"
#endif

namespace rel {
using kit::F;
using kit::T;
/* ---- small files ---- */
bool ReadSmall(const std::string &path, size_t max, std::string &out) {
    const base::Blob b = base::ReadFile(path.c_str());
    if (b.empty() || b.size() > max) return false;
    out.assign(b.begin(), b.end());
    return true;
}
namespace {
#ifdef RYZ_HOST
void MakeDir(const char *p) { _mkdir(HostPath(p)); }
#else
void MakeDir(const char *p) { mkdir(p, 0777); }
#endif
}
bool WriteSmall(const std::string &path, const void *data, size_t n) {
    for (const char *d : { "sdmc:/config", "sdmc:/config/aio-switch-updater", "sdmc:/config/aio-switch-updater/pack" }) MakeDir(d);
    const std::string tmp = path + ".new";
    if (!base::WriteFile(tmp.c_str(), data, n)) { load::Remove(tmp); return false; }
    return load::Rename(tmp, path);
}

namespace {

constexpr const char *kHome = "sdmc:/RyazhaHome/Update/";
constexpr size_t kMaxFeed = 1 << 20, kMaxPicture = 8 << 20;
constexpr int kPicW = 912, kPicH = 513;       /* the big tile with a reserve for the TV */

std::mutex g_mx;
Status g_st;
std::string g_etag, g_pictureTag, g_readyTag;
std::atomic<bool> g_loadAsk{false}, g_pause{false}, g_cancel{false}, g_goOn{false};      /* g_goOn — the program was closed while it downloaded */
#ifndef RYZ_HOST
std::atomic<bool> g_run{false}, g_ask{false}, g_picAsk{false}, g_forget{false};
UEvent g_wake;
#endif
std::atomic<u32> g_gen{1};
bool g_loaded = false;

void Changed() { g_gen.fetch_add(1); }
u64 Clock() { return (u64)time(nullptr); }

/* ---- files ---- */
void ReadState() {
    std::string s;
    if (!ReadSmall(std::string(kDir) + "state.ini", 16 << 10, s)) return;
    for (size_t at = 0; at < s.size();) {
        const size_t nl = std::min(s.find('\n', at), s.size());
        const std::string line = s.substr(at, nl - at);
        at = nl + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1, line.find_last_not_of(" \r") - eq);
        if (k == "checked") g_st.checked = strtoull(v.c_str(), nullptr, 10);
        else if (k == "etag" && v.size() < 200) g_etag = v;
        else if (k == "picture" && v.size() < 40) g_pictureTag = v;
        else if (k == "ready" && v.size() < 40) g_readyTag = v;
        else if (k == "run") g_goOn = v == "1";
    }
}
void WriteState() {
    std::string s;
    {
        std::lock_guard<std::mutex> l(g_mx);
        s = "checked=" + std::to_string(g_st.checked) + "\netag=" + g_etag + "\npicture=" + g_pictureTag + "\nready=" + g_readyTag + "\nrun=" + (g_goOn ? "1" : "0") + "\n";
    }
    WriteSmall(std::string(kDir) + "state.ini", s.data(), s.size());
}
std::shared_ptr<const Picture> Decode(const std::string &file) {
    std::vector<u8> src;
    int w = 0, h = 0;
    if (!kit::Decode(std::vector<u8>(file.begin(), file.end()), src, w, h)) return nullptr;
    auto p = std::make_shared<Picture>();
    p->w = kPicW; p->h = kPicH;
    p->rgba.resize((size_t)kPicW * kPicH * 4);
    kit::Resize(src.data(), w, h, p->rgba.data(), kPicW, kPicH);
    return p;
}

/* the console tells the version of Ryazhenka only to its HOME menu: read it from Atmosphère on the card */
std::string OnCard() {
    FILE *f = (fopen)(load::Path("sdmc:/atmosphere/package3").c_str(), "rb");
    if (!f) return "";
    const std::string tag = ryazhenka::version::of([f](u64 at, void *to, size_t size) { return !fseek(f, (long)at, SEEK_SET) && fread(to, 1, size, f) == size; });
    fclose(f);
    return tag;
}
/* the name of the archive: from the tag of the release, only letters, digits, a dot and a dash */
std::string PackOf(const std::string &tag) {
    std::string t;
    for (char c : tag) if (isalnum((u8)c) || c == '.' || c == '-' || c == '_') t += c;
    return t.empty() ? "" : std::string(kDir) + "Ryazhenka-" + t + ".zip";
}
std::string HomeOf(const std::string &tag) { const std::string own = PackOf(tag); return own.empty() ? "" : kHome + own.substr(strlen(kDir)); }
/* under the lock: the verified archive of this release, empty — there is none */
std::string Whole(const Release &r) {
    if (g_readyTag == r.tag && load::SizeOf(PackOf(r.tag)) == (s64)r.size) return PackOf(r.tag);
    return r.size && load::SizeOf(HomeOf(r.tag)) == (s64)r.size ? HomeOf(r.tag) : "";
}
/* under the lock: how much of this archive is on the card */
void Resume() {
    if (!g_st.rel.ok || g_st.load == Load::Running || g_st.load == Load::Verifying) return;
    if (!Whole(g_st.rel).empty()) { g_st.load = Load::Ready; g_st.got = g_st.rel.size; return; }
    const s64 have = load::SizeOf(PackOf(g_st.rel.tag) + ".part");
    g_st.got = have > 0 ? std::min<u64>((u64)have, g_st.rel.size) : 0;
    g_st.load = g_st.got ? Load::Paused : Load::None;
}
void Take(Release &&r) {
    const bool same = r.tag == g_st.rel.tag;
    g_st.rel = std::move(r);
    g_st.newer = !g_st.run.tag.empty() && Compare(ParseVersion(g_st.rel.tag), ParseVersion(g_st.run.tag)) > 0;
    if (!same) { g_st.load = Load::None; g_st.loadWhy.clear(); }
    if (!same || g_st.load == Load::None) Resume();
}
/* archives of other versions are not needed; keep — leave this one (empty — remove all) */
void Sweep(const std::string &keep) {
    const std::string stay = keep.empty() ? "" : PackOf(keep).substr(strlen(kDir));
    std::vector<std::string> drop;
    if (DIR *d = opendir(kDir)) {
        while (const dirent *e = readdir(d)) {
            const std::string n = e->d_name;
            if (n.compare(0, 10, "Ryazhenka-") == 0 && (stay.empty() || n.compare(0, stay.size(), stay) != 0)) drop.push_back(n);
        }
        closedir(d);
    }
    for (auto &n : drop) load::Remove(std::string(kDir) + n);
}

#ifndef RYZ_HOST
/* ---- the network ---- */
struct Answer { long code = 0; std::string body, etag; CURLcode err = CURLE_FAILED_INIT; };
struct Reader { std::string *body; size_t max; };
size_t OnBody(char *p, size_t size, size_t n, void *arg) {
    Reader &r = *(Reader *)arg;
    if (r.body->size() + size * n > r.max) return 0;
    r.body->append(p, size * n);
    return size * n;
}
size_t OnHead(char *p, size_t size, size_t n, void *arg) {
    const std::string line(p, size * n);
    if (line.size() > 6 && (line[0] | 32) == 'e' && (line[1] | 32) == 't' && (line[2] | 32) == 'a' && (line[3] | 32) == 'g' && line[4] == ':') {
        std::string v = line.substr(5);
        while (!v.empty() && (v.back() == '\r' || v.back() == '\n' || v.back() == ' ')) v.pop_back();
        while (!v.empty() && v.front() == ' ') v.erase(0, 1);
        *(std::string *)arg = v.size() < 200 ? v : "";
    }
    return size * n;
}
Answer Fetch(const std::string &url, const std::string &etag, size_t max, const char *accept) {
    Answer a;
    CURL *h = curl_easy_init();
    if (!h) return a;
    curl_slist *head = nullptr;
    if (accept) head = curl_slist_append(head, accept);
    if (!etag.empty()) head = curl_slist_append(head, ("If-None-Match: " + etag).c_str());
    Reader r{ &a.body, max };
    Common(h, url);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, head);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, OnHead);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &a.etag);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, OnBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &r);
    if (accept) curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
    a.err = curl_easy_perform(h);
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &a.code);
    curl_slist_free_all(head);
    curl_easy_cleanup(h);
    return a;
}
std::string Why(const Answer &a) {
    if (a.err == CURLE_PEER_FAILED_VERIFICATION || a.err == CURLE_SSL_CONNECT_ERROR)
        return T("Не удалось безопасно соединиться с GitHub. Проверьте дату и время на консоли.", "Couldn't connect to GitHub securely. Check the console's date and time.", "Keine sichere Verbindung zu GitHub. Prüfe Datum und Uhrzeit der Konsole.",
                 "Connexion sécurisée à GitHub impossible. Vérifiez la date et l'heure de la console.", "No se pudo conectar de forma segura con GitHub. Comprueba la fecha y la hora.", "Impossibile collegarsi a GitHub in modo sicuro. Controlla data e ora della console.");
    if (a.code == 403 || a.code == 429)
        return T("GitHub просит подождать: с этого адреса слишком много запросов.", "GitHub asks to wait: too many requests from this address.", "GitHub bittet zu warten: zu viele Anfragen von dieser Adresse.",
                 "GitHub demande de patienter : trop de requêtes depuis cette adresse.", "GitHub pide esperar: demasiadas solicitudes desde esta dirección.", "GitHub chiede di attendere: troppe richieste da questo indirizzo.");
    if (a.code >= 400)
        return F(T("GitHub ответил ошибкой %ld. Попробуйте позже.", "GitHub returned error %ld. Try again later.", "GitHub meldet Fehler %ld. Versuche es später erneut.", "GitHub a renvoyé l'erreur %ld. Réessayez plus tard.", "GitHub respondió con el error %ld. Inténtalo más tarde.", "GitHub ha risposto con l'errore %ld. Riprova più tardi."), a.code);
    return T("Нет связи с GitHub. Проверьте подключение к интернету.", "No connection to GitHub. Check the internet connection.", "Keine Verbindung zu GitHub. Prüfe die Internetverbindung.", "Pas de connexion à GitHub. Vérifiez la connexion Internet.",
             "Sin conexión con GitHub. Comprueba la conexión a Internet.", "Nessuna connessione a GitHub. Controlla la connessione a Internet.");
}

/* ---- the archive ---- */
Wire g_wire;
void Report(Load s, const std::string &why = "") { { std::lock_guard<std::mutex> l(g_mx); g_st.load = s; g_st.queue = false; g_st.loadWhy = why; if (s != Load::Running) g_st.rate = 0; } Changed(); }

/* what RyazhaHome has to know to download this release */
relay::Job AskFor(const Release &r) {
    relay::Job j;
    j.serial = relay::Serial();
    j.url = r.url; j.sha256 = r.sha256; j.size = r.size;
    j.file = HomeOf(r.tag).substr(strlen(kHome));
    j.title = "Ryazhenka " + r.tag;
    j.done = F(T("%s загружена", "%s is downloaded", "%s ist geladen", "%s est téléchargée", "%s está descargada", "%s è scaricata"), j.title.c_str());
    j.hint = T("Установить её можно в Ryazhenka Updater.", "Install it in Ryazhenka Updater.", "Installieren kannst du sie in Ryazhenka Updater.", "Installez-la dans Ryazhenka Updater.", "Instálala en Ryazhenka Updater.", "Installala in Ryazhenka Updater.");
    j.open = "--tab=update";
    return j;
}
/* RyazhaHome downloads it and goes on when this program is closed. false — nobody answers: it has to be done here */
bool ByHome(const Release &r, relay::Errand &e) {
    const auto show = [&](const relay::State &t, bool home) {
        const Load s = LoadOf(t.phase);
        std::lock_guard<std::mutex> l(g_mx);
        g_st.home = home; g_st.here = false; g_st.load = s; g_st.queue = s == Load::Waiting && t.why.empty();
        g_st.got = std::min<u64>(t.got, r.size); g_st.rate = s == Load::Running ? (u32)t.rate : 0;
        g_st.loadWhy = s == Load::Waiting || s == Load::Failed ? relay::Why(t) : "";
        g_gen.fetch_add(1);
    };
    const relay::News n = relay::Follow(e, relay::Serial(), [] { return !g_run || g_cancel ? relay::Wish::Leave : g_pause ? relay::Wish::Pause : relay::Wish::Go; },
                                        [&](const relay::State &t) { show(t, true); }, [] { waitSingle(waiterForUEvent(&g_wake), 500000000); }, relay::Clock);
    relay::State t = e.Now();
    base::Log("[rel] %s by the HOME menu: result %d, %llu KB, %s", r.tag.c_str(), (int)n, (unsigned long long)t.got >> 10, t.why.c_str());
    const bool stop = g_pause.exchange(false);
    if (g_cancel.exchange(false)) { relay::Forget(relay::kPack); show({}, false); return true; }
    bool whole = false;
    { std::lock_guard<std::mutex> l(g_mx); g_st.home = false; whole = n == relay::News::Ready && !Whole(r).empty(); }
    if (whole) t.got = r.size;
    if (n == relay::News::None) return true;                     /* this program is leaving */
    if (whole || n == relay::News::Paused || n == relay::News::Failed) { show(t, false); return true; }
    /* what is there already comes along */
    relay::Forget(relay::kPack);
    relay::Carry(HomeOf(r.tag), PackOf(r.tag));
    if (!stop) return false;
    t.phase = relay::Phase::Pause; t.got = (u64)std::max<s64>(0, load::SizeOf(PackOf(r.tag) + ".part"));
    show(t, false);
    return true;
}

/* returns in how many seconds to try again by itself (0 — wait for the user) */
u64 DoLoad() {
    Release r;
    bool have = false;
    { std::lock_guard<std::mutex> l(g_mx); r = g_st.rel; if (r.ok && !Whole(r).empty()) { have = true; g_st.got = r.size; } }
    if (have) { Report(Load::Ready); return 0; }
    if (!r.ok || r.url.empty() || r.sha256.empty()) {
        Report(Load::Failed, T("У этого релиза нет проверяемого архива", "This release has no archive that can be verified", "Diese Version hat kein prüfbares Archiv", "Cette version n'a pas d'archive vérifiable", "Esta versión no tiene un archivo verificable", "Questa versione non ha un archivio verificabile"));
        return 0;
    }
    const std::string pack = PackOf(r.tag);
    WriteState();                                                /* makes the folder */
    Sweep(r.tag);
    const u64 part = (u64)std::max({ (s64)0, load::SizeOf(pack + ".part"), load::SizeOf(HomeOf(r.tag) + ".part") });
    /* the archive and as much again for unpacking it */
    if (const std::string w = relay::Room(r.size - std::min(r.size, part) + r.size + (256ull << 20)); !w.empty()) { Report(Load::Failed, w); return 0; }
    g_pause = g_cancel = false;
    { std::lock_guard<std::mutex> l(g_mx); g_st.got = part; }
    Report(Load::Running);
    if (relay::Errand e(relay::kPack, relay::Files()); e.Can()) {
        relay::Carry(pack, HomeOf(r.tag));
        e.Ask(AskFor(r), relay::Clock());
        if (ByHome(r, e)) return 0;
    }
    base::Log("[rel] %s: %llu MB, on the card %llu KB", r.tag.c_str(), (unsigned long long)r.size >> 20, (unsigned long long)part >> 10);
    g_goOn = true;
    WriteState();
    { std::lock_guard<std::mutex> l(g_mx); g_st.here = true; }
    Changed();
    sys::Awake(true);
    const auto stop = [] { return !g_run || g_pause || g_cancel; };
    Pace pace(part);
    const auto step = [&](u64 n) {
        const bool show = pace.Step(n, n >= r.size);
        std::lock_guard<std::mutex> l(g_mx);
        g_st.got = n;
        if (n >= r.size) g_st.load = Load::Verifying;
        if (pace.rate) g_st.rate = (u32)pace.rate;
        if (show) g_gen.fetch_add(1);
    };
    const auto wait = [&](int s) { Report(Load::Running); for (int i = 0; i < s * 10; i++) { if (stop()) return false; svcSleepThread(100000000); } return true; };
    const Outcome o = Download([&](u64 from, const Sink &sink) { return g_wire.Serve(r.url, from, sink, stop); }, pack, r.size, r.sha256, stop, step, wait);
    sys::Awake(false);
    base::Log("[rel] %s: result %d, HTTP %d", r.tag.c_str(), (int)o.got, o.code);
    if (!g_run && !g_cancel) return 0;                           /* closed: it goes on the next time */
    if (o.got != Got::Net) { g_goOn = false; WriteState(); }
    if (g_cancel) { load::Remove(pack + ".part"); { std::lock_guard<std::mutex> l(g_mx); g_st.got = 0; } g_cancel = false; Report(Load::None); return 0; }
    switch (o.got) {
        case Got::Ok: { std::lock_guard<std::mutex> l(g_mx); g_readyTag = r.tag; g_st.got = r.size; } Report(Load::Ready); WriteState(); return 0;
        case Got::Stopped: Report(g_pause ? Load::Paused : Load::None); g_pause = false; return 0;
        case Got::Net: Report(Load::Waiting, relay::Why("net")); return 20;
        case Got::Server: Report(Load::Failed, relay::Why("http", o.code)); return 0;
        case Got::Disk: Report(Load::Failed, relay::Why("card")); return 0;
        case Got::Bad: Report(Load::Failed, relay::Why("sum")); return 0;
    }
    return 0;
}
void LoadPicture() {
    Release r; std::string have;
    { std::lock_guard<std::mutex> l(g_mx); r = g_st.rel; have = g_pictureTag; if (!r.ok || (g_st.picture && have == r.tag)) return; }
    std::string file;
    if (have != r.tag || !ReadSmall(std::string(kDir) + "picture", kMaxPicture, file)) {
        if (!Https(r.picture, "github.com")) return;
        const Answer a = Fetch(r.picture, "", kMaxPicture, nullptr);
        if (a.err != CURLE_OK || a.code != 200 || a.body.size() < 100) { base::Log("[rel] no picture: curl %d, HTTP %ld", (int)a.err, a.code); return; }
        file = a.body;
        if (WriteSmall(std::string(kDir) + "picture", file.data(), file.size())) { { std::lock_guard<std::mutex> l(g_mx); g_pictureTag = r.tag; } WriteState(); }
    }
    auto p = Decode(file);
    { std::lock_guard<std::mutex> l(g_mx); g_st.picture = p; }
    Changed();
}
void DoCheck() {
    std::string etag;
    { std::lock_guard<std::mutex> l(g_mx); g_st.phase = Phase::Checking; g_st.why.clear(); etag = g_st.rel.ok ? g_etag : ""; }
    Changed();
    const Answer a = Fetch(kFeed, etag, kMaxFeed, "Accept: application/vnd.github+json");
    Release r;
    if (a.err == CURLE_OK && a.code == 200) r = ParseRelease(a.body.data(), a.body.size());
    const bool good = r.ok || (a.err == CURLE_OK && a.code == 304);
    if (r.ok) WriteSmall(std::string(kDir) + "feed.json", a.body.data(), a.body.size());
    {
        std::lock_guard<std::mutex> l(g_mx);
        g_st.phase = good ? Phase::Idle : Phase::Failed;
        if (good) g_st.checked = Clock();
        if (r.ok) { g_etag = a.etag; Take(std::move(r)); }
        if (!good) g_st.why = a.err == CURLE_OK && a.code == 200 ? T("Ответ GitHub не разобран. Попробуйте позже.", "The answer from GitHub couldn't be read. Try again later.", "Die Antwort von GitHub war unlesbar. Versuche es später erneut.",
                                                                     "La réponse de GitHub est illisible. Réessayez plus tard.", "No se pudo leer la respuesta de GitHub. Inténtalo más tarde.", "La risposta di GitHub non è leggibile. Riprova più tardi.") : Why(a);
        base::Log("[rel] check: curl %d, HTTP %ld, release %s, newer %d", (int)a.err, a.code, g_st.rel.tag.c_str(), g_st.newer);
    }
    Changed();
    if (good) WriteState();
    if (r.ok) g_picAsk = true;
}

/* ---- the thread ---- */
Thread g_th;
/* the program was opened again: is RyazhaHome busy with this archive, because it was asked the last time or by itself? look — only show how far it is */
void Join(bool look) {
    Release r;
    { std::lock_guard<std::mutex> l(g_mx); r = g_st.rel; if (!r.ok || !Whole(r).empty()) return; }
    const relay::Job own = AskFor(r);
    relay::Errand e(relay::kPack, relay::Files());
    if (!e.Join(own, relay::Clock())) return;
    if (e.What().file != own.file) { if (!look) relay::Forget(relay::kPack); return; }        /* of another version */
    if (look || !e.What().run) {
        const relay::News n = e.Look(relay::Clock());
        if (n != relay::News::Step && n != relay::News::Paused && e.What().run) return;
        std::lock_guard<std::mutex> l(g_mx);
        g_st.got = std::min<u64>(e.Now().got ? e.Now().got : (u64)std::max<s64>(0, load::SizeOf(HomeOf(r.tag) + ".part")), r.size);
        g_st.load = n == relay::News::Step ? LoadOf(e.Now().phase) : Load::Paused;
        g_st.home = n == relay::News::Step;
        g_gen.fetch_add(1);
        return;
    }
    if (ByHome(r, e)) return;
    if (e.What().serial) { g_loadAsk = true; return; }           /* the user asked for it: it goes on here */
    { std::lock_guard<std::mutex> l(g_mx); g_st.load = Load::None; Resume(); }
    Changed();
}
void Worker(void *) {
    u64 again = 0;                                               /* tick when an interrupted download goes on by itself; 0 — no */
    bool join = true;
    Join(true);
    while (g_run) {
        if (g_forget.exchange(false)) relay::Forget(relay::kPack);
        if (g_picAsk.exchange(false)) LoadPicture();
        if (!g_ask && !g_loadAsk && !g_picAsk && !join) {
            const u64 now = armGetSystemTick();
            waitSingle(waiterForUEvent(&g_wake), again ? (again > now ? armTicksToNs(again - now) : 0) : UINT64_MAX);
        }
        if (!g_run) break;
        if (again && g_pause.exchange(false)) { again = 0; g_goOn = false; WriteState(); Report(Load::Paused); }      /* stopped while waiting for the connection */
        if (g_ask.exchange(false)) DoCheck();
        if (join) { join = false; if (!g_loadAsk) Join(false); if (g_goOn && Get().load == Load::Paused) g_loadAsk = true; }
        if (g_loadAsk.exchange(false) || (again && armGetSystemTick() >= again)) { const u64 later = DoLoad(); again = later ? armGetSystemTick() + later * armGetSystemTickFreq() : 0; }
    }
    if (g_forget.exchange(false)) relay::Forget(relay::kPack);
}
#else
/* the stand has no network: the download goes by the virtual clock, 12 MB/s; the check of the sum takes half a second */
struct { bool on = false; u64 t = 0, base = 0; int shown = -1; } g_sim;
void Advance() {
    if (!g_sim.on) return;
    const double s = armTicksToNs(armGetSystemTick() - g_sim.t) / 1e9;
    const u64 all = g_st.rel.size, got = std::min(all, g_sim.base + (u64)(s * 12e6));
    const double past = s - (all - g_sim.base) / 12e6;
    g_st.got = got; g_st.rate = 12000000;
    g_st.load = past < 0 ? Load::Running : past < 0.5 ? Load::Verifying : Load::Ready;
    if (g_st.load == Load::Ready) { g_sim.on = false; g_readyTag = g_st.rel.tag; g_st.rate = 0; g_st.home = false; }
    const int shown = (int)(s * 5) * 10 + (int)g_st.load;
    if (shown != g_sim.shown) { g_sim.shown = shown; g_gen.fetch_add(1); }
}
#endif

}  // namespace

void Start() {
    if (g_loaded) return;
    g_loaded = true;
    ReadState();
    SetSysFirmwareVersion fw{};
    if (R_SUCCEEDED(setsysGetFirmwareVersion(&fw))) g_st.run = ParseRunning(fw.display_version, sizeof(fw.display_version));
    if (g_st.run.tag.empty()) g_st.run.tag = OnCard();
    std::string s;
    if (ReadSmall(std::string(kDir) + "feed.json", kMaxFeed, s)) {
        Release r = ParseRelease(s.data(), s.size());
        if (r.ok) Take(std::move(r));
    }
#ifdef RYZ_HOST
    if (g_st.rel.ok && ReadSmall(std::string(kDir) + "picture", kMaxPicture, s)) g_st.picture = Decode(s);
    if (g_goOn && g_st.load == Load::Paused) Download();
#else
    base::Log("[rel] running %s (%s), the last release on the card %s", g_st.run.tag.empty() ? "-" : g_st.run.tag.c_str(), g_st.run.system.c_str(), g_st.rel.ok ? g_st.rel.tag.c_str() : "-");
    ueventCreate(&g_wake, true);
    g_run = g_ask = g_picAsk = true;
    /* away from the interface: core 1, or the default one when it is not allowed */
    if (R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2C, 1)) && R_FAILED(threadCreate(&g_th, Worker, nullptr, nullptr, 0x20000, 0x2C, -2))) { g_run = false; base::Log("[rel] no thread"); }
    else if (R_FAILED(threadStart(&g_th))) { threadClose(&g_th); g_run = false; base::Log("[rel] the thread did not start"); }
    if (g_run) g_st.phase = Phase::Checking;
#endif
    Changed();
}
void Stop() {
#ifndef RYZ_HOST
    if (!g_run) return;
    g_run = false;
    g_wire.Break();
    ueventSignal(&g_wake);
    threadWaitForExit(&g_th);
    threadClose(&g_th);
#endif
}
void Check() {
#ifndef RYZ_HOST
    g_ask = true;
    ueventSignal(&g_wake);
#else
    { std::lock_guard<std::mutex> l(g_mx); g_st.checked = Clock(); g_st.phase = Phase::Idle; }
#endif
    Changed();
}
void Download() {
    { std::lock_guard<std::mutex> l(g_mx); if (g_st.load == Load::Failed) { g_st.load = Load::None; g_st.loadWhy.clear(); } }
#ifndef RYZ_HOST
    g_loadAsk = true;
    ueventSignal(&g_wake);
#else
    { std::lock_guard<std::mutex> l(g_mx); g_sim.on = true; g_sim.t = armGetSystemTick(); g_sim.base = g_st.got; g_sim.shown = -1; g_st.load = Load::Running; g_st.home = relay::Errand(relay::kPack, relay::Files()).Can(); g_st.here = !g_st.home; }
#endif
    Changed();
}
void Pause() {
#ifndef RYZ_HOST
    g_pause = true;
    ueventSignal(&g_wake);
#else
    { std::lock_guard<std::mutex> l(g_mx); Advance(); g_sim.on = false; if (g_st.load == Load::Running) g_st.load = Load::Paused; }
#endif
    Changed();
}
void Cancel() {
#ifndef RYZ_HOST
    bool running;
    { std::lock_guard<std::mutex> l(g_mx); running = g_st.load == Load::Running || g_st.load == Load::Verifying || g_st.home; }
    if (running) { g_cancel = true; ueventSignal(&g_wake); return; }      /* the thread deletes it when it has closed the file */
#else
    g_sim.on = false;
#endif
    { std::lock_guard<std::mutex> l(g_mx); if (g_st.rel.ok) for (const char *end : { "", ".part" }) load::Remove(HomeOf(g_st.rel.tag) + end); }
    Done();
}
void Done() {
#ifndef RYZ_HOST
    g_forget = true;                          /* RyazhaHome must not download it again */
    ueventSignal(&g_wake);
#endif
    Sweep("");
    { std::lock_guard<std::mutex> l(g_mx); g_readyTag.clear(); g_st.load = Load::None; g_st.got = 0; g_st.loadWhy.clear(); }
    Changed();
    WriteState();
}
std::string File() {
    std::lock_guard<std::mutex> l(g_mx);
    if (g_st.load != Load::Ready) return "";
    const std::string at = Whole(g_st.rel);
    return at.empty() ? PackOf(g_st.rel.tag) : at;
}
Status Get() { std::lock_guard<std::mutex> l(g_mx); return g_st; }
u32 Generation() {
#ifdef RYZ_HOST
    { std::lock_guard<std::mutex> l(g_mx); Advance(); }
#endif
    return g_gen;
}

}
