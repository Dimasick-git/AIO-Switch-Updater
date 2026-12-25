/*
 * Ryazhenka Updater — the tab «Update»: the picture of the last release, what is new, and one button for the next step —
 * download, install, restart.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "pages.hpp"
#include "jobs.hpp"
#include "look.hpp"
#include "notes.hpp"
#include "pack.hpp"
#include "rel.hpp"
#include "snd.hpp"
#include "sys.hpp"
#include <cmath>

namespace pages {
using namespace kit;
using deck::Act;
using deck::CapButton;
using deck::kLeft;
using deck::kTop;
namespace {

constexpr float kH = deck::kBottom - kTop, kHeroW = 612, kGapW = 16, kCardW = deck::kRoom - kHeroW - kGapW, kRad = 24;
enum class At { Hero, Card, Buttons };
enum class B { Check, Load, Stop, Cancel, Install, Again, News, Menu, Reboot };
enum { Z_Hero = 1, Z_Card, Z_Btn };
/* Broken — there was no answer yet and it did not come; Unknown — the console does not run Ryazhenka */
enum class Look { First, Broken, Unknown, Latest, New };

rel::Status g_st;
u32 g_gen = 0;
int g_tex = -1;
std::shared_ptr<const rel::Picture> g_pic;    /* what is in g_tex */
u64 g_picT = 0;
notes::Lines g_notes;
std::string g_notesTag;
bool g_wait = false, g_broken = false;        /* the new files wait for a restart; the last installation was cut off */
std::string g_done;                           /* the version that waits, when it is known */
bool g_again = false;                         /* the user asked to install the same version once more */

u64 Clock() { return (u64)time(nullptr); }
bool Checking() { return g_st.phase == rel::Phase::Checking; }
Look LookOf() {
    if (!g_st.rel.ok) return g_st.phase == rel::Phase::Failed ? Look::Broken : Look::First;
    if (g_st.run.tag.empty()) return Look::Unknown;
    return g_st.newer ? Look::New : Look::Latest;
}
bool Loading() { return g_st.load == rel::Load::Running || g_st.load == rel::Load::Verifying; }
bool Installing() { return jobs::For(pack::kJob); }
/* the row of buttons is about getting this release, not about looking for another */
bool Taking() { const Look l = LookOf(); return l == Look::New || l == Look::Unknown || (l == Look::Latest && (g_again || g_st.load != rel::Load::None)); }
float Part() { return g_st.rel.size ? C01((float)((double)g_st.got / (double)g_st.rel.size)) : 0.f; }
std::string Version() { return g_st.rel.ok ? "Ryazhenka " + g_st.rel.tag : std::string("Ryazhenka"); }
std::string Tail(const std::string &s) { return s.empty() ? s : " · " + s; }

bool g_tell = false;                          /* asked just now: say that the program can be left, once it is known who downloads */
void Pump() {
    if (g_gen == rel::Generation()) return;
    g_gen = rel::Generation();
    g_st = rel::Get();
    if (g_tell && (g_st.home || g_st.here)) { g_tell = false; if (g_st.here && g_st.load == rel::Load::Running) deck::Say(G::Download, pages::LeaveLater()); }
    if (g_st.picture && g_st.picture != g_pic && g_tex >= 0) {
        gfx::UpdateRgba(g_tex, g_st.picture->rgba.data());
        g_pic = g_st.picture;
        g_picT = Now();
    }
    if (g_st.rel.tag != g_notesTag) { g_notesTag = g_st.rel.tag; g_notes = rel::Notes(g_st.rel.body); g_again = false; }
    Dirty();
}
/* what is on the card may have changed since: another start of the program, a component with the firmware */
void See() {
    g_broken = pack::Broken();
    if (g_wait || !pack::Waiting()) return;
    g_wait = true;
    g_done = pack::Installed();
    if (g_done == g_st.run.tag) g_done.clear();       /* that one runs already: something else was put */
}
float PicIn() { return g_pic ? C01(Sec(g_picT) / 0.25f) : 0.f; }

/* ---- the tiles ---- */
void Hero(float alpha) {
    const float x = kLeft, y = kTop, in = PicIn();
    const Ink k = Inks(alpha);
    if (in < 1.f) {
        float c[4]; Set(c, k.fg, alpha * (Dark() ? 0.09f : 0.07f));
        Fill(x, y, kHeroW, kH, c, kRad);
        const float g[4] = { k.acc[0], k.acc[1], k.acc[2], alpha * 0.16f };
        Fade(x, y, kHeroW, kH, g, kRad);
        Glyph(G::Refresh, x + kHeroW / 2, y + 128, 96, k.faint);
    }
    if (in > 0.f) {
        const float c[4] = { 1, 1, 1, alpha * Smooth(in) };
        Cover(g_tex, x, y, kHeroW, kH, (float)g_pic->w, (float)g_pic->h, kRad, c);
        const float d[4] = { 0, 0, 0, 0.86f * alpha * Smooth(in) };
        Fade(x, y + kH * 0.34f, kHeroW, kH * 0.66f, d, kRad, false, 0.78f);      /* dark enough under the title: the pictures have letters of their own */
    }
    notes::Edge(x, y, kHeroW, kH, kRad, 0.26f * alpha);
    const bool light = in <= 0.f && !Dark();
    const float t = light ? 0.12f : 1.f, big[4] = { t, t, t, alpha }, sub[4] = { t, t, t, 0.72f * alpha };
    const Look l = LookOf();
    const bool load = Loading(), put = Installing();
    std::string line;
    if (put) line = JobLine();
    else if (load) line = g_st.load == rel::Load::Verifying ? std::string(T("Сверяем сумму…", "Checking the checksum…", "Prüfsumme wird geprüft…", "Vérification de la somme…", "Comprobando la suma…", "Controllo della somma…"))
                         : g_st.home ? std::string(T("Можно выйти из программы: загрузка не прервётся", "You may leave the program: the download goes on", "Du kannst das Programm verlassen: Der Download läuft weiter", "Vous pouvez quitter : le téléchargement continue", "Puedes salir del programa: la descarga continúa", "Puoi uscire dal programma: il download continua")) : Got(g_st.got, g_st.rel.size);
    else if (g_st.rel.ok) line = F("%s · %s", Date(g_st.rel.published, false).c_str(), Size(g_st.rel.size).c_str());
    else line = l == Look::First ? T("Узнаём, что вышло", "Finding out what's new", "Neuigkeiten werden geholt", "Recherche des nouveautés", "Buscando novedades", "Cerco le novità") : g_st.why;
    const float up = load || put ? 10.f : 0.f;
    Line(Version(), 36, x + 28, y + kH - 56 - up, big, 0, kHeroW - 56);
    Line(line, 20, x + 28, y + kH - 24 - up, sub, 0, kHeroW - 56);
    if (put) Progress(x + 28, y + kH - 20, kHeroW - 56, 5, jobs::Now().Whole(), alpha);
    else if (load) Progress(x + 28, y + kH - 20, kHeroW - 56, 5, g_st.load == rel::Load::Verifying ? -1.f : Part(), alpha);
    const float px = x + kHeroW - 18, py = y + 34;
    if (put) notes::Pill(F("%d %%", (int)(jobs::Now().Whole() * 100)), G::Box, px, py, true, alpha);
    else if (g_wait && g_done == g_st.rel.tag) notes::Pill(T("Ждёт перезагрузки", "Waiting for a restart", "Wartet auf Neustart", "En attente de redémarrage", "Espera el reinicio", "In attesa del riavvio"), G::Power, px, py, true, alpha);
    else if (g_st.load == rel::Load::Running) notes::Pill(F("%d %%", (int)(Part() * 100)), G::Download, px, py, true, alpha);
    else if (g_st.load == rel::Load::Ready) notes::Pill(T("Загружена", "Downloaded", "Geladen", "Téléchargée", "Descargada", "Scaricata"), G::Check, px, py, true, alpha);
    else if (l == Look::New) notes::Pill(T("Новая версия", "New version", "Neue Version", "Nouvelle version", "Nueva versión", "Nuova versione"), G::None, px, py, true, alpha);
    else if (l == Look::Latest) notes::Pill(T("Установлена", "Installed", "Installiert", "Installée", "Instalada", "Installata"), G::Check, px, py, false, alpha);
}
void Card(float alpha) {
    const Ink k = Inks(alpha);
    const float x = kLeft + kHeroW + kGapW, y = kTop, pad = 26;
    float bg[4]; Set(bg, k.fg, alpha * (Dark() ? 0.062f : 0.05f));
    Fill(x, y, kCardW, kH, bg, kRad);
    notes::Edge(x, y, kCardW, kH, kRad, 0.16f * alpha);
    Line(T("Что нового", "What's new", "Was ist neu", "Nouveautés", "Novedades", "Novità"), 24, x + pad, y + 46, k.fg, 0, kCardW - 2 * pad);
    if (g_notes.empty()) {
        Para(g_st.rel.ok ? T("В этом релизе нет описания.", "This release has no description.", "Diese Version hat keine Beschreibung.", "Cette version n'a pas de description.", "Esta versión no tiene descripción.", "Questa versione non ha descrizione.")
                         : T("Описание появится, когда ответит GitHub.", "The description will appear when GitHub answers.", "Die Beschreibung erscheint, sobald GitHub antwortet.", "La description apparaîtra quand GitHub répondra.", "La descripción aparecerá cuando responda GitHub.", "La descrizione apparirà quando GitHub risponderà."),
             18, x + pad, y + 86, kCardW - 2 * pad, 26, k.dim, 4);
        return;
    }
    notes::Preview(g_notes, x + pad, y + 66, kCardW - 2 * pad, y + kH - 48, alpha);
    const char *all = T("Читать полностью", "Read all", "Alles lesen", "Tout lire", "Leer todo", "Leggi tutto");
    Line(all, 19, x + pad, y + kH - 22, k.hot);
    Glyph(G::Right, x + pad + LineW(all, 19) + 14, y + kH - 29, 20, k.hot);
}

/* ---- the buttons ---- */
std::vector<std::pair<B, CapButton>> Buttons() {
    std::vector<std::pair<B, CapButton>> b;
    const CapButton cancel{ G::Close, T("Удалить скачанное", "Delete the download", "Download löschen", "Supprimer le téléchargement", "Eliminar la descarga", "Elimina il download") };
    if (Installing()) b.push_back({ B::Install, { G::Box, T("Идёт установка", "Installing", "Wird installiert", "Installation en cours", "Instalando", "Installazione in corso"), false, true } });
    else if (g_wait) b.push_back({ B::Reboot, { G::Power, T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia"), !jobs::Now().on, true } });
    else if (Taking()) switch (g_st.load) {
        case rel::Load::Running: case rel::Load::Verifying: case rel::Load::Waiting:
            b.push_back({ B::Stop, { G::Stop, T("Остановить", "Stop", "Anhalten", "Arrêter", "Detener", "Ferma"), g_st.load != rel::Load::Verifying, true } });
            break;
        case rel::Load::Paused:
            b.push_back({ B::Load, { G::Download, T("Продолжить", "Resume", "Fortsetzen", "Reprendre", "Continuar", "Continua"), true, true } });
            b.push_back({ B::Cancel, cancel });
            break;
        case rel::Load::Ready:
            b.push_back({ B::Install, { G::Box, T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa"), !jobs::Now().on, true } });
            b.push_back({ B::Cancel, cancel });
            break;
        case rel::Load::Failed: b.push_back({ B::Load, { G::Refresh, T("Повторить", "Try again", "Erneut versuchen", "Réessayer", "Reintentar", "Riprova"), true, true } }); break;
        default: b.push_back({ B::Load, { G::Download, T("Загрузить", "Download", "Herunterladen", "Télécharger", "Descargar", "Scarica"), true, true } });
    } else {
        b.push_back({ B::Check, { G::Refresh, T("Проверить", "Check", "Prüfen", "Vérifier", "Comprobar", "Controlla"), !Checking(), true } });
        if (LookOf() == Look::Latest) b.push_back({ B::Again, { G::Download, T("Переустановить", "Reinstall", "Neu installieren", "Réinstaller", "Reinstalar", "Reinstalla") } });
    }
    if (!g_notes.empty()) b.push_back({ B::News, { G::Info, T("Что нового", "What's new", "Was ist neu", "Nouveautés", "Novedades", "Novità") } });
    b.push_back({ B::Menu, { G::More, T("Меню", "Menu", "Menü", "Menu", "Menú", "Menu") } });
    return b;
}
/* A on the picture: the next step, and while something runs or there is nothing to do — reading */
B HeroAct() { return !g_notes.empty() && (Loading() || Installing() || (!Taking() && !g_wait && LookOf() == Look::Latest)) ? B::News : Buttons()[0].first; }

void CheckNow() {
    if (Checking() || Installing()) { snd::Play(snd::Bad); return; }
    rel::Check();
    snd::Play(snd::Look);
    Keep(0.5f);
}
void Restart() {
    deck::Ask(G::Power, T("Перезагрузить консоль?", "Restart the console?", "Konsole neu starten?", "Redémarrer la console ?", "¿Reiniciar la consola?", "Riavviare la console?"),
              T("Новая версия заработает после перезагрузки. Закройте игры, если они открыты.", "The new version works after a restart. Close the games if any are open.", "Die neue Version läuft nach dem Neustart. Offene Spiele bitte schließen.",
                "La nouvelle version fonctionnera après le redémarrage. Fermez les jeux ouverts.", "La nueva versión funcionará tras el reinicio. Cierra los juegos abiertos.", "La nuova versione funzionerà dopo il riavvio. Chiudi i giochi aperti."),
              { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia") }, [](int i) { if (i == 1) pages::Reboot(); }, 1);
}
void Installed(const jobs::End &e) {
    const std::string tag = g_st.rel.tag;
    g_broken = pack::Broken();
    if (!e.ok) {
        snd::Play(snd::Fail);
        deck::Tell(G::Warn, T("Установить не удалось", "The installation failed", "Installation fehlgeschlagen", "L'installation a échoué", "La instalación falló", "Installazione non riuscita"),
                   e.why + " " + T("Скачанный архив остался на карте: можно попробовать ещё раз.", "The downloaded archive is still on the card: you can try again.", "Das Archiv liegt noch auf der Karte: Versuche es erneut.",
                                   "L'archive est toujours sur la carte : vous pouvez réessayer.", "El archivo sigue en la tarjeta: puedes intentarlo de nuevo.", "L'archivio è ancora sulla scheda: puoi riprovare."));
        return;
    }
    g_done = tag; g_wait = true;
    g_again = false;
    snd::Play(snd::Done);
    rel::Done();
    Pump();
    std::string text;
    for (auto &n : e.notes) text += (text.empty() ? "" : " ") + n;
    if (text.empty()) text = T("Осталось перезагрузить консоль.", "All that is left is to restart the console.", "Jetzt nur noch die Konsole neu starten.", "Il ne reste qu'à redémarrer la console.", "Solo falta reiniciar la consola.", "Resta solo da riavviare la console.");
    deck::Ask(G::Check, F(T("%s установлена", "%s is installed", "%s ist installiert", "%s est installée", "%s está instalada", "%s è installata"), Version().c_str()), text,
              { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia") }, [](int i) { if (i == 1) pages::Reboot(); }, 1);
}
void AskInstall() {
    if (!pack::Ready()) { snd::Play(snd::Bad); deck::Tell(G::Warn, Version(), pack::NoPayload()); return; }
    deck::Ask(G::Box, F(T("Установить %s?", "Install %s?", "%s installieren?", "Installer %s ?", "¿Instalar %s?", "Installare %s?"), Version().c_str()),
              !sys::KeepSettings()
                  ? T("Файлы прошивки и все настройки заменятся на те, что идут с Ряженкой. Не выключайте консоль и не вынимайте карту, пока идёт запись.", "The firmware files and all settings are replaced with those of Ryazhenka. Don't turn the console off or take the card out while it is writing.",
                      "Die Firmware-Dateien und alle Einstellungen werden durch die von Ryazhenka ersetzt. Konsole nicht ausschalten und Karte nicht entfernen, solange geschrieben wird.", "Les fichiers du firmware et tous les réglages sont remplacés par ceux de Ryazhenka. N'éteignez pas la console et ne retirez pas la carte pendant l'écriture.",
                      "Los archivos del firmware y todos los ajustes se reemplazan por los de Ryazhenka. No apagues la consola ni saques la tarjeta mientras se escribe.", "I file del firmware e tutte le impostazioni vengono sostituiti con quelli di Ryazhenka. Non spegnere la console e non togliere la scheda durante la scrittura.") :
              T("Файлы прошивки на карте заменятся новыми, ваши настройки останутся. Не выключайте консоль и не вынимайте карту, пока идёт запись.", "The firmware files on the card are replaced, your settings stay. Don't turn the console off or take the card out while it is writing.",
                "Die Firmware-Dateien auf der Karte werden ersetzt, deine Einstellungen bleiben. Konsole nicht ausschalten und Karte nicht entfernen, solange geschrieben wird.", "Les fichiers du firmware sont remplacés, vos réglages restent. N'éteignez pas la console et ne retirez pas la carte pendant l'écriture.",
                "Los archivos del firmware se reemplazan y tus ajustes se conservan. No apagues la consola ni saques la tarjeta mientras se escribe.", "I file del firmware vengono sostituiti, le tue impostazioni restano. Non spegnere la console e non togliere la scheda durante la scrittura."),
              { Cancel(), T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa") }, [](int i) {
                  if (i != 1) return;
                  if (!pack::Install(rel::File(), g_st.rel.tag, Installed)) snd::Play(snd::Bad);
                  Keep(0.5f);
              }, 1);
}
void News();
void Press(B b) {
    switch (b) {
        case B::Check: CheckNow(); break;
        case B::News: snd::Play(snd::Ok); News(); break;
        case B::Menu: deck::OpenMenu(); break;
        case B::Again: g_again = true; [[fallthrough]];
        case B::Load: g_tell = true; rel::Download(); snd::Play(snd::Look); Keep(0.5f); break;
        case B::Stop: rel::Pause(); snd::Play(snd::Halt); break;
        case B::Cancel: rel::Cancel(); g_again = false; snd::Play(snd::Halt); break;
        case B::Install: AskInstall(); break;
        case B::Reboot: Restart(); break;
    }
}

/* ---- the capsule: the same on the tab and on the page with the whole text ---- */
void CapsuleHead(float x, float y, float w, float alpha, int focus, Zones *zones, bool full) {
    const Look l = LookOf();
    std::string title, sub;
    const std::string when = g_st.checked ? When(g_st.checked, Clock()) : std::string();
    if (Installing()) { title = F(T("Устанавливаем %s", "Installing %s", "%s wird installiert", "Installation de %s", "Instalando %s", "Installazione di %s"), Version().c_str()); sub = JobLine(); }
    else if (g_wait && g_done.empty()) { title = T("Осталось перезагрузить консоль", "All that is left is a restart", "Nur noch neu starten", "Il ne reste qu'à redémarrer", "Solo falta reiniciar", "Resta solo da riavviare"); sub = T("Новые файлы прошивки уже на карте", "The new files of the firmware are on the card", "Die neuen Firmware-Dateien sind auf der Karte", "Les nouveaux fichiers du firmware sont sur la carte", "Los archivos nuevos del firmware están en la tarjeta", "I nuovi file del firmware sono sulla scheda"); }
    else if (g_wait) { title = F(T("%s установлена", "%s is installed", "%s ist installiert", "%s est installée", "%s está instalada", "%s è installata"), ("Ryazhenka " + g_done).c_str()); sub = T("Заработает после перезагрузки консоли", "It works after the console restarts", "Läuft nach einem Neustart der Konsole", "Active après le redémarrage de la console", "Funcionará tras reiniciar la consola", "Attiva dopo il riavvio della console"); }
    else if (g_st.load == rel::Load::Running) { title = F(T("Загружаем %s", "Downloading %s", "%s wird geladen", "Téléchargement de %s", "Descargando %s", "Scaricamento di %s"), Version().c_str()); sub = Got(g_st.got, g_st.rel.size) + Tail(Pace(g_st.got, g_st.rel.size, g_st.rate)); }
    else if (g_st.load == rel::Load::Verifying) { title = T("Проверяем архив…", "Checking the archive…", "Archiv wird geprüft…", "Vérification de l'archive…", "Comprobando el archivo…", "Controllo dell'archivio…"); sub = Version() + " · " + Size(g_st.rel.size); }
    else if (Checking()) { title = T("Проверяем обновления…", "Checking for updates…", "Nach Updates wird gesucht…", "Recherche de mises à jour…", "Buscando actualizaciones…", "Ricerca di aggiornamenti…"); sub = "Dimasick-git/Ryzhenka · GitHub"; }
    else if (g_st.load == rel::Load::Paused) { title = T("Загрузка остановлена", "Download stopped", "Download angehalten", "Téléchargement arrêté", "Descarga detenida", "Download fermato"); sub = Version() + " · " + Got(g_st.got, g_st.rel.size); }
    else if (g_st.load == rel::Load::Waiting) { title = g_st.queue ? Version() : T("Загрузка прервалась", "Download interrupted", "Download unterbrochen", "Téléchargement interrompu", "Descarga interrumpida", "Download interrotto"); sub = g_st.loadWhy; }
    else if (g_broken) { title = T("Прошлая установка прервалась", "The last installation was cut off", "Die letzte Installation brach ab", "La dernière installation a été coupée", "La última instalación se cortó", "L'ultima installazione si è interrotta"); sub = T("Повторите её до перезагрузки: часть файлов ещё старая", "Repeat it before a restart: some files are still old", "Vor dem Neustart wiederholen: Einige Dateien sind noch alt", "Relancez-la avant de redémarrer : des fichiers sont encore anciens", "Repítela antes de reiniciar: aún hay archivos antiguos", "Ripetila prima di riavviare: alcuni file sono ancora vecchi"); }
    else if (g_st.load == rel::Load::Ready) { title = F(T("%s загружена", "%s is downloaded", "%s ist geladen", "%s est téléchargée", "%s está descargada", "%s è scaricata"), Version().c_str()); sub = F(T("Проверена, %s", "Verified, %s", "Geprüft, %s", "Vérifiée, %s", "Comprobada, %s", "Verificata, %s"), Size(g_st.rel.size).c_str()); }
    else if (g_st.load == rel::Load::Failed) { title = T("Не удалось загрузить", "The download failed", "Download fehlgeschlagen", "Le téléchargement a échoué", "La descarga falló", "Download non riuscito"); sub = g_st.loadWhy; }
    else switch (l) {
        case Look::New: title = F(T("Доступна %s", "%s is available", "%s ist verfügbar", "%s est disponible", "%s está disponible", "%s è disponibile"), Version().c_str());
                        sub = F(T("Сейчас %s · %s", "Now %s · %s", "Jetzt %s · %s", "Actuellement %s · %s", "Ahora %s · %s", "Ora %s · %s"), g_st.run.tag.c_str(), Size(g_st.rel.size).c_str()); break;
        case Look::Latest: title = T("Установлена последняя версия", "You have the latest version", "Die neueste Version ist installiert", "Vous avez la dernière version", "Tienes la última versión", "Hai l'ultima versione");
                           sub = when.empty() ? Version() : F(T("%s · проверено %s", "%s · checked %s", "%s · geprüft %s", "%s · vérifié %s", "%s · comprobado %s", "%s · controllato %s"), g_st.rel.tag.c_str(), when.c_str()); break;
        case Look::Unknown: title = F(T("Последняя версия — %s", "The latest version is %s", "Neueste Version: %s", "Dernière version : %s", "Última versión: %s", "Ultima versione: %s"), g_st.rel.tag.c_str());
                            sub = T("Сейчас загружена не Ryazhenka", "The console is not running Ryazhenka", "Die Konsole läuft nicht mit Ryazhenka", "La console ne tourne pas sous Ryazhenka", "La consola no usa Ryazhenka", "La console non usa Ryazhenka"); break;
        case Look::Broken: title = T("Не удалось проверить обновления", "Couldn't check for updates", "Die Suche nach Updates ist fehlgeschlagen", "Impossible de vérifier les mises à jour", "No se pudieron buscar actualizaciones", "Impossibile cercare aggiornamenti"); sub = g_st.why; break;
        case Look::First: title = "Ryazhenka"; sub = g_st.run.tag.empty() ? g_st.run.system : g_st.run.tag; break;
    }
    /* the last answer is old and a new one did not come */
    if (g_st.phase == rel::Phase::Failed && l != Look::Broken && g_st.load == rel::Load::None && !Installing() && !g_wait && !g_broken) sub = g_st.why;
    const deck::Thumb thumb = [](float cx, float cy, float s, float a) {
        const float in = PicIn();
        if (in < 1.f) { const Ink k = Inks(a); float bg[4]; Set(bg, k.fg, a * 0.10f); Fill(cx - s / 2, cy - s / 2, s, s, bg, s * 0.22f); if (Checking()) Spinner(cx, cy, s * 0.26f, a); else Glyph(G::Refresh, cx, cy, s * 0.6f, k.hot); }
        if (in > 0.f) { const float c[4] = { 1, 1, 1, a * in }; Cover(g_tex, cx - s / 2, cy - s / 2, s, s, (float)g_pic->w, (float)g_pic->h, s * 0.22f, c); }
        Rim(cx, cy, s, s * 0.22f, 0.3f * a);
    };
    std::vector<CapButton> b;
    for (auto &q : Buttons()) b.push_back(q.second);
    deck::CapLine(x, y, w, alpha, thumb, title, sub, b, focus, zones, Z_Btn);
    if (full && (Loading() || Installing())) {
        const float right = deck::ButtonX(0, (int)b.size()) - deck::kBtnR - 22;
        Progress(x + 104, y + 84, right - x - 104, 4, Installing() ? jobs::Now().Whole() : g_st.load == rel::Load::Verifying ? -1.f : Part(), alpha);
    }
}
std::string Running() {
    std::string s = g_st.run.tag;
    if (!g_st.run.system.empty()) s += (s.empty() ? "" : " · ") + g_st.run.system;
    return s;
}
void News() {
    notes::Page p;
    p.name = T("Что нового", "What's new", "Was ist neu", "Nouveautés", "Novedades", "Novità");
    p.note = Version();
    p.lines = g_notes;
    p.head = [](float x, float y, float w, float a, int focus, Zones *z, bool full) { CapsuleHead(x, y, w, a, focus, z, full); };
    p.act = [] { const auto b = Buttons()[0].second; return b.enabled ? b.label : std::string(); };
    p.run = [] { const auto b = Buttons()[0]; if (b.second.enabled) Press(b.first); else snd::Play(snd::Bad); };
    deck::Push(notes::Open(std::move(p)));
}

/* ---- the tab ---- */
At g_at = At::Hero, g_back = At::Hero;
int g_btn = 0;
u64 g_inT = 0;
Zones g_zone;
struct { bool was = false, moved = false, hit = false; float x0 = 0, y0 = 0; Zone z; } g_f;

class UpdatePage final : public deck::Page {
public:
    std::string Name() override { return T("Обновление", "Update", "Update", "Mise à jour", "Actualización", "Aggiornamento"); }
    void Open() override {
        g_at = g_back = At::Hero; g_btn = 0; g_f = {};
        g_tex = gfx::PoolCreate(912, 513);
        g_pic.reset(); g_picT = 0; g_gen = 0;
        Pump();
    }
    void Close() override { g_tex = -1; g_pic.reset(); g_st.picture.reset(); g_zone.Clear(); }
    void Enter() override { See(); g_inT = Now(); g_at = At::Hero; Keep(0.6f); }
    void Leave() override { g_f.was = false; }
    void Sync() override { Pump(); }
    int Count() override { return LookOf() == Look::New && !g_wait && !Loading() && !Installing() ? 1 : 0; }
    float Progress() override { return Installing() ? jobs::Now().Whole() : Loading() ? (g_st.load == rel::Load::Verifying ? 1.f : Part()) : -1.f; }
    std::string Note() override { return Running(); }

    Act Keys(u64 down, bool left, bool right, bool up, bool dn) override {
        if (down & HidNpadButton_B) return Act::Back;
        if (down & HidNpadButton_Y) { CheckNow(); return Act::None; }
        const auto btn = Buttons();
        g_btn = std::min(g_btn, (int)btn.size() - 1);
        if (g_at == At::Buttons) {
            if (up) { g_at = g_back; snd::Play(snd::Row); Keep(0.2f); }
            else if (left || right) {
                const int b = g_btn + (right ? 1 : -1);
                if (b >= 0 && b < (int)btn.size()) { g_btn = b; snd::Play(snd::Btn); Keep(0.2f); }
                else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) Wall(right ? 1 : -1, 0);
            } else if (dn) { if (down & HidNpadButton_AnyDown) Wall(0, 1); }
            else if (down & HidNpadButton_A) { if (btn[g_btn].second.enabled) Press(btn[g_btn].first); else snd::Play(snd::Bad); }
            return Act::None;
        }
        if (left || right) {
            const At to = right ? At::Card : At::Hero;
            if (to != g_at) { g_at = to; snd::Play(snd::Row); Keep(0.2f); }
            else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) Wall(right ? 1 : -1, 0);
        } else if (dn) { g_back = g_at; g_at = At::Buttons; g_btn = 0; snd::Play(snd::Btn); Keep(0.2f); }
        else if (up) { if (down & HidNpadButton_AnyUp) Wall(0, -1); }
        else if (down & HidNpadButton_A) {
            const B b = g_at == At::Card ? B::News : HeroAct();
            if (b == B::News ? g_notes.empty() : !btn[0].second.enabled) snd::Play(snd::Bad); else Press(b);
        }
        return Act::None;
    }
    u64 Touch(bool down, float x, float y) override {
        auto &f = g_f;
        if (down && !f.was) {
            f = {}; f.was = true; f.x0 = x; f.y0 = y;
            if (const Zone *z = g_zone.At(x, y)) { f.hit = true; f.z = *z; }
            return 0;
        }
        if (down) { if (fabsf(x - f.x0) > 14 || fabsf(y - f.y0) > 14) f.moved = true; return 0; }
        if (!f.was) return 0;
        f.was = false;
        const Zone *z = g_zone.At(x, y);
        if (f.moved || !f.hit || !z || z->id != f.z.id || z->arg != f.z.arg) return 0;
        if (z->id == Z_Btn) { g_at = At::Buttons; g_btn = z->arg; Keep(0.2f); return HidNpadButton_A; }
        const At to = z->id == Z_Card ? At::Card : At::Hero;
        if (g_at == to) return HidNpadButton_A;
        g_at = to; snd::Play(snd::Row); Keep(0.2f);
        return 0;
    }
    void Draw(float alpha, float) override {
        g_zone.Clear();
        if (PicIn() < 1.f && g_pic) Dirty();
        struct { At at; int zone; float x, w; float delay; } cards[2] = { { At::Hero, Z_Hero, kLeft, kHeroW, 0.f }, { At::Card, Z_Card, kLeft + kHeroW + kGapW, kCardW, 0.07f } };
        for (auto &c : cards) {
            const float in = Out(C01((Sec(g_inT) - c.delay) / 0.34f)), a = alpha * in;
            if (in < 1.f) Dirty();
            const gfx::Xform keep = gfx::XformNow();
            gfx::XformShift(0, 24.f * (1.f - in));
            if (c.at == At::Hero) Hero(a); else Card(a);
            if (g_at == c.at && !deck::Cap().Modal() && deck::Top(this)) Aim().Draw(Spot::Card, (u64)c.zone, nullptr, false, c.x, kTop, c.w, kH, a, 5.f, kRad);
            gfx::XformSet(keep);
            g_zone.Add(c.zone, c.x, kTop, c.w, kH);
        }
    }
    void Head(float x, float y, float w, float alpha, bool full) override {
        CapsuleHead(x, y, w, alpha, g_at == At::Buttons && !deck::Cap().Modal() ? g_btn : -1, &g_zone, full);
    }
    void Footer(deck::Hints &f) override {
        const auto btn = Buttons();
        const int b = std::min(g_btn, (int)btn.size() - 1);
        f.push_back({ "A", g_at == At::Card || (g_at == At::Hero && HeroAct() == B::News) ? T("Читать", "Read", "Lesen", "Lire", "Leer", "Leggi") : btn[g_at == At::Buttons ? b : 0].second.label.c_str() });
        f.push_back({ "Y", T("Проверить", "Check", "Prüfen", "Vérifier", "Comprobar", "Controlla") });
    }
    bool Busy() override { return Checking() || Loading() || Installing() || (g_pic && PicIn() < 1.f); }
};

}  // namespace

std::string Got(u64 got, u64 all) { return F(T("%s из %s", "%s of %s", "%s von %s", "%s sur %s", "%s de %s", "%s di %s"), Size(got).c_str(), Size(all).c_str()); }
std::string Pace(u64 got, u64 all, u64 rate) {
    if (!rate || got >= all) return "";
    const u64 left = (all - got) / rate;
    std::string o = F(T("%s/с", "%s/s", "%s/s", "%s/s", "%s/s", "%s/s"), Size(rate).c_str());
    if (left < 60) o += " · " + F(T("ещё %d с", "%d s left", "noch %d s", "encore %d s", "quedan %d s", "ancora %d s"), (int)std::max<u64>(1, left));
    else if (left < 6000) o += " · " + F(T("ещё %d мин", "%d min left", "noch %d min", "encore %d min", "quedan %d min", "ancora %d min"), (int)((left + 30) / 60));
    return o;
}
std::string JobTitle() { return jobs::Now().title; }
std::string JobLine(bool percent) { return JobLine(jobs::Now(), percent); }
const char *LeaveLater() { return T("Можно выйти: загрузка продолжится при следующем запуске", "You can quit: the download goes on at the next start", "Beenden geht: Der Download läuft beim nächsten Start weiter", "Vous pouvez quitter : ça reprendra au prochain lancement", "Puedes salir: la descarga seguirá en el próximo inicio", "Puoi uscire: il download riprenderà al prossimo avvio"); }
std::string JobLine(const jobs::State &j, bool percent) {
    if (j.stopping) return T("Останавливаем…", "Stopping…", "Wird angehalten…", "Arrêt…", "Deteniendo…", "Arresto…");
    std::string s = j.step;
    if (j.all) { s += " · " + Got(j.got, j.all); if (const std::string p = Pace(j.got, j.all, j.rate); !p.empty()) s += " · " + p; }
    else if (percent && j.part > 0.f) s += F(" · %d %%", (int)(j.part * 100));
    return s;
}
deck::Thumb Plate(G g) {
    return [g](float cx, float cy, float s, float a) {
        const Ink k = Inks(a); float bg[4]; Set(bg, k.fg, a * 0.10f);
        Fill(cx - s / 2, cy - s / 2, s, s, bg, s * 0.22f);
        Glyph(g, cx, cy, s * 0.6f, k.hot);
        Rim(cx, cy, s, s * 0.22f, 0.2f * a);
    };
}
deck::Page &Update() { static UpdatePage p; return p; }

}
