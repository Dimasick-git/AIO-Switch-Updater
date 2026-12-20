#pragma once
#include <cerrno>
#include <cstdio>
#include <string>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

namespace nx_cleanup {
inline constexpr const char *marker = "config/ryazha-home/migrate-nxthemes.flag";
struct ResultInfo {
    unsigned moved = 0;
    std::string backup, failed;
};
inline bool directory(const std::string &p) {
    struct stat st{};
    if (stat(p.c_str(), &st) == 0) return S_ISDIR(st.st_mode);
    if (errno != ENOENT) return false;
#ifdef _WIN32
    return _mkdir(p.c_str()) == 0;
#else
    return mkdir(p.c_str(), 0777) == 0;
#endif
}
// Same-volume renames only. A failed or interrupted run leaves the marker for retry.
// Never move a title directory: 1000 also contains RyazhaHome's exefs.nsp.
inline ResultInfo run(const std::string &root, bool requireMarker) {
    ResultInfo r;
    struct stat st{};
    const auto flag = root + marker;
    const bool pending = stat(flag.c_str(), &st) == 0;
    if (!pending && requireMarker) return r;
    auto take = [&](const std::string &rel) {
        if (!r.failed.empty()) return;
        const auto src = root + rel;
        if (stat(src.c_str(), &st)) {
            if (errno != ENOENT) r.failed = src;
            return;
        }
        if (r.backup.empty()) {
            const auto base = root + "Ryazhenka-backups";
            if (!directory(base)) { r.failed = base; return; }
            for (unsigned i = 1; i <= 999; ++i) {
                const auto path = base + "/NXThemes-" + std::to_string(i);
                if (!stat(path.c_str(), &st)) continue;
                if (errno != ENOENT || !directory(path)) { r.failed = path; return; }
                r.backup = path;
                break;
            }
            if (r.backup.empty()) { r.failed = base; return; }
        }
        const auto dst = r.backup + "/" + rel;
        for (auto pos = rel.find('/'); pos != std::string::npos; pos = rel.find('/',pos+1)) {
            if (!directory(r.backup + "/" + rel.substr(0,pos))) { r.failed = dst; return; }
        }
        if (!stat(dst.c_str(), &st) || errno != ENOENT || std::rename(src.c_str(), dst.c_str())) {
            r.failed = src; return;
        }
        ++r.moved;
    };
    for (auto path : {"atmosphere/exefs_patches/NxThemesInstaller",
                      "atmosphere/contents/00FF007468656D65",
                      "switch/NXThemesInstaller.nro", "switch/NXThemesInstaller",
                      "config/NXThemesInstaller", "themes/systemData", "themes/systemPatches"})
        take(path);
    for (auto dir : {"atmosphere/contents/", "atmosphere/titles/"}) {
        const std::string base = dir;
        for (auto title : {"0100000000001000", "0100000000001007", "0100000000001013"}) {
            const auto prefix = base + title + "/romfs/lyt/";
            for (auto name : {"ResidentMenu", "common", "Entrance", "Flaunch", "Set",
                              "Notification", "MyPage", "Psl", "Option", "PlayerSelect"})
                take(prefix + name + ".szs");
        }
        const auto font = base + "0100000000000811/romfs/nintendo_udsg-r_std_003.bfttf";
        const auto dummy = base + "0100000000000039/romfs/dummy.bin";
        if (FILE *f = std::fopen((root + dummy).c_str(), "rb")) {
            char buf[4]{};
            bool match = std::fread(buf,1,4,f) == 3 && std::string(buf,3) == "666";
            std::fclose(f);
            if (match) take(dummy);
        }
        take(font);
    }
    if (pending && r.failed.empty() && std::remove(flag.c_str())) r.failed = flag;
    return r;
}
} // namespace nx_cleanup
