/*
 * Ryazhenka Updater — the pages opened from the shelves: the system firmware, cheats, games with a newer version.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "parts.hpp"
#include "app.hpp"
#include "fw.hpp"
#include "list.hpp"
#include "pages.hpp"
#include "rel.hpp"
#include "shelf.hpp"
#include "snd.hpp"
#include "sys.hpp"
#include <algorithm>
#include <memory>
#include <set>

namespace parts {
using namespace kit;
using list::Row;
using pages::Work;
namespace {

const char *Load() { return T("Скачать", "Download", "Laden", "Télécharger", "Descargar", "Scarica"); }
const char *Loading() { return T("Скачиваем", "Downloading", "Wird geladen", "Téléchargement", "Descargando", "Scaricamento"); }
const char *Unpacking() { return T("Распаковываем", "Unpacking", "Wird entpackt", "Extraction", "Extrayendo", "Estrazione"); }
const char *Remove() { return T("Убрать", "Remove", "Entfernen", "Supprimer", "Quitar", "Rimuovi"); }
void Bad(const std::string &s) { snd::Play(snd::Bad); deck::Say(G::Warn, s); }
void Good(const std::string &s) { snd::Play(snd::Done); deck::Say(G::Check, s); }
void Busy() { Bad(T("Дождитесь конца текущей работы", "Wait until the current work ends", "Warte, bis die laufende Aufgabe fertig ist", "Attendez la fin de la tâche en cours", "Espera a que termine la tarea actual", "Attendi la fine dell'operazione in corso")); }
void Head(std::vector<Row> &o, const std::string &s) { Row r; r.head = true; r.label = s; o.push_back(std::move(r)); }

/* ---- the system firmware ---- */
bool g_fwReady = false;
std::vector<sys::Firmware> g_fw;
int Num(const std::string &v) { int a = 0, b = 0, c = 0; sscanf(v.c_str(), "%d.%d.%d", &a, &b, &c); return a * 10000 + b * 100 + c; }

/* a newer system than this Atmosphère knows; what runs now is known for sure */
bool High(const std::string &tag) {
    const int top = std::max(Num(sys::SupportedSystem()), Num(rel::Get().run.system));
    return top && !sys::SupportedSystem().empty() && Num(tag) > top;
}
void RunDaybreak() {
    if (sys::Daybreak()) app::Leave();
    else Bad(T("На карте нет Daybreak", "Daybreak is not on the card", "Daybreak fehlt auf der Karte", "Daybreak n'est pas sur la carte", "Daybreak no está en la tarjeta", "Daybreak non è sulla scheda"));
}
std::string Title(const std::string &tag) { return F(T("Прошивка %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s"), tag.c_str()); }
/* it is unpacked, or was not */
void Came(const std::string &tag, const jobs::End &e) {
    const std::string title = Title(tag);
    list::Refresh();
    if (e.stopped) { deck::Say(G::Close, title + T(": остановлено", ": stopped", ": angehalten", " : arrêté", ": detenido", ": interrotto")); return; }
    if (!e.ok) { snd::Play(snd::Fail); deck::Tell(G::Warn, F(T("%s не скачалась", "%s was not downloaded", "%s wurde nicht geladen", "%s : échec du téléchargement", "%s no se descargó", "%s non è stato scaricato"), title.c_str()), e.why); return; }
    snd::Play(snd::Done);
    sys::FirmwareCame(tag);
    deck::Ask(G::Check, F(T("%s скачана", "%s is downloaded", "%s ist geladen", "%s est téléchargé", "%s está descargado", "%s è scaricato"), title.c_str()),
              T("Файлы лежат в папке firmware. Установить их сейчас? Daybreak проверит всё сам и спросит ещё раз.", "The files are in the firmware folder. Install them now? Daybreak checks everything and asks once more.", "Die Dateien liegen im Ordner firmware. Jetzt installieren? Daybreak prüft alles und fragt noch einmal.",
                "Les fichiers sont dans le dossier firmware. Les installer maintenant ? Daybreak vérifie tout et redemande.", "Los archivos están en la carpeta firmware. ¿Instalarlos ahora? Daybreak lo comprueba todo y vuelve a preguntar.", "I file sono nella cartella firmware. Installarli ora? Daybreak controlla tutto e chiede di nuovo."),
              { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Открыть Daybreak", "Open Daybreak", "Daybreak öffnen", "Ouvrir Daybreak", "Abrir Daybreak", "Apri Daybreak") }, [](int i) {
                  if (i != 1) return;
                  RunDaybreak();
              }, 1);
}
/* not from GitHub or of an unknown size: such an archive cannot go on from where it was left */
void Here(const sys::Firmware &f) {
    jobs::Plan p;
    p.id = "@fw:" + f.tag; p.title = Title(f.tag);
    const std::string url = f.url, tag = f.tag;
    p.steps = { { Loading(), [url] { sys::GetFirmware(url, 0); }, true, true, 4.0 }, { Unpacking(), [url] { sys::GetFirmware(url, 1); }, false, true, 1.6 } };
    p.end = [tag](const jobs::End &e) { Came(tag, e); };
    if (!jobs::Start(std::move(p))) Busy();
}
/* the archive is there, what is left is to unpack */
void Unpack() {
    const std::string file = fw::File(), tag = fw::Get().tag;
    if (file.empty()) return;
    jobs::Plan p;
    p.id = "@fw:" + tag; p.title = Title(tag);
    /* the archive goes when all of it is on the card, or when it is no good: stopped, it can be unpacked later */
    p.steps = { { Unpacking(), [file] { sys::UnpackFirmware(file); }, false, true, 1.6 } };
    p.end = [tag](const jobs::End &e) { if (e.ok || e.code == 406) fw::Drop(); Came(tag, e); };
    if (!jobs::Start(std::move(p))) Busy(); else list::Refresh();
}
bool g_tell = false;                          /* the user has just asked: say that the program may be closed, once that is certain */
bool Going(rel::Load l) { return l == rel::Load::Running || l == rel::Load::Waiting || l == rel::Load::Verifying; }
const char *Delete() { return T("Удалить скачанное", "Delete the download", "Download löschen", "Supprimer le téléchargement", "Eliminar la descarga", "Elimina il download"); }
/* the row of the version that is being downloaded, was stopped or did not come */
Row OnTheWay(const fw::Status &st) {
    Row r;
    r.label = st.tag; r.job = "@fw:" + st.tag;
    const bool bad = st.load == rel::Load::Failed;
    r.tone = bad ? list::Tone::Bad : list::Tone::Hot;
    r.value = bad ? T("Не скачалась", "Not downloaded", "Nicht geladen", "Échec", "No se descargó", "Non scaricato") : T("Остановлена", "Stopped", "Angehalten", "Arrêté", "Detenida", "Fermato");
    r.hint = bad ? st.why : pages::Got(st.got, st.size);
    r.act = bad ? T("Повторить", "Try again", "Erneut", "Réessayer", "Reintentar", "Riprova") : T("Продолжить", "Resume", "Fortsetzen", "Reprendre", "Continuar", "Continua");
    r.run = fw::Go; r.moreAct = Delete(); r.more = fw::Drop;
    return r;
}
void GetFirmware(const sys::Firmware &f) {
    if (const auto st = fw::Get(); Going(st.load)) {
        Bad(F(T("Сначала остановите загрузку прошивки %s", "Stop the download of firmware %s first", "Halte zuerst den Download der Firmware %s an", "Arrêtez d'abord le téléchargement du firmware %s", "Primero detén la descarga del firmware %s", "Prima ferma il download del firmware %s"), st.tag.c_str()));
        return;
    }
    if (jobs::For("@fw")) { Busy(); return; }
    if (!fw::Load(f)) { Here(f); return; }
    g_tell = true;
}
void AskFirmware(const sys::Firmware &f) {
    const std::string now = rel::Get().run.system, top = sys::SupportedSystem();
    const bool high = High(f.tag), old = !now.empty() && Num(f.tag) && Num(f.tag) < Num(now);
    std::string text;
    if (high) text = F(T("Ваша Atmosphère рассчитана на %s и ниже. На более новой прошивке консоль не загрузится: сначала обновите Ряженку.", "Your Atmosphère works with %s and lower. The console doesn't boot on a newer firmware: update Ryazhenka first.", "Dein Atmosphère läuft mit %s und älter. Mit neuerer Firmware startet die Konsole nicht: aktualisiere zuerst Ryazhenka.",
                         "Votre Atmosphère gère %s et moins. Avec un firmware plus récent la console ne démarre pas : mettez d'abord Ryazhenka à jour.", "Tu Atmosphère admite %s e inferiores. Con un firmware más nuevo la consola no arranca: actualiza antes Ryazhenka.", "La tua Atmosphère supporta fino a %s. Con un firmware più recente la console non parte: aggiorna prima Ryazhenka."), top.c_str());
    else text = T("Файлы скачаются в папку firmware на карте, потом их установит Daybreak.", "The files go to the firmware folder on the card, then Daybreak installs them.", "Die Dateien kommen in den Ordner firmware, danach installiert sie Daybreak.", "Les fichiers vont dans le dossier firmware de la carte, puis Daybreak les installe.", "Los archivos van a la carpeta firmware de la tarjeta y luego los instala Daybreak.", "I file vanno nella cartella firmware della scheda, poi li installa Daybreak.");
    if (!high && old) text += F(T(" Она ниже нынешней %s: игры и сохранения с новой версии могут не открыться.", " It is lower than the present %s: games and saves of the newer one may not open.", " Sie ist älter als %s: Spiele und Spielstände der neueren öffnen sich eventuell nicht.", " Elle est plus ancienne que %s : les jeux et sauvegardes récents peuvent ne plus s'ouvrir.", " Es anterior a %s: los juegos y partidas de la nueva quizá no se abran.", " È più vecchia di %s: giochi e salvataggi della nuova potrebbero non aprirsi."), now.c_str());
    const sys::Firmware cur = f;
    deck::Ask(high ? G::Warn : G::Download, F(T("Скачать прошивку %s?", "Download firmware %s?", "Firmware %s laden?", "Télécharger le firmware %s ?", "¿Descargar el firmware %s?", "Scaricare il firmware %s?"), f.tag.c_str()), text,
              { Cancel(), high ? T("Всё равно скачать", "Download anyway", "Trotzdem laden", "Télécharger quand même", "Descargar igualmente", "Scarica comunque") : Load() }, [cur](int i) { if (i == 1) GetFirmware(cur); }, high ? 0 : 1, high ? 1 : -1, high ? nullptr : shelf::Picture(emblem::E::Firmware));
}

/* ---- the installed games ---- */
bool g_gamesReady = false;
std::vector<sys::Game> g_games;
std::set<u64> g_with;                         /* those with codes on the card, installed or not */
void ReadWith() { const auto v = sys::GamesWithCheats(); g_with = { v.begin(), v.end() }; }
void ReadGames() { g_gamesReady = false; g_games.clear(); sys::GamesStart(); }
bool GamesCame() {
    if (g_gamesReady) return false;
    std::vector<sys::Game> v;
    if (!sys::Games(v)) return false;
    std::sort(v.begin(), v.end(), [](const sys::Game &a, const sys::Game &b) { return a.name < b.name; });
    g_games = std::move(v); g_gamesReady = true;
    ReadWith();
    return true;
}
/* each — fills the row of a game; false — this one is not shown. extra — rows after the games */
void OpenGames(const std::string &name, G icon, const std::string &note, const std::string &empty, std::function<bool(const sys::Game &, Row &)> each, std::function<void(std::vector<Row> &)> extra = nullptr) {
    ReadGames();
    list::Page p;
    p.name = name; p.icon = icon;
    p.note = [note] { return note; };
    p.poll = GamesCame;
    p.wait = [] { return !g_gamesReady; };
    p.empty = empty;
    p.fill = [each, extra] {
        std::vector<Row> o;
        if (!g_gamesReady) return o;
        for (auto &g : g_games) {
            Row r;
            r.label = g.name; r.game = g.id;
            if (each(g, r)) o.push_back(std::move(r));
        }
        if (extra) extra(o);
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
std::string Id(u64 id) { return F("%016llX", (unsigned long long)id); }

/* ---- cheats: whole databases ---- */
std::string BaseName(sys::Base b) {
    return b == sys::Base::Ours ? "NXCheatCode" : b == sys::Base::All ? T("Все коды", "All codes", "Alle Codes", "Tous les codes", "Todos los códigos", "Tutti i codici") : T("60 кадров и разрешение", "60 fps and resolution", "60 FPS und Auflösung", "60 images et résolution", "60 fps y resolución", "60 fps e risoluzione");
}
std::string BaseJob(sys::Base b) { return F("@cheats:%d", (int)b); }
constexpr sys::Base kBases[] = { sys::Base::Ours, sys::Base::All, sys::Base::Graphics };
std::vector<jobs::Step> StepsOf(sys::Base b) { return { { Loading(), [b] { sys::GetCheats(b, 0); }, true, true, 2.6 }, { Unpacking(), [b] { sys::GetCheats(b, 1); }, false, false, 1.8 } }; }
void AskBase(sys::Base b) {
    const std::string name = BaseName(b);
    deck::Ask(G::Wand, F(T("Скачать базу %s?", "Download the database %s?", "Datenbank %s laden?", "Télécharger la base %s ?", "¿Descargar la base %s?", "Scaricare l'archivio %s?"), Quoted(name).c_str()),
              T("Коды для установленных игр лягут в папку atmosphere/contents, прежние файлы с теми же именами заменятся. Игры из списка «Не трогать эти игры» останутся как есть.", "The codes for the installed games go to atmosphere/contents and replace files with the same names. Games marked in «Leave these games alone» stay as they are.",
                "Die Codes für installierte Spiele kommen nach atmosphere/contents und ersetzen gleichnamige Dateien. Spiele aus «Diese Spiele nicht ändern» bleiben unverändert.", "Les codes des jeux installés vont dans atmosphere/contents et remplacent les fichiers du même nom. Les jeux de « Ne pas toucher à ces jeux » restent tels quels.",
                "Los códigos de los juegos instalados van a atmosphere/contents y reemplazan los archivos del mismo nombre. Los juegos de «No tocar estos juegos» quedan igual.", "I codici dei giochi installati vanno in atmosphere/contents e sostituiscono i file con lo stesso nome. I giochi in «Non toccare questi giochi» restano com'erano."),
              { Cancel(), Load() }, [b, name](int i) {
                  if (i != 1) return;
                  relay::Want w;
                  w.title = T("Читы: ", "Cheats: ", "Cheats: ", "Triches : ", "Trucos: ", "Trucchi: ") + name; w.link = sys::CheatsLink(b);
                  if (sys::CheatsGames(w.games)) { Take({ w }); return; }
                  jobs::Plan p;               /* the console does not tell its games: all the codes, and only this program can do that */
                  p.id = BaseJob(b); p.title = w.title;
                  p.steps = StepsOf(b);
                  p.end = [name](const jobs::End &e) {
                      list::Refresh();
                      if (e.stopped) return;
                      if (!e.ok) { snd::Play(snd::Fail); deck::Tell(G::Warn, T("База не установилась", "The database was not installed", "Die Datenbank wurde nicht installiert", "La base n'a pas été installée", "La base no se instaló", "L'archivio non è stato installato"), e.why); return; }
                      Good(F(T("База %s на карте", "The database %s is on the card", "Datenbank %s ist auf der Karte", "La base %s est sur la carte", "La base %s está en la tarjeta", "L'archivio %s è sulla scheda"), Quoted(name).c_str()));
                  };
                  if (!jobs::Start(std::move(p))) Busy();
              }, 1, -1, shelf::Picture(emblem::E::Cheats));
}

/* ---- cheats: one game ---- */
struct Found { sys::Game game; sys::Site site; sys::CheatPage page; std::vector<char> on; std::set<std::string> have; };
std::string Bare(std::string s) {             /* «[Max Rupees]» and «Max Rupees» are the same */
    const size_t a = s.find_first_not_of("[{ "), b = s.find_last_not_of("]} ");
    return a == std::string::npos ? s : s.substr(a, b - a + 1);
}
void ReadHave(Found &f) { f.have.clear(); for (auto &c : sys::CheatFiles(f.game.id)) if (c.build == f.page.build) for (auto &n : c.names) f.have.insert(Bare(n)); }
void SaveChosen(std::shared_ptr<Found> f) {
    int n = 0;
    for (char c : f->on) n += c != 0;
    if (!n) { Bad(T("Сначала отметьте коды", "Mark some codes first", "Markiere zuerst Codes", "Cochez d'abord des codes", "Marca antes algún código", "Seleziona prima dei codici")); return; }
    auto done = [f, n] {
        std::fill(f->on.begin(), f->on.end(), 0);
        ReadHave(*f); list::Refresh();
        Good(F(T("Кодов на карте прибавилось: %d", "Codes added to the card: %d", "Codes auf die Karte gebracht: %d", "Codes ajoutés sur la carte : %d", "Códigos añadidos a la tarjeta: %d", "Codici aggiunti alla scheda: %d"), n));
    };
    if (f->site == sys::Site::CheatSlips) {
        static std::string why;
        why.clear();
        std::vector<int> ids;
        for (size_t i = 0; i < f->on.size(); i++) if (f->on[i]) ids.push_back(f->page.cheats[i].id);
        Work("@cheats", "CheatSlips", Loading(), [f, ids] { sys::FetchSlips(f->game.id, f->page.build, ids, why); }, [done] { if (why.empty()) done(); else { snd::Play(snd::Fail); deck::Tell(G::Warn, "CheatSlips", why); } }, 1.2);
        return;
    }
    bool ok = true;
    for (size_t i = 0; i < f->on.size(); i++) if (f->on[i]) ok = sys::PutCheats(f->game.id, f->page.build, f->page.cheats[i].text) && ok;
    if (ok) done(); else Bad(T("Не удалось записать на карту", "Couldn't write to the card", "Schreiben auf die Karte fehlgeschlagen", "Écriture sur la carte impossible", "No se pudo escribir en la tarjeta", "Impossibile scrivere sulla scheda"));
}
void OpenFound(std::shared_ptr<Found> f) {
    f->on.assign(f->page.cheats.size(), 0);
    ReadHave(*f);
    list::Page p;
    p.name = f->game.name; p.icon = G::Wand;
    p.note = [f] { int n = 0; for (char c : f->on) n += c != 0; return n ? F(T("Отмечено: %d", "Marked: %d", "Markiert: %d", "Cochés : %d", "Marcados: %d", "Selezionati: %d"), n) : std::string(T("Отметьте нужные коды и нажмите X", "Mark the codes you need and press X", "Markiere die gewünschten Codes und drücke X", "Cochez les codes voulus et appuyez sur X", "Marca los códigos que quieras y pulsa X", "Seleziona i codici che ti servono e premi X")); };
    p.fill = [f] {
        std::vector<Row> o;
        for (size_t i = 0; i < f->page.cheats.size(); i++) {
            Row r;
            r.label = f->page.cheats[i].name; r.mark = f->on[i];
            if (f->have.count(Bare(r.label))) r.value = T("уже на карте", "on the card", "auf der Karte", "sur la carte", "en la tarjeta", "sulla scheda");
            r.run = [f, i] { f->on[i] = !f->on[i]; };
            r.moreAct = Load(); r.more = [f] { SaveChosen(f); };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void Find(const sys::Game &g, sys::Site s) {
    auto f = std::make_shared<Found>();
    f->game = g; f->site = s;
    const deck::Page *at = deck::Shown();
    Work("@cheats:" + Id(g.id), g.name, T("Ищем коды", "Looking for codes", "Codes werden gesucht", "Recherche des codes", "Buscando códigos", "Ricerca dei codici"), [f] { f->page = sys::FindCheats(f->site, f->game.id); }, [f, at] {
        if (deck::Shown() != at) return;      /* the user has left */
        if (!f->page.cheats.empty()) { OpenFound(f); return; }
        snd::Play(snd::Fail);
        deck::Tell(G::Search, T("Кодов не нашлось", "No codes were found", "Keine Codes gefunden", "Aucun code trouvé", "No se encontraron códigos", "Nessun codice trovato"), f->page.why);
    }, 0.9);
}
void PickGame(sys::Site s) {
    OpenGames(s == sys::Site::GbaTemp ? std::string("GBAtemp") : s == sys::Site::Graphics ? BaseName(sys::Base::Graphics) : std::string("CheatSlips"), G::Wand,
              T("Для какой игры искать коды", "Which game to look for", "Für welches Spiel suchen", "Pour quel jeu chercher", "Para qué juego buscar", "Per quale gioco cercare"),
              T("Игр нет", "There are no games", "Keine Spiele", "Aucun jeu", "No hay juegos", "Nessun gioco"), [s](const sys::Game &g, Row &r) {
                  const sys::Game cur = g;
                  r.act = T("Найти коды", "Find codes", "Codes suchen", "Chercher", "Buscar códigos", "Cerca codici");
                  r.job = "@cheats:" + Id(g.id);
                  r.run = [cur, s] { Find(cur, s); };
                  return true;
              });
}
void Slips() {
    if (sys::SlipsKnown()) { PickGame(sys::Site::CheatSlips); return; }
    std::string mail, word;
    if (!sys::Type(T("Почта от cheatslips.com", "The e-mail of cheatslips.com", "E-Mail von cheatslips.com", "E-mail de cheatslips.com", "Correo de cheatslips.com", "E-mail di cheatslips.com"), mail, 64, "") || mail.empty()) return;
    if (!sys::Type(T("Пароль от cheatslips.com", "The password of cheatslips.com", "Passwort von cheatslips.com", "Mot de passe de cheatslips.com", "Contraseña de cheatslips.com", "Password di cheatslips.com"), word, 64, "", true) || word.empty()) return;
    static bool in;
    in = false;
    const deck::Page *at = deck::Shown();
    Work("@cheats", "CheatSlips", T("Входим", "Signing in", "Anmeldung", "Connexion", "Iniciando sesión", "Accesso"), [mail, word] { in = sys::SlipsLogin(mail, word); }, [at] {
        list::Refresh();
        if (!in) { Bad(T("Почта или пароль не подошли", "The e-mail or the password is wrong", "E-Mail oder Passwort stimmt nicht", "E-mail ou mot de passe incorrect", "El correo o la contraseña no valen", "E-mail o password errati")); return; }
        if (deck::Shown() == at) PickGame(sys::Site::CheatSlips);
    }, 0.8);
}

/* ---- cheats on the card ---- */
void OpenFiles(u64 id, const std::string &name) {
    list::Page p;
    p.name = name; p.icon = G::Wand;
    p.note = [id] { return Id(id); };
    p.empty = T("Читов для этой игры нет", "There are no cheats for this game", "Keine Cheats für dieses Spiel", "Aucune triche pour ce jeu", "No hay trucos para este juego", "Nessun trucco per questo gioco");
    p.fill = [id, name] {
        std::vector<Row> o;
        const auto files = sys::CheatFiles(id);
        if (files.empty()) return o;
        Row d;
        d.label = T("Убрать читы этой игры", "Remove the cheats of this game", "Cheats dieses Spiels entfernen", "Supprimer les triches de ce jeu", "Quitar los trucos de este juego", "Rimuovi i trucchi di questo gioco"); d.act = Remove();
        d.run = [id, name] {
            deck::Ask(G::Trash, F(T("Убрать читы для %s?", "Remove the cheats for %s?", "Cheats für %s entfernen?", "Supprimer les triches de %s ?", "¿Quitar los trucos de %s?", "Rimuovere i trucchi di %s?"), Quoted(name).c_str()), T("Сохранения и сама игра не изменятся.", "The saves and the game itself stay the same.", "Spielstände und Spiel bleiben unverändert.", "Les sauvegardes et le jeu ne changent pas.", "Las partidas y el juego no cambian.", "I salvataggi e il gioco non cambiano."),
                      { Cancel(), Remove() }, [id](int i) { if (i != 1) return; if (sys::DropCheats(id)) Good(T("Читы убраны", "The cheats are removed", "Cheats entfernt", "Triches supprimées", "Trucos quitados", "Trucchi rimossi")); else Bad(T("Не удалось удалить", "Couldn't delete", "Löschen fehlgeschlagen", "Suppression impossible", "No se pudo borrar", "Impossibile eliminare")); ReadWith(); list::Refresh(); }, 0, 1);
        };
        o.push_back(std::move(d));
        for (auto &f : files) {
            Head(o, F(T("Сборка %s", "Build %s", "Build %s", "Version %s", "Versión %s", "Build %s"), f.build.c_str()));
            const std::string build = f.build;
            for (auto &n : f.names) {
                Row r;
                r.label = Bare(n);
                r.moreAct = T("Убрать сборку", "Remove the build", "Build entfernen", "Supprimer la version", "Quitar la versión", "Rimuovi la build");
                r.more = [id, build] { if (sys::DropCheatFile(id, build)) Good(F(T("Файл %s убран", "The file %s is removed", "Datei %s entfernt", "Fichier %s supprimé", "Archivo %s quitado", "File %s rimosso"), (build + ".txt").c_str())); ReadWith(); list::Refresh(); };
                o.push_back(std::move(r));
            }
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenInstalled() {
    OpenGames(T("Установленные читы", "Installed cheats", "Installierte Cheats", "Triches installées", "Trucos instalados", "Trucchi installati"), G::Wand, T("Коды, которые лежат на карте", "The codes on the card", "Codes auf der Karte", "Les codes présents sur la carte", "Los códigos de la tarjeta", "I codici sulla scheda"),
              T("Читов на карте нет", "There are no cheats on the card", "Keine Cheats auf der Karte", "Aucune triche sur la carte", "No hay trucos en la tarjeta", "Nessun trucco sulla scheda"), [](const sys::Game &g, Row &r) {
                  if (!g_with.count(g.id)) return false;
                  const sys::Game cur = g;
                  r.act = T("Посмотреть", "Look", "Ansehen", "Voir", "Ver", "Guarda"); r.goes = true;
                  r.run = [cur] { OpenFiles(cur.id, cur.name); };
                  return true;
              }, [](std::vector<Row> &o) {
                  std::set<u64> rest = g_with;
                  for (auto &g : g_games) rest.erase(g.id);
                  if (rest.empty()) return;
                  Head(o, T("Игры не установлены", "The games are not installed", "Spiele nicht installiert", "Jeux non installés", "Juegos no instalados", "Giochi non installati"));
                  int n = 0;
                  for (u64 id : rest) {
                      if (++n > 200) break;   /* a whole database has thousands of them */
                      Row r; r.goes = true; r.label = Id(id); r.act = T("Посмотреть", "Look", "Ansehen", "Voir", "Ver", "Guarda");
                      r.run = [id] { OpenFiles(id, Id(id)); };
                      o.push_back(std::move(r));
                  }
              });
}
void OpenSkipped() {
    OpenGames(T("Не трогать эти игры", "Leave these games alone", "Diese Spiele nicht ändern", "Ne pas toucher à ces jeux", "No tocar estos juegos", "Non toccare questi giochi"), G::Hide, T("Выключенные не получают коды из общих баз", "The ones turned off get no codes from the databases", "Ausgeschaltete erhalten keine Codes aus den Datenbanken", "Les jeux désactivés ne reçoivent pas de codes", "Los desactivados no reciben códigos de las bases", "Quelli disattivati non ricevono codici dagli archivi"),
              T("Игр нет", "There are no games", "Keine Spiele", "Aucun jeu", "No hay juegos", "Nessun gioco"), [](const sys::Game &g, Row &r) {
                  const auto skip = sys::Skipped();
                  const u64 id = g.id;
                  const bool off = std::find(skip.begin(), skip.end(), id) != skip.end();
                  r.toggle = off ? 0 : 1;
                  r.run = [id, off] { auto v = sys::Skipped(); v.erase(std::remove(v.begin(), v.end(), id), v.end()); if (!off) v.push_back(id); sys::SetSkipped(v); };
                  r.moreAct = T("Выключить все", "Turn all off", "Alle aus", "Tout désactiver", "Desactivar todos", "Disattiva tutti"); r.more = [] { std::vector<u64> v; for (auto &q : g_games) v.push_back(q.id); sys::SetSkipped(v); };
                  r.otherAct = T("Включить все", "Turn all on", "Alle an", "Tout activer", "Activar todos", "Attiva tutti"); r.other = [] { sys::SetSkipped({}); };
                  return true;
              });
}
void AskDrop(bool orphans) {
    deck::Ask(G::Trash, orphans ? T("Убрать читы удалённых игр?", "Remove the cheats of deleted games?", "Cheats gelöschter Spiele entfernen?", "Supprimer les triches des jeux désinstallés ?", "¿Quitar los trucos de juegos borrados?", "Rimuovere i trucchi dei giochi eliminati?") : T("Убрать все читы?", "Remove all cheats?", "Alle Cheats entfernen?", "Supprimer toutes les triches ?", "¿Quitar todos los trucos?", "Rimuovere tutti i trucchi?"),
              orphans ? T("Останутся только коды игр, которые сейчас установлены.", "Only the codes of the installed games stay.", "Es bleiben nur Codes installierter Spiele.", "Seuls les codes des jeux installés restent.", "Solo quedan los códigos de los juegos instalados.", "Restano solo i codici dei giochi installati.") : T("Удалятся коды всех игр, кроме отмеченных в «Не трогать эти игры». Модули и патчи останутся.", "The codes of all games are deleted except those in «Leave these games alone». Modules and patches stay.", "Codes aller Spiele werden gelöscht, außer in «Diese Spiele nicht ändern». Module und Patches bleiben.",
                    "Les codes de tous les jeux sont supprimés sauf « Ne pas toucher à ces jeux ». Les modules et patchs restent.", "Se borran los códigos de todos los juegos salvo «No tocar estos juegos». Los módulos y parches quedan.", "I codici di tutti i giochi vengono eliminati tranne «Non toccare questi giochi». Moduli e patch restano."),
              { Cancel(), Remove() }, [orphans](int i) {
                  if (i == 1) Work(orphans ? "@cheats:drop1" : "@cheats:drop0", T("Уборка читов", "Removing cheats", "Cheats werden entfernt", "Suppression des triches", "Quitando trucos", "Rimozione dei trucchi"), T("Удаляем", "Deleting", "Wird gelöscht", "Suppression", "Borrando", "Eliminazione"), [orphans] { sys::DropAllCheats(orphans); }, nullptr, 1.0, true);
              }, 0, 1);
}

}  // namespace

std::string CheatsJob(const std::string &link) { for (sys::Base b : kBases) if (sys::CheatsLink(b) == link) return BaseJob(b); return ""; }
void CheatsDone(const std::string &link) { for (sys::Base b : kBases) if (sys::CheatsLink(b) == link) sys::CheatsCame(b); sys::GamesStart(); list::Refresh(); }
bool CheatsHere(const relay::Want &w, std::function<void(const jobs::End &)> end) {
    for (sys::Base b : kBases) {
        if (sys::CheatsLink(b) != w.link) continue;
        jobs::Plan p;
        p.id = BaseJob(b); p.title = w.title; p.steps = StepsOf(b);
        p.end = [end = std::move(end)](const jobs::End &e) { list::Refresh(); end(e); };
        return jobs::Start(std::move(p));
    }
    return false;
}

/* the download of the HOME menu is shown like the other works; while the program is open, the rest is done as soon as it is there */
void Turn() {
    Serve();
    static u32 gen = 0, changes = 0;
    static bool unpack = false;
    if (gen != fw::Generation()) {
        gen = fw::Generation();
        const fw::Status st = fw::Get();
        jobs::State j;
        if (Going(st.load)) {
            const bool check = st.load == rel::Load::Verifying, wait = st.load == rel::Load::Waiting;
            j.on = true; j.id = "@fw:" + st.tag; j.title = Title(st.tag); j.stop = !check;
            j.step = wait ? st.why : check ? T("Проверяем архив", "Checking the archive", "Archiv wird geprüft", "Vérification de l'archive", "Comprobando el archivo", "Controllo dell'archivio") : Loading();
            if (!check) j.part = st.size ? (float)((double)st.got / (double)st.size) : 0.f;
            if (!check && !wait) { j.got = st.got; j.all = st.size; j.rate = st.rate; }
        }
        jobs::Side(j, fw::Pause);
        if (g_tell && (st.home || st.here)) {
            g_tell = false;
            if (Going(st.load)) deck::Say(G::Download, st.home ? T("Можно выйти или играть: загрузка не прервётся", "You can leave or play: the download goes on", "Beenden oder spielen geht: Der Download läuft weiter", "Vous pouvez quitter ou jouer : ça continue", "Puedes salir o jugar: la descarga continúa", "Puoi uscire o giocare: il download continua") : pages::LeaveLater());
        }
        if (changes != fw::Changes()) {
            changes = fw::Changes();
            list::Refresh();
            unpack = st.load == rel::Load::Ready && st.seen;
            if (st.load == rel::Load::Failed && st.seen) { snd::Play(snd::Fail); deck::Say(G::Warn, Title(st.tag) + ". " + st.why); }
        }
    }
    if (unpack && !jobs::Now().on) { unpack = false; Unpack(); }
}

/* what the rows of a firmware do that is on the card already: whole — as an archive, else unpacked */
void OnCard(Row &r, bool whole) {
    r.act = whole ? T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa")
                  : T("Открыть Daybreak", "Open Daybreak", "Daybreak öffnen", "Ouvrir Daybreak", "Abrir Daybreak", "Apri Daybreak");
    r.goes = true;
    if (whole) { r.run = Unpack; r.moreAct = Delete(); r.more = fw::Drop; } else r.run = RunDaybreak;
}
void OpenFirmware() {
    g_fwReady = false; g_fw.clear();
    sys::FirmwareStart();
    list::Page p;
    p.name = T("Системная прошивка", "System firmware", "System-Firmware", "Firmware du système", "Firmware del sistema", "Firmware di sistema");
    p.icon = G::Download;
    p.note = [] {
        const std::string now = rel::Get().run.system;
        return now.empty() ? std::string() : F(T("Сейчас установлена %s", "%s is installed now", "Jetzt installiert: %s", "Version actuelle : %s", "Ahora está instalada %s", "Ora è installata la %s"), now.c_str());
    };
    p.poll = [] { if (g_fwReady) return false; std::vector<sys::Firmware> v; if (!sys::FirmwareList(v)) return false; g_fw = std::move(v); g_fwReady = true; return true; };
    p.wait = [] { return !g_fwReady; };
    p.empty = T("Список не загрузился", "The list did not load", "Die Liste wurde nicht geladen", "La liste n'a pas été chargée", "La lista no se cargó", "L'elenco non è stato caricato");
    p.emptyText = T("GitHub не ответил. Проверьте интернет и попробуйте ещё раз.", "GitHub did not answer. Check the internet and try again.", "GitHub antwortet nicht. Prüfe das Internet und versuche es erneut.", "GitHub ne répond pas. Vérifiez Internet et réessayez.", "GitHub no responde. Comprueba internet e inténtalo de nuevo.", "GitHub non risponde. Controlla internet e riprova.");
    p.retry = [] { g_fwReady = false; sys::FirmwareStart(); };
    p.fill = [] {
        std::vector<Row> o;
        const std::string now = rel::Get().run.system;
        const fw::Status st = fw::Get();
        std::string laid;                     /* unpacked and not installed yet; empty — there is none, or which one is not known */
        if (jobs::For("@fw")) {}              /* on its way to the folder: its row below shows it */
        else if (st.load == rel::Load::Ready) {
            Row r;
            r.label = F(T("Установить %s", "Install %s", "%s installieren", "Installer %s", "Instalar %s", "Installa %s"), st.tag.c_str());
            r.hint = T("Архив загружен: он распакуется, потом откроется Daybreak", "The archive is downloaded: it is unpacked, then Daybreak opens", "Das Archiv ist geladen: Es wird entpackt, dann öffnet sich Daybreak", "L'archive est téléchargée : elle est extraite, puis Daybreak s'ouvre", "El archivo está descargado: se extrae y se abre Daybreak", "L'archivio è scaricato: viene estratto, poi si apre Daybreak");
            OnCard(r, true);
            o.push_back(std::move(r));
        } else if (sys::FirmwareReady(laid) && (laid.empty() || laid != now)) {
            Row r;
            r.label = laid.empty() ? std::string(T("Установить скачанную прошивку", "Install the downloaded firmware", "Geladene Firmware installieren", "Installer le firmware téléchargé", "Instalar el firmware descargado", "Installa il firmware scaricato")) : F(T("Установить %s", "Install %s", "%s installieren", "Installer %s", "Instalar %s", "Installa %s"), laid.c_str());
            r.hint = T("Файлы уже на карте, откроется Daybreak", "The files are on the card, Daybreak opens", "Die Dateien sind auf der Karte, Daybreak öffnet sich", "Les fichiers sont sur la carte, Daybreak s'ouvre", "Los archivos están en la tarjeta, se abre Daybreak", "I file sono sulla scheda, si apre Daybreak");
            OnCard(r, false);
            o.push_back(std::move(r));
        } else laid.clear();
        bool there = false;                   /* the one that is on the way has a row even when the list did not come */
        for (auto &f : g_fw) there |= f.tag == st.tag;
        if (!there && st.load != rel::Load::None && st.load != rel::Load::Ready) o.push_back(OnTheWay(st));
        if (g_fwReady && g_fw.empty() && !o.empty()) {
            Row r;
            r.label = T("Список не загрузился", "The list did not load", "Die Liste wurde nicht geladen", "La liste n'a pas été chargée", "La lista no se cargó", "L'elenco non è stato caricato");
            r.hint = T("Проверьте интернет и попробуйте ещё раз", "Check the internet and try again", "Prüfe das Internet und versuche es erneut", "Vérifiez Internet et réessayez", "Comprueba internet e inténtalo de nuevo", "Controlla internet e riprova");
            r.act = T("Повторить", "Try again", "Erneut", "Réessayer", "Reintentar", "Riprova"); r.run = [] { g_fwReady = false; sys::FirmwareStart(); };
            o.push_back(std::move(r));
        }
        if (!o.empty() && !g_fw.empty()) Head(o, T("Скачать", "Download", "Laden", "Télécharger", "Descargar", "Scarica"));
        for (auto &f : g_fw) {
            if (f.tag == st.tag && (Going(st.load) || st.load == rel::Load::Paused || st.load == rel::Load::Failed)) { o.push_back(OnTheWay(st)); continue; }
            Row r;
            const sys::Firmware cur = f;
            const bool same = f.tag == now, high = High(f.tag);
            r.label = f.tag; r.job = "@fw:" + f.tag; r.tone = same ? list::Tone::Hot : list::Tone::Fact;
            if (f.at) r.hint = Date(f.at, true);
            if (f.bytes) r.hint += (r.hint.empty() ? "" : " · ") + Size(f.bytes);
            r.value = same ? T("Установлена", "Installed", "Installiert", "Installée", "Instalada", "Installata") : high ? T("Нужна новая Atmosphère", "Needs a newer Atmosphère", "Braucht neueres Atmosphère", "Nécessite une Atmosphère récente", "Necesita una Atmosphère nueva", "Serve una Atmosphère più recente") : "";
            r.act = Load();
            r.run = [cur] { AskFirmware(cur); };
            if (const bool whole = f.tag == st.tag && st.load == rel::Load::Ready; whole || f.tag == laid) {        /* not a second time */
                if (high) r.hint += (r.hint.empty() ? "" : " · ") + r.value;
                r.value = T("Загружена", "Downloaded", "Geladen", "Téléchargée", "Descargada", "Scaricata"); r.tone = list::Tone::Hot;
                if (!whole) { r.moreAct = T("Загрузить заново", "Download again", "Erneut laden", "Retélécharger", "Descargar de nuevo", "Scarica di nuovo"); r.more = r.run; }
                OnCard(r, whole);
            }
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}

void OpenCheats() {
    list::Page p;
    p.name = T("Читы для игр", "Cheats for games", "Cheats für Spiele", "Triches pour les jeux", "Trucos para juegos", "Trucchi per i giochi");
    p.icon = G::Wand;
    p.note = [] { return std::string(T("Включаются в самой игре, через EdiZon", "They are turned on in the game, with EdiZon", "Eingeschaltet werden sie im Spiel, mit EdiZon", "Ils s'activent en jeu, avec EdiZon", "Se activan en el juego, con EdiZon", "Si attivano nel gioco, con EdiZon")); };
    p.fill = [] {
        std::vector<Row> o;
        const char *open = T("Открыть", "Open", "Öffnen", "Ouvrir", "Abrir", "Apri");
        auto row = [&](const std::string &name, const std::string &hint, const char *act, std::function<void()> run, const std::string &value = "", const std::string &job = "") {
            Row r; r.label = name; r.hint = hint; r.act = act; r.goes = act == open; r.run = std::move(run); r.value = value; r.job = job; o.push_back(std::move(r));
        };
        Head(o, T("Для всех игр сразу", "For all games at once", "Für alle Spiele zugleich", "Pour tous les jeux à la fois", "Para todos los juegos a la vez", "Per tutti i giochi insieme"));
        row("NXCheatCode", T("Обновляется каждый день, есть коды для свежих игр", "Updated every day, has codes for recent games", "Wird täglich aktualisiert, mit Codes für neue Spiele", "Mise à jour chaque jour, avec des codes pour les jeux récents", "Se actualiza cada día, con códigos de juegos recientes", "Aggiornato ogni giorno, con codici per i giochi recenti"), Load(), [] { AskBase(sys::Base::Ours); }, "", BaseJob(sys::Base::Ours));
        const std::string when = sys::CheatsWhen();
        row(BaseName(sys::Base::All), T("Большой сборник кодов с форума GBAtemp", "A large collection of codes from the GBAtemp forum", "Große Codesammlung aus dem GBAtemp-Forum", "Grande collection de codes du forum GBAtemp", "Gran colección de códigos del foro GBAtemp", "Grande raccolta di codici dal forum GBAtemp"), Load(), [] { AskBase(sys::Base::All); },
            when.empty() ? "" : F(T("на карте с %s", "on the card since %s", "auf der Karte seit %s", "sur la carte depuis %s", "en la tarjeta desde %s", "sulla scheda dal %s"), when.c_str()), BaseJob(sys::Base::All));
        row(BaseName(sys::Base::Graphics), T("Снимают предел кадров и поднимают разрешение", "Remove the frame limit and raise the resolution", "Heben das Bildlimit auf und erhöhen die Auflösung", "Retirent la limite d'images et augmentent la résolution", "Quitan el límite de fotogramas y suben la resolución", "Tolgono il limite di fotogrammi e alzano la risoluzione"), Load(), [] { AskBase(sys::Base::Graphics); }, "", BaseJob(sys::Base::Graphics));
        Head(o, T("Для одной игры", "For a single game", "Für ein einzelnes Spiel", "Pour un seul jeu", "Para un solo juego", "Per un solo gioco"));
        row("GBAtemp", T("Найти коды для игры и взять только нужные", "Find the codes of a game and take only what you need", "Codes eines Spiels finden und nur die nötigen nehmen", "Trouver les codes d'un jeu et ne prendre que l'utile", "Buscar los códigos de un juego y tomar solo los necesarios", "Trova i codici di un gioco e prendi solo quelli utili"), open, [] { PickGame(sys::Site::GbaTemp); });
        row(BaseName(sys::Base::Graphics), T("Кадры и разрешение для выбранной игры", "Frames and resolution of the chosen game", "Bildrate und Auflösung für das gewählte Spiel", "Images et résolution du jeu choisi", "Fotogramas y resolución del juego elegido", "Fotogrammi e risoluzione del gioco scelto"), open, [] { PickGame(sys::Site::Graphics); });
        row("CheatSlips", T("Нужна учётная запись на cheatslips.com", "Needs an account on cheatslips.com", "Braucht ein Konto auf cheatslips.com", "Nécessite un compte sur cheatslips.com", "Necesita una cuenta en cheatslips.com", "Serve un account su cheatslips.com"), open, Slips, sys::SlipsKnown() ? T("вход выполнен", "signed in", "angemeldet", "connecté", "sesión iniciada", "accesso eseguito") : "");
        if (sys::SlipsKnown()) { o.back().otherAct = T("Выйти", "Sign out", "Abmelden", "Se déconnecter", "Cerrar sesión", "Esci"); o.back().other = [] { sys::SlipsForget(); }; }
        Head(o, T("На карте", "On the card", "Auf der Karte", "Sur la carte", "En la tarjeta", "Sulla scheda"));
        const size_t skip = sys::Skipped().size();
        row(T("Установленные читы", "Installed cheats", "Installierte Cheats", "Triches installées", "Trucos instalados", "Trucchi installati"), T("Посмотреть коды по играм и убрать лишние", "Look at the codes by game and remove what is not needed", "Codes nach Spielen ansehen und Überflüssiges entfernen", "Voir les codes par jeu et retirer l'inutile", "Ver los códigos por juego y quitar lo que sobra", "Guarda i codici per gioco e togli quelli inutili"), open, OpenInstalled);
        row(T("Не трогать эти игры", "Leave these games alone", "Diese Spiele nicht ändern", "Ne pas toucher à ces jeux", "No tocar estos juegos", "Non toccare questi giochi"), T("Общие базы их пропустят", "The databases skip them", "Die Datenbanken überspringen sie", "Les bases les ignorent", "Las bases los omiten", "Gli archivi li saltano"), open, OpenSkipped, skip ? F("%d", (int)skip) : "");
        row(T("Убрать читы удалённых игр", "Remove cheats of deleted games", "Cheats gelöschter Spiele entfernen", "Supprimer les triches des jeux désinstallés", "Quitar trucos de juegos borrados", "Rimuovi i trucchi dei giochi eliminati"), T("Общие базы кладут коды и для игр, которых у вас нет", "The databases bring codes for games you don't have", "Die Datenbanken bringen Codes für Spiele, die du nicht hast", "Les bases ajoutent des codes pour des jeux absents", "Las bases traen códigos de juegos que no tienes", "Gli archivi portano codici di giochi che non hai"), Remove(), [] { AskDrop(true); }, "", "@cheats:drop1");
        row(T("Убрать все читы", "Remove all cheats", "Alle Cheats entfernen", "Supprimer toutes les triches", "Quitar todos los trucos", "Rimuovi tutti i trucchi"), T("Останутся только коды игр из списка «Не трогать эти игры»", "Only the codes of «Leave these games alone» stay", "Nur die Codes aus «Diese Spiele nicht ändern» bleiben", "Seuls restent les codes de « Ne pas toucher à ces jeux »", "Solo quedan los códigos de «No tocar estos juegos»", "Restano solo i codici di «Non toccare questi giochi»"), Remove(), [] { AskDrop(false); }, "", "@cheats:drop0");
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}

void OpenOutdated() {
    static std::vector<sys::Outdated> found;
    static bool ready, asked, silent;
    found.clear(); ready = asked = silent = false;
    ReadGames();
    list::Page p;
    p.name = T("Обновления игр", "Game updates", "Spiel-Updates", "Mises à jour des jeux", "Actualizaciones de juegos", "Aggiornamenti dei giochi");
    p.icon = G::Clock;
    p.note = [] { return std::string(T("Обновить можно в меню игры на главном экране", "Update them in the menu of the game on the HOME screen", "Aktualisieren im Menü des Spiels auf dem HOME-Bildschirm", "À mettre à jour dans le menu du jeu sur l'écran HOME", "Se actualizan en el menú del juego en el menú HOME", "Si aggiornano dal menu del gioco nella schermata HOME")); };
    p.wait = [] { return !ready; };
    p.poll = [] {
        if (!asked && (g_gamesReady || GamesCame())) {
            asked = true;
            static std::vector<sys::Outdated> got;
            static bool ok;
            got.clear(); ok = false;
            const auto games = g_games;
            if (!Work("@old", T("Обновления игр", "Game updates", "Spiel-Updates", "Mises à jour des jeux", "Actualizaciones de juegos", "Aggiornamenti dei giochi"), T("Сверяем версии", "Comparing versions", "Versionen werden verglichen", "Comparaison des versions", "Comparando versiones", "Confronto delle versioni"),
                      [games] { ok = sys::OutdatedGames(games, got); }, [] { found = got; silent = !ok; ready = true; list::Refresh(); }, 0.8)) { silent = true; ready = true; return true; }
        }
        return false;
    };
    p.empty = T("Все игры обновлены", "All games are up to date", "Alle Spiele sind aktuell", "Tous les jeux sont à jour", "Todos los juegos están al día", "Tutti i giochi sono aggiornati");
    p.fill = [] {
        std::vector<Row> o;
        if (ready && silent) {
            Row r; r.label = T("Список версий не загрузился", "The list of versions did not load", "Versionsliste nicht geladen", "La liste des versions n'a pas été chargée", "La lista de versiones no se cargó", "L'elenco delle versioni non è stato caricato");
            r.hint = T("Проверьте интернет и попробуйте ещё раз", "Check the internet and try again", "Prüfe das Internet und versuche es erneut", "Vérifiez Internet et réessayez", "Comprueba internet e inténtalo de nuevo", "Controlla internet e riprova");
            r.act = T("Повторить", "Try again", "Erneut", "Réessayer", "Reintentar", "Riprova"); r.run = [] { ready = asked = silent = false; };
            o.push_back(std::move(r));
        }
        for (auto &g : found) {
            Row r; r.game = g.id; r.label = g.name;
            r.value = F("v%u → v%u", g.have >> 16, g.latest >> 16);
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}

}
