/*
 * Ryazhenka Updater — work on the card (see jobs.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "jobs.hpp"
#include "base.hpp"
#include "deck.hpp"
#include "kit.hpp"
#include <algorithm>
#include <atomic>
#include <mutex>
#ifndef RYZ_HOST
#include <thread>
#include "download.hpp"
#include "progress_event.hpp"
#include "sys.hpp"
#endif

namespace jobs {
using kit::F;
using kit::T;
namespace {

State g_st;
Plan g_plan;
End g_end;
std::mutex g_mx;                              /* g_end, g_name — written by the worker */
std::string g_name;
std::atomic<int> g_at{0};
std::atomic<bool> g_over{false}, g_halt{false};
bool g_last = false;
State g_side;
std::function<void()> g_sideStop;
std::vector<State> g_row;
std::function<void(const std::string &)> g_rowStop;
[[maybe_unused]] std::function<void(bool)> g_alone;
bool Same(const State &s, const std::string &id) { return s.on && (s.id == id || s.id.compare(0, id.size() + 1, id + ":") == 0); }
u64 g_t = 0;                                  /* the stand: when the step began; the console: when the progress was last read */
#ifndef RYZ_HOST
std::thread g_worker;
/* what cannot be stopped halfway comes to its end: neither the HOME button nor closing the program breaks it off. Only the worker calls it */
void Hold(bool on) {
    static bool held = false;
    if (on == held) return;
    held = on;
    if (on) { appletLockExit(); appletBeginBlockingHomeButton(0); }
    else { appletEndBlockingHomeButton(); appletUnlockExit(); }
}
bool Good(long code) { return code == 0 || (code >= 200 && code < 300); }
std::string Reason(long code) {
    switch (code) {
        case 403: case 429: return T("Сервер просит подождать: слишком много запросов. Попробуйте через час.", "The server asks to wait: too many requests. Try again in an hour.", "Der Server bittet zu warten: zu viele Anfragen. Versuche es in einer Stunde.",
                                     "Le serveur demande d'attendre : trop de requêtes. Réessayez dans une heure.", "El servidor pide esperar: demasiadas solicitudes. Inténtalo dentro de una hora.", "Il server chiede di attendere: troppe richieste. Riprova tra un'ora.");
        case 404: return T("На сервере нет такого файла.", "There is no such file on the server.", "Diese Datei gibt es auf dem Server nicht.", "Ce fichier n'existe pas sur le serveur.", "Ese archivo no está en el servidor.", "Questo file non è sul server.");
        case 406: return T("Архив повреждён или это не архив. Скачайте его ещё раз.", "The archive is damaged or it is not an archive. Download it again.", "Das Archiv ist beschädigt oder keines. Lade es erneut.",
                           "L'archive est endommagée ou n'en est pas une. Téléchargez-la à nouveau.", "El archivo está dañado o no es un archivo comprimido. Descárgalo otra vez.", "L'archivio è danneggiato o non è un archivio. Scaricalo di nuovo.");
        case 408: return T("Сервер не ответил. Проверьте подключение к интернету.", "The server did not answer. Check the internet connection.", "Der Server antwortet nicht. Prüfe die Internetverbindung.", "Le serveur ne répond pas. Vérifiez la connexion Internet.",
                           "El servidor no responde. Comprueba la conexión a internet.", "Il server non risponde. Controlla la connessione a internet.");
        case 495: return T("Защищённое соединение не установилось. Проверьте дату и время на консоли.", "No secure connection. Check the date and time of the console.", "Keine sichere Verbindung. Prüfe Datum und Uhrzeit der Konsole.",
                           "Pas de connexion sécurisée. Vérifiez la date et l'heure de la console.", "No hay conexión segura. Comprueba la fecha y la hora de la consola.", "Nessuna connessione sicura. Controlla data e ora della console.");
        case 500: return T("Карта памяти не приняла файлы.", "The memory card did not take the files.", "Die Speicherkarte hat die Dateien nicht angenommen.", "La carte mémoire a refusé les fichiers.", "La tarjeta no aceptó los archivos.", "La scheda di memoria non ha accettato i file.");
        case 507: return T("На карте памяти не хватает места.", "There is not enough room on the memory card.", "Auf der Speicherkarte ist zu wenig Platz.", "Il n'y a pas assez de place sur la carte mémoire.", "No hay espacio suficiente en la tarjeta.", "Non c'è abbastanza spazio sulla scheda.");
        default: return code >= 501 ? T("Сервер сейчас не работает. Попробуйте позже.", "The server is out of order now. Try later.", "Der Server ist gerade gestört. Versuche es später.", "Le serveur est en panne. Réessayez plus tard.", "El servidor no funciona ahora. Inténtalo más tarde.", "Il server ora non funziona. Riprova più tardi.")
                                    : F(T("Ошибка %ld.", "Error %ld.", "Fehler %ld.", "Erreur %ld.", "Error %ld.", "Errore %ld."), code);
    }
}
void Worker() {
    struct Others { bool wait = false; void Stop() { if (!wait && g_alone) { wait = true; g_alone(true); } } ~Others() { if (wait) g_alone(false); } } others;
    for (int i = 0; i < (int)g_plan.steps.size(); i++) {
        {
            std::lock_guard<std::mutex> l(g_mx);      /* together with Stop: it must not come a moment too late */
            if (g_halt) break;
            ProgressEvent::instance().reset();
            g_at = i;
        }
        Hold(g_plan.writes && !g_plan.steps[i].stop);
        if (g_plan.writes && !g_plan.steps[i].stop) others.Stop();
        try { g_plan.steps[i].run(); }
        catch (const std::exception &e) { base::Log("[job] %s: %s", g_plan.title.c_str(), e.what()); ProgressEvent::instance().setStatusCode(500); }
        catch (...) { base::Log("[job] %s: failed", g_plan.title.c_str()); ProgressEvent::instance().setStatusCode(500); }
        const long code = ProgressEvent::instance().getStatusCode();
        Hold(false);
        if (g_halt) break;
        if (!Good(code)) {
            base::Log("[job] %s: step %d, status %ld", g_plan.title.c_str(), i, code);
            std::lock_guard<std::mutex> l(g_mx);
            if (g_end.why.empty()) g_end.why = Reason(code);
            g_end.code = code;
            g_over = true;
            return;
        }
    }
    { std::lock_guard<std::mutex> l(g_mx); g_end.ok = !g_halt; g_end.stopped = g_halt; }
    g_over = true;
}
#endif

}  // namespace

bool Start(Plan p) {
    if (g_st.on || g_last || p.steps.empty()) return false;
    g_plan = std::move(p);
    g_end = End();
    g_name.clear();
    g_at = 0; g_over = false; g_halt = false;
    g_st = State();
    g_st.on = true;
    g_st.id = g_plan.id; g_st.title = g_plan.title; g_st.step = g_plan.steps[0].name;
    g_st.of = (int)g_plan.steps.size();
    g_st.stop = g_plan.steps[0].stop;
    g_st.hold = g_plan.writes && !g_st.stop;
    g_t = kit::Now();
#ifndef RYZ_HOST
    if (g_plan.writes) sys::Awake(true);
    ProgressEvent::instance().reset();
    base::Log("[job] %s: %d steps", g_plan.title.c_str(), g_st.of);
    g_worker = std::thread(Worker);
#endif
    kit::Dirty();
    return true;
}

void Poll() {
    if (!g_st.on) return;
#ifdef RYZ_HOST
    int at = g_at;
    double s = armTicksToNs(armGetSystemTick() - g_t) / 1e9;
    while (at < g_st.of && (s >= g_plan.steps[at].sim || g_halt)) {
        s -= g_plan.steps[at].sim; g_t += armNsToTicks((u64)(g_plan.steps[at].sim * 1e9));
        if (g_halt) break;
        if (g_plan.steps[at].run) g_plan.steps[at].run();
        at++;
    }
    g_at = std::min(at, g_st.of - 1);
    if (at >= g_st.of || g_halt) { g_over = true; g_end.ok = !g_halt; g_end.stopped = g_halt; }
    const Step &w = g_plan.steps[g_at];
    const float part = (float)std::min(1.0, s / w.sim);
    g_st.part = part;
    g_st.all = w.bytes ? 38u << 20 : 0; g_st.got = (u64)(g_st.all * part); g_st.rate = w.bytes ? 9u << 20 : 0;
#else
    const Step &w = g_plan.steps[g_at];
    auto &pe = ProgressEvent::instance();
    if (w.bytes && pe.getTotal() > 0) {
        g_st.got = (u64)pe.getNow(); g_st.all = (u64)pe.getTotal(); g_st.rate = (u64)std::max(0.0, (double)pe.getSpeed());
        g_st.part = (float)std::min(1.0, (double)g_st.got / (double)g_st.all);
    } else {
        g_st.got = g_st.all = g_st.rate = 0;
        g_st.part = pe.getMax() > 0 ? std::min(1.f, (float)pe.getStep() / (float)pe.getMax()) : -1.f;
    }
#endif
    g_st.at = g_at;
    { std::lock_guard<std::mutex> l(g_mx); g_st.step = g_name.empty() ? w.name : g_name; }
    g_st.stop = w.stop && !g_halt;
    g_st.hold = g_plan.writes && !w.stop;
    g_st.stopping = g_halt;
    kit::Dirty();
    if (!g_over) return;
#ifndef RYZ_HOST
    if (g_worker.joinable()) g_worker.join();
    if (g_plan.writes) sys::Awake(false);
    ProgressEvent::instance().reset();
#endif
    g_st = State();
    const End end = g_end;
    auto then = std::move(g_plan.end);
    g_plan = Plan();
    if (then) { const deck::Itself by; then(end); }
}
const State &Now() { return g_st; }
bool For(const std::string &id) { return Same(g_st, id); }
void Side(State s, std::function<void()> stop) { g_side = std::move(s); g_sideStop = std::move(stop); kit::Dirty(); }
void Row(std::vector<State> all, std::function<void(const std::string &)> stop) { g_row = std::move(all); g_rowStop = std::move(stop); kit::Dirty(); }
const State *InRow(const std::string &id) { for (const State &s : g_row) if (Same(s, id)) return &s; return nullptr; }
bool Queued(const std::string &id) { return InRow(id); }
const State *Of(const std::string &id) { return Same(g_st, id) ? &g_st : Same(g_side, id) ? &g_side : InRow(id); }
void Stop(const std::string &id) {
    if (Same(g_st, id)) { Stop(); return; }
    if (Same(g_side, id)) { if (g_side.stop && g_sideStop) g_sideStop(); return; }
    if (const State *s = InRow(id); s && s->stop && g_rowStop) g_rowStop(id);
}
void Guard(std::function<void(bool)> alone) { g_alone = std::move(alone); }
bool Closing() { return g_last; }
void Stop() {
#ifndef RYZ_HOST
    std::lock_guard<std::mutex> l(g_mx);
    if (!g_st.on || !g_plan.steps[g_at].stop) return;
    ProgressEvent::instance().setInterupt(true);
#else
    if (!g_st.on || !g_st.stop) return;
#endif
    g_halt = true;
}
void Last() {
    g_last = true;
    Stop();
#ifndef RYZ_HOST
    if (!g_st.hold) download::shutdown();     /* nor does it wait for an answer of a server */
#endif
}
void Note(const std::string &line) { std::lock_guard<std::mutex> l(g_mx); g_end.notes.push_back(line); }
void Name(const std::string &step) { std::lock_guard<std::mutex> l(g_mx); g_name = step; }
void Why(const std::string &text) { std::lock_guard<std::mutex> l(g_mx); g_end.why = text; }

}
