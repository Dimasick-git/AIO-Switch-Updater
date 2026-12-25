// What of the user's an update leaves alone (include/ryazhenka_settings.hpp), on a real folder.
//   g++ -std=c++20 -Iinclude tests/settings.cpp -o settings && ./settings
#include <fstream>
#include <iostream>
#include "ryazhenka_settings.hpp"
namespace fs = std::filesystem;
namespace st = ryazhenka::settings;
static std::string root;
static bool folds = true;                     // the card of the console, like Windows, does not tell «A» from «a»; where the folder does, the files get lower case names
static void put(const std::string& p, const std::string& data)
{
    const std::string at = root + (folds ? p : upd::clean::Low(p));
    fs::create_directories(fs::path(at).parent_path());
    std::ofstream(at, std::ios::binary) << data;
}
#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED " << __LINE__ << ": " #x "\n"; return 1; } } while (0)
int main()
{
    root = (fs::temp_directory_path() / "ryazhenka-settings").string() + "/";
    fs::remove_all(root);
    fs::create_directories(root);
    put("Case.tmp", "");
    folds = fs::exists(root + "case.tmp");
    auto line = [](const std::string& p, const std::string& data) {
        put("crc.tmp", data);
        char b[32]; std::snprintf(b, sizeof b, "%08x %zu ", ryazhenka::leftovers::crcOf(root + "crc.tmp"), data.size());
        return b + p + "\n";
    };
    st::Versions was;
    st::read("something else\n" + line("exosphere.ini", "x"), was);
    CHECK(was.empty());
    st::read("ryazhenka-settings 1\r\n# a comment\n" + line("Config/Fizeau/config.ini", "v1") + line("config/Fizeau/config.ini", "v2") + line("exosphere.ini", "stock")
             + line("atmosphere/bluetooth_devices.db", std::string(8, '\0')) + line("config/aio-switch-updater/hide_tabs.json", "{}"), was);
    CHECK(was.size() == 4 && was["config/fizeau/config.ini"].size() == 2);

    const std::set<std::string> pack{ "config/fizeau/config.ini", "exosphere.ini", "bootloader/hekate_ipl.ini", "atmosphere/bluetooth_devices.db", "config/aio-switch-updater/hide_tabs.json",
        "config/aio-switch-updater/custom_packs.json", "switch/.packages/tuner/package.ini", "switch/.packages/tuner/data/config.ini", "config/ryazhahand/release.ini", "atmosphere/config_templates/exosphere.ini",
        "config/ryazhahand/flags/notifications.flag", "config/ryazhahand/flags/other.flag",
        "atmosphere/contents/01/exefs.nsp", "atmosphere/contents/01/flags/boot2.flag", "atmosphere/contents/02/exefs.nsp", "atmosphere/contents/02/flags/boot2.flag",
        "atmosphere/contents/03/exefs.nsp", "atmosphere/contents/03/flags/boot2.flag", "switch/dbi.nro" };
    // an empty card: everything is written
    st::Kept k = st::plan(root, pack, was);
    CHECK(k.names.empty() && !k.files && !k.modules);

    put("config/Fizeau/config.ini", "v2");                       // shipped once: replaced
    put("exosphere.ini", "stocK");                               // the same size, but changed: stays
    put("bootloader/hekate_ipl.ini", "mine");                    // no such version known: stays
    put("atmosphere/bluetooth_devices.db", "paired controllers");
    put("config/aio-switch-updater/hide_tabs.json", "{}");       // as shipped
    put("config/aio-switch-updater/custom_packs.json", "links");
    put("switch/.packages/tuner/package.ini", "old menu");       // the menu itself: replaced
    put("switch/.packages/tuner/data/config.ini", "choice");     // the user's choice in it
    put("config/ryazhahand/RELEASE.ini", "old");
    put("atmosphere/config_templates/exosphere.ini", "old");
    put("config/ryazhahand/flags/other.flag", "");               // the folder is there: the other one was switched off
    put("atmosphere/contents/01/exefs.nsp", "on");
    put("atmosphere/contents/01/flags/boot2.flag", "");
    put("atmosphere/contents/02/exefs.nsp", "off");              // 03 is new
    put("switch/dbi.nro", "old");
    k = st::plan(root, pack, was);
    const std::set<std::string> want{ "exosphere.ini", "bootloader/hekate_ipl.ini", "atmosphere/bluetooth_devices.db", "config/aio-switch-updater/custom_packs.json", "switch/.packages/tuner/data/config.ini",
        "config/ryazhahand/flags/notifications.flag", "atmosphere/contents/02/flags/boot2.flag" };
    for (const auto& n : k.names) if (!want.count(n)) std::cerr << "extra " << n << "\n";
    CHECK(k.names == want);
    CHECK(k.files == 5 && k.modules == 1);

    CHECK(st::untouched(root, "config/fizeau/config.ini", was) && st::untouched(root, "config/aio-switch-updater/hide_tabs.json", was));
    CHECK(!st::untouched(root, "exosphere.ini", was));                              // changed
    CHECK(!st::untouched(root, "bootloader/hekate_ipl.ini", was));                  // no such version known
    fs::remove(root + "exosphere.ini");
    CHECK(!st::untouched(root, "exosphere.ini", was));                              // not on the card
    CHECK(st::belongs("switch/dbi/dbi.config") && st::belongs("switch/dbi/dbi.locations") && !st::belongs("switch/dbi/dbi.nro"));

    // the versions of the releases themselves: what the installation counts on
    st::Versions all;
    { std::ifstream in("resources/settings.txt", std::ios::binary); st::read(std::string(std::istreambuf_iterator<char>(in), {}), all); }
    for (const char* f : {"config/aio-switch-updater/preserve.txt", "bootloader/hekate_ipl.ini", "atmosphere/config/system_settings.ini", "switch/dbi/dbi.config", "switch/dbi/dbi.locations", "config/tesla/config.ini", "config/status-monitor/config.ini"})
        if (!all.count(f)) { std::cerr << "resources/settings.txt does not know " << f << "\n"; return 1; }
    fs::remove_all(root);
    std::cout << "settings: ok\n";
}
