/*
 * Ryazhenka Updater — putting the downloaded Ryazhenka on the card (see pack.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "pack.hpp"
#include "base.hpp"
#include "kit.hpp"
#include "rel.hpp"
#include "sys.hpp"
#include "ryazhenka_later.hpp"
#include "ryazhenka_leftovers.hpp"
#ifndef RYZ_HOST
#include <filesystem>
#include <memory>
#include <set>
#include "constants.hpp"
#include "extract.hpp"
#include "fs.hpp"
#include "nx_cleanup.hpp"
#include "progress_event.hpp"
#include "ryazhenka_backup.hpp"
#include "ryazhenka_config.hpp"
#include "ryazhenka_staged.hpp"
#include "ryazhenka_update.hpp"
#include "utils.hpp"
#else
#include "rel_load.hpp"
#endif

namespace pack {
using kit::F;
using kit::T;
namespace left = ryazhenka::leftovers;
namespace {

const char *Tidying() { return T("Убираем устаревшее", "Removing what is out of date", "Veraltetes wird entfernt", "Suppression de l'obsolète", "Quitando lo obsoleto", "Rimozione dei file obsoleti"); }
/* what went and where it is now: told when the work is over */
void Told(const left::Result &r, unsigned themes) {
    base::Log("[pack] out of date: moved %u, busy %u, changed by the user %u, %s", r.moved, r.busy, r.mine, r.backup.c_str());
    for (auto &name : r.programs) if (name == "sphaira") jobs::Note(T("Прежнее меню программ Sphaira убрано.", "The former homebrew menu, Sphaira, is removed.", "Das frühere Homebrew-Menü Sphaira ist entfernt.", "L'ancien menu homebrew, Sphaira, est retiré.", "El antiguo menú homebrew, Sphaira, se ha quitado.", "Il vecchio menu homebrew, Sphaira, è stato rimosso."));
    if (r.loader) jobs::Note(T("Старый loader.kip убран.", "The old loader.kip is removed.", "Die alte loader.kip ist entfernt.", "L'ancien loader.kip est retiré.", "El viejo loader.kip se ha quitado.", "Il vecchio loader.kip è stato rimosso."));
    if (r.button) jobs::Note(T("В ваших настройках загрузчика homebrew выключено прежнее меню: его больше нет. Старый файл — в Ryazhenka-backups.", "Your homebrew loader settings no longer open the former menu: it is gone. The old file is in Ryazhenka-backups.",
                               "Deine Einstellungen des Homebrew-Loaders öffnen das frühere Menü nicht mehr: Es ist weg. Die alte Datei liegt in Ryazhenka-backups.", "Vos réglages du chargeur homebrew n'ouvrent plus l'ancien menu : il n'existe plus. L'ancien fichier est dans Ryazhenka-backups.",
                               "Tus ajustes del cargador de homebrew ya no abren el menú anterior: ya no existe. El archivo anterior está en Ryazhenka-backups.", "Le tue impostazioni del caricatore homebrew non aprono più il vecchio menu: non c'è più. Il vecchio file è in Ryazhenka-backups."));
    if (r.moved + themes) jobs::Note(F(T("Лишних файлов убрано: %u, они лежат в папке Ryazhenka-backups.", "Leftover files moved to Ryazhenka-backups: %u.", "Überflüssige Dateien nach Ryazhenka-backups verschoben: %u.", "Fichiers inutiles déplacés dans Ryazhenka-backups : %u.",
                                         "Archivos sobrantes movidos a Ryazhenka-backups: %u.", "File superflui spostati in Ryazhenka-backups: %u."), r.moved + themes));
    for (auto &name : r.loaders) jobs::Note(F(T("В atmosphere/kips остался второй загрузчик %s: с ним разгон может не работать.", "A second loader %s is still in atmosphere/kips: overclocking may not work with it.", "In atmosphere/kips liegt noch ein zweiter Loader %s: Übertakten geht damit eventuell nicht.",
                                                "Un second chargeur %s reste dans atmosphere/kips : l'overclocking risque de ne pas marcher.", "Queda un segundo cargador %s en atmosphere/kips: el overclock puede fallar.", "In atmosphere/kips resta un secondo loader %s: l'overclock potrebbe non funzionare."), kit::FileName(name).c_str()));
}
/* a pack that came without this program, and nobody has tidied up after it */
ryazhenka::Later<left::Waiting> g_late;
left::Waiting g_old;
std::function<void(const jobs::End &)> g_oldEnd;
#ifdef RYZ_HOST
std::string Card() { return rel::load::Path("sdmc:/"); }
#else
std::string Card() { return ROOT_PATH; }

void Fail(long code, const std::string &why = "") {
    if (!why.empty()) jobs::Why(why);
    ProgressEvent::instance().setStatusCode(code);
}
bool Is(const char *path) { std::error_code ec; return std::filesystem::exists(path, ec); }
std::string Plain(const std::string &path) { return path.compare(0, 5, "sdmc:") == 0 ? path.substr(5) : path; }

struct Shipped { std::string old; std::set<std::string> files; };     /* what the archive tells about files of former versions, and its own names */

void Put(const std::string &zip, const std::string &tag, Shipped &s) {
    if (!Ready()) { Fail(500, NoPayload()); return; }
    if (!sys::Erista()) ryazhenka::update::unstageHelper(RCM_PAYLOAD_PATH, MARIKO_PAYLOAD_PATH);
    if (!extract::list(zip, s.files)) { Fail(406); return; }
    s.old = extract::read(zip, left::kList);
    if (s.old.empty()) s.old = left::readSome(left::kBundled, 4 << 20);
    extract::Report r;
    if (!extract::extract(zip, { .root = ROOT_PATH, .id = "Ryazhenka " + tag, .keep = sys::KeepSettings() }, &r)) return;
    fs::writeFile(ryazhenka::kInstalledPackTagPath, tag);
    if (r.self) {                             /* what comes after this takes aio_rcm.bin out of the new build */
        romfsExit();
        const auto self = extract::renew();
        romfsInit();
        if (self == extract::Renewed::Done) jobs::Note(T("Ryazhenka Updater тоже обновлён.", "Ryazhenka Updater is updated as well.", "Ryazhenka Updater ist auch aktualisiert.", "Ryazhenka Updater est aussi mis à jour.", "Ryazhenka Updater también está actualizado.", "Anche Ryazhenka Updater è aggiornato."));
        if (self == extract::Renewed::Busy) r.busy.push_back(NRO_PATH + 1);
    }
    base::Log("[pack] %s: settings kept %u, modules left off %u, busy %zu", tag.c_str(), r.settings, r.modules, r.busy.size());
    if (r.settings) jobs::Note(T("Ваши настройки остались прежними.", "Your settings stayed as they were.", "Deine Einstellungen sind geblieben.", "Vos réglages sont conservés.", "Tus ajustes se conservan.", "Le tue impostazioni sono rimaste."));
    if (r.modules) jobs::Note(T("Выключенные модули не включились.", "The modules you turned off stay off.", "Ausgeschaltete Module bleiben aus.", "Les modules désactivés le restent.", "Los módulos desactivados siguen así.", "I moduli disattivati restano tali."));
    if (!r.busy.empty()) {
        std::string names;
        for (auto &n : r.busy) { base::Log("[pack] in use: %s", n.c_str()); if (names.size() < 60) names += (names.empty() ? "" : ", ") + kit::FileName(n); }
        jobs::Note(F(T("Заняты и не заменились: %s.", "In use, not replaced: %s.", "In Benutzung, nicht ersetzt: %s.", "Utilisés, non remplacés : %s.", "En uso, sin reemplazar: %s.", "In uso, non sostituiti: %s."), names.c_str()));
    }
    if (const std::string bad = fs::copyFiles(COPY_FILES_TXT); !bad.empty()) base::Log("[pack] copy_files.txt: %s", bad.c_str());
}
/* nothing here spoils an installation that is complete: what could not be removed is only told */
void Tidy(const Shipped &s) {
    const auto themes = nx_cleanup::run("/", false);
    if (!themes.failed.empty()) base::Log("[pack] old themes: %s", themes.failed.c_str());
    Told(left::run(Card(), s.old, s.files), themes.moved);
    Fail(200);
}
#endif
}  // namespace

void Late(std::function<void(const jobs::End &)> end) {
    if (Broken()) return;                     /* an installation that was cut off is done again and tidies up itself */
    g_oldEnd = std::move(end);
    g_late.start([tag = rel::Get().run.tag] { return left::late(Card(), tag); });
}
void Poll() {
    g_late.take(g_old);
    if (g_old.files.empty() || jobs::Now().on) return;
    jobs::Plan p;
    p.id = "tidy"; p.title = "Ryazhenka";
    p.steps.push_back({ Tidying(), [w = std::move(g_old)] {
        Told(left::run(Card(), w.list, w.files), 0);
#ifndef RYZ_HOST
        Fail(200);
#endif
    }, false, false, 0.8 });
    p.end = g_oldEnd;
    g_old = {};
    jobs::Start(std::move(p));
}
void Stop() { g_late.stop(); }

#ifndef RYZ_HOST
bool Waiting() {
    /* the sums of 19 MB are counted once for each note: only an installation changes it */
    static std::string seen;
    static bool waits = false;
    if (extract::interrupted()) return false;
    if (const std::string now = left::readSome(std::string(ROOT_PATH) + ryazhenka::staged::kNote, 1024); now != seen) { seen = now; waits = ryazhenka::staged::waiting(ROOT_PATH); }
    return waits;
}
bool Broken() { return extract::interrupted(); }
std::string Installed() {
    std::string s = left::readSome(ryazhenka::kInstalledPackTagPath, 32);
    while (!s.empty() && (u8)s.back() <= ' ') s.pop_back();
    return s;
}
bool Ready() { return sys::Erista() || Is(MARIKO_PAYLOAD_PATH) || Is(MARIKO_PAYLOAD_PATH_TEMP); }
bool Reboot(bool off) {
    if (!extract::interrupted()) ryazhenka::staged::dropStale(ROOT_PATH);
    if (!extract::interrupted() && ryazhenka::staged::waiting(ROOT_PATH)) {
        /* two files of Atmosphère are finished by the helper while the system is down: on Erista it is started at once, on Mariko
           the modchip starts it in place of payload.bin, and it brings that one back */
        if (sys::Erista()) { if (!off) util::rebootToPayload(RCM_PAYLOAD_PATH); }
        else if (!Is(MARIKO_PAYLOAD_PATH_TEMP) && !ryazhenka::update::stageHelper(RCM_PAYLOAD_PATH, MARIKO_PAYLOAD_PATH)) { base::Log("[pack] the helper of the restart was not put"); return false; }
    }
    sys::PowerOff(!off);
    return true;
}
#else
bool Waiting() { return false; }
bool Broken() { return false; }
std::string Installed() { return ""; }
bool Ready() { return true; }
bool Reboot(bool off) { sys::PowerOff(!off); return true; }
#endif

std::string NoPayload() {
    return T("В корне карты нет файла payload.bin. Без него консоль с чипом не закончит установку: верните файл и повторите.", "There is no payload.bin in the root of the card. A console with a modchip cannot finish the installation without it: bring the file back and try again.",
             "Im Stammordner der Karte fehlt payload.bin. Ohne sie kann eine Konsole mit Modchip die Installation nicht beenden: Datei zurücklegen und wiederholen.", "Il manque payload.bin à la racine de la carte. Sans lui, une console avec puce ne peut pas terminer : remettez le fichier et réessayez.",
             "Falta payload.bin en la raíz de la tarjeta. Sin él, una consola con chip no puede terminar la instalación: devuelve el archivo y repite.", "Manca payload.bin nella radice della scheda. Senza, una console con modchip non può finire l'installazione: rimetti il file e riprova.");
}

bool Install(const std::string &zip, const std::string &tag, std::function<void(const jobs::End &)> end) {
    if (zip.empty()) return false;
    jobs::Plan p;
    p.id = kJob; p.title = "Ryazhenka " + tag;
    p.end = std::move(end);
    const char *copy = T("Сохраняем копию прошивки", "Saving a copy of the firmware", "Kopie der Firmware wird gesichert", "Copie du firmware", "Guardando una copia del firmware", "Salvataggio di una copia del firmware"),
               *put = T("Записываем файлы", "Writing the files", "Dateien werden geschrieben", "Écriture des fichiers", "Escribiendo los archivos", "Scrittura dei file"),
               *tidy = Tidying();
#ifdef RYZ_HOST
    if (sys::BackupFirst()) p.steps.push_back({ copy, nullptr, false, false, 1.5 });
    p.steps.push_back({ put, nullptr, false, false, 5.0 });
    p.steps.push_back({ tidy, nullptr, false, false, 0.8 });
#else
    auto s = std::make_shared<Shipped>();
    if (sys::BackupFirst()) p.steps.push_back({ copy, [] {
        std::string bad;
        if (ryazhenka::backup::snapshot(&bad).empty())
            jobs::Why(T("Копия прошивки не сохранилась. Освободите место на карте или выключите копию в меню.", "The copy of the firmware was not saved. Free some room on the card or turn the copy off in the menu.",
                        "Die Kopie der Firmware wurde nicht gesichert. Schaffe Platz auf der Karte oder schalte die Kopie im Menü aus.", "La copie du firmware n'a pas été enregistrée. Libérez de la place ou désactivez la copie dans le menu.",
                        "No se guardó la copia del firmware. Libera espacio en la tarjeta o desactiva la copia en el menú.", "La copia del firmware non è stata salvata. Libera spazio sulla scheda o disattiva la copia nel menu."));
    } });
    p.steps.push_back({ put, [zip = Plain(zip), tag, s] { Put(zip, tag, *s); } });
    p.steps.push_back({ tidy, [s] { Tidy(*s); } });
#endif
    return jobs::Start(std::move(p));
}

}
