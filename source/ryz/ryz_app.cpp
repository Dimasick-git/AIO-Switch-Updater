/*
 * Ryazhenka Updater — the interface as a whole (see app.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "app.hpp"
#include "base.hpp"
#include "deck.hpp"
#include "emblem.hpp"
#include "fw.hpp"
#include "jobs.hpp"
#include "latest.hpp"
#include "look.hpp"
#include "pack.hpp"
#include "pages.hpp"
#include "parts.hpp"
#include "rel.hpp"
#include "snd.hpp"
#include "status.hpp"
#include "signs.hpp"
#include "sys.hpp"
#include "text.hpp"
#include "tools.hpp"
#include "ryazhenka_hand.hpp"
#include "ryazhenka_later.hpp"

namespace app {
using namespace kit;
namespace {

constexpr u32 kPictures = 912 * 513 * 4 + 4096 + signs::kBytes + sys::kIconBytes;
bool g_on = false, g_done = false, g_finger = false, g_close = false;
u64 g_poll = 0;

/* the language the texts are shown in: of the settings of the program, else of the console */
int LangNow() {
    std::string code = sys::Language();
    if (code.empty()) {
        u64 c = 0;
        SetLanguage l = SetLanguage_ENUS;
        if (R_SUCCEEDED(setGetSystemLanguage(&c))) setMakeLanguage(c, &l);
        switch (l) {
            case SetLanguage_RU: code = "ru"; break;
            case SetLanguage_DE: code = "de"; break;
            case SetLanguage_FR: case SetLanguage_FRCA: code = "fr"; break;
            case SetLanguage_ES: case SetLanguage_ES419: code = "es"; break;
            case SetLanguage_IT: code = "it"; break;
            default: code = "en";
        }
    }
    static const char *const known[] = { "ru", "en", "de", "fr", "es", "it" };
    for (int i = 0; i < 6; i++) if (code.compare(0, 2, known[i]) == 0) return i;
    return 1;
}

/* for the journal: a part of a turn that makes a frame late */
template <class Fn> void Timed(const char *what, Fn f) {
    const u64 t = Now();
    f();
    if (const float s = Sec(t); s > 0.008f) base::Log("[turn] %s: %.0f ms", what, s * 1000);
}

/* ---- changed from outside ---- the theme, the switches of Ryazhahand and the airplane mode of the HOME menu are files, the state of the network
 * comes from a service. While the card is written to, even a look at the smallest file takes up to 0.2 s: a thread looks every two seconds,
 * the interface takes what it has seen */
struct Outside { base::Blob theme; status::Info net; ryazhenka::hand::Settings hand; };
ryazhenka::Later<Outside> g_look;
Outside Look() {
    Outside o;
    o.theme = base::ReadFile(look::kFile);
    o.net = status::Net();
#ifndef RYZ_HOST
    o.hand = ryazhenka::hand::load("sdmc:/config/ryazhahand/");
#endif
    return o;
}
void Take(const Outside &o) {
    if (look::Take(o.theme)) Dirty();
    status::TakeNet(o.net);
#ifndef RYZ_HOST
    snd::Take(o.hand);
#endif
}
void Outer() {
    if (Outside o; g_look.take(o)) Take(o);
    if (g_look.busy() || Sec(g_poll) < 2.f) return;
    g_poll = Now();
#ifdef RYZ_HOST
    Take(Look());                             /* the pictures of the stand are the same every time */
#else
    g_look.start(Look);
#endif
}

/* ---- «+» ---- */
enum { M_Check, M_Keep, M_Backup, M_Touch, M_Lang, M_Hide, M_About, M_Quit };
std::vector<Row> Rows() {
    return {
        { G::Refresh, T("Проверить обновления", "Check for updates", "Nach Updates suchen", "Rechercher des mises à jour", "Buscar actualizaciones", "Cerca aggiornamenti"), "",
          T("Спрашивает GitHub, вышла ли новая Ряженка.", "Asks GitHub whether a new Ryazhenka is out.", "Fragt GitHub, ob eine neue Ryazhenka da ist.", "Demande à GitHub si une nouvelle Ryazhenka est sortie.", "Pregunta a GitHub si hay una nueva Ryazhenka.", "Chiede a GitHub se è uscita una nuova Ryazhenka."), rel::Get().phase != rel::Phase::Checking },
        { G::Save, T("Оставлять мои настройки", "Leave my settings", "Meine Einstellungen behalten", "Garder mes réglages", "Conservar mis ajustes", "Mantieni le mie impostazioni"), "",
          T("Обновление не тронет то, что вы изменили. Выключите, чтобы получить настройки Ряженки.", "The update doesn't touch what you changed. Turn it off to get the settings of Ryazhenka.", "Das Update lässt deine Änderungen in Ruhe. Aus: es gelten die Einstellungen von Ryazhenka.",
            "La mise à jour ne touche pas à vos changements. Désactivez pour prendre les réglages de Ryazhenka.", "La actualización no toca lo que cambiaste. Desactívalo para usar los ajustes de Ryazhenka.", "L'aggiornamento non tocca le tue modifiche. Disattiva per avere le impostazioni di Ryazhenka."), true, false, false, sys::KeepSettings() },
        { G::Copy, T("Копия перед установкой", "Copy before installing", "Kopie vor der Installation", "Copie avant l'installation", "Copia antes de instalar", "Copia prima dell'installazione"), "",
          T("Папка atmosphere сохранится на карте: её можно вернуть в «Инструментах».", "The atmosphere folder is saved on the card: you can bring it back in Tools.", "Der Ordner atmosphere wird auf der Karte gesichert: Rückkehr in «Werkzeuge».",
            "Le dossier atmosphere est enregistré sur la carte : à rétablir dans « Outils ».", "La carpeta atmosphere se guarda en la tarjeta: se recupera en «Herramientas».", "La cartella atmosphere viene salvata sulla scheda: si ripristina in «Strumenti»."), true, false, false, sys::BackupFirst() },
        { G::Touch, T("Управление касанием", "Touch control", "Touch-Steuerung", "Commande tactile", "Control táctil", "Controllo touch"), "", "", true, false, false, sys::Touch() },
        { G::Globe, T("Язык", "Language", "Sprache", "Langue", "Idioma", "Lingua"), tools::LanguageName(), "" },
        { G::Show, T("Что показывать", "What to show", "Was angezeigt wird", "Éléments affichés", "Qué mostrar", "Cosa mostrare"), "",
          T("Выключенные карточки не видны, вернуть их можно здесь же.", "The cards that are off are not seen; bring them back here.", "Ausgeschaltete Karten sind nicht zu sehen, hier holst du sie zurück.", "Les cartes désactivées ne sont pas visibles ; on les rétablit ici.", "Las tarjetas desactivadas no se ven; aquí se recuperan.", "Le schede disattivate non si vedono; qui si ripristinano.") },
        { G::Info, T("О программе", "About", "Über das Programm", "À propos", "Acerca de", "Informazioni"), "", "" },
        { G::Power, T("Выйти из программы", "Quit the program", "Programm beenden", "Quitter le programme", "Salir del programa", "Esci dal programma"), "", "", !jobs::Now().hold },
    };
}
void Menu() {
    deck::Menu(Rows(), [](int row, int dir) {
        switch (row) {
            case M_Check: deck::Cap().Close(); rel::Check(); parts::Look(); snd::Play(snd::Look); break;
            case M_Keep: sys::SetKeepSettings(!sys::KeepSettings()); deck::Cap().Rows(Rows()); snd::Play(sys::KeepSettings() ? snd::On : snd::Off); break;
            case M_Backup: sys::SetBackupFirst(!sys::BackupFirst()); deck::Cap().Rows(Rows()); snd::Play(sys::BackupFirst() ? snd::On : snd::Off); break;
            case M_Touch: sys::SetTouch(!sys::Touch()); deck::Cap().Rows(Rows()); snd::Play(sys::Touch() ? snd::On : snd::Off); break;
            case M_Lang: deck::Cap().Close(); snd::Play(snd::Ok); tools::OpenLanguage(); break;
            case M_Hide: deck::Cap().Close(); snd::Play(snd::Ok); tools::OpenHide(); break;
            case M_About: deck::Cap().Close(); snd::Play(snd::Ok); tools::OpenAbout(); break;
            case M_Quit: deck::Cap().Close(); deck::Quit(); break;
        }
        (void)dir;
        Dirty();
    });
}

/* what this program downloads itself stops with it; the HOME menu goes on with its own */
std::string Stops() {
    if (const auto &j = jobs::Now(); j.on && fw::Get().load == rel::Load::Ready && j.id == "@fw:" + fw::Get().tag)
        return F(T("%s ещё распаковывается. Если выйти, скачанный архив останется на карте.", "%s is still being unpacked. If you quit, the downloaded archive stays on the card.", "%s wird noch entpackt. Beim Beenden bleibt das geladene Archiv auf der Karte.",
                   "%s : extraction en cours. Si vous quittez, l'archive téléchargée reste sur la carte.", "%s aún se está descomprimiendo. Si sales, el archivo descargado queda en la tarjeta.", "%s: estrazione in corso. Se esci, l'archivio scaricato resta sulla scheda."), j.title.c_str());
    else if (queue::Going() && !queue::Home())
        return T("Очередь остановится и продолжится при следующем запуске программы.", "The queue stops and goes on the next time you open the program.", "Die Warteschlange hält an und läuft beim nächsten Programmstart weiter.",
                 "La file s'arrête et reprendra au prochain lancement.", "La cola se detiene y continuará la próxima vez que abras el programa.", "La coda si ferma e riprende al prossimo avvio del programma.");
    else if (j.stop)
        return F(T("%s ещё скачивается. Если выйти, загрузка остановится.", "%s is still downloading. If you quit, the download stops.", "%s wird noch geladen. Beim Beenden stoppt der Download.", "%s : téléchargement en cours. Si vous quittez, il s'arrête.",
                   "%s aún se está descargando. Si sales, la descarga se detiene.", "%s è ancora in download. Se esci, il download si interrompe."), j.title.c_str());
    const auto going = [](rel::Load l) { return l == rel::Load::Running || l == rel::Load::Waiting || l == rel::Load::Verifying; };
    std::string what;
    if (const auto f = fw::Get(); f.here && going(f.load)) what = F(T("Прошивка %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s", "Firmware %s"), f.tag.c_str());
    else if (const auto r = rel::Get(); !r.home && going(r.load)) what = "Ryazhenka " + r.rel.tag;
    if (what.empty()) return what;
    return F(T("%s ещё загружается. Если выйти, загрузка продолжится при следующем запуске программы.", "%s is still downloading. If you quit, it goes on the next time you open the program.", "%s wird noch geladen. Nach dem Beenden geht es beim nächsten Start weiter.",
               "%s : téléchargement en cours. Si vous quittez, il reprendra au prochain lancement.", "%s aún se está descargando. Si sales, continuará la próxima vez que abras el programa.", "%s è ancora in download. Se esci, riprenderà al prossimo avvio."), what.c_str());
}

}  // namespace

void Language() { SetLang(LangNow()); TextReset(); Dirty(); }

bool Start(int tab) {
    if (g_on) return true;
    if (!gfx::Init()) return false;
    gfx::PoolOpen(kGlyphBytes + kPictures + emblem::Bytes());   /* no memory — without the pictures, everything else works */
    if (!text::Init() && !text::Ready()) { base::Log("[app] no fonts"); gfx::PoolClose(); gfx::Exit(); return false; }
    look::Start();
    Language();
    status::Start();
    snd::Start();                             /* no output — it stays silent */
    Take(Look());
    g_poll = Now();
    rel::Start();
    fw::Start();
    queue::Start();
    jobs::Guard(queue::Alone);
    deck::Setup s;
    s.badge = G::Refresh;
    s.title = "Ryazhenka";
    s.note = [] {
        const auto st = rel::Get();
        std::string n = st.run.tag;
        if (!st.run.system.empty()) n += (n.empty() ? "" : " · ") + st.run.system;
        return n;
    };
    s.tabs = { &pages::Update(), &pages::Parts(), &pages::Tools() };
    s.menu = Menu;
    s.quit = Close;
    s.stay = [] { return jobs::Now().hold; };
    s.stops = Stops;
    s.guest = tab >= 0;
    sys::Guest(s.guest);
    g_done = false;
    if (!deck::Open(s, tab == Firmware ? 1 : std::max(tab, 0))) { base::Log("[app] the interface did not open"); snd::Stop(); status::Stop(); fw::Stop(); rel::Stop(); gfx::PoolClose(); gfx::Exit(); return false; }
    g_on = true;
    if (tab == Firmware) parts::OpenFirmware();
    pack::Late([](const jobs::End &e) {
        std::string s;
        for (auto &n : e.notes) s += (s.empty() ? "" : " ") + n;
        if (!s.empty()) deck::Tell(G::Check, T("Старое убрано", "Leftovers are removed", "Altes ist entfernt", "Anciens fichiers retirés", "Restos eliminados", "Vecchi file rimossi"), s);
    });
    return true;
}
void Stop() {
    if (!g_on) return;
    g_on = false;
    pack::Stop();
    queue::Stop();
    fw::Stop();
    rel::Stop();
    parts::Stop();
    g_look.stop();
    latest::Stop();
    sys::Stop();
    deck::Close();
    snd::Stop();
    status::Stop();
    emblem::Stop();
    gfx::PoolClose();
    gfx::Exit();
}
void Turn(u64 down, bool left, bool right, bool up, bool dn, bool touch, float x, float y) {
    if (!g_on) return;
    Timed("outside", Outer);
    Timed("status", status::Poll);
    snd::Poll();
    Timed("jobs", jobs::Poll);
    pack::Poll();
    parts::Turn();
    if (g_close && !jobs::Now().on) g_done = true;
    if (sys::Fresh()) Dirty();
    Timed("emblems", emblem::Make);
    static float fx = 0, fy = 0;
    if (touch) { fx = x; fy = y; }            /* a finger that has left the screen has no place any more: it left from where it was */
    if (touch || g_finger) {
        const u64 b = sys::Touch() ? deck::Touch(touch, fx, fy) : 0;
        g_finger = touch;
        down |= b;
        Keep(0.1f);
    }
    Timed("pages", [&] { deck::Update(down, left, right, up, dn); });
}
void Draw(float alpha) { if (g_on) deck::Frame(alpha); }
bool Busy() { return g_on && deck::Busy(); }
bool Done() { return g_done; }
void Leave() { g_done = true; }
void Close() {
    if (!g_on || !jobs::Now().on) { g_done = true; return; }
    const bool write = jobs::Now().hold;
    g_close = true;
    jobs::Last();
    if (write) deck::Say(G::Power, T("Закончим запись на карту и закроемся", "Will close when the card is written", "Wird nach dem Schreiben geschlossen", "Fermeture dès la fin de l'écriture", "Se cerrará al terminar de escribir", "Si chiuderà a scrittura finita"));
}

}
