#pragma once
// After the pack is installed: files that earlier pack releases put on the card and this one no longer ships are moved to
// /Ryazhenka-backups/old-N/ (never deleted). What counts as ours is decided by upd_clean.hpp from the list inside the pack
// (kList). Packs up to v8.1.5 have none: for them the updater has its own (kBundled), made for v8.1.5. The files of the pack
// being installed are never touched, so that list is safe for an older pack as well.
// A pack that something else has put on the card — an updater up to 1.25, a PC — is tidied up later: late() finds its lists on the
// card (kList, kFiles) and no word in kMarks that they have been worked through.
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "upd_clean.hpp"

namespace ryazhenka::leftovers {

inline constexpr const char* kList = "config/ryazhenka/obsolete.txt";
inline constexpr const char* kFiles = "config/ryazhenka/files.txt";       // the pack's own files
inline constexpr const char* kMarks = "config/ryazhenka/cleaned.txt";     // written on the console: what has been done
inline constexpr const char* kBundled = "romfs:/obsolete.txt";

struct Result {
    unsigned moved = 0, busy = 0, mine = 0;      // busy: could not be moved; mine: changed by the user, left alone
    unsigned long long bytes = 0;
    std::string backup;                          // where they went; empty: nothing was moved
    std::vector<std::string> loaders;            // a second Loader next to rcu.kip that stays (not our old loader.kip)
    std::vector<std::string> programs;           // programs that went whole, with their settings: «sphaira»
    bool loader = false;                         // the old loader.kip was among the moved files
    bool button = false;                         // the user's own settings of the homebrew loader do not open the former menu any more
};

inline std::string readSome(const std::string& path, size_t limit)
{
    std::string s;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        char b[4096];
        size_t n;
        while (s.size() < limit && (n = std::fread(b, 1, std::min(sizeof b, limit - s.size()), f)) > 0) s.append(b, n);
        std::fclose(f);
    }
    return s;
}

inline uint32_t crcOf(const std::string& path)
{
    uint32_t c = 0;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        std::vector<unsigned char> b(64 << 10);
        size_t n;
        while ((n = std::fread(b.data(), 1, b.size(), f)) > 0) c = upd::clean::Crc(b.data(), n, c);
        std::fclose(f);
    }
    return c;
}

inline upd::CardView viewOf(const std::string& root)
{
    namespace fs = std::filesystem;
    upd::CardView card;
    card.size = [root](const std::string& p) -> int64_t {
        std::error_code e;
        return fs::is_regular_file(root + p, e) ? static_cast<int64_t>(fs::file_size(root + p, e)) : -1;
    };
    card.crc = [root](const std::string& p) { return crcOf(root + p); };
    card.head = [root](const std::string& p, size_t n) { return readSome(root + p, n); };
    card.part = [root](const std::string& p, uint64_t at, size_t n) {
        std::string s(n, '\0');
        FILE* f = std::fopen((root + p).c_str(), "rb");
        if (!f) return std::string();
        s.resize(std::fseek(f, static_cast<long>(at), SEEK_SET) ? 0 : std::fread(s.data(), 1, n, f));
        std::fclose(f);
        return s;
    };
    card.names = [root](const std::string& dir) {
        std::vector<std::string> names;
        std::error_code e;
        for (fs::directory_iterator i(root + dir, e), end; !e && i != end; i.increment(e)) names.push_back(i->path().filename().string());
        return names;
    };
    return card;
}

// kMarks: this list has been worked through, these programs are gone
inline void note(const std::string& root, upd::Marks marks, const std::string& list, const upd::Cleanup& plan)
{
    std::error_code ec;
    const std::string at = root + kMarks;
    marks.list = upd::Marks::Id(list);
    marks.gone.insert(plan.gone.begin(), plan.gone.end());
    std::filesystem::create_directories(std::filesystem::path(at).parent_path(), ec);
    const std::string s = marks.Text();
    if (FILE* f = std::fopen(at.c_str(), "wb")) { std::fwrite(s.data(), 1, s.size(), f); std::fclose(f); }
}

// root: "/" on the console, a folder in the test. list, packFiles: kList and the file names (lower case) of the archive that has
// just been installed; its own files are never touched.
// A new folder for what is taken off the card, without root; empty: it was not made.
inline std::string folder(const std::string& root)
{
    std::error_code ec;
    for (int i = 1; i <= 999; ++i) {
        const std::string p = "Ryazhenka-backups/old-" + std::to_string(i);
        if (!std::filesystem::exists(root + p, ec)) return std::filesystem::create_directories(root + p, ec) && !ec ? p : "";
    }
    return "";
}
// The settings of the homebrew loader once /hbmenu.nro is gone (upd::NewLoader): what has to be written, empty: nothing.
struct Loader { std::string text; bool there = false, mine = false, unread = false; };
inline Loader loaderOf(const std::string& root)
{
    std::error_code ec;
    Loader l;
    const std::string at = root + upd::kLoaderIni;
    if (std::filesystem::exists(root + "hbmenu.nro", ec)) return l;
    l.there = std::filesystem::exists(at, ec);
    const std::string now = l.there ? readSome(at, 64 << 10) : "";
    if (l.there && now.size() != std::filesystem::file_size(at, ec)) { l.unread = now.empty(); return l; }     // a huge one is not ours
    l.text = upd::NewLoader(l.there, now, readSome(root + upd::kLoaderNew, 8192), readSome(root + upd::kSettings, 1 << 20), l.mine);
    return l;
}
// Puts them in place; the former file goes to the folder `to`, empty: to a new one. False: it did not work, once more at the next start.
inline bool putLoader(const std::string& root, const Loader& l, std::string& to)
{
    namespace fs = std::filesystem;
    if (l.text.empty()) return !l.unread;
    std::error_code ec;
    const std::string at = root + upd::kLoaderIni, tmp = at + ".new";
    fs::create_directories(fs::path(at).parent_path(), ec);
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(l.text.data(), 1, l.text.size(), f) == l.text.size();
    if (std::fclose(f) || !ok) { fs::remove(tmp, ec); return false; }
    if (l.there) {
        const bool made = to.empty();
        if (made) to = folder(root);
        const std::string old = root + to + "/" + upd::kLoaderIni;
        ec = to.empty() ? std::make_error_code(std::errc::io_error) : std::error_code();
        if (!ec) fs::create_directories(fs::path(old).parent_path(), ec);
        if (!ec) fs::rename(at, old, ec);
        if (ec) { fs::remove(tmp, ec); if (made && !to.empty()) { fs::remove_all(root + to, ec); to.clear(); } return false; }
    }
    fs::rename(tmp, at, ec);
    return !ec;
}

inline Result run(const std::string& root, const std::string& list, const std::set<std::string>& packFiles)
{
    namespace fs = std::filesystem;
    Result r;
    upd::Obsolete old;
    if (packFiles.empty() || !upd::ParseObsolete(list, old)) return r;
    std::error_code ec;
    const upd::CardView card = viewOf(root);
    const upd::Marks marks = upd::Marks::Parse(readSome(root + kMarks, 4096));
    const upd::Cleanup plan = upd::Clean(old, card, packFiles, marks.gone);
    r.mine = plan.mine.size();
    r.loaders = plan.loaders;
    r.programs = plan.programs;
    // The last step: when hbmenu.nro has gone, nothing may be left that opens it.
    const auto finish = [&](std::string at, bool all) {
        const Loader l = loaderOf(root);
        const bool set = putLoader(root, l, at);
        r.button = l.mine && set;
        r.backup = at;
        if (all && set) note(root, marks, list, plan);
        return r;
    };
    if (plan.drop.empty() && plan.whole.empty()) return finish("", true);
    const std::string name = folder(root), to = root + name;
    if (name.empty()) return r;
    for (const std::string& dir : plan.whole) {
        std::error_code e;
        unsigned n = 0;
        unsigned long long bytes = 0;
        for (fs::recursive_directory_iterator i(root + dir, e), end; !e && i != end; i.increment(e))
            if (i->is_regular_file(e)) { ++n; bytes += i->file_size(e); }
        fs::create_directories(fs::path(to + "/" + dir).parent_path(), ec);
        fs::rename(root + dir, to + "/" + dir, ec);
        if (ec) { ++r.busy; continue; }
        r.moved += n;
        r.bytes += bytes;
    }
    for (const std::string& p : plan.drop) {
        const int64_t size = card.size(p);
        fs::create_directories(fs::path(to + "/" + p).parent_path(), ec);
        fs::rename(root + p, to + "/" + p, ec);
        if (ec) { ++r.busy; continue; }
        ++r.moved;
        r.bytes += size > 0 ? size : 0;
        r.loader = r.loader || upd::clean::Low(p) == "atmosphere/kips/loader.kip";
        // Folders that are now empty go too, but never the shared ones.
        for (const std::string& dir : upd::clean::Folders(p)) {
            std::error_code e;
            if (!fs::is_empty(root + dir, e) || e || !fs::remove(root + dir, e)) break;
        }
    }
    if (!r.moved) fs::remove_all(to, ec);
    // Some could not be moved: they are tried once more the next time.
    return finish(r.moved ? name : "", !r.busy || !r.moved);
}

// A pack on the card that nobody has tidied up after, with something to move away: its lists. running: the version Atmosphère says it
// is («v8.1.6»). Only looks, a second or two.
struct Waiting { std::string list; std::set<std::string> files; };
inline Waiting late(const std::string& root, const std::string& running)
{
    const std::string list = readSome(root + kList, 4 << 20), files = list.empty() ? "" : readSome(root + kFiles, 1 << 20), marks = readSome(root + kMarks, 4096);
    Waiting w;
    upd::Obsolete old;
    if (!upd::Waits(list, files, marks, running) || (w.files = upd::Names(files)).empty() || !upd::ParseObsolete(list, old)) return {};
    const upd::Marks was = upd::Marks::Parse(marks);
    const upd::Cleanup plan = upd::Clean(old, viewOf(root), w.files, was.gone);
    if (const Loader l = loaderOf(root); plan.drop.empty() && plan.whole.empty() && l.text.empty() && !l.unread) { note(root, was, list, plan); return {}; }
    w.list = list;
    return w;
}

}  // namespace ryazhenka::leftovers
