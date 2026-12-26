/*
 * Ryazhenka Updater — the tab «Components» (see parts.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "parts.hpp"
#include "latest.hpp"
#include "base.hpp"
#include "fw.hpp"
#include "pages.hpp"
#include "pack.hpp"
#include "rel.hpp"
#include "snd.hpp"
#include "sys.hpp"
#include "tools.hpp"
#include "ryazhenka_later.hpp"
#include <algorithm>
#include <cstring>
#include <json.hpp>
#include <cctype>
#include <map>
#include <memory>
#include <set>
#include <utility>
#ifndef RYZ_HOST
#include <filesystem>
#include "constants.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "rel_load.hpp"
#include "ryazhenka_catalog.hpp"
#include "utils.hpp"
#endif

namespace parts {
using namespace kit;
using Json = nlohmann::ordered_json;
using shelf::Button;
using shelf::Item;
using emblem::E;
namespace {

enum Group { System, Overlays, Apps, Cheats, Mine };
enum { B_Install = 1, B_Open, B_Remove, B_Stop };
using Six = const char *[6];
struct Meta {
    const char *key;                          /* how the entry of nx-links.json begins */
    G icon; E pict; Group group; After after;
    const char *path;                         /* the file that tells it is on the card, «a|b» — either; nullptr — cannot tell */
    Six sub, about;
    const char *name = nullptr;               /* called so instead of the title of the entry */
};
/* the titles are names and stay as they are; what a thing is for is told in the language of the console */
const Meta kMeta[] = {
    { "Atmosphère RYZ", G::Shield, E::Ryz, System, After::Boot, nullptr,
      { "Прошивка только для Ряженки", "Firmware for Ryazhenka only", "Firmware nur für Ryazhenka", "Firmware réservé à Ryazhenka", "Firmware solo para Ryazhenka", "Firmware solo per Ryazhenka" },
      { "Наша сборка Atmosphère: ядро, загрузчик программ и системные модули, на которых держится Ряженка. Обычно обновляется вместе со всем паком; отдельно ставьте, если вышла новая сборка, а пак ещё нет.",
        "Our build of Atmosphère: the kernel, the program loader and the system modules Ryazhenka stands on. It usually comes with the whole pack; install it separately when a new build is out and the pack is not.",
        "Unser Atmosphère-Build: Kernel, Programmlader und Systemmodule, auf denen Ryazhenka läuft. Kommt normalerweise mit dem ganzen Paket; einzeln nur, wenn ein neuer Build vor dem Paket erscheint.",
        "Notre version d'Atmosphère : le noyau, le chargeur et les modules système de Ryazhenka. Elle arrive d'habitude avec le pack ; installez-la seule si elle sort avant lui.",
        "Nuestra compilación de Atmosphère: el núcleo, el cargador y los módulos del sistema de Ryazhenka. Suele llegar con el paquete completo; instálala por separado si sale antes que él.",
        "La nostra build di Atmosphère: kernel, caricatore e moduli di sistema su cui si regge Ryazhenka. Di solito arriva con il pacchetto; installala a parte se esce prima." } },
    { "Atmosphère —", G::Shield, E::Atmos, System, After::Boot, nullptr,
      { "Оригинальная версия", "The original version", "Die Originalversion", "La version originale", "La versión original", "La versione originale" },
      { "Atmosphère от её авторов, без наших изменений. На Ряженке не нужна: заменит нашу сборку, и часть возможностей пропадёт.",
        "Atmosphère from its authors, without our changes. Not needed on Ryazhenka: it replaces our build and some features go away.",
        "Atmosphère von den Autoren, ohne unsere Änderungen. Auf Ryazhenka nicht nötig: ersetzt unseren Build, einige Funktionen fallen weg.",
        "Atmosphère de ses auteurs, sans nos modifications. Inutile sur Ryazhenka : elle remplace notre version et des fonctions disparaissent.",
        "Atmosphère de sus autores, sin nuestros cambios. No hace falta en Ryazhenka: reemplaza nuestra compilación y se pierden funciones.",
        "Atmosphère dei suoi autori, senza le nostre modifiche. Non serve su Ryazhenka: sostituisce la nostra build e alcune funzioni spariscono." } },
    { "Hekate RYZ", G::Bolt, E::Sword, System, After::Restart, "/bootloader/update.bin",
      { "Загрузчик и меню Nyx, только для Ряженки", "Bootloader and the Nyx menu, for Ryazhenka only", "Bootloader und Nyx-Menü, nur für Ryazhenka", "Chargeur et menu Nyx, réservé à Ryazhenka", "Cargador y menú Nyx, solo para Ryazhenka", "Bootloader e menu Nyx, solo per Ryazhenka" },
      { "С него начинается включение консоли: выбор прошивки, резервные копии памяти, разметка карты. Наша сборка в цветах Ряженки. Новый Hekate запустится при следующем включении.",
        "The console starts from it: choosing the firmware, backups of the memory, partitioning the card. Our build in Ryazhenka colours. The new Hekate starts the next time the console is turned on.",
        "Damit startet die Konsole: Firmware-Auswahl, Speichersicherungen, Partitionierung der Karte. Unser Build in Ryazhenka-Farben. Das neue Hekate startet beim nächsten Einschalten.",
        "La console démarre avec lui : choix du firmware, sauvegardes de la mémoire, partitions de la carte. Notre version aux couleurs de Ryazhenka, active au prochain démarrage.",
        "La consola arranca con él: elegir firmware, copias de la memoria, particiones de la tarjeta. Nuestra versión con los colores de Ryazhenka; se usa en el próximo encendido.",
        "La console parte da qui: scelta del firmware, backup della memoria, partizioni della scheda. La nostra build con i colori di Ryazhenka, attiva alla prossima accensione." } },
    { "Hekate — основной payload", G::Bolt, E::Hekate, System, After::Nothing, "/bootloader/hekate_ctcaer.bin",
      { "Основной payload от CTCaer", "The main payload by CTCaer", "Haupt-Payload von CTCaer", "Payload principal de CTCaer", "Payload principal de CTCaer", "Payload principale di CTCaer" },
      { "Один файл оригинального Hekate. Пригодится, чтобы запустить его через программатор или из меню payload-файлов.",
        "A single file of the original Hekate. Useful to start it with an injector or from the payload menu.",
        "Eine einzelne Datei des originalen Hekate. Nützlich zum Starten per Injector oder aus dem Payload-Menü.",
        "Un seul fichier du Hekate original. Utile pour le lancer avec un injecteur ou depuis le menu des payloads.",
        "Un único archivo del Hekate original. Útil para iniciarlo con un inyector o desde el menú de payloads.",
        "Un solo file dell'Hekate originale. Utile per avviarlo con un injector o dal menu dei payload." } },
    { "Lockpick_RCM", G::Key, E::Lockpick, System, After::Nothing, "/bootloader/payloads/Lockpick_RCM.bin",
      { "Ключи консоли", "The keys of the console", "Schlüssel der Konsole", "Les clés de la console", "Las claves de la consola", "Le chiavi della console" },
      { "Сохраняет ключи вашей консоли в файл prod.keys: их просят программы для работы с образами игр и эмуляторы. Запускается из Hekate, раздел Payloads.",
        "Saves the keys of your console to prod.keys: programs that work with game images and emulators ask for them. Started from Hekate, Payloads.",
        "Speichert die Schlüssel deiner Konsole in prod.keys, die Programme für Spielabbilder und Emulatoren brauchen. Start aus Hekate, Payloads.",
        "Enregistre les clés de votre console dans prod.keys, demandées par les outils d'images de jeux et les émulateurs. Se lance depuis Hekate, Payloads.",
        "Guarda las claves de tu consola en prod.keys, que piden los programas de imágenes de juegos y los emuladores. Se inicia desde Hekate, Payloads.",
        "Salva le chiavi della console in prod.keys, richieste dai programmi per le immagini dei giochi e dagli emulatori. Si avvia da Hekate, Payloads." } },
    { "TegraExplorer", G::Folder, E::Explorer, System, After::Nothing, "/bootloader/payloads/TegraExplorer.bin",
      { "Файловый менеджер до запуска системы", "A file manager before the system starts", "Dateimanager vor dem Systemstart", "Gestionnaire de fichiers avant le système", "Gestor de archivos antes del sistema", "Gestore di file prima del sistema" },
      { "Открывает карту и память консоли ещё до запуска системы: скопировать, удалить или вернуть файл, когда консоль не загружается. Запускается из Hekate, раздел Payloads.",
        "Opens the card and the memory before the system starts: copy, delete or bring back a file when the console doesn't boot. Started from Hekate, Payloads.",
        "Öffnet Karte und Speicher vor dem Systemstart: Dateien kopieren, löschen oder zurückholen, wenn die Konsole nicht startet. Start aus Hekate, Payloads.",
        "Ouvre la carte et la mémoire avant le système : copier, supprimer ou rétablir un fichier quand la console ne démarre pas. Se lance depuis Hekate, Payloads.",
        "Abre la tarjeta y la memoria antes del sistema: copiar, borrar o recuperar un archivo cuando la consola no arranca. Se inicia desde Hekate, Payloads.",
        "Apre la scheda e la memoria prima del sistema: copiare, eliminare o ripristinare un file quando la console non parte. Si avvia da Hekate, Payloads." } },
    { "Ryazhenka Tuner", G::Wrench, E::Tuner, Overlays, After::Nothing, "/switch/.packages/Ryazhenkabestcfw Tuner/package.ini",
      { "Мультитул в меню Ryazhahand", "A multitool in the Ryazhahand menu", "Multitool im Ryazhahand-Menü", "Un multi-outil dans le menu Ryazhahand", "Una multiherramienta en el menú Ryazhahand", "Un multiuso nel menu Ryazhahand" },
      { "Пакет для меню оверлеев: кривые вентилятора, загрузка модулей и программ, моды для Zelda, память и другие системные настройки. Открывается в Ryazhahand, на странице пакетов.",
        "A package for the overlay menu: fan curves, downloads of modules and programs, mods for Zelda, memory and other system settings. Opens in Ryazhahand, on the page of packages.",
        "Ein Paket für das Overlay-Menü: Lüfterkurven, Downloads von Modulen und Programmen, Mods für Zelda, Speicher und weitere Systemeinstellungen. Zu finden in Ryazhahand auf der Paketseite.",
        "Un paquet pour le menu des overlays : courbes du ventilateur, téléchargement de modules et programmes, mods pour Zelda, mémoire et autres réglages. S'ouvre dans Ryazhahand, page des paquets.",
        "Un paquete para el menú de overlays: curvas del ventilador, descarga de módulos y programas, mods para Zelda, memoria y otros ajustes. Se abre en Ryazhahand, en la página de paquetes.",
        "Un pacchetto per il menu degli overlay: curve della ventola, download di moduli e programmi, mod per Zelda, memoria e altre impostazioni. Si apre in Ryazhahand, nella pagina dei pacchetti." } },
    { "Ryazhahand", G::Layers, E::Hand, Overlays, After::Restart, "/switch/.overlays/ovlmenu.ovl",
      { "Меню оверлеев", "The overlay menu", "Das Overlay-Menü", "Le menu des overlays", "El menú de overlays", "Il menu degli overlay" },
      { "Меню поверх игры: оверлеи, пакеты с настройками, темы и обои. Открывается сочетанием кнопок, по умолчанию L + R + крестовина вверх.",
        "A menu over the game: overlays, packages with settings, themes and wallpapers. Opens with a button combination, by default L + R + Up on the D-pad.",
        "Ein Menü über dem Spiel: Overlays, Pakete, Themen und Hintergründe. Öffnet per Tastenkombination, standardmäßig L + R + Steuerkreuz oben.",
        "Un menu par-dessus le jeu : overlays, paquets de réglages, thèmes et fonds. S'ouvre avec une combinaison, par défaut L + R + haut sur la croix.",
        "Un menú sobre el juego: overlays, paquetes de ajustes, temas y fondos. Se abre con una combinación, por defecto L + R + arriba en la cruceta.",
        "Un menu sopra il gioco: overlay, pacchetti di impostazioni, temi e sfondi. Si apre con una combinazione, di norma L + R + su sulla croce direzionale." } },
    { "Sys-clk", G::Gauge, E::Rcu, Overlays, After::Restart, "/switch/.overlays/ryazha-clk.ovl",
      { "Частоты процессора, видеочипа и памяти", "CPU, GPU and memory clocks", "Takte von CPU, GPU und Speicher", "Fréquences CPU, GPU et mémoire", "Frecuencias de CPU, GPU y memoria", "Frequenze di CPU, GPU e memoria" },
      { "Держит частоты, которые вы выбрали: свои для каждой игры, для дока и портативного режима. Меняются на ходу из оверлея.",
        "Keeps the clocks you chose: separate for every game, docked and handheld. Changed on the fly from the overlay.",
        "Hält die gewählten Takte: getrennt je Spiel, für Dock und Handheld. Lässt sich im Overlay im laufenden Spiel ändern.",
        "Garde les fréquences choisies : par jeu, sur le dock et en mode portable. Se règle à la volée depuis l'overlay.",
        "Mantiene las frecuencias elegidas: por juego, en la base y en portátil. Se cambian al vuelo desde el overlay.",
        "Mantiene le frequenze scelte: per ogni gioco, nel dock e in portatile. Si cambiano al volo dall'overlay." }, "Ryazha-clk" },
    { "Fizeau", G::Drop, E::Fizz, Overlays, After::Restart, "/switch/.overlays/Fizeau.ovl",
      { "Цвет экрана", "Screen colours", "Bildschirmfarben", "Couleurs de l'écran", "Color de la pantalla", "Colori dello schermo" },
      { "Цветовая температура, насыщенность, контраст и яркость экрана, отдельно для дня и ночи и для телевизора.",
        "Colour temperature, saturation, contrast and brightness, separate for day and night and for the TV.",
        "Farbtemperatur, Sättigung, Kontrast und Helligkeit, getrennt für Tag und Nacht und für den Fernseher.",
        "Température de couleur, saturation, contraste et luminosité, séparés pour le jour, la nuit et la télévision.",
        "Temperatura de color, saturación, contraste y brillo, aparte para el día, la noche y el televisor.",
        "Temperatura colore, saturazione, contrasto e luminosità, separati per giorno, notte e TV." } },
    { "EdiZon", G::Wand, E::Bulb, Overlays, After::Nothing, "/switch/.overlays/ovlEdiZon.ovl",
      { "Включение читов в игре", "Turns cheats on in the game", "Schaltet Cheats im Spiel ein", "Active les triches en jeu", "Activa trucos en el juego", "Attiva i trucchi nel gioco" },
      { "Включает и выключает читы, которые лежат на карте, прямо во время игры. Показывает температуры, частоты и сеть. Сами коды скачиваются здесь же, в карточке «Читы для игр».",
        "Turns the cheats on the card on and off right during the game. Shows temperatures, clocks and the network. The codes themselves are downloaded here too, on the card «Cheats for games».",
        "Schaltet die Cheats auf der Karte mitten im Spiel ein und aus. Zeigt Temperaturen, Takte und Netzwerk. Die Codes selbst gibt es ebenfalls hier, unter «Cheats für Spiele».",
        "Active et désactive en plein jeu les triches présentes sur la carte. Affiche les températures, les fréquences et le réseau. Les codes se téléchargent ici aussi, carte « Triches pour les jeux ».",
        "Activa y desactiva durante el juego los trucos que hay en la tarjeta. Muestra temperaturas, frecuencias y la red. Los códigos se descargan aquí mismo, en «Trucos para juegos».",
        "Attiva e disattiva durante il gioco i trucchi presenti sulla scheda. Mostra temperature, frequenze e rete. I codici si scaricano sempre qui, nella scheda «Trucchi per i giochi»." } },
    { "ReverseNX-RT", G::Tv, E::Reverse, Overlays, After::Restart, "/switch/.overlays/ReverseNX-RT-ovl.ovl",
      { "Режим дока без дока", "Docked mode without a dock", "Dock-Modus ohne Dock", "Mode dock sans dock", "Modo base sin base", "Modalità dock senza dock" },
      { "Говорит игре, что консоль в доке или в руках, что бы ни было на самом деле: чёткая картинка на ходу или меньше нагрузки у телевизора.",
        "Tells the game that the console is docked or handheld regardless of what it is: a sharper picture on the go or less load at the TV.",
        "Meldet dem Spiel Dock oder Handheld, egal was stimmt: schärferes Bild unterwegs oder weniger Last am Fernseher.",
        "Indique au jeu que la console est sur le dock ou portable, quoi qu'il en soit : image plus nette en voyage ou moins de charge sur la télé.",
        "Le dice al juego que está en la base o en portátil, sea cierto o no: mejor imagen fuera de casa o menos carga en la tele.",
        "Dice al gioco che la console è nel dock o in portatile, qualunque sia la realtà: immagine più nitida in viaggio o meno carico sulla TV." } },
    { "RyazhaTune", G::Music, E::Tune, Overlays, After::Restart, "/switch/.overlays/RyazhTune-Overlay.ovl",
      { "Музыка поверх игры", "Music over the game", "Musik über dem Spiel", "Musique par-dessus le jeu", "Música sobre el juego", "Musica sopra il gioco" },
      { "Играет вашу музыку с карты, пока вы в игре или в меню: списки, перемотка, громкость, пауза игры не нужна.", "Plays your music from the card while you are in a game or in the menu: playlists, seeking, volume, no need to pause the game.",
        "Spielt Musik von der Karte im Spiel oder Menü: Listen, Spulen, Lautstärke, ohne das Spiel anzuhalten.", "Joue votre musique de la carte en jeu ou dans le menu : listes, avance, volume, sans mettre le jeu en pause.",
        "Reproduce tu música de la tarjeta en el juego o en el menú: listas, avance, volumen, sin pausar el juego.", "Riproduce la musica dalla scheda in gioco o nel menu: playlist, avanzamento, volume, senza mettere in pausa." } },
    { "ovlSysmodules", G::Puzzle, E::Sysmodules, Overlays, After::Nothing, "/switch/.overlays/ovlSysmodules.ovl",
      { "Включение модулей", "Turns modules on and off", "Module ein- und ausschalten", "Active et désactive les modules", "Activa y desactiva módulos", "Attiva e disattiva i moduli" },
      { "Включает и выключает системные модули прямо из меню оверлеев и показывает, какие работают сейчас.", "Turns system modules on and off right from the overlay menu and shows which are running now.", "Schaltet Systemmodule im Overlay-Menü ein und aus und zeigt, welche laufen.",
        "Active et désactive les modules système depuis le menu des overlays et montre ceux qui tournent.", "Activa y desactiva los módulos del sistema desde el menú de overlays y muestra cuáles funcionan.", "Attiva e disattiva i moduli di sistema dal menu degli overlay e mostra quali sono in funzione." } },
    { "Mission Control", G::Pad, E::Mission, Overlays, After::Restart, "/atmosphere/contents/010000000000bd00/exefs.nsp",
      { "Контроллеры других приставок", "Controllers of other consoles", "Controller anderer Konsolen", "Manettes d'autres consoles", "Mandos de otras consolas", "Controller di altre console" },
      { "Подключает по Bluetooth геймпады PlayStation, Xbox, Wii и другие без переходника. Подключаются там же, где обычные контроллеры.",
        "Connects PlayStation, Xbox, Wii and other gamepads over Bluetooth without an adapter, in the same place as ordinary controllers.",
        "Verbindet Controller von PlayStation, Xbox, Wii und anderen per Bluetooth ohne Adapter, dort, wo auch normale Controller gekoppelt werden.",
        "Connecte en Bluetooth les manettes PlayStation, Xbox, Wii et autres sans adaptateur, au même endroit que les manettes ordinaires.",
        "Conecta por Bluetooth mandos de PlayStation, Xbox, Wii y otros sin adaptador, en el mismo sitio que los normales.",
        "Collega via Bluetooth i controller PlayStation, Xbox, Wii e altri senza adattatore, nello stesso posto di quelli normali." } },
    { "Ryazha Status Monitor", G::Chart, E::Monitor, Overlays, After::Nothing, "/switch/.overlays/Ryazha-Status-Monitor.ovl",
      { "Кадры, частоты и температуры", "Frames, clocks and temperatures", "Bilder, Takte und Temperaturen", "Images, fréquences et températures", "Fotogramas, frecuencias y temperaturas", "Fotogrammi, frequenze e temperature" },
      { "Показывает поверх игры частоту кадров, нагрузку, частоты, температуры и расход батареи. Есть большой, малый и строчный вид.",
        "Shows the frame rate, load, clocks, temperatures and battery drain over the game. Big, small and one-line views.",
        "Zeigt über dem Spiel Bildrate, Last, Takte, Temperaturen und Akkuverbrauch. Groß, klein oder als Zeile.",
        "Affiche par-dessus le jeu les images par seconde, la charge, les fréquences, les températures et la batterie. Grand, petit ou en ligne.",
        "Muestra sobre el juego fotogramas, carga, frecuencias, temperaturas y consumo de batería. Vista grande, pequeña o en línea.",
        "Mostra sopra il gioco fotogrammi, carico, frequenze, temperature e consumo della batteria. Vista grande, piccola o a riga." } },
    { "FPSLocker", G::Pulse, E::Fps, Overlays, After::Restart, "/switch/.overlays/FPSLocker.ovl",
      { "Частота кадров в играх", "Frame rate in games", "Bildrate in Spielen", "Images par seconde en jeu", "Fotogramas en los juegos", "Fotogrammi nei giochi" },
      { "Меняет предел кадров в игре: 60 вместо 30, где хватает мощности, или ровные 40. Частота экрана подстраивается под игру.",
        "Changes the frame limit of a game: 60 instead of 30 where there is enough power, or a steady 40. The screen rate follows the game.",
        "Ändert das Bildlimit eines Spiels: 60 statt 30, wo die Leistung reicht, oder stabile 40. Die Bildschirmfrequenz passt sich an.",
        "Change la limite d'images d'un jeu : 60 au lieu de 30 si la puissance suffit, ou 40 stables. La fréquence de l'écran suit le jeu.",
        "Cambia el límite de fotogramas: 60 en vez de 30 donde alcanza la potencia, o 40 estables. La frecuencia de la pantalla sigue al juego.",
        "Cambia il limite di fotogrammi: 60 invece di 30 dove la potenza basta, o 40 stabili. La frequenza dello schermo segue il gioco." } },
    { "SwitchWave", G::Film, E::Player, Apps, After::Nothing, "/switch/SwitchWave/SwitchWave.nro",
      { "Видео с карты и из сети", "Video from the card and the network", "Videos von Karte und Netzwerk", "Vidéos de la carte et du réseau", "Vídeo de la tarjeta y de la red", "Video dalla scheda e dalla rete" },
      { "Медиаплеер, в котором видео разбирает видеочип консоли, вплоть до 4K. Открывает фильмы с карты, с внешнего диска и с компьютера по сети, понимает субтитры и несколько звуковых дорожек.",
        "A media player where the video chip of the console does the decoding, up to 4K. Opens films from the card, an external drive and a computer over the network, with subtitles and several audio tracks.",
        "Ein Mediaplayer, bei dem der Videochip dekodiert, bis zu 4K. Öffnet Filme von Karte, externem Laufwerk und Computer im Netz, mit Untertiteln und mehreren Tonspuren.",
        "Un lecteur où la puce vidéo de la console décode, jusqu'en 4K. Ouvre les films de la carte, d'un disque externe et d'un ordinateur du réseau, avec sous-titres et plusieurs pistes audio.",
        "Un reproductor en el que decodifica el chip de vídeo, hasta 4K. Abre películas de la tarjeta, de un disco externo y de un ordenador en red, con subtítulos y varias pistas de audio.",
        "Un lettore in cui decodifica il chip video, fino al 4K. Apre film dalla scheda, da un disco esterno e da un computer in rete, con sottotitoli e più tracce audio." } },
    { "Minecraft Shader Studio", G::Cube, E::Prism, Apps, After::Nothing, "/atmosphere/contents/0100d71004694000/exefs/subsdk9",
      { "Онлайн для Minecraft 1.21.130", "Online for Minecraft 1.21.130", "Online für Minecraft 1.21.130", "Jeu en ligne pour Minecraft 1.21.130", "Juego en línea para Minecraft 1.21.130", "Online per Minecraft 1.21.130" },
      { "Мод для Minecraft: игра по сети в версии 1.21.130, для других версий он не подходит. Если игра не запускается, держите L при её открытии — мод не загрузится.",
        "A mod for Minecraft: online play in version 1.21.130, it does not fit other versions. If the game doesn't start, hold L while opening it and the mod is not loaded.",
        "Eine Mod für Minecraft: Online-Spiel in Version 1.21.130, für andere Versionen ungeeignet. Startet das Spiel nicht, beim Öffnen L halten, dann wird die Mod nicht geladen.",
        "Un mod pour Minecraft : jeu en ligne en version 1.21.130, il ne convient pas aux autres. Si le jeu ne démarre pas, maintenez L à l'ouverture et le mod ne se charge pas.",
        "Un mod para Minecraft: juego en línea en la versión 1.21.130, no sirve para otras. Si el juego no arranca, mantén L al abrirlo y el mod no se carga.",
        "Una mod per Minecraft: gioco online nella versione 1.21.130, non adatta ad altre. Se il gioco non parte, tieni premuto L all'apertura e la mod non viene caricata." } },
    { "PPSSPP", G::Handheld, E::Leaves, Apps, After::Nothing, "/switch/ppsspp/PPSSPP.nro|/switch/PPSSPP_GL.nro",
      { "Игры PSP", "PSP games", "PSP-Spiele", "Jeux PSP", "Juegos de PSP", "Giochi PSP" },
      { "Эмулятор PlayStation Portable: ваши образы игр в повышенном разрешении, сохранения в любой момент.", "A PlayStation Portable emulator: your game images in higher resolution, saves at any moment.", "Ein PlayStation-Portable-Emulator: deine Abbilder in höherer Auflösung, Speichern jederzeit.",
        "Un émulateur de PlayStation Portable : vos images de jeux en meilleure résolution, sauvegarde à tout moment.", "Un emulador de PlayStation Portable: tus imágenes de juegos con más resolución y guardado en cualquier momento.", "Un emulatore di PlayStation Portable: le tue immagini in risoluzione più alta, salvataggi in ogni momento." } },
    { "RyazhaAI", G::Spark, E::Milk, Apps, After::Nothing, "/switch/RyazhaAI/ryazha-ai.nro|/switch/ryazha-ai.nro",
      { "Помощник Ряженки", "The assistant of Ryazhenka", "Der Assistent von Ryazhenka", "L'assistant de Ryazhenka", "El asistente de Ryazhenka", "L'assistente di Ryazhenka" },
      { "Открывает в браузере консоли чат, который знает Ряженку: разгон, оверлеи, установку игр и эмуляторы. Нужен интернет.", "Opens a chat in the browser of the console that knows Ryazhenka: clocks, overlays, installing games and emulators. Needs the internet.",
        "Öffnet im Browser der Konsole einen Chat, der Ryazhenka kennt: Takte, Overlays, Spieleinstallation und Emulatoren. Braucht Internet.", "Ouvre dans le navigateur de la console un chat qui connaît Ryazhenka : fréquences, overlays, installation de jeux et émulateurs. Nécessite Internet.",
        "Abre en el navegador de la consola un chat que conoce Ryazhenka: frecuencias, overlays, instalación de juegos y emuladores. Necesita Internet.", "Apre nel browser della console una chat che conosce Ryazhenka: frequenze, overlay, installazione di giochi ed emulatori. Serve Internet." } },
};
const char *Of(const Six &s) { return T(s[0], s[1], s[2], s[3], s[4], s[5]); }
const Meta *MetaOf(const std::string &key) {
    for (auto &m : kMeta) if (key.compare(0, strlen(m.key), m.key) == 0) return &m;
    return nullptr;
}

/* «@download_to:/switch/a.nro:@latest_asset:OWNER/REPO#x» → OWNER/REPO; a direct GitHub link too */
std::string RepoOf(const std::string &url) {
    const size_t mark = url.find("@latest_asset:"), hub = url.find("github.com/");
    size_t at = mark != std::string::npos ? mark + 14 : hub != std::string::npos ? hub + 11 : std::string::npos;
    if (at == std::string::npos) return "";
    const size_t slash = url.find('/', at);
    if (slash == std::string::npos) return "";
    return url.substr(at, url.find_first_of("/#", slash + 1) - at);
}
/* …/releases/download/<tag>/<file> → tag */
std::string TagOf(const std::string &url) {
    static constexpr char mark[] = "/releases/download/";
    const size_t at = url.find(mark), from = at + sizeof(mark) - 1;
    return at == std::string::npos ? "" : url.substr(from, url.find('/', from) - from);
}
/* the user's own links are deleted from the file, the others come with the program */
struct Entry { Source src; const Meta *meta = nullptr; Group group = Apps; bool own = false; std::string note, list; };

std::vector<Entry> g_all;
u32 g_gen = 1;
bool g_read = false;
int g_updates = 0;                            /* how many have something newer */
std::map<std::string, std::string> g_ver;     /* what VersionOf has told: the files are read again after a change */
ryazhenka::Later<std::map<std::string, std::string>> g_look;      /* the same once more, away from the interface: all of them take 0.15 s */
bool g_again = false;

/* the first place of «a|b» where the program is, and its version; it is nowhere — the first place and an empty version */
std::string PlaceOf(const std::string &all, std::string &ver) {
    for (size_t at = 0; at != std::string::npos;) {
        const size_t bar = all.find('|', at);
        const std::string one = all.substr(at, bar == std::string::npos ? bar : bar - at);
        auto i = g_ver.find(one);
        if (i == g_ver.end()) i = g_ver.emplace(one, VersionOf(one)).first;
        if (!i->second.empty()) { ver = i->second; return one; }
        at = bar == std::string::npos ? bar : bar + 1;
    }
    ver.clear();
    return all.substr(0, all.find('|'));
}
/* the version on the card: empty — not there, «?» — there, but it does not tell */
std::string Have(const Entry &e, std::string *path = nullptr) {
    std::string v, p;
    if (e.meta && e.meta->pict == E::Ryz) v = latest::Short(rel::Get().run.tag);         /* it is what the console runs */
    else if (e.meta && e.meta->path) p = PlaceOf(e.meta->path, v);
    if (path) *path = p;
    return v;
}

/* something was put on the card. The files of that one are read at once; its archive may have brought others too — they wait until the queue is over */
void Put(const Entry *e) {
    if (e && e->meta && e->meta->path) {
        const std::string all = e->meta->path;
        for (size_t at = 0; at < all.size();) { const size_t bar = std::min(all.find('|', at), all.size()); g_ver.erase(all.substr(at, bar - at)); at = bar + 1; }
    }
    g_gen++;
    g_again = true;
}
bool Busy();
/* once a turn */
void Reread() {
    std::map<std::string, std::string> now;
    if (g_look.take(now) && !g_again)         /* put in the meantime: what was read is old already */
        for (auto &[path, ver] : now) if (const auto i = g_ver.find(path); i != g_ver.end() && i->second != ver) { i->second = ver; g_gen++; }
    if (!g_again || g_look.busy() || jobs::Now().on || Busy()) return;
    g_again = false;
    std::vector<std::string> all;
    for (auto &i : g_ver) all.push_back(i.first);
    g_look.start([all] { std::map<std::string, std::string> v; for (auto &p : all) v[p] = VersionOf(p); return v; });
}

void Ask() {
    std::vector<std::string> repos;
    for (auto &e : g_all) if (const std::string r = RepoOf(e.src.url); !r.empty() && !e.own) repos.push_back(r);
    latest::Ask(repos);
}

Json ReadLinks() {
#ifdef RYZ_HOST
    const char *file = getenv("RYZ_LINKS");   /* the PC stand says where the list is */
    const base::Blob b = base::ReadFile(file ? file : "nx-links/nx-links.json");
    return Json::parse(b.begin(), b.end(), nullptr, false);
#else
    return ryazhenka::catalog::loadNxLinks();
#endif
}
constexpr char kOwn[] = "/config/aio-switch-updater/custom_packs.json";
Json ReadOwn() {
    const base::Blob b = base::ReadFile((std::string("sdmc:") + kOwn).c_str());
    Json j = b.empty() ? Json::object() : Json::parse(b.begin(), b.end(), nullptr, false);
    return j.is_object() ? j : Json::object();
}
void Read() {
    g_all.clear();
    const Json j = ReadLinks();
    auto add = [](const Json &links, Kind kind, Group group, const char *own = nullptr) {
        if (!links.is_object()) return;
        for (auto it = links.begin(); it != links.end(); ++it) {
            if (!it->is_string()) continue;
            Entry e;
            e.src.id = it.key(); e.src.url = it->get<std::string>(); e.src.kind = kind;
            e.meta = own ? nullptr : MetaOf(e.src.id);
            e.group = e.meta ? e.meta->group : group;
            const size_t dash = e.src.id.find(" — ");
            e.src.title = e.src.id.substr(0, dash);
            if (e.meta && e.meta->name) e.src.title = e.meta->name;
            if (dash != std::string::npos) e.note = e.src.id.substr(dash + 5);
            if (own) { e.own = true; e.list = own; }
            g_all.push_back(std::move(e));
        }
    };
    if (j.is_object()) {
        if (j.contains("cfws") && j["cfws"].is_object()) for (auto &g : j["cfws"]) add(g, Kind::Cfw, System);
        if (j.contains("bootloaders")) add(j["bootloaders"], Kind::Boot, System);
        if (j.contains("hekate_ipl")) add(j["hekate_ipl"], Kind::Hekate, System);
        if (j.contains("payloads")) add(j["payloads"], Kind::Payload, System);
        if (j.contains("custom") && j["custom"].is_object()) for (auto &g : j["custom"]) add(g, Kind::Custom, Apps);
    }
    const Json own = ReadOwn();
    if (own.contains("ams")) add(own["ams"], Kind::Cfw, Mine, "ams");
    if (own.contains("misc")) add(own["misc"], Kind::Custom, Mine, "misc");
    std::stable_sort(g_all.begin(), g_all.end(), [](const Entry &a, const Entry &b) {
        static const int order[] = { 0, 1, 2, 3, 4 };
        return order[a.group] < order[b.group];
    });
    g_gen++;
    g_read = true;
    g_ver.clear();
    Ask();
}
bool Hidden(const char *key) { return sys::Hidden(key); }
const Entry *Find(const std::string &id) { for (auto &e : g_all) if (e.src.id == id) return &e; return nullptr; }

/* ---- installing ---- */
#ifndef RYZ_HOST
/* the address behind the markers; status — why there is none */
std::string Resolve(const Source &s, const std::string &to, long &status) {
    std::string url = s.url;
    if (url.compare(0, 13, "@download_to:") == 0) url = url.substr(url.find(':', 13) + 1);
    if (url.compare(0, 14, "@reorg_ppsspp:") == 0) url = "@latest_asset:" + url.substr(14);
    if (url.compare(0, 14, "@latest_asset:") == 0) {
        const std::string rest = url.substr(14);
        const size_t hash = rest.find('#');
        url = download::resolveLatestAssetUrl(rest.substr(0, hash), to.empty() ? ".zip" : std::filesystem::path(to).extension().string(), hash == std::string::npos ? "" : rest.substr(hash + 1), &status);
    }
    return url;
}
const char *Category(Kind k) { return k == Kind::Payload ? "payloads" : k == Kind::Hekate ? "hekate_ipl" : "custom"; }
contentType Type(Kind k) { return k == Kind::Cfw ? contentType::ams_cfw : k == Kind::Boot ? contentType::bootloaders : contentType::custom; }
#endif

E Pict(const Entry &e) { return e.meta ? e.meta->pict : e.own ? E::Link : E::Archive; }
u32 Colour(const Entry &e) {
    if (e.meta) return 0;
    static constexpr u32 some[] = { 0x2F7BF0, 0x00A9C9, 0x14A37F, 0x2FB344, 0xEE9200, 0xF0532D, 0xEC3D7B, 0x8E4EE8 };
    u32 h = 2166136261u; for (char c : e.src.id) h = (h ^ (u8)c) * 16777619u;         /* not ours: always the same one for the same link */
    return some[h % 8];
}
/* ---- the queue ---- */
After AfterOf(const Entry &e) { return e.meta ? e.meta->after : e.src.kind == Kind::Cfw ? After::Boot : After::Nothing; }
/* a firmware of the card is only downloaded there: this program installs it, with a restart */
relay::Want WantOf(const Entry &e) {
    relay::Want w;
    w.title = e.src.title; w.link = e.src.url;
    w.keep = sys::KeepSettings(); w.restart = AfterOf(e) != After::Nothing; w.only = e.src.kind == Kind::Cfw;
    return w;
}
const Entry *EntryOf(const relay::Want &w) {
    for (auto &e : g_all) if (e.src.url == w.link) return &e;
    const std::string key = relay::KeyOf(w.link);             /* the HOME menu writes its own links */
    for (auto &e : g_all) if (relay::KeyOf(e.src.url) == key) return &e;
    return nullptr;
}
/* the card or the row that shows it */
std::string ShownBy(const relay::Want &w) {
    if (const std::string c = CheatsJob(w.link); !c.empty()) return c;
    const Entry *e = EntryOf(w);
    return e ? e->src.id : "";
}
bool Left(const relay::Piece &p) { return p.mine && p.want.only; }          /* downloaded, waits for this program */
std::string Step(const relay::Piece &p) {
    using P = relay::Phase;
    const std::string &why = p.now.why;
    if (Left(p)) return T("Скачано, осталось установить", "Downloaded, ready to install", "Geladen, bereit zur Installation", "Téléchargé, prêt à installer", "Descargado, listo para instalar", "Scaricato, pronto da installare");
    if (p.now.phase == P::Put) return T("Устанавливаем", "Installing", "Wird installiert", "Installation", "Instalando", "Installazione");
    if (p.now.phase == P::Run) return p.now.size ? T("Скачиваем", "Downloading", "Wird geladen", "Téléchargement", "Descargando", "Scaricamento")
                                                 : T("Узнаём последнюю версию", "Looking for the latest version", "Neueste Version wird gesucht", "Recherche de la dernière version", "Buscando la última versión", "Ricerca dell'ultima versione");
    if (why == "net" || why == "http") return relay::Why(why, p.now.code);
    if (why == "busy") return T("Ждёт, пока освободится файл", "Waiting for a file in use", "Wartet auf eine benutzte Datei", "Attend un fichier utilisé", "Espera un archivo en uso", "Attende un file in uso");
    return T("В очереди", "In the queue", "In der Warteschlange", "En file d'attente", "En cola", "In coda");
}
struct Sum { int done = 0, bad = 0; std::string one, failed, why; After after = After::Nothing; };
Sum g_sum;                                    /* what has ended since the user was told */
u64 g_quiet = 0;                              /* since when nothing goes on */
std::set<u64> g_later, g_agreed;              /* «Later»: not in this run of the program; the user has said yes once more */
u64 g_doing = 0;                              /* the one this program does itself */
/* something is on its way, and nobody has put it off */
bool Busy() {
    if (g_doing) return true;
    for (const relay::Piece &p : queue::All()) if (p.Going() && !g_later.count(p.want.id)) return true;
    return false;
}
void Count(const std::string &title, bool ok, After after, const std::string &why) {
    if (ok) { g_sum.done++; g_sum.one = title; g_sum.after = std::max(g_sum.after, after); }
    else { g_sum.bad++; g_sum.failed += (g_sum.failed.empty() ? "" : ", ") + title; g_sum.why = why; }
}
void Came(const relay::Piece &p) {
    const Entry *e = EntryOf(p.want);
    const bool ok = p.now.phase == relay::Phase::Ready, cheats = !CheatsJob(p.want.link).empty();
    Put(e);
    if (ok && cheats) CheatsDone(p.want.link);
    else if (ok && e) latest::Installed(RepoOf(e->src.url), p.now.tag, Have(*e));
    if (p.late) return;                       /* it ended without this program, and the HOME menu has told so */
    std::string why;
    if (!ok) why = cheats && p.now.why == "none" && !p.now.code ? T("В этой базе нет кодов для ваших игр.", "This database has no codes for your games.", "Diese Datenbank hat keine Codes für deine Spiele.", "Cette base n'a pas de codes pour vos jeux.", "Esta base no tiene códigos para tus juegos.", "Questo archivio non ha codici per i tuoi giochi.")
                                                                   : relay::Why(p.now.why, p.now.code, p.now.need);
    Count(p.want.title, ok, ok && e ? AfterOf(*e) : After::Nothing, why);
}
/* it is all over: once for all of them */
void TellAll() {
    const Sum m = std::exchange(g_sum, Sum());
    const deck::Itself by;
    if (!m.done) {
        snd::Play(snd::Fail);
        if (m.bad == 1) deck::Tell(G::Warn, F(T("%s: установить не удалось", "%s: the installation failed", "%s: Installation fehlgeschlagen", "%s : l'installation a échoué", "%s: la instalación falló", "%s: installazione non riuscita"), m.failed.c_str()), m.why);
        else deck::Tell(G::Warn, T("Установить не удалось", "The installation failed", "Installation fehlgeschlagen", "L'installation a échoué", "La instalación falló", "Installazione non riuscita"), m.failed + ". " + m.why);
        return;
    }
    const std::string done = m.done == 1 ? F(T("%s — готово", "%s is ready", "%s ist fertig", "%s est prêt", "%s está listo", "%s è pronto"), m.one.c_str()) : F(T("Установлено: %d", "Installed: %d", "Installiert: %d", "Installés : %d", "Instalados: %d", "Installati: %d"), m.done),
                      failed = !m.bad ? "" : F(T("Не получилось: %s.", "These failed: %s.", "Fehlgeschlagen: %s.", "Échecs : %s.", "Fallaron: %s.", "Non riusciti: %s."), m.failed.c_str());
    snd::Play(snd::Done);
    if (m.after != After::Nothing) {
        const std::string boot = m.after == After::Boot ? T("Новая прошивка заработает после перезагрузки консоли.", "The new firmware works after the console restarts.", "Die neue Firmware läuft nach einem Neustart der Konsole.", "Le nouveau firmware fonctionnera après le redémarrage.", "El nuevo firmware funcionará tras reiniciar la consola.", "Il nuovo firmware funzionerà dopo il riavvio della console.") : "";
        AskRestart(done, failed.empty() ? boot : failed + " " + T("Остальное заработает после перезагрузки консоли.", "The rest works after the console restarts.", "Der Rest läuft nach einem Neustart der Konsole.",
                                                                  "Le reste fonctionne après le redémarrage de la console.", "Lo demás funcionará tras reiniciar la consola.", "Il resto funziona dopo il riavvio della console."));
    } else if (m.bad) deck::Tell(G::Warn, done, failed + " " + m.why);
    else deck::Say(G::Check, done);
}
/* what only this program can do, or all of it when no HOME menu answers */
void Here(const relay::Piece &p) {
    const u64 id = p.want.id;
    const Entry *e = EntryOf(p.want);
    const std::string title = p.want.title;
    if (e && e->src.kind == Kind::Cfw && !pack::Ready()) { queue::Done(id); Count(title, false, After::Nothing, pack::NoPayload()); return; }      /* nothing would finish it while restarting */
    if (p.want.only && p.old && !g_agreed.count(id)) {   /* a firmware asked for in another run of the program: not without a word */
        g_later.insert(id);
        const std::string ver = latest::Short(p.now.tag);
        const deck::Itself by;
        deck::Ask(G::Download, F(Left(p) ? T("%s скачана. Установить?", "%s is downloaded. Install it?", "%s ist geladen. Installieren?", "%s est téléchargé. L'installer ?", "%s está descargado. ¿Instalar?", "%s è scaricato. Installarlo?")
                                         : T("Установить %s?", "Install %s?", "%s installieren?", "Installer %s ?", "¿Instalar %s?", "Installare %s?"), (title + (ver.empty() ? "" : " " + ver)).c_str()),
                  T("Заменит файлы прошивки на карте. Заработает после перезагрузки консоли.", "It replaces the firmware files on the card and works after the console restarts.", "Ersetzt die Firmware-Dateien auf der Karte. Läuft nach einem Neustart der Konsole.",
                    "Remplace les fichiers du firmware sur la carte. Actif après le redémarrage de la console.", "Reemplaza los archivos del firmware en la tarjeta. Funcionará tras reiniciar la consola.", "Sostituisce i file del firmware sulla scheda. Attivo dopo il riavvio della console."),
                  { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa") }, [id](int i) { if (i == 1) { g_agreed.insert(id); g_later.erase(id); } }, 1, -1, e ? shelf::Picture(Pict(*e), Colour(*e)) : nullptr);
        return;
    }
    const After after = e ? AfterOf(*e) : After::Nothing;
    const auto end = [id, title, after](const jobs::End &x) {
        g_doing = 0;
        if (x.stopped && jobs::Closing()) return;            /* it goes on at the next start */
        queue::Done(id);
        g_gen++;
        if (!x.stopped) Count(title, x.ok, after, x.why);
    };
    bool runs = false;
    if (!CheatsJob(p.want.link).empty()) runs = CheatsHere(p.want, end);
    else if (e) runs = Install(e->src, after, end, Left(p) && !p.now.file.empty() ? std::string("sdmc:") + relay::kStore + p.now.file : "");
    if (runs) { g_doing = id; return; }
    queue::Done(id);                          /* the catalogue has no such thing any more */
    Count(title, false, After::Nothing, relay::Why("none"));
}
/* the cards show how far each of them is */
void Tell() {
    std::vector<jobs::State> v;
    for (const relay::Piece &p : queue::All()) {
        if (!p.Going() || p.want.id == g_doing) continue;
        jobs::State s;
        s.id = ShownBy(p.want);
        if (s.id.empty()) continue;
        const bool run = p.now.phase == relay::Phase::Run, put = p.now.phase == relay::Phase::Put;
        s.on = true; s.title = p.want.title; s.step = Step(p);
        s.wait = !run && !put; s.stop = !put;
        if (run && p.now.size) { s.got = p.now.got; s.all = p.now.size; s.rate = p.now.rate; s.part = (float)((double)s.got / (double)s.all); }
        if (put) s.at = 1;
        v.push_back(std::move(s));
    }
    jobs::Row(std::move(v), [](const std::string &id) { for (const relay::Piece &p : queue::All()) if (p.Going() && ShownBy(p.want) == id) queue::Cancel(p.want.id); });
}
const relay::Piece *Waiting(const std::string &id) {         /* put off with «Later»: this card starts it */
    static relay::Piece found;
    for (const relay::Piece &p : queue::All()) if ((Left(p) || g_later.count(p.want.id)) && ShownBy(p.want) == id) { found = p; return &found; }
    return nullptr;
}
void AskInstall(const Entry &e, bool again) {
    const Source s = e.src;
    const relay::Want w = WantOf(e);
    const bool ours = s.id.find("только для Ряженки") != std::string::npos;
    if (s.kind == Kind::Cfw && !pack::Ready()) { snd::Play(snd::Bad); deck::Tell(G::Warn, s.title, pack::NoPayload()); return; }
    if (!again && s.kind != Kind::Cfw) { Take({ w }); return; }              /* what is asked for by mistake is taken out of the queue on the same card */
    std::string text = F(T("Скачается с GitHub: %s.", "Downloaded from GitHub: %s.", "Wird von GitHub geladen: %s.", "Téléchargé depuis GitHub : %s.", "Se descarga de GitHub: %s.", "Scaricato da GitHub: %s."), RepoOf(s.url).empty() ? s.url.c_str() : RepoOf(s.url).c_str());
    if (again) text = T("На карте уже последняя версия.", "The latest version is on the card already.", "Die neueste Version ist schon auf der Karte.", "La dernière version est déjà sur la carte.", "La última versión ya está en la tarjeta.", "L'ultima versione è già sulla scheda.");
    if (s.kind == Kind::Cfw && ours) text += std::string(" ") + T("Только для тех, у кого установлена Ряженка.", "Only for those who run Ryazhenka.", "Nur für Konsolen mit Ryazhenka.", "Réservé aux consoles sous Ryazhenka.", "Solo para quienes usan Ryazhenka.", "Solo per chi usa Ryazhenka.");
    else if (s.kind == Kind::Cfw) text += std::string(" ") + T("Заменит файлы прошивки на карте.", "It replaces the firmware files on the card.", "Ersetzt die Firmware-Dateien auf der Karte.", "Remplace les fichiers du firmware sur la carte.", "Reemplaza los archivos del firmware en la tarjeta.", "Sostituisce i file del firmware sulla scheda.");
    deck::Ask(e.meta ? e.meta->icon : G::Download, F(again ? T("Установить %s заново?", "Install %s again?", "%s neu installieren?", "Réinstaller %s ?", "¿Reinstalar %s?", "Reinstallare %s?") : T("Установить %s?", "Install %s?", "%s installieren?", "Installer %s ?", "¿Instalar %s?", "Installare %s?"), s.title.c_str()), text,
              { Cancel(), T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa") }, [w](int i) { if (i == 1) Take({ w }); }, 1, -1, shelf::Picture(Pict(e), Colour(e)));
}
/* what has something newer; a whole firmware is only installed by itself, with its own questions */
std::vector<Entry> Outdated() {
    std::vector<Entry> o;
    for (auto &e : g_all) if (e.src.kind != Kind::Cfw && !e.own && !queue::Has(e.src.url)) if (const std::string v = Have(e); !v.empty() && latest::Newer(RepoOf(e.src.url), v)) o.push_back(e);
    return o;
}
void AskAll() {
    const std::vector<Entry> v = Outdated();
    if (v.empty()) return;
    std::string names;
    for (auto &e : v) names += (names.empty() ? "" : ", ") + e.src.title;
    deck::Ask(G::Refresh, Lang() == 0 ? F("Обновить %d %s?", (int)v.size(), Rus((u32)v.size(), "компонент", "компонента", "компонентов"))
                                       : F(T("", "Update %d components?", "%d Komponenten aktualisieren?", "Mettre à jour %d composants ?", "¿Actualizar %d componentes?", "Aggiornare %d componenti?"), (int)v.size()), names + ".",
              { Cancel(), T("Обновить", "Update", "Aktualisieren", "Mettre à jour", "Actualizar", "Aggiorna") }, [v](int i) {
                  if (i != 1) return;
                  std::vector<relay::Want> w;
                  for (auto &e : v) w.push_back(WantOf(e));
                  Take(std::move(w));
              }, 1);
}
/* what Y is for: updates that nobody has asked for yet, or everything that is on its way */
struct Total { int left = 0, going = 0; };
const Total &Totals() {
    static Total t;
    static u32 at = 0, asked = 0;
    if (const u32 now = g_gen + latest::Generation(), q = queue::Generation(); now != at || q != asked) {
        at = now; asked = q;
        t = { (int)Outdated().size(), 0 };
        for (const relay::Piece &p : queue::All()) t.going += p.Going() && !Left(p);
    }
    return t;
}
void AskNone() {
    deck::Ask(G::Stop, T("Остановить всё?", "Stop everything?", "Alles anhalten?", "Tout arrêter ?", "¿Detener todo?", "Fermare tutto?"),
              F(T("Не установлено: %d. Установленное останется на карте.", "Not installed yet: %d. What is installed stays on the card.", "Noch nicht installiert: %d. Bereits Installiertes bleibt auf der Karte.", "Pas encore installés : %d. Ce qui est installé reste sur la carte.",
                  "Sin instalar: %d. Lo instalado se queda en la tarjeta.", "Non ancora installati: %d. Ciò che è installato resta sulla scheda."), Totals().going),
              { Cancel(), T("Остановить", "Stop", "Anhalten", "Arrêter", "Detener", "Ferma") }, [](int i) {
                  if (i != 1) return;
                  for (const relay::Piece &p : queue::All()) if (p.Going() && !Left(p) && p.want.id != g_doing && p.now.phase != relay::Phase::Put) queue::Cancel(p.want.id);
                  if (g_doing) jobs::Stop();
              }, 1);
}
void RemoveOwn(const Entry &e) {
    const std::string id = e.src.id, list = e.list;
    deck::Ask(G::Trash, F(T("Убрать ссылку %s?", "Remove the link %s?", "Link %s entfernen?", "Retirer le lien %s ?", "¿Quitar el enlace %s?", "Rimuovere il link %s?"), Quoted(e.src.title).c_str()), T("Установленное останется на карте.", "What was installed stays on the card.", "Bereits Installiertes bleibt auf der Karte.", "Ce qui est installé reste sur la carte.", "Lo instalado se queda en la tarjeta.", "Ciò che è installato resta sulla scheda."),
              { Cancel(), T("Убрать", "Remove", "Entfernen", "Retirer", "Quitar", "Rimuovi") }, [id, list](int i) {
                  if (i != 1) return;
                  Json j = ReadOwn();
                  if (j.contains(list) && j[list].is_object()) j[list].erase(id);
                  const std::string s = j.dump(2);
                  base::WriteFile((std::string("sdmc:") + kOwn).c_str(), s.data(), s.size());
                  Read();
              }, 0, 1);
}
/* two questions to the keyboard: the title and the address */
void AddOwn() {
    std::string title, link = "https://";
    if (!sys::Type(T("Название", "Title", "Name", "Titre", "Título", "Titolo"), title, 128, "")) return;
    if (!sys::Type(T("Прямая ссылка на архив", "A direct link to the archive", "Direkter Link zum Archiv", "Lien direct vers l'archive", "Enlace directo al archivo", "Link diretto all'archivio"), link, 256, "https://")) return;
    if (title.empty() || link.compare(0, 8, "https://") != 0 || link.size() < 12) { deck::Say(G::Warn, T("Нужны название и ссылка https://", "A title and an https:// link are needed", "Name und https://-Link nötig", "Il faut un titre et un lien https://", "Hacen falta un título y un enlace https://", "Servono un titolo e un link https://")); return; }
    Json j = ReadOwn();
    if (!j.contains("ams")) j["ams"] = Json::object();
    j["misc"][title] = link;
    const std::string s = j.dump(2);
    if (!base::WriteFile((std::string("sdmc:") + kOwn).c_str(), s.data(), s.size())) deck::Say(G::Warn, T("Не удалось записать на карту", "Couldn't write to the card", "Schreiben auf die Karte fehlgeschlagen", "Écriture sur la carte impossible", "No se pudo escribir en la tarjeta", "Impossibile scrivere sulla scheda"));
    Read();
}

class PartsModel final : public shelf::Model {
public:
    std::string Name() override { return T("Компоненты", "Components", "Komponenten", "Composants", "Componentes", "Componenti"); }
    G Icon() override { return G::Layers; }
    u32 Generation() override { if (!g_read) Read(); return g_gen + latest::Generation() + fw::Changes(); }
    int Count() override { return g_updates; }
    static constexpr int Updates = 0, OnCard = 1, First = 2;   /* the chips; then the groups */
    int Counted() override { return Updates; }
    std::vector<std::string> Groups() override {
        return { T("Обновления", "Updates", "Updates", "Mises à jour", "Actualizaciones", "Aggiornamenti"), T("На карте", "On the card", "Auf der Karte", "Sur la carte", "En la tarjeta", "Sulla scheda"),
                 T("Система", "System", "System", "Système", "Sistema", "Sistema"), T("Оверлеи и модули", "Overlays and modules", "Overlays und Module", "Overlays et modules", "Overlays y módulos", "Overlay e moduli"),
                 T("Приложения", "Apps", "Apps", "Applications", "Aplicaciones", "App"), T("Читы", "Cheats", "Cheats", "Triches", "Trucos", "Trucchi"), T("Мои ссылки", "My links", "Meine Links", "Mes liens", "Mis enlaces", "I miei link") };
    }
    std::vector<Item> Items() override {
        if (!g_read) Read();
        std::vector<Item> o;
        auto special = [&](const char *id, const std::string &title, const std::string &sub, G icon, E pict, Group g) {
            Item i; i.id = id; i.title = title; i.sub = sub; i.icon = icon; i.pict = pict; i.chips = shelf::In(First + g); o.push_back(i);
        };
        g_updates = 0;
        auto firmware = [&, shown = Hidden("firmware")]() mutable {     /* the one of the console itself: after ours. The packs up to v8.1.5 hid it under
                                                                         * the name "firmwares": that is not a choice of the user and does not count */
            if (shown) return;
            shown = true;
            special("@fw", T("Системная прошивка", "System firmware", "System-Firmware", "Firmware du système", "Firmware del sistema", "Firmware di sistema"), T("Версии для установки через Daybreak", "Versions to install with Daybreak", "Versionen zur Installation mit Daybreak", "Versions à installer avec Daybreak", "Versiones para instalar con Daybreak", "Versioni da installare con Daybreak"), G::Download, E::Firmware, System);
            if (const auto st = fw::Get(); st.load == rel::Load::Ready || st.load == rel::Load::Paused) {
                const bool whole = st.load == rel::Load::Ready;
                o.back().ver = F(whole ? T("%s загружена", "%s is downloaded", "%s ist geladen", "%s est téléchargé", "%s está descargado", "%s è scaricato") : T("загрузка %s остановлена", "%s is stopped", "%s ist angehalten", "%s est arrêté", "%s está detenido", "%s è fermato"), st.tag.c_str());
                if (whole) o.back().mark = Item::Mark::New;
            } else if (const std::string now = rel::Get().run.system; !now.empty()) o.back().ver = F(T("сейчас %s", "%s now", "jetzt %s", "actuellement %s", "ahora %s", "ora %s"), now.c_str());
        };
        for (auto &e : g_all) {
            if (e.group == System && Hidden(e.src.kind == Kind::Cfw ? "atmosphere" : e.src.kind == Kind::Payload ? "downloadpayload" : "cfw")) continue;
            if (e.group != System && Hidden("custom")) continue;
            if (e.group != System || e.src.kind != Kind::Cfw) firmware();
            Item i;
            i.id = e.src.id; i.title = e.src.title;
            i.sub = e.meta ? Of(e.meta->sub) : e.own ? e.src.url : e.note;
            i.icon = e.meta ? e.meta->icon : e.own ? G::Link : G::Box;
            i.pict = Pict(e); i.colour = Colour(e);
            if (e.meta) i.about = Of(e.meta->about);
            const std::string repo = RepoOf(e.src.url), tag = latest::Tag(repo), fresh = latest::Short(tag);
            std::string path;
            const std::string have = Have(e, &path);
            const bool there = !have.empty(), newer = there && latest::Newer(repo, have);
            i.mark = newer ? Item::Mark::New : there ? Item::Mark::Have : Item::Mark::None;
            i.ver = !there ? fresh : have == "?" ? newer ? fresh : "" : newer ? have + " → " + fresh : have;
            i.by = repo.substr(0, repo.find('/'));
            i.chips = shelf::In(First + e.group) | (there ? shelf::In(OnCard) : 0) | (newer ? shelf::In(Updates) : 0);
            if (newer) g_updates++;
            if (!path.empty()) i.facts.push_back(F(T("На карте: %s", "On the card: %s", "Auf der Karte: %s", "Sur la carte : %s", "En la tarjeta: %s", "Sulla scheda: %s"), path.c_str()));
            if (!repo.empty()) i.facts.push_back(F(T("Источник: github.com/%s", "Source: github.com/%s", "Quelle: github.com/%s", "Source : github.com/%s", "Fuente: github.com/%s", "Fonte: github.com/%s"), repo.c_str()));
            if (const latest::Story s = latest::Told(repo); s.ready && !s.lines.empty()) {
                i.news.push_back({ F(T("Что нового в %s", "What's new in %s", "Neu in %s", "Nouveautés de la %s", "Novedades de la %s", "Novità della %s"), latest::Short(s.tag).c_str()) + (s.at ? "  ·  " + Date(s.at, true) : ""), true });
                i.news.insert(i.news.end(), s.lines.begin(), s.lines.end());
            }
            o.push_back(std::move(i));
        }
        firmware();                           /* everything after it is hidden */
        if (!Hidden("cheats")) special("@cheats", T("Читы для игр", "Cheats for games", "Cheats für Spiele", "Triches pour les jeux", "Trucos para juegos", "Trucchi per i giochi"), T("Базы кодов и читы для отдельных игр", "Code databases and cheats for single games", "Code-Datenbanken und Cheats für einzelne Spiele", "Bases de codes et triches par jeu", "Bases de códigos y trucos por juego", "Archivi di codici e trucchi per singoli giochi"), G::Wand, E::Cheats, Cheats);
        if (!Hidden("custom")) special("@add", T("Добавить ссылку", "Add a link", "Link hinzufügen", "Ajouter un lien", "Añadir enlace", "Aggiungi link"), T("Свой архив: скачается и распакуется в корень карты", "Your own archive: downloaded and unpacked to the root of the card", "Eigenes Archiv: wird geladen und auf die Karte entpackt", "Votre archive : téléchargée et extraite à la racine", "Tu archivo: se descarga y se extrae en la raíz", "Il tuo archivio: scaricato ed estratto nella radice"), G::Plus, E::Add, Mine);
        /* what is switched off is said here: the pack itself hides some kinds, and whoever looks for them finds nothing */
        std::string away;
        const std::pair<const char *, const char *> kinds[] = {
            { "firmware", T("системная прошивка", "system firmware", "System-Firmware", "firmware du système", "firmware del sistema", "firmware di sistema") }, { "atmosphere", "Atmosphère" },
            { "cfw", T("загрузчики", "bootloaders", "Bootloader", "chargeurs", "cargadores", "bootloader") }, { "downloadpayload", T("файлы payload", "payload files", "Payload-Dateien", "fichiers payload", "archivos payload", "file payload") },
            { "custom", T("оверлеи и приложения", "overlays and apps", "Overlays und Apps", "overlays et applications", "overlays y aplicaciones", "overlay e app") }, { "cheats", T("читы", "cheats", "Cheats", "triches", "trucos", "trucchi") } };
        for (auto &[key, name] : kinds) if (Hidden(key)) away += (away.empty() ? "" : ", ") + std::string(name);
        if (!away.empty()) special("@hidden", T("Скрытые карточки", "Hidden cards", "Ausgeblendete Karten", "Cartes masquées", "Tarjetas ocultas", "Schede nascoste"), away, G::Show, E::Hide, System);
        return o;
    }
    std::vector<Button> Buttons(const Item &i) override {
        std::vector<Button> b;
        if (i.id[0] == '@') { b.push_back({ B_Open, { i.icon == G::Plus ? G::Plus : G::Right, i.icon == G::Plus ? T("Добавить", "Add", "Hinzufügen", "Ajouter", "Añadir", "Aggiungi") : T("Открыть", "Open", "Öffnen", "Ouvrir", "Abrir", "Apri"), true, true } }); return b; }
        if (const jobs::State *q = jobs::Of(i.id)) {
            const bool ready = Waiting(i.id);
            if (ready) b.push_back({ B_Install, { G::Download, T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa"), true, true } });
            b.push_back({ B_Stop, { q->wait ? G::Close : G::Stop, q->wait ? T("Убрать из очереди", "Take out of the queue", "Aus der Warteschlange nehmen", "Retirer de la file", "Quitar de la cola", "Togli dalla coda") : T("Остановить", "Stop", "Anhalten", "Arrêter", "Detener", "Ferma"), q->stop, !ready } });
            return b;
        }
        const bool newer = i.mark == Item::Mark::New, have = i.mark == Item::Mark::Have;
        b.push_back({ B_Install, { newer ? G::Refresh : G::Download, newer ? T("Обновить", "Update", "Aktualisieren", "Mettre à jour", "Actualizar", "Aggiorna")
                                                                   : have ? T("Установить заново", "Install again", "Neu installieren", "Réinstaller", "Reinstalar", "Reinstalla") : T("Установить", "Install", "Installieren", "Installer", "Instalar", "Installa"), true, !have } });
        if (const Entry *e = Find(i.id); e && e->own) b.push_back({ B_Remove, { G::Trash, T("Убрать ссылку", "Remove the link", "Link entfernen", "Retirer le lien", "Quitar el enlace", "Rimuovi il link") } });
        return b;
    }
    void Opened(const Item &i) override { if (const Entry *e = Find(i.id)) if (const std::string r = RepoOf(e->src.url); !r.empty()) latest::Tell(r); }
    std::string Other() override {
        if (Totals().left > 1) return T("Обновить всё", "Update all", "Alles aktualisieren", "Tout mettre à jour", "Actualizar todo", "Aggiorna tutto");
        return Totals().going > 1 ? T("Остановить всё", "Stop all", "Alles anhalten", "Tout arrêter", "Detener todo", "Ferma tutto") : "";
    }
    void DoOther() override { if (Totals().left > 1) AskAll(); else AskNone(); }
    void Press(const Item &i, int button) override {
        if (i.id == "@fw") { OpenFirmware(); return; }
        if (i.id == "@cheats") { OpenCheats(); return; }
        if (i.id == "@add") { AddOwn(); return; }
        if (i.id == "@hidden") { tools::OpenHide(); return; }
        const Entry *e = Find(i.id);
        if (!e) return;
        const Entry cur = *e;
        if (button == B_Remove) RemoveOwn(cur);
        else if (button == B_Stop) jobs::Stop(i.id);
        else if (const relay::Piece *p = Waiting(i.id)) { g_agreed.insert(p->want.id); g_later.erase(p->want.id); }
        else AskInstall(cur, i.mark == Item::Mark::Have);
    }
};

}  // namespace

std::string VersionOf(const std::string &path) {
    FILE *f = fopen(("sdmc:" + path).c_str(), "rb");
    if (!f) return "";
    std::string v = "?";
    if (path.size() > 4 && !path.compare(path.size() - 4, 4, ".ini")) {       /* a package of Ryazhahand: «;version=v1.2» */
        char line[256];
        for (int i = 0; i < 60 && fgets(line, sizeof(line), f); i++) {
            const char *p = line;
            while (*p == ';' || *p == ' ') p++;
            if (strncmp(p, "version=", 8)) continue;
            v = p + 8;
            while (!v.empty() && ((u8)v.back() <= ' ' || v.back() == '\'')) v.pop_back();
            while (!v.empty() && (v[0] == '\'' || v[0] == 'v')) v.erase(0, 1);
            break;
        }
        fclose(f);
        return v.empty() ? "?" : v;
    }
    /* Hekate: «ICTC» at 0x118 and its three numbers as letters. A program: «NRO0» at 0x10, its size at 0x18, then «ASET» with the place of
     * the control data: the author at 0x200, the version at 0x3060; «1.0.0» of nobody is what devkitPro writes itself: it means nothing */
    u8 h[0x20], a[0x38], who[20] = {};
    char ver[17] = {};
    if (path.size() > 4 && !path.compare(path.size() - 4, 4, ".bin")) {
        if (!fseek(f, 0x118, SEEK_SET) && fread(h, 1, 8, f) == 8 && (!memcmp(h, "ICTC", 4) || !memcmp(h, "LOCK", 4)) && isdigit(h[4]) && isdigit(h[5]) && isdigit(h[6])) v = std::string{ (char)h[4], '.', (char)h[5], '.', (char)h[6] };
        fclose(f);
        return v;
    }
    if (fread(h, 1, sizeof(h), f) == sizeof(h) && !memcmp(h + 0x10, "NRO0", 4)) {
        u32 size; memcpy(&size, h + 0x18, 4);
        if (!fseek(f, (long)size, SEEK_SET) && fread(a, 1, sizeof(a), f) == sizeof(a) && !memcmp(a, "ASET", 4)) {
            u64 off, len; memcpy(&off, a + 0x18, 8); memcpy(&len, a + 0x20, 8);
            if (len >= 0x3070 && off < (64u << 20) && !fseek(f, (long)(size + off + 0x200), SEEK_SET) && fread(who, 1, 18, f) == 18 &&
                !fseek(f, (long)(size + off + 0x3060), SEEK_SET) && fread(ver, 1, 16, f) == 16 && ver[0]) {
                v = !strcmp((char *)who, "Unspecified Author") && !strcmp(ver, "1.0.0") ? "?" : ver;
                for (char c : v) if ((u8)c < 0x20 || (u8)c > 0x7E) { v = "?"; break; }
            }
        }
    }
    fclose(f);
    return v;
}

bool Install(const Source &s, After, std::function<void(const jobs::End &)> end, const std::string &file) {
    auto url = std::make_shared<std::string>();              /* the address it was taken from: with the tag of the release */
    jobs::Plan p;
    p.id = s.id; p.title = s.title;
    const char *look = T("Узнаём последнюю версию", "Looking for the latest version", "Neueste Version wird gesucht", "Recherche de la dernière version", "Buscando la última versión", "Ricerca dell'ultima versione"),
               *load = T("Скачиваем", "Downloading", "Wird geladen", "Téléchargement", "Descargando", "Scaricamento"), *put = T("Распаковываем", "Unpacking", "Wird entpackt", "Extraction", "Extrayendo", "Estrazione");
#ifdef RYZ_HOST
    if (file.empty()) p.steps = { { look, nullptr, false, true, 0.6 }, { load, nullptr, true, true, 3.0 } };
    p.steps.push_back({ put, nullptr, false, false, 1.4 });
#else
    std::string to;                           /* a single file goes straight to its place */
    if (s.url.compare(0, 13, "@download_to:") == 0) {
        const size_t sep = s.url.find(':', 13);
        if (sep == std::string::npos) return false;
        to = s.url.substr(13, sep - 13);
        if (!ryazhenka::catalog::validDestination(to, Category(s.kind))) return false;
    } else if (s.kind == Kind::Payload || s.kind == Kind::Hekate) return false;
    const bool own = s.url.compare(0, 8, "https://") == 0 && s.url.find("https://github.com/") != 0;
    const contentType type = Type(s.kind);
    const bool psp = s.url.compare(0, 14, "@reorg_ppsspp:") == 0 || s.id.compare(0, 6, "PPSSPP") == 0;
    if (file.empty()) p.steps.push_back({ look, [s, to, url, own] {
        long status = 404;
        *url = Resolve(s, to, status);
        if (url->empty() || (!own && url->compare(0, 19, "https://github.com/") != 0)) ProgressEvent::instance().setStatusCode(url->empty() && status >= 300 ? status : 404);
    }, false, true });
    if (!to.empty()) p.steps.push_back({ load, [url, to] {
        fs::createTree(std::filesystem::path(to).parent_path().string() + "/");
        ProgressEvent::instance().setStatusCode(download::downloadFile(*url, to));
    }, true, true });
    else {
        if (file.empty()) p.steps.push_back({ load, [url, type] { util::downloadArchive(*url, type); }, true, true });
        p.steps.push_back({ put, [type, file] {
            if (!file.empty()) {              /* the HOME menu has brought it: to the place where archives are unpacked */
                fs::createTree(DOWNLOAD_PATH);
                rel::load::Rename(file, util::archivePath(type));
            }
            /* nothing is replaced unless the download is a real archive */
            if (type == contentType::bootloaders && !util::isArchive(BOOTLOADER_FILENAME)) { ProgressEvent::instance().setStatusCode(406); return; }
            util::extractArchive(type, sys::KeepSettings());
        } });
        if (psp) p.steps.push_back({ put, [] {
            /* the archive unpacks to the root, the emulator looks for itself in /switch */
            std::error_code ec;
            if (std::filesystem::exists("/PPSSPP_GL.nro", ec)) {
                std::filesystem::create_directories("/switch/ppsspp", ec);
                std::filesystem::remove("/switch/PPSSPP_GL.nro", ec);
                std::filesystem::rename("/PPSSPP_GL.nro", "/switch/PPSSPP_GL.nro", ec);
                if (std::filesystem::is_directory("/assets", ec)) { std::filesystem::remove_all("/switch/ppsspp/assets", ec); std::filesystem::rename("/assets", "/switch/ppsspp/assets", ec); }
            }
            ProgressEvent::instance().setStatusCode(200);
        } });
    }
#endif
    p.end = [s, url, end = std::move(end)](const jobs::End &e) {
        const Entry *was = Find(s.id);
        Put(was);
        if (e.ok && was) latest::Installed(RepoOf(s.url), TagOf(*url), Have(*was));
        if (end) end(e);
    };
    return jobs::Start(std::move(p));
}
void Changed() { g_look.stop(); g_gen++; g_ver.clear(); }      /* what is being read just now is old already */
void Stop() { g_look.stop(); }
void Take(std::vector<relay::Want> v) {
    static bool told = false;                 /* once is enough */
    if (!queue::Add(std::move(v))) return;
    if (queue::Home() && !std::exchange(told, true)) deck::Say(G::Download, T("Всё поставится само: можно выйти или играть", "It all installs by itself: you can leave or play", "Alles wird von selbst installiert: Beenden oder Spielen geht", "Tout s'installe tout seul : vous pouvez quitter ou jouer", "Todo se instala solo: puedes salir o jugar", "Si installa tutto da solo: puoi uscire o giocare"));
    Keep(0.4f);
}
void Serve() {
    static u32 gen = 0, all = 0;
    if (!g_read) { if (!queue::Going()) return; Read(); }     /* the names and the cards come from the catalogue */
    for (const relay::Piece &p : queue::Ended()) Came(p);
    if (!jobs::Now().on && !jobs::Closing()) if (relay::Piece p; queue::Next(p, g_later)) Here(p);
    if (const u32 now = queue::Generation(); gen != now || all != g_gen) { gen = now; all = g_gen; Tell(); }
    Reread();
    if (!g_sum.done && !g_sum.bad) return;
    /* somebody presses one after another: not a word until he has done */
    if (Busy()) { g_quiet = 0; return; }
    if (!g_quiet) g_quiet = kit::Now();
    if (kit::Sec(g_quiet) > 1.5f) { g_quiet = 0; TellAll(); }
}
void Look() { latest::Again(); if (!g_read) Read(); else Ask(); }
void AskRestart(const std::string &title, const std::string &text) {
    deck::Ask(G::Check, title, !text.empty() ? text : T("Заработает после перезагрузки консоли. Её можно отложить.", "It works after the console restarts. You can do it later.", "Läuft nach einem Neustart der Konsole. Das geht auch später.", "Actif après le redémarrage de la console. Vous pouvez le faire plus tard.", "Funcionará tras reiniciar la consola. Puedes hacerlo más tarde.", "Attivo dopo il riavvio della console. Puoi farlo più tardi."),
              { T("Позже", "Later", "Später", "Plus tard", "Más tarde", "Più tardi"), T("Перезагрузить", "Restart", "Neu starten", "Redémarrer", "Reiniciar", "Riavvia") }, [](int i) { if (i == 1) pages::Reboot(); }, text.empty() ? 0 : 1);
}
std::unique_ptr<shelf::Model> Shelf() { return std::make_unique<PartsModel>(); }

}

namespace pages {
deck::Page &Parts() { static std::unique_ptr<deck::Page> p = shelf::Open(parts::Shelf()); return *p; }
}
