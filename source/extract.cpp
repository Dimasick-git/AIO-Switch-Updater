#include "extract.hpp"

#include <minizip/unzip.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_kip.hpp"
#include "ryazhenka_logger.hpp"
#include "ryazhenka_settings.hpp"
#include "ryazhenka_staged.hpp"
#include "ryazhenka_update.hpp"
#include "utils.hpp"

namespace extract {

    namespace {
        using upd::clean::Low;
        using upd::clean::Under;

        constexpr const char STAGED[] = ".aio";        // finished by the helper while the system is down
        constexpr const char FRESH[] = ".aio-new";
        constexpr u64 MARGIN = 16 << 20;

        struct Zip
        {
            unzFile f;
            explicit Zip(const std::string& path) : f(unzOpen(path.c_str())) {}
            ~Zip() { if (f) unzClose(f); }
            Zip(const Zip&) = delete;
            Zip& operator=(const Zip&) = delete;

            /// Every entry in turn; false — the archive is broken or `each` has given up.
            bool forEach(const std::function<bool(const std::string&, const unz_file_info&)>& each)
            {
                if (!f || unzGoToFirstFile(f) != UNZ_OK) return false;
                for (;;) {
                    char name[0x301] = "";
                    unz_file_info info{};
                    if (unzGetCurrentFileInfo(f, &info, name, sizeof name, nullptr, 0, nullptr, 0) != UNZ_OK || info.size_filename >= sizeof name ||
                        !ryazhenka::update::validEntry(std::string_view(name, info.size_filename)) || !each(name, info)) return false;
                    const int next = unzGoToNextFile(f);
                    if (next == UNZ_END_OF_LIST_OF_FILE) return true;
                    if (next != UNZ_OK) return false;
                }
            }

            /// The whole file in memory; empty — there is none, it is larger than the limit or broken.
            std::vector<unsigned char> read(const std::string& name, size_t limit)
            {
                unz_file_info info{};
                if (!f || unzLocateFile(f, name.c_str(), 2) != UNZ_OK || unzGetCurrentFileInfo(f, &info, nullptr, 0, nullptr, 0, nullptr, 0) != UNZ_OK ||
                    !info.uncompressed_size || info.uncompressed_size > limit || unzOpenCurrentFile(f) != UNZ_OK) return {};
                std::vector<unsigned char> data(info.uncompressed_size);
                size_t at = 0;
                while (at < data.size()) {
                    const int n = unzReadCurrentFile(f, data.data() + at, data.size() - at);
                    if (n <= 0) break;
                    at += n;
                }
                return unzCloseCurrentFile(f) == UNZ_OK && at == data.size() ? data : std::vector<unsigned char>{};
            }
        };

        enum class Put { Done, Bad, Full, Busy, Stopped };

        long statusOf(Put p) { return p == Put::Bad ? 406 : p == Put::Full ? 507 : p == Put::Busy ? 500 : p == Put::Stopped ? 499 : 200; }

        bool roomFor(u64 bytes)
        {
            s64 free = 0;
            return R_SUCCEEDED(fs::getFreeStorageSD(free)) && free > 0 && static_cast<u64>(free) >= bytes + MARGIN;
        }

        /// The entry the archive stands at.
        Put write(unzFile zip, const std::string& path, std::vector<char>& buf, const std::function<void(size_t)>& wrote)
        {
            fs::createTree(path);    // an archive need not list the folders
            FILE* out = std::fopen(path.c_str(), "wb");
            if (!out) {
                ryazhenka::log::error("unpack: cannot open " + path + ", errno " + std::to_string(errno));
                return Put::Busy;
            }
            Put result = unzOpenCurrentFile(zip) == UNZ_OK ? Put::Done : Put::Bad;
            for (int n = 1; result == Put::Done;) {
                if (ProgressEvent::instance().getInterupt()) { result = Put::Stopped; break; }
                n = unzReadCurrentFile(zip, buf.data(), buf.size());
                if (n < 0) result = Put::Bad;
                if (n <= 0) break;
                if (std::fwrite(buf.data(), 1, n, out) != static_cast<size_t>(n)) result = Put::Full;
                else wrote(n);
            }
            // The checksum of the entry is compared when it is closed.
            if (unzCloseCurrentFile(zip) != UNZ_OK && result == Put::Done) result = Put::Bad;
            if (std::fclose(out) != 0 && result == Put::Done) result = Put::Full;
            if (result == Put::Full && roomFor(0)) result = Put::Busy;    // there is room: the card itself refuses
            if (result != Put::Done && result != Put::Stopped) ryazhenka::log::error("unpack: " + path + " — " + std::to_string(statusOf(result)));
            return result;
        }

        /// Half of such a file would leave the console without a start: it is written beside and takes the place in one move.
        bool vital(const std::string& low)
        {
            return low.find('/') == std::string::npos || Under(low, "bootloader/") || (Under(low, "atmosphere/") && !Under(low, "atmosphere/contents/"));
        }

        bool equal(const std::string& a, const std::string& b)
        {
            std::error_code ec;
            const auto size = std::filesystem::file_size(a, ec);
            return !ec && size == std::filesystem::file_size(b, ec) && !ec && ryazhenka::leftovers::crcOf(a) == ryazhenka::leftovers::crcOf(b);
        }

        /// The Loader on the card is the one of the archive, only tuned by the user: it stays, together with its profile.
        bool keepConfiguredLoader(Zip& zip, const std::set<std::string>& files)
        {
            constexpr const char DIR[] = "/config/ryazha-clk/kip/";
            constexpr size_t LIMIT = 2 << 20, TABLE = 13392;
            std::error_code ec;
            for (auto name : {"parked.bin", "restore.flag"})
                if (std::filesystem::exists(std::string(DIR) + name, ec) || ec) return false;
            if (!files.count("config/ryazha-clk/kip/restore.flag")) return false;
            auto bytes = [](const std::string& path, size_t limit) {
                const std::string s = ryazhenka::leftovers::readSome(path, limit + 1);
                return s.size() > limit ? ryazhenka::kip::Bytes{} : ryazhenka::kip::Bytes(s.begin(), s.end());
            };
            const auto fresh = zip.read("atmosphere/kips/rcu.kip", LIMIT);
            return !fresh.empty() && ryazhenka::kip::sameLoader(bytes("/atmosphere/kips/rcu.kip", LIMIT), fresh, bytes(std::string(DIR) + "current.bin", TABLE), bytes(std::string(DIR) + "factory.bin", TABLE));
        }

        /// What must not be written. The decisions are kept on the card until the end: after a break half of the files are new
        /// already, and one could not tell any more what the user had.
        ryazhenka::settings::Kept decide(const Options& how, const std::set<std::string>& files, const ryazhenka::settings::Versions& shipped, bool& marked)
        {
            marked = true;
            namespace st = ryazhenka::settings;
            const std::string id = how.id + (how.keep ? "" : " *");
            std::ifstream before(INSTALLING_PATH);
            std::string line;
            st::Kept kept;
            if (before && std::getline(before, line) && line == id) {
                while (std::getline(before, line)) {
                    if (line.empty()) continue;
                    kept.names.insert(line);
                    if (line.ends_with("/flags/boot2.flag")) ++kept.modules;
                    else if (!Under(line, "config/ryazhahand/flags/")) ++kept.files;
                }
                ryazhenka::log::info("unpack: going on with " + id);
                return kept;
            }
            if (how.keep) kept = st::plan(ROOT_PATH, files, shipped);
            if (before.is_open() && !files.count("atmosphere/package3")) {
                marked = false;    // the firmware is still half installed, a small archive does not change that
                return kept;
            }
            before.close();
            std::string text = id + "\n";
            for (const auto& name : kept.names) text += name + "\n";
            fs::createTree(INSTALLING_PATH);
            fs::writeFile(INSTALLING_PATH, text);
            return kept;
        }
    }  // namespace

    bool interrupted()
    {
        std::error_code ec;
        return std::filesystem::exists(INSTALLING_PATH, ec);
    }

    bool list(const std::string& archive, std::set<std::string>& files)
    {
        files.clear();
        Zip zip(archive);
        return zip.forEach([&](const std::string& name, const unz_file_info&) {
            if (name.back() != '/') files.insert(Low(name));
            return true;
        });
    }

    std::string read(const std::string& archive, const std::string& name, size_t limit)
    {
        const auto data = Zip(archive).read(name, limit);
        return std::string(data.begin(), data.end());
    }

    bool extract(const std::string& archive, const Options& how, Report* report)
    {
        auto& progress = ProgressEvent::instance();
        auto fail = [&](long code) { progress.setStatusCode(code); return false; };
        Zip zip(archive);
        std::set<std::string> files;
        u64 bytes = 0;
        if (!zip.forEach([&](const std::string& name, const unz_file_info& info) {
                if (name.back() != '/') files.insert(Low(name));
                bytes += info.uncompressed_size;
                return true;
            })) return fail(406);
        if (!roomFor(bytes)) return fail(507);

        const bool card = how.root == ROOT_PATH;
        ryazhenka::settings::Versions shipped;    // the settings the releases have ever put on a card: known to the program and to the archive
        ryazhenka::settings::Kept kept;
        bool marked = false;
        if (card && !how.id.empty()) {
            ryazhenka::settings::read(ryazhenka::leftovers::readSome(ryazhenka::settings::kBundled, 1 << 20), shipped);
            const auto own = zip.read(ryazhenka::settings::kList, 1 << 20);
            ryazhenka::settings::read(std::string(own.begin(), own.end()), shipped);
            kept = decide(how, files, shipped, marked);
        }
        if (card && keepConfiguredLoader(zip, files)) {
            ryazhenka::log::info("unpack: the tuned Loader stays");
            kept.names.insert({"atmosphere/kips/rcu.kip", "config/ryazha-clk/kip/restore.flag"});
        }
        // preserve.txt: the beginnings of paths that stay as they are once they are on the card. The list former packs have brought
        // is not the user's: it would hold back new versions of files nobody has touched, and what was touched stays anyway.
        std::vector<std::string> preserved;
        if (card && !ryazhenka::settings::untouched(ROOT_PATH, FILES_IGNORE + 1, shipped))
            for (const auto& line : fs::readLineByLine(FILES_IGNORE)) {
                const std::string low = Low(line.front() == '/' ? line.substr(1) : line);
                if (!low.empty()) preserved.push_back(low);
            }
        const std::string self = card ? Low(util::getAppPath().substr(1)) : "";    // it runs: its new build is put beside, for renew()

        progress.setTotalSteps(static_cast<int>(bytes >> 10) + 1);
        progress.setStep(0);
        std::vector<char> buf(512 << 10);
        std::string hekate;
        Report r;
        r.settings = kept.files;
        r.modules = kept.modules;
        u64 done = 0;
        long bad = 0;
        const bool all = zip.forEach([&](const std::string& name, const unz_file_info& info) {
            const std::string low = Low(name), path = how.root + name;
            if (progress.getInterupt()) { bad = 499; return false; }
            if (name.back() == '/') { fs::createTree(path); return true; }
            std::error_code ec;
            const u64 after = done + info.uncompressed_size;
            const bool mine = low == self;
            const bool stays = (mine && !report) || kept.names.count(low) || (std::ranges::any_of(preserved, [&](const std::string& p) { return low.starts_with(p); }) && std::filesystem::exists(path, ec));
            if (!stays) {
                const bool staged = card && (low == "atmosphere/package3" || low == "atmosphere/stratosphere.romfs"), beside = !staged && card && (mine || vital(low));
                const std::string to = path + (staged ? STAGED : beside ? FRESH : "");
                Put p = write(zip.f, to, buf, [&](size_t n) { done += n; progress.setStep(static_cast<int>(done >> 10)); });
                if (p == Put::Done && mine) r.self = true;
                else if (p == Put::Done && beside && !fs::replaceFile(to, path)) p = Put::Busy;
                if (p != Put::Done && beside) std::filesystem::remove(to, ec);
                if (p == Put::Busy && card && !staged && r.busy.size() < 10) r.busy.push_back(name);    // the old one stays, the rest goes on
                else if (p != Put::Done) { bad = statusOf(p); return false; }
                if (card && low.starts_with("hekate_ctcaer") && low.ends_with(".bin")) hekate = path;
            }
            done = after;
            progress.setStep(static_cast<int>(done >> 10));
            return true;
        });
        if (!all) return fail(bad ? bad : 406);

        if (!hekate.empty()) {
            // Hekate starts from update.bin; reboot_payload.bin follows only if it was Hekate as well.
            std::error_code ec;
            const bool both = !std::filesystem::exists(REBOOT_PAYLOAD_PATH, ec) || equal(REBOOT_PAYLOAD_PATH, UPDATE_BIN_PATH);
            fs::createTree(UPDATE_BIN_PATH);
            if (!fs::copyFile(hekate, UPDATE_BIN_PATH)) r.busy.push_back(UPDATE_BIN_PATH + 1);
            if (both) { fs::createTree(REBOOT_PAYLOAD_PATH); fs::copyFile(hekate, REBOOT_PAYLOAD_PATH); }
        }
        // Which files wait for the restart and in place of what: without this nobody will put them there.
        if (card && std::ranges::any_of(ryazhenka::staged::kFiles, [&](const char* f) { return files.count(f); }) && !ryazhenka::staged::note(how.root))
            return fail(roomFor(0) ? 500 : 507);
        if (marked) std::remove(INSTALLING_PATH);
        progress.setStep(progress.getMax());
        progress.setStatusCode(200);
        if (report) *report = std::move(r);
        return true;
    }

    bool updateApplication(const std::string& archive)
    {
        auto& progress = ProgressEvent::instance();
        progress.setStatusCode(406);
        Zip zip(archive);
        const std::string dest = util::getAppPath(), staged = dest + FRESH;
        unz_file_info info{};
        if (!zip.f || unzLocateFile(zip.f, NRO_PATH + 1, 2) != UNZ_OK || unzGetCurrentFileInfo(zip.f, &info, nullptr, 0, nullptr, 0, nullptr, 0) != UNZ_OK || info.uncompressed_size > (64u << 20)) return false;
        std::vector<char> buf(512 << 10);
        u64 done = 0;
        progress.setTotalSteps(static_cast<int>(info.uncompressed_size >> 10) + 1);
        const Put p = write(zip.f, staged, buf, [&](size_t n) { done += n; progress.setStep(static_cast<int>(done >> 10)); });
        if (p != Put::Done || progress.getInterupt() || !ryazhenka::update::installNro(staged, dest, info.uncompressed_size)) {
            std::remove(staged.c_str());
            if (p != Put::Done) progress.setStatusCode(statusOf(p));
            return false;
        }
        progress.setStatusCode(200);
        return true;
    }

    Renewed renew()
    {
        const std::string dest = util::getAppPath(), fresh = dest + FRESH, version = ryazhenka::update::nroVersion(fresh);
        std::error_code ec;
        const auto size = std::filesystem::file_size(fresh, ec);
        Renewed done = Renewed::Not;
        if (!ec && !version.empty() && !ryazhenka::update::newer(APP_VERSION, version) && !equal(fresh, dest)) {
            if (std::filesystem::exists(dest, ec)) std::filesystem::remove(dest + ".aio-prev", ec);    // left by a replacement that was cut off
            done = ryazhenka::update::installNro(fresh, dest, size) ? Renewed::Done : Renewed::Busy;
        }
        ryazhenka::log::info("unpack: this program, " + version + (done == Renewed::Done ? ": replaced" : done == Renewed::Busy ? ": in use" : ": stays"));
        std::filesystem::remove(fresh, ec);
        return done;
    }

    u64 parseId(const std::string& name)
    {
        if (name.size() != 16 || !std::ranges::all_of(name, [](unsigned char c) { return std::isxdigit(c); })) return 0;
        return std::strtoull(name.c_str(), nullptr, 16);
    }

    int extractCheats(const std::string& archive, const std::string& contents, const std::function<bool(u64)>& wanted)
    {
        auto& progress = ProgressEvent::instance();
        Zip zip(archive);
        unz_global_info all{};
        if (!zip.f || unzGetGlobalInfo(zip.f, &all) != UNZ_OK) { progress.setStatusCode(406); return -1; }
        progress.setTotalSteps(static_cast<int>(all.number_entry) + 1);
        std::vector<char> buf(256 << 10);
        long bad = 0;
        int written = 0;
        const bool read = zip.forEach([&](const std::string& name, const unz_file_info&) {
            progress.incrementStep(1);
            const std::string low = Low(name);
            const size_t at = low.rfind("/cheats/");
            if (at == std::string::npos || at < 16 || !low.ends_with(".txt")) return true;
            const std::string title = name.substr(at - 16, 16), build = name.substr(at + 8, name.size() - at - 12);
            if (!parseId(title) || !parseId(build) || !wanted(parseId(title))) return true;
            const Put p = write(zip.f, contents + title + "/cheats/" + build + ".txt", buf, [](size_t) {});
            if (p != Put::Done) { bad = statusOf(p); return false; }
            ++written;
            return true;
        });
        progress.setStatusCode(read ? 200 : bad ? bad : 406);
        progress.setStep(progress.getMax());
        return read ? written : -1;
    }

}  // namespace extract
