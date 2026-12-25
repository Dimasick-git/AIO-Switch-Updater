/*
 * Ryazhenka Updater — downloads given to the HOME menu: the files on the card, the clock and the words (see errand.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "errand.hpp"
#include "base.hpp"
#include "kit.hpp"
#include "rel_load.hpp"
#include <algorithm>
#include <cerrno>
#include <ctime>
#include <mutex>
#include <sys/stat.h>
#ifdef RYZ_HOST
#include <direct.h>
static void svcSleepThread(long long) {}      /* on the stand the card belongs to one program */
#endif

namespace relay {
using kit::F;
using kit::T;
namespace {
std::string On(const std::string &name) { return std::string("sdmc:") + kJobs + name; }
}

Card Files(std::size_t most) {
    return {
        [most](const std::string &n, std::string &s) {
            const std::string p = rel::load::Path(On(n));
            for (int i = 0; i < 4; i++) {     /* the other side writes it just now: once more */
                if (FILE *f = (fopen)(p.c_str(), "rb")) {
                    s.resize(most);
                    const size_t k = fread(s.data(), 1, most, f);
                    fclose(f);
                    s.resize(k);
                    return k > 0 && k < most;
                }
                if (errno == ENOENT) break;
                svcSleepThread(15000000);
            }
            return false;
        },
        /* in its place, without a temporary name: nothing can be renamed over a file, and a question that is missing for a moment is a cancelled one */
        [](const std::string &n, const std::string &s) { return base::WriteFile(On(n).c_str(), s.data(), s.size()); },
        [](const std::string &n) { rel::load::Remove(On(n)); },
    };
}
double Clock() { return armTicksToNs(armGetSystemTick()) / 1e9; }
std::uint64_t Serial() {
    static std::mutex mx;                     /* more than one thread asks */
    static std::uint64_t last;
    std::lock_guard<std::mutex> l(mx);
    return last = std::max<std::uint64_t>(last + 1, (std::uint64_t)time(nullptr) * 1000);
}
void Forget(const char *name) {
    const std::string job = rel::load::Path(On(std::string(name) + ".job"));
    for (int i = 0; i < 20; i++) {            /* it is being read just now: once more */
        if (!(remove)(job.c_str()) || errno == ENOENT) return;
        svcSleepThread(50000000);
    }
    base::Log("[relay] %s.job could not be removed", name);
}
void Carry(const std::string &from, const std::string &to) {
    using namespace rel::load;
    if (SizeOf(from + ".part") > std::max<s64>(0, SizeOf(to + ".part"))) Rename(from + ".part", to + ".part");
}

std::string Room(std::uint64_t need) {
    s64 free = 0;
    if (R_FAILED(nsGetFreeSpaceSize(NcmStorageId_SdCard, &free)) || (u64)std::max<s64>(0, free) >= need) return "";
    return Why("room", 0, need - (u64)std::max<s64>(0, free));
}
std::string Why(const std::string &w, int code, std::uint64_t need) {
    if (w == "net") return T("Связь пропала, продолжим сами", "The connection was lost; it will resume by itself", "Verbindung verloren; es geht von selbst weiter", "Connexion perdue ; la reprise sera automatique", "Se perdió la conexión; seguirá por sí sola", "Connessione persa; riprenderà da sola");
    if (w == "http") return F(T("GitHub ответил ошибкой %d. Попробуйте позже.", "GitHub returned error %d. Try again later.", "GitHub meldet Fehler %d. Versuche es später erneut.", "GitHub a renvoyé l'erreur %d. Réessayez plus tard.", "GitHub respondió con el error %d. Inténtalo más tarde.", "GitHub ha risposto con l'errore %d. Riprova più tardi."), code);
    if (w == "room") return F(T("На карте мало места: нужно ещё %s", "Not enough space on the card: %s more needed", "Zu wenig Platz auf der Karte: %s fehlen", "Espace insuffisant sur la carte : il manque %s", "Falta espacio en la tarjeta: %s más", "Spazio insufficiente sulla scheda: mancano %s"), kit::Size(need).c_str());
    if (w == "sum") return T("Архив приходит испорченным: сумма не сходится", "The archive arrives damaged: its checksum doesn't match", "Das Archiv kommt beschädigt an: Prüfsumme falsch", "L'archive arrive endommagée : somme incorrecte", "El archivo llega dañado: la suma no coincide", "L'archivio arriva danneggiato: somma errata");
    if (w == "card") return T("Не удалось записать на карту", "Couldn't write to the card", "Schreiben auf die Karte fehlgeschlagen", "Écriture sur la carte impossible", "No se pudo escribir en la tarjeta", "Impossibile scrivere sulla scheda");
    if (w == "zip") return T("Архив повреждён или это не архив", "The archive is damaged or it is not an archive", "Das Archiv ist beschädigt oder keines", "L'archive est endommagée ou n'en est pas une", "El archivo está dañado o no es un archivo comprimido", "L'archivio è danneggiato o non è un archivio");
    if (w == "none") return T("В последнем выпуске нет нужного файла", "The latest release doesn't have the needed file", "Die neueste Version enthält die benötigte Datei nicht", "La dernière version ne contient pas le fichier nécessaire", "La última versión no tiene el archivo necesario", "L'ultima versione non contiene il file necessario");
    if (w == "busy") return T("Его файлы заняты. Перезагрузите консоль и обновите ещё раз.", "Its files are in use. Restart the console and update again.", "Seine Dateien sind in Benutzung. Starte die Konsole neu und aktualisiere erneut.", "Ses fichiers sont utilisés. Redémarrez la console et recommencez.", "Sus archivos están en uso. Reinicia la consola y vuelve a actualizar.", "I suoi file sono in uso. Riavvia la console e aggiorna di nuovo.");
    if (w.empty()) return T("Начнётся после другой загрузки", "It starts after another download", "Startet nach einem anderen Download", "Démarre après un autre téléchargement", "Empieza tras otra descarga", "Inizia dopo un altro download");
    return T("Загрузка прервалась", "The download was interrupted", "Download unterbrochen", "Téléchargement interrompu", "Descarga interrumpida", "Download interrotto");
}
std::string Why(const State &t) {
    if (t.phase != Phase::Wait || t.why != "http") return Why(t.why, t.code, t.need);
    return F(T("GitHub ответил ошибкой %d, попробуем ещё раз сами", "GitHub returned error %d; it will try again by itself", "GitHub meldet Fehler %d; es wird von selbst erneut versucht", "GitHub a renvoyé l'erreur %d ; nouvel essai automatique", "GitHub respondió con el error %d; se reintentará solo", "GitHub ha risposto con l'errore %d; riproverà da solo"), t.code);
}

}
