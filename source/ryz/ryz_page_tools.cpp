/*
 * Ryazhenka Updater — the tab «Tools» and its pages (see tools.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "tools.hpp"
#include "app.hpp"
#include "fw.hpp"
#include "jobs.hpp"
#include "list.hpp"
#include "notes.hpp"
#include "pack.hpp"
#include "pad_pict.hpp"
#include "pages.hpp"
#include "parts.hpp"
#include "rel.hpp"
#include "shelf.hpp"
#include "snd.hpp"
#include "status.hpp"
#include "sys.hpp"
#include "ryazhenka_config.hpp"
#include <algorithm>
#include <map>

namespace tools {
using namespace kit;
using shelf::Button;
using emblem::E;
using shelf::Item;
using pages::Work;
namespace {

enum { B_Do = 1, B_Notes };
u32 g_gen = 1;
std::string g_new;                            /* a newer version of the program */

const char *Done() { return T("Готово", "Done", "Fertig", "Terminé", "Listo", "Fatto"); }
void Say(const std::string &s, bool ok = true) { deck::Say(ok ? G::Check : G::Warn, s); if (!ok) snd::Play(snd::Bad); }
/* ---- the program itself ---- */
void InstallSelf() {
    jobs::Plan p;
    p.id = "@self"; p.title = "Ryazhenka Updater " + g_new;
    p.steps = { { T("Скачиваем", "Downloading", "Wird geladen", "Téléchargement", "Descargando", "Scaricamento"), [] { sys::InstallSelf(0); }, true, true, 2.4 },
                { T("Распаковываем", "Unpacking", "Wird entpackt", "Extraction", "Extrayendo", "Estrazione"), [] { sys::InstallSelf(1); }, false, false, 0.8 } };
    p.end = [](const jobs::End &e) {
        if (e.stopped) return;
        if (!e.ok) { snd::Play(snd::Fail); deck::Tell(G::Warn, T("Обновить программу не удалось", "The program was not updated", "Programm-Update fehlgeschlagen", "La mise à jour du programme a échoué", "No se pudo actualizar el programa", "Aggiornamento del programma non riuscito"), e.why); return; }
        snd::Play(snd::Done);
        deck::Ask(G::Check, T("Программа обновлена", "The program is updated", "Das Programm ist aktualisiert", "Le programme est à jour", "El programa está actualizado", "Il programma è aggiornato"),
                  T("Новая версия откроется после перезапуска.", "The new version opens after a restart of the program.", "Die neue Version öffnet sich nach einem Neustart des Programms.", "La nouvelle version s'ouvrira au redémarrage du programme.", "La nueva versión se abrirá al reiniciar el programa.", "La nuova versione si aprirà al riavvio del programma."),
                  { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Перезапустить", "Restart", "Neu starten", "Relancer", "Reiniciar", "Riavvia") }, [](int i) { if (i == 1) { sys::Relaunch(); app::Leave(); } }, 1);
    };
    if (!jobs::Start(std::move(p))) snd::Play(snd::Bad);
}
void CheckSelf() {
    if (!g_new.empty()) { InstallSelf(); return; }
    static std::string answer;
    Work("@self", "Ryazhenka Updater", T("Проверяем версию", "Checking the version", "Version wird geprüft", "Vérification de la version", "Comprobando la versión", "Controllo della versione"), [] { answer = sys::LatestVersion(); }, [] {
        if (answer.empty()) { Say(T("GitHub не ответил, попробуйте позже", "GitHub did not answer, try later", "GitHub antwortet nicht, versuche es später", "GitHub ne répond pas, réessayez plus tard", "GitHub no responde, inténtalo más tarde", "GitHub non risponde, riprova più tardi"), false); return; }
        if (!sys::Newer(answer, sys::Version())) { snd::Play(snd::Done); Say(F(T("У вас последняя версия — %s", "You have the latest version, %s", "Du hast die neueste Version, %s", "Vous avez la dernière version, %s", "Tienes la última versión, %s", "Hai l'ultima versione, %s"), sys::Version().c_str())); return; }
        g_new = answer; g_gen++;
        deck::Ask(G::Refresh, F(T("Вышла версия %s", "Version %s is out", "Version %s ist da", "La version %s est sortie", "Ha salido la versión %s", "È uscita la versione %s"), g_new.c_str()),
                  F(T("Сейчас у вас %s. Обновление займёт меньше минуты.", "You have %s now. The update takes less than a minute.", "Du hast jetzt %s. Das Update dauert weniger als eine Minute.", "Vous avez %s. La mise à jour prend moins d'une minute.", "Ahora tienes %s. La actualización tarda menos de un minuto.", "Ora hai %s. L'aggiornamento richiede meno di un minuto."), sys::Version().c_str()),
                  { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Обновить", "Update", "Aktualisieren", "Mettre à jour", "Actualizar", "Aggiorna") }, [](int i) { if (i == 1) InstallSelf(); }, 1, -1, shelf::Picture(E::Letter));
    }, 0.8);
}

/* ---- small actions ---- */
void Web(const std::string &url) {
    if (sys::Browser(url)) return;
    snd::Play(snd::Bad);
    deck::Tell(G::Warn, T("Браузер не открылся", "The browser did not open", "Der Browser ließ sich nicht öffnen", "Le navigateur ne s'est pas ouvert", "El navegador no se abrió", "Il browser non si è aperto"),
               sys::Applet() ? T("Из альбома консоль его не запускает. Откройте программу, удерживая R при запуске любой игры.", "The console doesn't start it from the album. Open the program by holding R while starting any game.", "Aus dem Album startet die Konsole ihn nicht. Öffne das Programm, indem du beim Start eines Spiels R hältst.",
                                 "La console ne le lance pas depuis l'album. Ouvrez le programme en maintenant R au lancement d'un jeu.", "La consola no lo abre desde el álbum. Abre el programa manteniendo R al iniciar un juego.", "La console non lo apre dall'album. Apri il programma tenendo premuto R all'avvio di un gioco.")
                             : T("Проверьте подключение к интернету.", "Check the internet connection.", "Prüfe die Internetverbindung.", "Vérifiez la connexion Internet.", "Comprueba la conexión a internet.", "Controlla la connessione a internet."));
}
void Browse() {
    std::string url = "https://";
    if (!sys::Type(T("Адрес страницы", "Address of the page", "Adresse der Seite", "Adresse de la page", "Dirección de la página", "Indirizzo della pagina"), url, 256, "https://")) return;
    if (url.size() < 9) return;
    Web(url);
}
void Copy() {
    static std::string text;
    static bool ok;
    static std::string title;
    title = T("Копирование по списку", "Copying by the list", "Kopieren nach Liste", "Copie selon la liste", "Copia según la lista", "Copia secondo l'elenco");
    Work("copy", title, T("Копируем файлы", "Copying files", "Dateien werden kopiert", "Copie des fichiers", "Copiando archivos", "Copia dei file"), [] { text = sys::CopyByList(ok); }, [] { snd::Play(ok ? snd::Done : snd::Fail); deck::Tell(ok ? G::Check : G::Warn, title, text); }, 0.6, true);
}
void Sweep() {
    const u64 n = sys::Litter();
    if (!n) { Say(T("Убирать нечего: лишних загрузок нет", "Nothing to clean: there are no leftover downloads", "Nichts zu entfernen: keine alten Downloads", "Rien à nettoyer : aucun téléchargement oublié", "Nada que limpiar: no hay descargas sobrantes", "Niente da pulire: nessun download rimasto")); return; }
    deck::Ask(G::Broom, T("Убрать старые загрузки?", "Remove old downloads?", "Alte Downloads entfernen?", "Supprimer les anciens téléchargements ?", "¿Quitar las descargas antiguas?", "Rimuovere i vecchi download?"),
              F(T("Освободится %s. Удалятся только архивы, которые скачала эта программа, и распакованная прошивка.", "Frees %s. Only the archives this program downloaded and the unpacked firmware are deleted.", "Gibt %s frei. Gelöscht werden nur Archive dieses Programms und die entpackte Firmware.",
                  "Libère %s. Seules les archives de ce programme et le firmware extrait sont supprimés.", "Libera %s. Solo se borran los archivos de este programa y el firmware extraído.", "Libera %s. Vengono eliminati solo gli archivi di questo programma e il firmware estratto."), Size(n).c_str()),
              { Cancel(), T("Убрать", "Remove", "Entfernen", "Supprimer", "Quitar", "Rimuovi") }, [](int i) {
                  if (i == 1) Work("sweep", T("Старые загрузки", "Old downloads", "Alte Downloads", "Anciens téléchargements", "Descargas antiguas", "Vecchi download"), T("Удаляем файлы", "Deleting files", "Dateien werden gelöscht", "Suppression des fichiers", "Borrando archivos", "Eliminazione dei file"), [] { sys::Sweep(); }, [] { rel::Cancel(); fw::Drop(); snd::Play(snd::Done); Say(Done()); }, 0.6, true);
              }, 1, -1, shelf::Picture(E::Sweep));
}

/* ---- the shelf ---- */
class ToolsModel final : public shelf::Model {
public:
    std::string Name() override { return T("Инструменты", "Tools", "Werkzeuge", "Outils", "Herramientas", "Strumenti"); }
    void Start() override { sys::ModulesRead(); }       /* the first card: ready by the time it is opened */
    G Icon() override { return G::Wrench; }
    u32 Generation() override { return g_gen; }
    int Count() override { return g_new.empty() ? 0 : 1; }
    std::vector<std::string> Groups() override {
        return { T("Обслуживание", "Maintenance", "Wartung", "Entretien", "Mantenimiento", "Manutenzione"), T("Консоль", "Console", "Konsole", "Console", "Consola", "Console"), T("Программа", "Program", "Programm", "Programme", "Programa", "Programma") };
    }
    std::vector<Item> Items() override {
        std::vector<Item> o;
        auto add = [&](const char *id, int group, G icon, emblem::E pict, const std::string &title, const std::string &sub, const char *hide = nullptr) {
            if (hide && sys::Hidden(hide)) return;
            Item i; i.id = id; i.chips = shelf::In(group); i.icon = icon; i.pict = pict; i.title = title; i.sub = sub;
            o.push_back(std::move(i));
        };
        add("modules", 0, G::Puzzle, E::Modules, T("Модули", "Modules", "Module", "Modules", "Módulos", "Moduli"), T("Что запускается вместе с консолью", "What starts with the console", "Was mit der Konsole startet", "Ce qui démarre avec la console", "Lo que arranca con la consola", "Cosa parte con la console"));
        add("backups", 0, G::Copy, E::Backups, T("Копии прошивки", "Firmware copies", "Firmware-Kopien", "Copies du firmware", "Copias del firmware", "Copie del firmware"), T("Вернуть папку atmosphere из копии", "Bring back the atmosphere folder", "Ordner atmosphere zurückholen", "Rétablir le dossier atmosphere", "Recuperar la carpeta atmosphere", "Ripristina la cartella atmosphere"));
        add("health", 0, G::Pulse, E::Health, T("Диагностика", "Diagnostics", "Diagnose", "Diagnostic", "Diagnóstico", "Diagnostica"), T("Связь с серверами, журнал и отчёт", "Servers, the log and a report", "Server, Protokoll und Bericht", "Serveurs, journal et rapport", "Servidores, registro e informe", "Server, registro e rapporto"));
        add("sweep", 0, G::Broom, E::Sweep, T("Очистка загрузок", "Clean downloads", "Downloads aufräumen", "Nettoyage", "Limpiar descargas", "Pulisci i download"), T("Убрать архивы, которые уже не нужны", "Remove archives that are not needed any more", "Nicht mehr benötigte Archive entfernen", "Supprimer les archives inutiles", "Quitar archivos que ya no hacen falta", "Rimuovi gli archivi non più necessari"), "cleanup");
        add("old", 0, G::Clock, E::Games, T("Обновления игр", "Game updates", "Spiel-Updates", "Mises à jour des jeux", "Actualizaciones de juegos", "Aggiornamenti dei giochi"), T("Для каких игр вышла новая версия", "Which games have a newer version", "Für welche Spiele es Neues gibt", "Quels jeux ont une version récente", "Qué juegos tienen versión nueva", "Quali giochi hanno una versione nuova"), "outdatedtitles");
        add("joycon", 1, G::Drop, E::JoyCon, T("Цвета Joy-Con", "Joy-Con colours", "Joy-Con-Farben", "Couleurs des Joy-Con", "Colores de los Joy-Con", "Colori dei Joy-Con"), T("Каким консоль рисует ваш Joy-Con", "How the console draws your Joy-Con", "Wie die Konsole deine Joy-Con zeigt", "Comment la console dessine vos Joy-Con", "Cómo dibuja la consola tus Joy-Con", "Come la console disegna i Joy-Con"), "jccolor");
        add("procon", 1, G::Pad, E::ProCon, T("Цвета Pro-контроллера", "Pro Controller colours", "Pro-Controller-Farben", "Couleurs manette Pro", "Colores del mando Pro", "Colori del Pro Controller"), T("Каким консоль рисует Pro-контроллер", "How the console draws the Pro Controller", "Wie die Konsole den Pro Controller zeigt", "Comment la console dessine la manette Pro", "Cómo dibuja la consola el mando Pro", "Come la console disegna il Pro Controller"), "pccolor");
        if (sys::Erista()) add("payloads", 1, G::Bolt, E::Payload, T("Запуск payload", "Start a payload", "Payload starten", "Lancer un payload", "Iniciar un payload", "Avvia un payload"), T("Перезагрузка в файл .bin, выключение", "Restart into a .bin file, power off", "Neustart in eine .bin-Datei, Ausschalten", "Redémarrer sur un .bin, éteindre", "Reiniciar en un .bin, apagar", "Riavvia in un .bin, spegni"), "rebootpayload");
        add("network", 1, G::Lan, E::Network, T("Настройки интернета", "Internet settings", "Interneteinstellungen", "Réglages Internet", "Ajustes de internet", "Impostazioni internet"), T("Готовые наборы адресов и DNS", "Ready sets of addresses and DNS", "Fertige Sätze aus Adressen und DNS", "Jeux d'adresses et de DNS prêts", "Conjuntos de direcciones y DNS", "Set pronti di indirizzi e DNS"), "netsettings");
        add("browser", 1, G::Globe, E::Browser, T("Браузер", "Browser", "Browser", "Navigateur", "Navegador", "Browser"), T("Открыть страницу по адресу", "Open a page by its address", "Seite per Adresse öffnen", "Ouvrir une page par son adresse", "Abrir una página por su dirección", "Apri una pagina dall'indirizzo"), "browser");
        add("copy", 1, G::Folder, E::Copy, T("Копирование по списку", "Copy by a list", "Kopieren nach Liste", "Copie selon une liste", "Copia por lista", "Copia da elenco"), "copy_files.txt", "move");
        add("@self", 2, G::Refresh, E::Letter, T("Обновить программу", "Update the program", "Programm aktualisieren", "Mettre à jour le programme", "Actualizar el programa", "Aggiorna il programma"), "Ryazhenka Updater " + sys::Version() + (g_new.empty() ? "" : " → " + g_new));
        if (!g_new.empty()) o.back().mark = Item::Mark::New;
        add("language", 2, G::Talk, E::Language, T("Язык", "Language", "Sprache", "Langue", "Idioma", "Lingua"), LanguageName(), "language");
        add("hide", 2, G::Show, E::Hide, T("Что показывать", "What to show", "Was angezeigt wird", "Éléments affichés", "Qué mostrar", "Cosa mostrare"), T("Какие карточки видны в разделах", "Which cards are seen in the sections", "Welche Karten in den Bereichen zu sehen sind", "Les cartes visibles dans les sections", "Qué tarjetas se ven en las secciones", "Quali schede si vedono nelle sezioni"));
        add("log", 2, G::History, E::Log, T("Список изменений", "Changelog", "Änderungsliste", "Liste des changements", "Lista de cambios", "Elenco delle modifiche"), T("Что менялось в программе", "What changed in the program", "Was sich im Programm geändert hat", "Ce qui a changé dans le programme", "Qué cambió en el programa", "Cosa è cambiato nel programma"));
        add("about", 2, G::Info, E::About, T("О программе", "About", "Über das Programm", "À propos", "Acerca de", "Informazioni"), T("Ссылки проекта и авторы", "Links of the project and the authors", "Links des Projekts und die Autoren", "Liens du projet et auteurs", "Enlaces del proyecto y autores", "Link del progetto e autori"), "about");
        return o;
    }
    std::vector<Button> Buttons(const Item &i) override {
        if (jobs::For(i.id)) return { { B_Do, { G::Stop, T("Остановить", "Stop", "Anhalten", "Arrêter", "Detener", "Ferma"), jobs::Now().stop, true } } };
        const bool self = i.id == "@self";
        return { { B_Do, { self ? (g_new.empty() ? G::Refresh : G::Download) : i.id == "sweep" ? G::Broom : i.id == "copy" ? G::Copy : G::Right,
                           self ? (g_new.empty() ? T("Проверить", "Check", "Prüfen", "Vérifier", "Comprobar", "Controlla") : T("Обновить", "Update", "Aktualisieren", "Mettre à jour", "Actualizar", "Aggiorna"))
                                : i.id == "sweep" ? T("Очистить", "Clean", "Aufräumen", "Nettoyer", "Limpiar", "Pulisci") : i.id == "copy" ? T("Скопировать", "Copy", "Kopieren", "Copier", "Copiar", "Copia") : T("Открыть", "Open", "Öffnen", "Ouvrir", "Abrir", "Apri"),
                           !self || !jobs::Now().on, true } } };
    }
    void Press(const Item &i, int) override {
        if (jobs::For(i.id)) { jobs::Stop(); return; }
        const std::string &id = i.id;
        if (id == "modules") OpenModules();
        else if (id == "backups") OpenBackups();
        else if (id == "health") OpenHealth();
        else if (id == "sweep") Sweep();
        else if (id == "old") parts::OpenOutdated();
        else if (id == "joycon") OpenColours(false);
        else if (id == "procon") OpenColours(true);
        else if (id == "payloads") OpenPayloads();
        else if (id == "network") OpenNetwork();
        else if (id == "browser") Browse();
        else if (id == "copy") Copy();
        else if (id == "@self") CheckSelf();
        else if (id == "language") OpenLanguage();
        else if (id == "hide") OpenHide();
        else if (id == "log") Web("https://github.com/Dimasick-git/AIO-Switch-Updater/releases");
        else if (id == "about") OpenAbout();
    }
};

}  // namespace

std::string LanguageName() {
    const std::string code = sys::Language();
    if (code.empty()) return T("Как в консоли", "As in the console", "Wie auf der Konsole", "Comme la console", "Como en la consola", "Come nella console");
    for (auto &l : sys::Languages()) if (l.code == code) return l.name;
    return code;
}
void OpenLanguage() {
    list::Page p;
    p.name = T("Язык", "Language", "Sprache", "Langue", "Idioma", "Lingua");
    p.icon = G::Globe;
    p.fill = [] {
        std::vector<list::Row> o;
        const std::string now = sys::Language();
        auto row = [&](const std::string &code, const std::string &name, const std::string &hint) {
            list::Row r;
            r.label = name; r.hint = hint; r.chosen = code == now;
            r.run = [code] { sys::SetLanguage(code); app::Language(); g_gen++; snd::Play(snd::Done); };
            o.push_back(std::move(r));
        };
        row("", T("Как в консоли", "As in the console", "Wie auf der Konsole", "Comme la console", "Como en la consola", "Come nella console"),
            T("Язык из настроек консоли", "The language set on the console", "Die Sprache aus den Konsoleneinstellungen", "La langue réglée sur la console", "El idioma ajustado en la consola", "La lingua impostata nella console"));
        for (auto &l : sys::Languages()) row(l.code, l.name, "");
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenHide() {
    list::Page p;
    p.name = T("Что показывать", "What to show", "Was angezeigt wird", "Éléments affichés", "Qué mostrar", "Cosa mostrare");
    p.note = [] { return std::string(T("Выключенные карточки не видны", "The cards that are off are not seen", "Ausgeschaltete Karten sind nicht zu sehen", "Les cartes désactivées ne sont pas visibles", "Las tarjetas desactivadas no se ven", "Le schede disattivate non si vedono")); };
    p.icon = G::Show;
    p.fill = [] {
        std::vector<list::Row> o;
        auto head = [&](const char *s) { list::Row r; r.head = true; r.label = s; o.push_back(r); };
        auto row = [&](const char *key, const char *name) {
            list::Row r;
            r.label = name; r.toggle = sys::Hidden(key) ? 0 : 1;
            const std::string k = key;
            r.run = [k] { sys::SetHidden(k, !sys::Hidden(k)); g_gen++; parts::Changed(); };
            o.push_back(std::move(r));
        };
        head(T("Компоненты", "Components", "Komponenten", "Composants", "Componentes", "Componenti"));
        row("atmosphere", "Atmosphère");
        row("cfw", T("Загрузчики", "Bootloaders", "Bootloader", "Chargeurs", "Cargadores", "Bootloader"));
        row("downloadpayload", T("Файлы payload", "Payload files", "Payload-Dateien", "Fichiers payload", "Archivos payload", "File payload"));
        row("firmware", T("Системная прошивка", "System firmware", "System-Firmware", "Firmware du système", "Firmware del sistema", "Firmware di sistema"));
        row("custom", T("Оверлеи, приложения и свои ссылки", "Overlays, apps and own links", "Overlays, Apps und eigene Links", "Overlays, applications et liens", "Overlays, aplicaciones y enlaces", "Overlay, app e link propri"));
        row("cheats", T("Читы", "Cheats", "Cheats", "Triches", "Trucos", "Trucchi"));
        head(T("Инструменты", "Tools", "Werkzeuge", "Outils", "Herramientas", "Strumenti"));
        row("cleanup", T("Очистка загрузок", "Clean downloads", "Downloads aufräumen", "Nettoyage", "Limpiar descargas", "Pulisci i download"));
        row("outdatedtitles", T("Обновления игр", "Game updates", "Spiel-Updates", "Mises à jour des jeux", "Actualizaciones de juegos", "Aggiornamenti dei giochi"));
        row("jccolor", T("Цвета Joy-Con", "Joy-Con colours", "Joy-Con-Farben", "Couleurs des Joy-Con", "Colores de los Joy-Con", "Colori dei Joy-Con"));
        row("pccolor", T("Цвета Pro-контроллера", "Pro Controller colours", "Pro-Controller-Farben", "Couleurs manette Pro", "Colores del mando Pro", "Colori del Pro Controller"));
        if (sys::Erista()) row("rebootpayload", T("Запуск payload", "Start a payload", "Payload starten", "Lancer un payload", "Iniciar un payload", "Avvia un payload"));
        row("netsettings", T("Настройки интернета", "Internet settings", "Interneteinstellungen", "Réglages Internet", "Ajustes de internet", "Impostazioni internet"));
        row("browser", T("Браузер", "Browser", "Browser", "Navigateur", "Navegador", "Browser"));
        row("move", T("Копирование по списку", "Copy by a list", "Kopieren nach Liste", "Copie selon une liste", "Copia por lista", "Copia da elenco"));
        row("language", T("Язык", "Language", "Sprache", "Langue", "Idioma", "Lingua"));
        row("about", T("О программе", "About", "Über das Programm", "À propos", "Acerca de", "Informazioni"));
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenAbout() {
    list::Page p;
    p.name = T("О программе", "About", "Über das Programm", "À propos", "Acerca de", "Informazioni");
    p.note = [] { return "Ryazhenka Updater " + sys::Version(); };
    p.icon = G::Info;
    p.fill = [] {
        std::vector<list::Row> o;
        auto head = [&](const char *s) { list::Row r; r.head = true; r.label = s; o.push_back(r); };
        auto link = [&](const char *name, const char *what, const char *url) {
            list::Row r; r.label = name; r.value = what; r.goes = true; r.act = T("Открыть", "Open", "Öffnen", "Ouvrir", "Abrir", "Apri");
            const std::string u = url;
            r.run = [u] { Web(u); };
            o.push_back(std::move(r));
        };
        auto line = [&](const char *name, const char *value) { list::Row r; r.label = name; r.value = value; o.push_back(r); };
        head(T("Проект", "Project", "Projekt", "Projet", "Proyecto", "Progetto"));
        link("Ryazhenka", T("Прошивка", "Firmware", "Firmware", "Firmware", "Firmware", "Firmware"), "https://github.com/Dimasick-git/Ryzhenka");
        link("Ryazhenka Updater", T("Эта программа", "This program", "Dieses Programm", "Ce programme", "Este programa", "Questo programma"), "https://github.com/Dimasick-git/AIO-Switch-Updater");
        link("Telegram", "t.me/Ryazhenkacfw", "https://t.me/Ryazhenkacfw");
        head(T("Из чего она собрана", "What it is made of", "Woraus sie besteht", "De quoi elle est faite", "De qué está hecha", "Di cosa è fatta"));
        for (auto &l : ryazhenka::kEcosystemLinks) {
            const std::string url(l.url), name(l.name.substr(0, l.name.find(" — ")));
            if (url.find("github.com") == std::string::npos || url == ryazhenka::kHomepageUrl) continue;
            link(name.c_str(), "GitHub", url.c_str());
        }
        head(T("Авторы", "Authors", "Autoren", "Auteurs", "Autores", "Autori"));
        line("Dimasick-git", T("Ryazhenka, с 2025 года", "Ryazhenka, since 2025", "Ryazhenka, seit 2025", "Ryazhenka, depuis 2025", "Ryazhenka, desde 2025", "Ryazhenka, dal 2025"));
        line("HamletDuFromage", T("AIO-Switch-Updater, 2020–2022", "AIO-Switch-Updater, 2020–2022", "AIO-Switch-Updater, 2020–2022", "AIO-Switch-Updater, 2020–2022", "AIO-Switch-Updater, 2020–2022", "AIO-Switch-Updater, 2020–2022"));
        line(T("Лицензия", "Licence", "Lizenz", "Licence", "Licencia", "Licenza"), "GPL-3.0");
        line(T("Права", "Rights", "Rechte", "Droits", "Derechos", "Diritti"), T("у их владельцев", "with their owners", "bei den Inhabern", "à leurs propriétaires", "de sus propietarios", "dei rispettivi titolari"));
        o.back().hint = T("Программы и коды принадлежат своим авторам. В общей базе только читы из темы GBAtemp.", "The programs and codes belong to their authors. The common database has only cheats from the GBAtemp thread.", "Programme und Codes gehören ihren Autoren. Die große Datenbank enthält nur Cheats aus dem GBAtemp-Thread.",
                          "Les programmes et les codes appartiennent à leurs auteurs. La base commune ne contient que des triches du fil GBAtemp.", "Los programas y códigos son de sus autores. La base común solo tiene trucos del hilo de GBAtemp.", "I programmi e i codici sono dei rispettivi autori. L'archivio comune contiene solo trucchi dalla discussione GBAtemp.");
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
/* what a module is for; the names of the programs say it to few */
std::string ModuleNote(const sys::Module &m) {
    if (m.critical) return T("Без этого модуля консоль не загрузится, выключить его нельзя", "The console doesn't boot without this module, it cannot be turned off", "Ohne dieses Modul startet die Konsole nicht, es bleibt an", "Sans ce module la console ne démarre pas : il reste activé", "Sin este módulo la consola no arranca: no se puede desactivar", "Senza questo modulo la console non si avvia: resta attivo");
    const char *tune = T("Музыка с карты, пока вы играете", "Music from the card while you play", "Musik von der Karte beim Spielen", "Musique de la carte pendant le jeu", "Música de la tarjeta mientras juegas", "Musica dalla scheda mentre giochi");
    const struct { const char *id, *what; } all[] = {
        { "0000000000534C56", T("Нужен FPSLocker, ReverseNX-RT и счётчику кадров", "Needed by FPSLocker, ReverseNX-RT and the frame counter", "Für FPSLocker, ReverseNX-RT und den Bildzähler", "Requis par FPSLocker, ReverseNX-RT et le compteur d'images", "Lo usan FPSLocker, ReverseNX-RT y el contador de fotogramas", "Serve a FPSLocker, ReverseNX-RT e al contatore dei fotogrammi") },
        { "00FF0000636C6BFF", T("Частоты процессора, видеочипа и памяти", "Clocks of the CPU, the GPU and the memory", "Takte von CPU, GPU und Speicher", "Fréquences du processeur, du GPU et de la mémoire", "Frecuencias de la CPU, la GPU y la memoria", "Frequenze di CPU, GPU e memoria") },
        { "0100000000000ED1", T("Подсветка кнопки HOME на контроллерах", "The light of the HOME button on the controllers", "Licht der HOME-Taste an den Controllern", "Éclairage du bouton HOME des manettes", "Luz del botón HOME de los mandos", "Luce del pulsante HOME sui controller") },
        { "0100000000000F12", T("Цвета, яркость и ночной режим экрана", "Colours, brightness and night mode of the screen", "Farben, Helligkeit und Nachtmodus des Bildschirms", "Couleurs, luminosité et mode nuit de l'écran", "Colores, brillo y modo nocturno de la pantalla", "Colori, luminosità e modalità notte dello schermo") },
        { "010000000000BD00", T("Контроллеры других консолей по Bluetooth", "Controllers of other consoles over Bluetooth", "Controller anderer Konsolen über Bluetooth", "Manettes d'autres consoles en Bluetooth", "Mandos de otras consolas por Bluetooth", "Controller di altre console via Bluetooth") },
        { "690000000000000D", T("Контроллеры других консолей по USB", "Controllers of other consoles over USB", "Controller anderer Konsolen über USB", "Manettes d'autres consoles en USB", "Mandos de otras consolas por USB", "Controller di altre console via USB") },
        { "420000000000000B", T("Правит системные службы при включении консоли", "Patches the system services when the console starts", "Patcht die Systemdienste beim Start der Konsole", "Corrige les services du système au démarrage", "Modifica los servicios del sistema al arrancar", "Modifica i servizi di sistema all'avvio") },
        { "42000000000000A0", T("Высокая частота обновления на телевизоре", "A higher refresh rate on the TV", "Höhere Bildwiederholrate am Fernseher", "Fréquence d'affichage élevée sur le téléviseur", "Mayor frecuencia de actualización en el televisor", "Frequenza di aggiornamento più alta sulla TV") },
        { "420000000007E51A", T("Открывает Ryazhahand и остальные оверлеи", "Opens Ryazhahand and the other overlays", "Öffnet Ryazhahand und die anderen Overlays", "Ouvre Ryazhahand et les autres overlays", "Abre Ryazhahand y los demás overlays", "Apre Ryazhahand e gli altri overlay") },
        { "4200000000000000", tune },
        { "0100000000000352", T("Виртуальные фигурки amiibo", "Virtual amiibo figures", "Virtuelle amiibo-Figuren", "Figurines amiibo virtuelles", "Figuras amiibo virtuales", "Statuine amiibo virtuali") },
        { "4200000000000010", T("Локальная игра через интернет", "Local play over the internet", "Lokales Spiel über das Internet", "Jeu local par Internet", "Juego local por internet", "Gioco locale via internet") },
        { "00FF0000A53BB665", T("Видео с экрана консоли на компьютер", "The screen of the console as video on a computer", "Bild der Konsole als Video am Computer", "L'écran de la console en vidéo sur un ordinateur", "La pantalla de la consola en vídeo en un ordenador", "Lo schermo della console in video su un computer") },
    };
    std::string id = m.id;
    for (char &c : id) c = (char)toupper((unsigned char)c);
    if (id == "420000000000000E" && Fold(m.name).find("tun") != std::string::npos) return tune;      /* the number is also that of an FTP server */
    for (auto &q : all) if (id == q.id) return q.what;
    return m.name == m.id ? std::string(T("Модуль без названия", "A module without a name", "Modul ohne Namen", "Module sans nom", "Módulo sin nombre", "Modulo senza nome")) : id;
}
/* the name of a module as the program itself is called; its own file often has a working one */
std::string ModuleName(const sys::Module &m) {
    static const std::map<std::string, const char *> known = { { "ryazha-clk", "Ryazha-clk" }, { "missioncontrol", "Mission Control" }, { "ryazhtune", "RyazhaTune" }, { "ovlloader", "nx-ovlloader" }, { "saltynx", "SaltyNX" } };
    const auto i = known.find(Fold(m.name));
    return i == known.end() ? m.name : i->second;
}
void OpenModules() {
    list::Page p;
    p.name = T("Модули", "Modules", "Module", "Modules", "Módulos", "Moduli");
    p.note = [] { return std::string(T("Изменения заработают после перезагрузки консоли", "Changes work after the console restarts", "Änderungen gelten nach dem Neustart der Konsole", "Les changements s'appliquent après le redémarrage", "Los cambios se aplican tras reiniciar la consola", "Le modifiche valgono dopo il riavvio della console")); };
    p.icon = G::Puzzle;
    p.empty = T("Модулей нет", "There are no modules", "Keine Module", "Aucun module", "No hay módulos", "Nessun modulo");
    static bool ready = false;                /* the tab has asked for them already; on the next opening they are read once more */
    if (sys::ModulesCame()) ready = true;
    if (ready) sys::ModulesRead();
    p.wait = [] { return !ready; };
    p.poll = [] { if (!sys::ModulesCame()) return false; ready = true; return true; };
    p.fill = [] {
        std::vector<list::Row> o;
        for (auto &m : sys::Modules()) {
            list::Row r;
            r.label = ModuleName(m); r.toggle = m.on; r.enabled = !m.critical;
            r.hint = ModuleNote(m);
            r.act = m.on ? T("Выключить", "Turn off", "Ausschalten", "Désactiver", "Desactivar", "Disattiva") : T("Включить", "Turn on", "Einschalten", "Activer", "Activar", "Attiva");
            const sys::Module cur = m;
            r.run = [cur] { if (!sys::SetModule(cur, !cur.on)) Say(T("Не удалось записать на карту", "Couldn't write to the card", "Schreiben auf die Karte fehlgeschlagen", "Écriture sur la carte impossible", "No se pudo escribir en la tarjeta", "Impossibile scrivere sulla scheda"), false); };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenBackups() {
    list::Page p;
    p.name = T("Копии прошивки", "Firmware copies", "Firmware-Kopien", "Copies du firmware", "Copias del firmware", "Copie del firmware");
    p.note = [] { return F(T("Свободно на карте %s", "%s free on the card", "%s frei auf der Karte", "%s libres sur la carte", "%s libres en la tarjeta", "%s liberi sulla scheda"), Size(sys::FreeSpace()).c_str()); };
    p.icon = G::Copy;
    p.empty = T("Копий пока нет", "No copies yet", "Noch keine Kopien", "Aucune copie pour l'instant", "Aún no hay copias", "Ancora nessuna copia");
    p.emptyText = T("Включите в меню «Копия перед установкой» — и перед каждым обновлением здесь будет появляться новая.", "Turn on «Copy before installing» in the menu and a new one appears here before every update.", "Schalte im Menü «Kopie vor der Installation» ein: vor jedem Update entsteht hier eine neue.",
                    "Activez « Copie avant l'installation » dans le menu : une copie apparaîtra avant chaque mise à jour.", "Activa «Copia antes de instalar» en el menú y aparecerá una nueva antes de cada actualización.", "Attiva «Copia prima dell'installazione» nel menu: ne apparirà una nuova prima di ogni aggiornamento.");
    p.fill = [] {
        std::vector<list::Row> o;
        const auto all = sys::Backups();
        {
            list::Row r;
            r.label = T("Сохранить копию сейчас", "Make a copy now", "Jetzt eine Kopie anlegen", "Faire une copie maintenant", "Hacer una copia ahora", "Crea una copia ora");
            r.hint = T("Папка atmosphere целиком: к ней можно вернуться, если обновление не понравится", "The whole atmosphere folder: you can return to it if an update goes wrong", "Der ganze Ordner atmosphere: Rückkehr möglich, falls ein Update nicht passt", "Tout le dossier atmosphere : pour y revenir si une mise à jour déçoit", "Toda la carpeta atmosphere: podrás volver si una actualización no va bien", "Tutta la cartella atmosphere: potrai tornarci se un aggiornamento non va bene");
            r.act = T("Сохранить", "Save", "Speichern", "Enregistrer", "Guardar", "Salva"); r.job = "copy";
            r.run = [] { Work("copy", T("Копия прошивки", "Firmware copy", "Firmware-Kopie", "Copie du firmware", "Copia del firmware", "Copia del firmware"), T("Копируем файлы", "Copying files", "Dateien werden kopiert", "Copie des fichiers", "Copiando archivos", "Copia dei file"), sys::MakeBackup, nullptr, 2.0, true); };
            o.push_back(std::move(r));
            if (all.empty()) return o;
            list::Row h; h.head = true; h.label = T("На карте", "On the card", "Auf der Karte", "Sur la carte", "En la tarjeta", "Sulla scheda"); o.push_back(h);
        }
        for (auto &b : all) {
            list::Row r;
            r.label = b.name; r.value = b.bytes ? Size(b.bytes) : std::string();
            r.act = T("Вернуть", "Restore", "Zurückholen", "Rétablir", "Restaurar", "Ripristina");
            const std::string path = b.path, name = b.name;
            r.job = "restore:" + path;
            r.run = [path, name] {
                deck::Ask(G::History, F(T("Вернуть копию %s?", "Restore the copy %s?", "Kopie %s zurückholen?", "Rétablir la copie %s ?", "¿Restaurar la copia %s?", "Ripristinare la copia %s?"), Quoted(name).c_str()),
                          T("Папка atmosphere заменится этой копией. Нынешняя сначала сохранится отдельно.", "The atmosphere folder is replaced with this copy. The present one is saved first.", "Der Ordner atmosphere wird durch diese Kopie ersetzt. Der jetzige wird zuvor gesichert.",
                            "Le dossier atmosphere sera remplacé par cette copie. L'actuel sera d'abord enregistré.", "La carpeta atmosphere se reemplaza por esta copia. La actual se guarda antes.", "La cartella atmosphere viene sostituita da questa copia. Quella attuale viene prima salvata."),
                          { Cancel(), T("Вернуть", "Restore", "Zurückholen", "Rétablir", "Restaurar", "Ripristina") }, [path](int i) {
                              if (i != 1) return;
                              Work("restore:" + path, T("Возврат копии", "Restoring the copy", "Kopie wird zurückgeholt", "Restauration de la copie", "Restauración de la copia", "Ripristino della copia"), T("Копируем файлы", "Copying files", "Dateien werden kopiert", "Copie des fichiers", "Copiando archivos", "Copia dei file"),
                                   [path] { sys::Restore(path); }, [] { snd::Play(snd::Done); parts::AskRestart(T("Копия возвращена", "The copy is restored", "Die Kopie ist zurück", "La copie est rétablie", "La copia está restaurada", "La copia è ripristinata")); }, 2.5, true);
                          }, 0, -1, shelf::Picture(E::Backups));
            };
            o.push_back(std::move(r));
        }
        if (all.size() > 1) {
            list::Row r; r.label = T("Убрать старше 30 дней", "Remove those older than 30 days", "Älter als 30 Tage entfernen", "Supprimer celles de plus de 30 jours", "Quitar las de más de 30 días", "Rimuovi quelle oltre 30 giorni");
            r.act = T("Убрать", "Remove", "Entfernen", "Supprimer", "Quitar", "Rimuovi"); r.job = "old copies";
            r.run = [] {
                static int n;
                Work("old copies", T("Старые копии", "Old copies", "Alte Kopien", "Anciennes copies", "Copias antiguas", "Vecchie copie"), T("Удаляем файлы", "Deleting files", "Dateien werden gelöscht", "Suppression des fichiers", "Borrando archivos", "Eliminazione dei file"), [] { n = sys::DropOldBackups(30); }, [] {
                    Say(n ? F(T("Убрано копий: %d", "Copies removed: %d", "Kopien entfernt: %d", "Copies supprimées : %d", "Copias quitadas: %d", "Copie rimosse: %d"), n) : std::string(T("Старых копий нет", "There are no old copies", "Keine alten Kopien", "Aucune ancienne copie", "No hay copias antiguas", "Nessuna copia vecchia")));
                }, 0.6, true);
            };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenHealth() {
    static std::vector<sys::Probe> found;
    static bool ready = false;
    found.clear(); ready = false;
    auto probe = [] {
        ready = false;
        Work("probe", T("Проверка связи", "Checking the connection", "Verbindung wird geprüft", "Vérification de la connexion", "Comprobación de la conexión", "Verifica della connessione"), T("Опрашиваем серверы", "Asking the servers", "Server werden gefragt", "Interrogation des serveurs", "Consultando los servidores", "Interrogo i server"), [] { found = sys::ProbeNetwork(); }, [] { ready = true; }, 1.2);
    };
    list::Page p;
    p.name = T("Диагностика", "Diagnostics", "Diagnose", "Diagnostic", "Diagnóstico", "Diagnostica");
    p.note = [] { return F(T("Свободно на карте %s", "%s free on the card", "%s frei auf der Karte", "%s libres sur la carte", "%s libres en la tarjeta", "%s liberi sulla scheda"), Size(sys::FreeSpace()).c_str()); };
    p.icon = G::Pulse;
    p.fill = [probe] {
        std::vector<list::Row> o;
        auto head = [&](const char *s) { list::Row r; r.head = true; r.label = s; o.push_back(r); };
        auto row = [&](const char *name, const char *hint, std::function<void()> run, const char *act, const char *job = "") { list::Row r; r.job = job; r.label = name; r.hint = hint; r.run = std::move(run); r.act = act; o.push_back(std::move(r)); };
        const char *open = T("Открыть", "Open", "Öffnen", "Ouvrir", "Abrir", "Apri");
        row(T("Проверить связь", "Check the connection", "Verbindung prüfen", "Vérifier la connexion", "Comprobar la conexión", "Verifica la connessione"), T("Отвечают ли серверы, с которых скачиваются обновления", "Do the servers the updates come from answer", "Antworten die Server, von denen Updates kommen", "Les serveurs des mises à jour répondent-ils", "Si responden los servidores de las actualizaciones", "Se rispondono i server degli aggiornamenti"), probe, T("Проверить", "Check", "Prüfen", "Vérifier", "Comprobar", "Controlla"), "probe");
        row(T("Журнал программы", "The log of the program", "Protokoll des Programms", "Journal du programme", "Registro del programa", "Registro del programma"), T("Что программа делала и на чём остановилась", "What the program did and where it stopped", "Was das Programm getan hat und wo es stoppte", "Ce que le programme a fait et où il s'est arrêté", "Qué hizo el programa y dónde se detuvo", "Cosa ha fatto il programma e dove si è fermato"), [] {
            const auto lines = sys::LogTail(200);
            if (lines.empty()) { Say(T("Журнал пуст", "The log is empty", "Das Protokoll ist leer", "Le journal est vide", "El registro está vacío", "Il registro è vuoto")); return; }
            notes::Page n;
            n.name = T("Журнал программы", "The log of the program", "Protokoll des Programms", "Journal du programme", "Registro del programa", "Registro del programma");
            n.icon = G::Doc;
            for (auto &l : lines) { rel::NoteLine q; q.text = l; n.lines.push_back(q); }
            deck::Push(notes::Open(std::move(n)));
        }, open);
        row(T("Сохранить отчёт", "Save a report", "Bericht speichern", "Enregistrer un rapport", "Guardar un informe", "Salva un rapporto"), T("Один файл со сведениями о консоли и журналом — его можно прислать разработчику", "One file with the facts about the console and the log, to send to the developer", "Eine Datei mit Angaben zur Konsole und dem Protokoll, für den Entwickler", "Un fichier avec les informations de la console et le journal, à envoyer au développeur", "Un archivo con los datos de la consola y el registro para el desarrollador", "Un file con i dati della console e il registro, da inviare allo sviluppatore"), [] {
            const std::string path = sys::WriteReport();
            if (path.empty()) Say(T("Не удалось записать отчёт", "The report was not written", "Der Bericht wurde nicht gespeichert", "Le rapport n'a pas été enregistré", "No se pudo guardar el informe", "Il rapporto non è stato salvato"), false);
            else { snd::Play(snd::Done); deck::Tell(G::Check, T("Отчёт сохранён", "The report is saved", "Bericht gespeichert", "Rapport enregistré", "Informe guardado", "Rapporto salvato"), path); }
        }, T("Сохранить", "Save", "Speichern", "Enregistrer", "Guardar", "Salva"));
        if (!ready || found.empty()) return o;
        head(T("Серверы", "Servers", "Server", "Serveurs", "Servidores", "Server"));
        for (auto &q : found) {
            list::Row r;
            r.label = q.host; r.tone = q.ok ? list::Tone::Fact : list::Tone::Bad;
            r.value = q.ok ? F(T("%d мс", "%d ms", "%d ms", "%d ms", "%d ms", "%d ms"), q.ms) : q.code ? F(T("ошибка %d", "error %d", "Fehler %d", "erreur %d", "error %d", "errore %d"), q.code) : std::string(T("не отвечает", "no answer", "keine Antwort", "pas de réponse", "no responde", "non risponde"));
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenColours(bool pro) {
    if (pro) pad_pict::Prepare();
    list::Page p;
    p.name = pro ? T("Цвета Pro-контроллера", "Pro Controller colours", "Pro-Controller-Farben", "Couleurs manette Pro", "Colores del mando Pro", "Colori del Pro Controller") : T("Цвета Joy-Con", "Joy-Con colours", "Joy-Con-Farben", "Couleurs des Joy-Con", "Colores de los Joy-Con", "Colori dei Joy-Con");
    p.note = [pro] { return std::string(pro ? T("Подключите контроллер кабелем или по Bluetooth", "Connect the controller by cable or Bluetooth", "Controller per Kabel oder Bluetooth verbinden", "Connectez la manette par câble ou Bluetooth", "Conecta el mando por cable o Bluetooth", "Collega il controller via cavo o Bluetooth")
                                            : T("Joy-Con должны быть присоединены к консоли", "The Joy-Con must be attached to the console", "Die Joy-Con müssen an der Konsole stecken", "Les Joy-Con doivent être fixés à la console", "Los Joy-Con deben estar acoplados a la consola", "I Joy-Con devono essere agganciati alla console")); };
    p.icon = pro ? G::Pad : G::Drop;
    p.empty = T("Готовых цветов нет", "There are no colour sets", "Keine Farbsätze", "Aucun jeu de couleurs", "No hay conjuntos de colores", "Nessun set di colori");
    p.fill = [pro] {
        std::vector<list::Row> o;
        list::Row s;
        s.label = T("Запомнить нынешние цвета", "Remember the present colours", "Jetzige Farben merken", "Mémoriser les couleurs actuelles", "Guardar los colores actuales", "Salva i colori attuali");
        s.hint = T("Они появятся в этом списке, и к ним можно будет вернуться", "They appear in this list and you can return to them", "Sie erscheinen in dieser Liste, du kannst zu ihnen zurück", "Elles apparaîtront dans cette liste pour y revenir", "Aparecerán en esta lista para volver a ellos", "Appariranno in questo elenco per tornarci");
        s.act = T("Запомнить", "Remember", "Merken", "Mémoriser", "Guardar", "Salva");
        s.job = "colours:save";
        s.run = [pro] { Work("colours:save", T("Цвета", "Colours", "Farben", "Couleurs", "Colores", "Colori"), T("Читаем контроллер", "Reading the controller", "Controller wird gelesen", "Lecture de la manette", "Leyendo el mando", "Lettura del controller"), [pro] { sys::SaveColours(pro); }); };
        o.push_back(std::move(s));
        for (auto &c : sys::ColourSets(pro)) {
            list::Row r;
            r.label = c.name;
            r.pict = [rgb = c.rgb](float cx, float cy, float, float a) { status::Sample(rgb, cx, cy, rgb.size() == 2 ? 0.92f : 1.2f, a); };
            r.act = T("Применить", "Apply", "Anwenden", "Appliquer", "Aplicar", "Applica");
            const auto value = c.value; const std::string name = c.name;
            r.job = "colours:" + name;
            r.run = [pro, value, name] {
                deck::Ask(G::Drop, F(T("Применить цвета %s?", "Apply the colours %s?", "Farben %s anwenden?", "Appliquer les couleurs %s ?", "¿Aplicar los colores %s?", "Applicare i colori %s?"), Quoted(name).c_str()),
                          T("Цвет запишется в память контроллера. Новый увидите, когда отсоедините его и присоедините снова.", "The colour is written to the memory of the controller. You see it after detaching and attaching it again.", "Die Farbe wird im Controller gespeichert. Sichtbar nach erneutem Verbinden.",
                            "La couleur est enregistrée dans la manette. Visible après l'avoir détachée puis rattachée.", "El color se guarda en la memoria del mando. Lo verás al desconectarlo y volver a conectarlo.", "Il colore viene scritto nella memoria del controller. Visibile dopo averlo staccato e riattaccato."),
                          { Cancel(), T("Применить", "Apply", "Anwenden", "Appliquer", "Aplicar", "Applica") }, [pro, value, name](int i) {
                              if (i == 1) Work("colours:" + name, T("Цвета", "Colours", "Farben", "Couleurs", "Colores", "Colori"), T("Записываем в контроллер", "Writing to the controller", "Wird in den Controller geschrieben", "Écriture dans la manette", "Escribiendo en el mando", "Scrittura nel controller"), [pro, value] { sys::SetColours(pro, value); }, nullptr, 1.0, true);
                          }, 1, -1, pro ? shelf::Picture(E::ProCon) : shelf::Picture(E::JoyCon));
            };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenPayloads() {
    list::Page p;
    p.name = T("Запуск payload", "Start a payload", "Payload starten", "Lancer un payload", "Iniciar un payload", "Avvia un payload");
    p.note = [] { return std::string(T("Консоль перезагрузится сразу", "The console restarts at once", "Die Konsole startet sofort neu", "La console redémarre aussitôt", "La consola se reinicia al momento", "La console si riavvia subito")); };
    p.icon = G::Bolt;
    p.fill = [] {
        std::vector<list::Row> o;
        for (auto &path : sys::Payloads()) {
            list::Row r;
            r.label = FileName(path); r.value = path.substr(1, path.rfind('/') - 1);
            r.act = T("Запустить", "Start", "Starten", "Lancer", "Iniciar", "Avvia");
            const std::string f = path;
            const bool fits = sys::PayloadFits(f);
            r.run = [f, fits] {
                if (!fits) {
                    snd::Play(snd::Bad);
                    deck::Tell(G::Warn, FileName(f), T("Файл больше 144 КБ, столько Atmosphère не запускает. Откройте его из Hekate, раздел Payloads.", "The file is larger than 144 KB, Atmosphère cannot start it. Open it from Hekate, Payloads.",
                               "Die Datei ist größer als 144 KB, Atmosphère kann sie nicht starten. Öffne sie in Hekate, Payloads.", "Le fichier dépasse 144 Ko, Atmosphère ne peut pas le lancer. Ouvrez-le depuis Hekate, Payloads.",
                               "El archivo supera los 144 KB y Atmosphère no puede iniciarlo. Ábrelo desde Hekate, Payloads.", "Il file supera i 144 KB, Atmosphère non può avviarlo. Aprilo da Hekate, Payloads."));
                    return;
                }
                deck::Ask(G::Power, F(T("Перезагрузить в %s?", "Restart into %s?", "Neustart in %s?", "Redémarrer sur %s ?", "¿Reiniciar en %s?", "Riavviare in %s?"), FileName(f).c_str()), T("Закройте игры, если они открыты.", "Close the games if any are open.", "Offene Spiele bitte schließen.", "Fermez les jeux ouverts.", "Cierra los juegos abiertos.", "Chiudi i giochi aperti."),
                          { Cancel(), T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia") }, [f](int i) { if (i == 1) sys::StartPayload(f); }, 1, -1, shelf::Picture(E::Payload));
            };
            auto copy = [f](bool update) { if (sys::CopyPayload(f, update)) { snd::Play(snd::Done); Say(FileName(f) + " → " + (update ? "bootloader/update.bin" : "atmosphere/reboot_payload.bin")); } else Say(T("Не удалось скопировать", "The copy failed", "Kopieren fehlgeschlagen", "La copie a échoué", "No se pudo copiar", "Copia non riuscita"), false); };
            r.moreAct = T("Назначить", "Assign", "Zuweisen", "Attribuer", "Asignar", "Assegna");
            r.more = [copy, fits] {
                std::vector<kit::Row> m(2);
                m[0].icon = G::Refresh; m[0].label = T("Для перезагрузки", "For a restart", "Für den Neustart", "Pour le redémarrage", "Para el reinicio", "Per il riavvio"); m[0].value = "reboot_payload.bin";
                m[0].hint = T("Этот файл запустится, когда вы перезагрузите консоль из меню", "This file starts when you restart the console from the menu", "Diese Datei startet beim Neustart aus dem Menü", "Ce fichier démarre au redémarrage depuis le menu", "Este archivo se inicia al reiniciar desde el menú", "Questo file si avvia al riavvio dal menu");
                m[1].icon = G::Bolt; m[1].label = T("Для загрузчика", "For the bootloader", "Für den Bootloader", "Pour le chargeur", "Para el cargador", "Per il bootloader"); m[1].value = "update.bin";
                m[1].hint = T("Загрузчик, что стартует первым, передаст управление этому файлу", "The bootloader that starts first passes on to this file", "Der zuerst gestartete Bootloader übergibt an diese Datei", "Le premier chargeur passe la main à ce fichier", "El primer cargador pasa el control a este archivo", "Il primo bootloader passa il controllo a questo file");
                if (!fits) m.erase(m.begin());
                deck::Menu(std::move(m), [copy, fits](int i, int) { deck::Cap().Close(); copy(!fits || i == 1); });
            };
            o.push_back(std::move(r));
        }
        list::Row h; h.head = true; h.label = T("Консоль", "Console", "Konsole", "Console", "Consola", "Console"); o.push_back(h);
        for (int i = 0; i < 2; i++) {
            list::Row r;
            r.label = i ? T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia") : T("Выключить", "Turn off", "Ausschalten", "Éteindre", "Apagar", "Spegni");
            r.run = [i] { pages::Reboot(i != 1); };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
void OpenNetwork() {
    list::Page p;
    p.name = T("Настройки интернета", "Internet settings", "Interneteinstellungen", "Réglages Internet", "Ajustes de internet", "Impostazioni internet");
    p.note = [] { const auto n = sys::Network(); return n.on ? n.name : std::string(T("Нет подключения", "Not connected", "Nicht verbunden", "Non connecté", "Sin conexión", "Non connesso")); };
    p.icon = G::Lan;
    p.empty = T("Нет подключения", "Not connected", "Nicht verbunden", "Non connecté", "Sin conexión", "Non connesso");
    p.emptyText = T("Подключите консоль к сети: наборы меняют настройки той сети, что работает сейчас.", "Connect the console: the sets change the settings of the network in use now.", "Verbinde die Konsole: Die Sätze ändern das gerade genutzte Netz.", "Connectez la console : les jeux modifient le réseau utilisé.", "Conecta la consola: los conjuntos cambian la red en uso.", "Collega la console: i set cambiano la rete in uso.");
    p.fill = [] {
        std::vector<list::Row> o;
        const auto n = sys::Network();
        if (!n.on) return o;
        for (auto &[what, value] : n.facts) { list::Row r; r.label = what; r.value = value; o.push_back(r); }
        list::Row h; h.head = true; h.label = T("Применить набор", "Apply a set", "Satz anwenden", "Appliquer un jeu", "Aplicar un conjunto", "Applica un set"); o.push_back(h);
        for (auto &s : sys::NetSets()) {
            list::Row r;
            r.label = s.name; r.hint = s.text;
            r.act = T("Применить", "Apply", "Anwenden", "Appliquer", "Aplicar", "Applica");
            const int id = s.id; const std::string name = s.name, text = s.text;
            r.job = F("network:%d", id);
            r.run = [id, name, text] {
                deck::Ask(G::Lan, F(T("Применить %s?", "Apply %s?", "%s anwenden?", "Appliquer %s ?", "¿Aplicar %s?", "Applicare %s?"), Quoted(name).c_str()), text, { Cancel(), T("Применить", "Apply", "Anwenden", "Appliquer", "Aplicar", "Applica") }, [id](int i) {
                    if (i == 1) Work(F("network:%d", id), T("Настройки интернета", "Internet settings", "Interneteinstellungen", "Réglages Internet", "Ajustes de internet", "Impostazioni internet"), T("Переподключаемся", "Connecting again", "Verbindung wird neu aufgebaut", "Reconnexion", "Volviendo a conectar", "Riconnessione"), [id] { sys::SetNetwork(id); });
                }, 1, -1, shelf::Picture(E::Network));
            };
            o.push_back(std::move(r));
        }
        return o;
    };
    deck::Push(list::Open(std::move(p)));
}
bool Hidden(const char *key) { return sys::Hidden(key); }
void HiddenChanged() { g_gen++; }

}

namespace pages {
using namespace kit;
bool Work(const std::string &id, const std::string &title, const std::string &step, std::function<void()> run, std::function<void()> then, double sim, bool writes) {
    jobs::Plan p;
    p.id = id; p.title = title; p.writes = writes;
    p.steps = { { step, std::move(run), false, false, sim } };
    p.end = [title, then](const jobs::End &e) {
        tools::HiddenChanged(); parts::Changed();
        list::Refresh();
        if (!e.ok) { snd::Play(snd::Fail); deck::Tell(G::Warn, title, e.why); return; }
        if (then) then(); else { snd::Play(snd::Done); deck::Say(G::Check, title + " — " + T("Готово", "Done", "Fertig", "Terminé", "Listo", "Fatto")); }
    };
    if (jobs::Start(std::move(p))) return true;
    deck::Say(G::Clock, T("Дождитесь конца текущей работы", "Wait until the current work ends", "Warte, bis die laufende Aufgabe fertig ist", "Attendez la fin de la tâche en cours", "Espera a que termine la tarea actual", "Attendi la fine dell'operazione in corso"));
    snd::Play(snd::Bad);
    return false;
}
void Reboot(bool off) {
    if (pack::Reboot(off)) return;
    snd::Play(snd::Bad);
    deck::Tell(G::Warn, T("Перезагрузить не удалось", "The restart did not work", "Neustart nicht möglich", "Redémarrage impossible", "No se pudo reiniciar", "Riavvio non riuscito"),
               T("Файл, который заканчивает установку, не записался. Проверьте, что в корне карты есть payload.bin и свободное место, и попробуйте ещё раз.", "The file that finishes the installation was not written. Check that payload.bin and some free room are on the card and try again.",
                 "Die Datei, die die Installation beendet, wurde nicht geschrieben. Prüfe, ob payload.bin und freier Platz auf der Karte sind, und versuche es erneut.", "Le fichier qui termine l'installation n'a pas été écrit. Vérifiez que la carte contient payload.bin et de la place, puis réessayez.",
                 "No se escribió el archivo que termina la instalación. Comprueba que en la tarjeta esté payload.bin y haya espacio, y repite.", "Il file che completa l'installazione non è stato scritto. Controlla che sulla scheda ci siano payload.bin e spazio libero, poi riprova."));
}
deck::Page &Tools() { static std::unique_ptr<deck::Page> p = shelf::Open(std::make_unique<tools::ToolsModel>()); return *p; }
}
