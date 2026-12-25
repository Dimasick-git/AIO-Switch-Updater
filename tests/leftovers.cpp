// Moving away what earlier packs left (include/ryazhenka_leftovers.hpp), on a real folder.
//   g++ -std=c++20 -Iinclude tests/leftovers.cpp -o leftovers && ./leftovers
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include "ryazhenka_leftovers.hpp"
namespace fs = std::filesystem;
static std::string root;
static void put(const std::string& p, const std::string& data) { fs::create_directories(fs::path(root + p).parent_path()); std::ofstream(root + p, std::ios::binary) << data; }
static bool has(const std::string& p) { return fs::exists(root + p); }
// a program for the console: the name inside is all that matters here
static std::string nro(const std::string& name, const std::string& body)
{
    std::string h(0x80, '\0'), a(0x38, '\0'), n(0x4000, '\0');
    const uint32_t size = static_cast<uint32_t>(h.size() + body.size());
    const uint64_t at = a.size(), len = n.size();
    h.replace(0x10, 4, "NRO0"); std::memcpy(&h[0x18], &size, 4);
    a.replace(0, 4, "ASET"); std::memcpy(&a[0x18], &at, 8); std::memcpy(&a[0x20], &len, 8);
    n.replace(0x300, name.size(), name);                                       // the first language is empty, as in some programs
    return h + body + a + n;
}
#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED " << __LINE__ << ": " #x "\n"; return 1; } } while (0)
int main()
{
    root = (fs::temp_directory_path() / "ryazhenka-leftovers").string() + "/";
    fs::remove_all(root);
    auto line = [](const std::string& p, const std::string& data) {
        std::ofstream("crc.tmp", std::ios::binary) << data;
        char b[32]; std::snprintf(b, sizeof b, "%08x %zu ", ryazhenka::leftovers::crcOf("crc.tmp"), data.size());
        std::remove("crc.tmp");
        return b + p + "\n";
    };
    CHECK(line("x", "123456789").substr(0, 8) == "cbf43926");               // the CRC-32 check value
    std::string list = "ryazhenka-obsolete 1\n";
    list += line("switch/.overlays/old.ovl", "OLD") + line("switch/.overlays/old.ovl", "OLDER") + line("switch/.overlays/mine.ovl", "OLD");
    list += line("atmosphere/contents/4200000000000000/exefs.nsp", "TUNE") + line("atmosphere/contents/4200000000000000/flags/boot2.flag", "") + line("config/old/lang/ru.json", "{}") + line("atmosphere/kips/loader.kip", "KIP1Loader");
    const std::set<std::string> pack{ "atmosphere/kips/rcu.kip", "switch/.overlays/new.ovl" };
    put("switch/.overlays/old.ovl", "OLDER");
    put("switch/.overlays/mine.ovl", "changed by the user");
    put("switch/.overlays/other.ovl", "not ours");
    put("atmosphere/contents/4200000000000000/exefs.nsp", "TUNE");
    put("atmosphere/contents/4200000000000000/flags/boot2.flag", "");
    put("atmosphere/contents/0100000000001000/exefs.nsp", "HOME");
    put("config/old/lang/ru.json", "{}");
    put("atmosphere/kips/rcu.kip", std::string("KIP1Loader\0\0\0\0\0\0\x01\0\0\0\0\0\0\x01", 24));
    put("atmosphere/kips/loader.kip", std::string("KIP1Loader\0\0\0\0\0\0\x01\0\0\0\0\0\0\x01tuned", 29));
    put("atmosphere/kips/rcu.kip.bak", std::string("KIP1Loader\0\0\0\0\0\0\x01\0\0\0\0\0\0\x01", 24));
    auto r = ryazhenka::leftovers::run(root, list, pack);
    CHECK(r.moved == 5 && r.mine == 1 && r.busy == 0 && r.bytes == 11 + 29 && r.loader);
    CHECK(!has("switch/.overlays/old.ovl") && has("switch/.overlays/mine.ovl") && has("switch/.overlays/other.ovl"));
    CHECK(!has("atmosphere/contents/4200000000000000") && has("atmosphere/contents/0100000000001000/exefs.nsp"));   // the empty folder is gone, the shared one stays
    CHECK(!has("config/old") && has("config"));
    CHECK(!has("atmosphere/kips/loader.kip") && has("atmosphere/kips/rcu.kip") && has("Ryazhenka-backups/old-1/atmosphere/kips/loader.kip"));
    CHECK(r.loaders.size() == 1 && r.loaders[0] == "atmosphere/kips/rcu.kip.bak" && has("atmosphere/kips/rcu.kip.bak"));   // not ours to decide: reported
    CHECK(has("Ryazhenka-backups/old-1/switch/.overlays/old.ovl") && has("Ryazhenka-backups/old-1/atmosphere/contents/4200000000000000/flags/boot2.flag"));
    r = ryazhenka::leftovers::run(root, list, pack);                    // a second run finds nothing and leaves no empty backup
    CHECK(r.moved == 0 && r.backup.empty() && !has("Ryazhenka-backups/old-2"));
    put("switch/.overlays/old.ovl", "OLD");
    put("config/ryazhenka/obsolete.txt", list);                                // the list of a newer pack is still on the card, the older pack has none
    r = ryazhenka::leftovers::run(root, "", pack);
    CHECK(r.moved == 0 && has("switch/.overlays/old.ovl"));
    r = ryazhenka::leftovers::run(root, list, { "switch/.overlays/old.ovl" });   // the pack has brought the file back: it stays
    CHECK(r.moved == 0 && has("switch/.overlays/old.ovl"));
    r = ryazhenka::leftovers::run(root, list, {});                      // the archive could not be read
    CHECK(r.moved == 0 && has("switch/.overlays/old.ovl"));

    // A pack that an old updater has unpacked over the card. Sphaira, the former menu, has updated itself: no list knows its bytes.
    fs::remove_all(root);
    using ryazhenka::leftovers::late;
    const std::string obsolete = "ryazhenka-obsolete 1\n# v9.0.0: test\n" + line("switch/.overlays/old.ovl", "OLD") + line("switch/sphaira/sphaira.nro", "1.0") + line("config/sphaira/config.ini", "[c]") + line("hbmenu.nro", nro("sphaira", "1.1"));
    const std::string files = "ryazhenka-files 1\n# v9.0.0: test\n" + line("hbmenu.nro", nro("nx-hbmenu", "3.6")) + line("Switch/.overlays/New.ovl", "NEW");
    auto card = [&] {
        fs::remove_all(root);
        put("config/ryazhenka/obsolete.txt", obsolete);
        put("config/ryazhenka/files.txt", files);
        put("hbmenu.nro", nro("nx-hbmenu", "3.6"));
        put("switch/.overlays/old.ovl", "OLD");
        put("switch/.overlays/new.ovl", "NEW");
        put("switch/sphaira/sphaira.nro", nro("Sphaira", "1.2, its own update"));
        put("switch/sphaira/readme.txt", "x");
        put("config/sphaira/config.ini", "changed");
        put("config/sphaira/themes/my.ini", "my");
        put("switch/other.nro", nro("other", "x"));
    };
    card();
    CHECK(late(root, "v8.1.5").files.empty() && late(root, "").files.empty());      // not restarted yet; not Ryazhenka
    auto w = late(root, "v9.0.0");
    CHECK(w.files.size() == 2 && w.files.count("switch/.overlays/new.ovl") && has("switch/sphaira/sphaira.nro"));   // it only looks
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(r.moved == 5 && !r.busy && r.programs.size() == 1 && r.programs[0] == "sphaira");
    CHECK(!has("switch/sphaira") && !has("config/sphaira") && !has("switch/.overlays/old.ovl") && has("switch/.overlays/new.ovl") && has("switch/other.nro") && has("hbmenu.nro"));
    CHECK(has("Ryazhenka-backups/old-1/config/sphaira/themes/my.ini") && has("Ryazhenka-backups/old-1/switch/sphaira/sphaira.nro") && has("Ryazhenka-backups/old-1/switch/.overlays/old.ovl"));
    CHECK(late(root, "v9.0.0").files.empty());                                    // once for every list
    put("switch/sphaira/sphaira.nro", nro("sphaira", "1.3"));                     // the user has put it back: it stays from now on
    put("config/sphaira/config.ini", "mine");
    put("switch/.overlays/old.ovl", "OLD");
    put("config/ryazhenka/obsolete.txt", obsolete + line("switch/x.nro", "X"));   // the next pack
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(r.moved == 1 && r.programs.empty() && has("switch/sphaira/sphaira.nro") && has("config/sphaira/config.ini") && !has("switch/.overlays/old.ovl"));
    card();                                                                       // the pack without a menu of its own
    put("config/ryazhenka/files.txt", "ryazhenka-files 1\n# v9.0.0: test\n" + line("switch/.overlays/new.ovl", "NEW"));
    put("hbmenu.nro", nro("sphaira", "1.2"));
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(r.moved == 6 && !has("hbmenu.nro") && has("Ryazhenka-backups/old-1/hbmenu.nro"));
    card();
    put("config/ryazhenka/files.txt", "ryazhenka-files 1\n# v9.0.0: test\n" + line("switch/.overlays/new.ovl", "NEW"));
    put("switch/sphaira/sphaira.nro", nro("someone's fork", "1.2"));              // another program under this name, and a menu of the user's
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(r.moved == 1 && r.programs.empty() && has("switch/sphaira/sphaira.nro") && has("config/sphaira/themes/my.ini") && has("hbmenu.nro"));
    card();                                                                       // v8.1.5: the menu of the pack is Sphaira itself and needs its settings
    put("hbmenu.nro", nro("sphaira", "1.1"));
    fs::remove_all(root + "switch/sphaira");
    r = ryazhenka::leftovers::run(root, obsolete, { "hbmenu.nro", "switch/.overlays/new.ovl" });
    CHECK(r.moved == 1 && r.programs.empty() && has("hbmenu.nro") && has("config/sphaira/config.ini"));
    card();
    for (const char* p : { "switch/sphaira/readme.txt", "switch/sphaira/sphaira.nro" }) fs::remove(root + p);
    put("switch/sphaira/sphaira.nro", "NRO0 cut off");                            // cannot be read: left alone
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(r.moved == 1 && has("switch/sphaira/sphaira.nro") && has("config/sphaira/config.ini"));
    card();                                                                       // nothing to remove: noted at once, nobody is told
    for (const char* p : { "switch/sphaira", "config/sphaira", "switch/.overlays/old.ovl" }) fs::remove_all(root + p);
    CHECK(late(root, "v9.0.0").files.empty() && has("config/ryazhenka/cleaned.txt") && !has("Ryazhenka-backups"));
    fs::remove(root + "config/ryazhenka/cleaned.txt");
    fs::remove(root + "config/ryazhenka/files.txt");
    put("switch/.overlays/old.ovl", "OLD");
    CHECK(late(root, "v9.0.0").files.empty() && !has("config/ryazhenka/cleaned.txt"));   // a pack without its own list: nothing is certain
    // The settings of the homebrew loader. Without /hbmenu.nro the Album and R at the start of a game would end in the error 2347-0003.
    const std::string ini = upd::kLoaderIni, r1 = "[hbl_config]\noverride_any_app=true\n", r0 = "[hbl_config]\nprogram_id_0=0000000000000000\noverride_any_app=false\n";
    const std::string off = "; /hbmenu.nro is gone from the card: these lines stop the Album and R from opening it, they win over the ones above\n[hbl_config]\noverride_any_app=false\nprogram_id_0=0000000000000000\n"
        "program_id_1=0000000000000000\nprogram_id_2=0000000000000000\nprogram_id_3=0000000000000000\nprogram_id_4=0000000000000000\nprogram_id_5=0000000000000000\nprogram_id_6=0000000000000000\nprogram_id_7=0000000000000000\n", mine = r1 + "; mine\n";
    const std::string kept = "Ryazhenka-backups/old-1/" + ini;
    auto loader = [&](const char* now, const std::string& menu, bool rest = true) {
        card();
        put("config/ryazhenka/files.txt", "ryazhenka-files 1\n# v9.0.0: test\n" + line("switch/.overlays/new.ovl", "NEW"));
        put(upd::kSettings, "ryazhenka-settings 1\n# test\n" + line(ini, r1) + line(ini, r0));
        put(upd::kLoaderNew, r0);
        if (now) put(ini, now);
        if (menu.empty()) fs::remove(root + "hbmenu.nro"); else put("hbmenu.nro", nro(menu, "1.2"));
        if (!rest) for (const char* p : { "switch/sphaira", "config/sphaira", "switch/.overlays/old.ovl" }) fs::remove_all(root + p);
        w = late(root, "v9.0.0");
        r = {};
        if (!w.files.empty()) r = ryazhenka::leftovers::run(root, w.list, w.files);
        return ryazhenka::leftovers::readSome(root + ini, 4096);
    };
    CHECK(loader(r1.c_str(), "sphaira") == r0 && !has("hbmenu.nro") && has(kept) && !r.button);       // ours: the new one takes its place
    CHECK(loader(r1.c_str(), "", false) == r0 && has(kept) && has("config/ryazhenka/cleaned.txt"));   // nothing else to do
    CHECK(loader(mine.c_str(), "sphaira") == mine + "\n" + off && r.button);                        // changed by the user: his lines stay, ours win over them
    CHECK(ryazhenka::leftovers::readSome(root + kept, 4096) == mine && late(root, "v9.0.0").files.empty());
    CHECK(loader(mine.c_str(), "", false) == mine + "\n" + off && r.button && !r.moved && r.backup == "Ryazhenka-backups/old-1");
    CHECK(loader(r1.c_str(), "someone's menu") == r1 && has("hbmenu.nro") && !has(kept));             // there is something to open
    CHECK(loader(r0.c_str(), "sphaira") == r0 && !has(kept) && !r.button);
    CHECK(loader(nullptr, "sphaira") == r0 && !has(kept));                                            // no file: Atmosphère would open the menu by itself
    CHECK(loader("", "sphaira") == off);
    CHECK(loader("[hbl_config]\npath=/atmosphere/my.nsp\n", "sphaira") == "[hbl_config]\npath=/atmosphere/my.nsp\n" && !has(kept) && !r.button);   // not hbl
    put(ini, r1);                                                                                     // the card refuses once: the next start does it
    fs::remove(root + "config/ryazhenka/cleaned.txt");
    fs::create_directories(root + ini + ".new");
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(ryazhenka::leftovers::readSome(root + ini, 4096) == r1 && !has("config/ryazhenka/cleaned.txt") && !r.button);
    fs::remove(root + ini + ".new");
    w = late(root, "v9.0.0");
    r = ryazhenka::leftovers::run(root, w.list, w.files);
    CHECK(ryazhenka::leftovers::readSome(root + ini, 4096) == r0 && has("config/ryazhenka/cleaned.txt"));
    // Read as Atmosphère does: an indented line goes on with the one before it, " ;" starts a comment, without a key both the Album and R are on.
    const std::string v815 = "[hbl_config]\r\n; override_any_app_key=R\r\n\r\ntitle_id=010000000000100D\r\noverride_any_app=true\r\npath=atmosphere/hbl.nsp\r\noverride_key=R\r\n\r\n[default_config]\r\noverride_key=!L\r\n";
    CHECK(upd::LoaderOff(v815).find(v815 + "\r\n; /hbmenu.nro") == 0 && upd::LoaderOff(v815).find("\r\noverride_any_app=false\r\n") != std::string::npos);
    CHECK(!upd::OpensMenu(upd::LoaderOff(v815)) && upd::LoaderOff(upd::LoaderOff(v815)).empty() && upd::LoaderOff(off).empty() && upd::LoaderOff(r0).empty());
    CHECK(upd::LoaderOff("[default_config]\noverride_key=!L") == "[default_config]\noverride_key=!L\n\n" + off);
    CHECK(upd::OpensMenu("") && upd::OpensMenu("[other]\noverride_any_app=0\nprogram_id_0=0\n") && upd::OpensMenu("[hbl_config]\noverride_any_app=0\n") && upd::OpensMenu("[hbl_config]\nprogram_id_0=0\n"));
    CHECK(!upd::OpensMenu("[HBL_config] ; x\nOverride_Any_App = 0 ; no\nprogram_id:0\n") && upd::OpensMenu("[hbl_config]\nOverride_Any_App=0\nprogram_id_0=0\nprogram_id_3=0100AAAA00000000\n"));
    CHECK(upd::OpensMenu("[hbl_config]\n  program_id_0=0\n  override_any_app=false\n") && !upd::OpensMenu("[hbl_config]\n  program_id_0=0\noverride_any_app=false\n"));
    CHECK(!upd::OpensMenu("[hbl_config]\npath=/atmosphere/my.nsp\n") && upd::OpensMenu("[hbl_config]\noverride_key=R\n path=/atmosphere/my.nsp\n") && upd::OpensMenu("[hbl_config]\npath=\\Atmosphere\\hbl.nsp\n"));
    fs::remove_all(root);
    // The bundled list: readable, and nothing in it is a save, a KIP or a setting of the overclock.
    upd::Obsolete bundled;
    const std::string text = ryazhenka::leftovers::readSome("resources/obsolete.txt", 4 << 20);
    CHECK(upd::ParseObsolete(text, bundled) && bundled.files.size() > 500 && bundled.files.count("switch/.overlays/sys-clk-overlay.ovl"));
    size_t paths = 0;
    for (size_t at = text.find('\n') + 1; at < text.size(); at = text.find('\n', at) + 1) paths += text[at] != '#';
    size_t versions = 0;
    for (const auto& f : bundled.files) versions += f.second.was.size();
    CHECK(paths == versions);                                                  // the parser refuses none of its lines
    std::cout << "OK\n";
}
