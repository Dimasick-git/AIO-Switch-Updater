/*
 * Ryazhenka Updater — what the pages ask from the console: modules, backups, colours, cheats, the network. The console part is
 * ryz_sys.cpp and ryz_sys_games.cpp, the PC stand has its own with made-up answers. «worker» — call it from a step of jobs: it is
 * slow, the result is the status of ProgressEvent as everywhere, the reason in words — jobs::Why.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <functional>
#include <string>
#include <vector>

namespace sys {

void Stop();                                  ///< the program quits: what reads the games in the background ends

/* ---- the console and the program ---- */
bool Erista();
bool Applet();                                ///< started over the album: the browser of the console does not open from there
std::string Version();                        ///< of the program
std::string LatestVersion();                  ///< worker: the last release of the program, empty — no answer
bool Newer(const std::string &a, const std::string &b);
void InstallSelf(int step);                   ///< worker: 0 — download, 1 — unpack
/* the latest releases on GitHub, for latest.hpp */
void LatestTags(const std::vector<std::string> &repos, const std::function<bool(const std::string &repo, const std::string &tag)> &got);     ///< worker
bool LatestNotes(const std::string &repo, std::string &tag, u64 &at, std::string &markdown);          ///< worker; false — no answer
void Guest(bool on);                          ///< RyazhaHome has opened the program: a restart stays its guest
bool Next(const std::string &path, const std::string &args);      ///< what starts when the program quits; args begin with a space
void Relaunch();                              ///< the program starts again with the new file when it quits
bool LoaderLost();                            ///< nx-hbloader opens /hbmenu.nro after a program that has named no next one, and the file is gone
void Awake(bool on);                          ///< the console does not fall asleep; as many times off as on
void PowerOff(bool restart);                  ///< at once, see pack::Reboot
void StartPayload(const std::string &path);   ///< Erista
bool Browser(const std::string &url);
/* the keyboard of the console: text — what is there, then what was typed; false — cancelled */
bool Type(const std::string &title, std::string &text, int max, const std::string &hint, bool secret = false);
u64 FreeSpace();                              ///< on the card, bytes
bool BackupFirst();                           ///< the setting «copy before installing»
void SetBackupFirst(bool on);
bool KeepSettings();                          ///< the setting «leave my settings»
void SetKeepSettings(bool on);
bool Touch();                                 ///< the setting «touch control»
void SetTouch(bool on);

/* ---- the language ---- */
struct Lang { std::string code, name; };
std::vector<Lang> Languages();
std::string Language();                       ///< the code of the settings, empty — as in the console
void SetLanguage(const std::string &code);    ///< works after the program starts again

/* ---- hidden sections ---- */
bool Hidden(const std::string &key);
void SetHidden(const std::string &key, bool on);

/* ---- system modules ---- */
struct Module { std::string id, name; bool on = false, critical = false; };
void ModulesRead();                           ///< looks at the card, away from the interface
bool ModulesCame();                           ///< once: Modules has something newer
std::vector<Module> Modules();                ///< as they were read last
bool SetModule(const Module &m, bool on);

/* ---- copies of the atmosphere folder ---- */
struct Backup { std::string path, name; u64 bytes = 0; };     /* bytes 0 — not known */
std::vector<Backup> Backups();
void MakeBackup();                            ///< worker
void Restore(const std::string &path);        ///< worker
int DropOldBackups(int days);                 ///< worker

/* ---- diagnostics ---- */
struct Probe { std::string host; bool ok = false; int code = 0, ms = 0; };
std::vector<Probe> ProbeNetwork();            ///< worker
std::vector<std::string> LogTail(int lines);
std::string WriteReport();                    ///< the path, empty — failed

/* ---- colours of the controllers ---- */
struct Colours { std::string name; std::vector<int> value, rgb; };      /* value — as the controller wants it, rgb — 0xRRGGBB: body and buttons of the left Joy-Con and the right one, or of a Pro Controller */
std::vector<Colours> ColourSets(bool pro);
void SetColours(bool pro, const std::vector<int> &value);     ///< worker
void SaveColours(bool pro);                   ///< worker: the present ones, as a set

/* ---- payloads ---- */
std::vector<std::string> Payloads();
bool PayloadFits(const std::string &path);   ///< Atmosphère has room for it: of a larger file it would start the beginning only
bool CopyPayload(const std::string &from, bool update);       ///< to reboot_payload.bin or bootloader/update.bin

/* ---- the network ---- */
struct Net { bool on = false; std::string name; std::vector<std::pair<std::string, std::string>> facts; };
Net Network();
struct NetSet { std::string name, text; int id = 0; };
std::vector<NetSet> NetSets();
void SetNetwork(int id);                      ///< worker

/* ---- files ---- */
u64 Litter();                                 ///< what the downloads left, bytes
void Sweep();                                 ///< worker
std::string CopyByList(bool &ok);             ///< worker: copy_files.txt; what to tell

/* ---- the system firmware ---- */
struct Firmware { std::string tag, url, sha; u64 at = 0, bytes = 0; };      /* 0, empty — not known; sha — sha256 */
bool FirmwareList(std::vector<Firmware> &out);                ///< once a turn while the page is open: true — the list is here (or there is none)
void FirmwareStart();
void GetFirmware(const std::string &url, int step);           ///< worker: 0 — download, 1 — unpack and remove the archive
void UnpackFirmware(const std::string &file);                 ///< worker: an archive that is on the card already; it stays there
bool FirmwareReady(std::string &tag);          ///< there is one in /firmware, downloaded and unpacked; tag empty — which one is not known
void FirmwareCame(const std::string &tag);    ///< this one is there now
bool Daybreak();                              ///< it starts when the program quits; false — not on the card
std::string SupportedSystem();                ///< the newest system this Atmosphère starts with, empty — not known

/* ---- cheats ---- */
enum class Base : u8 { Ours, All, Graphics };                 /* NXCheatCode, the whole database, 60 fps and resolution */
std::string CheatsLink(Base b);
bool CheatsGames(std::string &ids);           ///< the games a database is for, as upd_relay.hpp wants them; false — the console does not tell
void CheatsCame(Base b);                      ///< it is on the card now
void GetCheats(Base b, int step);             ///< worker: 0 — download, 1 — unpack
std::string CheatsWhen();                     ///< when the whole database was put on the card, empty — not known
struct Game { u64 id = 0; std::string name; };
constexpr u32 kIconBytes = 40 * (128 * 128 * 4 + 256);                    /* the pool keeps so many of them at once */
int GameIcon(u64 id);                         ///< the picture, −1 — not ready (it is being read) or there is none
bool Fresh();                                 ///< once a turn: a picture has been read, the frame is to be drawn again
void GamesStart();                            ///< read the installed games in the background
bool Games(std::vector<Game> &out);           ///< true — the list is ready
struct Cheat { std::string name, text; int id = -1; };
enum class Site : u8 { GbaTemp, Graphics, CheatSlips };
struct CheatPage { bool ready = false; std::string build, why; std::vector<Cheat> cheats; };
CheatPage FindCheats(Site s, u64 game);       ///< worker
bool PutCheats(u64 game, const std::string &build, const std::string &text);
bool FetchSlips(u64 game, const std::string &build, const std::vector<int> &ids, std::string &why);     ///< worker
bool SlipsKnown();                            ///< there is a token
bool SlipsLogin(const std::string &mail, const std::string &password);        ///< worker
void SlipsForget();
struct CheatFile { std::string build; std::vector<std::string> names; };
std::vector<CheatFile> CheatFiles(u64 game);
std::vector<u64> GamesWithCheats();           ///< known when Games is ready
bool DropCheats(u64 game);                    ///< of one game
bool DropCheatFile(u64 game, const std::string &build);
void DropAllCheats(bool orphans);             ///< worker; orphans — only of the games that are not installed
std::vector<u64> Skipped();                   ///< the games the whole databases do not touch
void SetSkipped(const std::vector<u64> &ids);
struct Outdated { u64 id = 0; std::string name; u32 have = 0, latest = 0; };
bool OutdatedGames(const std::vector<Game> &games, std::vector<Outdated> &out);       ///< worker; false — no answer

}
