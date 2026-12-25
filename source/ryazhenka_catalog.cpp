#include "ryazhenka_catalog.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>

#include "constants.hpp"
#include "download.hpp"
#include "ryazhenka_later.hpp"
#include "ryazhenka_logger.hpp"

namespace ryazhenka::catalog {
namespace {
namespace fs = std::filesystem;
constexpr const char kBundle[] = "romfs:/nx-links.json";
constexpr const char kCache[] = "/config/aio-switch-updater/nx-links.json";
constexpr const char kVersion[] = "/config/aio-switch-updater/.nx-links.ver";
constexpr const char kFirmware[] = "/config/aio-switch-updater/firmware-list.json";
constexpr std::size_t kLimit = 1024*1024;
Later<bool> refresh;
bool pending = false;
bool started = false;
std::uint64_t minRevision = 1;

std::size_t append(void* bytes, std::size_t size, std::size_t count, void* user)
{
    auto& body = *static_cast<std::string*>(user);
    if (!size || count > (kLimit-body.size())/size) return 0;
    try {
        body.append(static_cast<const char*>(bytes), size*count);
        return size*count;
    } catch (...) { return 0; }
}

std::string readFile(const std::string& path)
{
    std::string body;
    auto* f = std::fopen(path.c_str(), "rb");
    if (!f) return {};
    char buf[4096];
    while (const auto n = std::fread(buf,1,sizeof(buf),f)) {
        if (append(buf,1,n,&body)!=n) { body.clear(); break; }
    }
    if (std::ferror(f)) body.clear();
    std::fclose(f);
    return body;
}

Json readJson(const std::string& path)
{
    return Json::parse(readFile(path), nullptr, false);
}

// FAT may reject rename over an existing target. Stage a full write before touching the last good file.
bool replaceFile(const std::string& path, const std::string& body)
{
    const std::string tmp = path+".part", backup = path+".bak";
    std::error_code ec;
    auto* f = std::fopen(tmp.c_str(),"wb");
    if (!f) return false;
    const bool written = std::fwrite(body.data(),1,body.size(),f)==body.size() && std::fflush(f)==0;
    if (std::fclose(f)!=0 || !written) { fs::remove(tmp,ec); return false; }
    fs::rename(tmp,path,ec);
    if (!ec) return true;
    if (!fs::is_regular_file(path,ec)) { fs::remove(tmp,ec); return false; }
    fs::remove(backup,ec);
    fs::rename(path,backup,ec);
    if (ec) { fs::remove(tmp,ec); return false; }
    fs::rename(tmp,path,ec);
    if (ec) {
        fs::rename(backup,path,ec);
        fs::remove(tmp,ec);
        return false;
    }
    fs::remove(backup,ec);
    return true;
}

bool currentVersion()
{
    if (readFile(kVersion)!=APP_VERSION) return false;
    std::error_code ec;
    const auto last=fs::last_write_time(kCache,ec);
    if (ec) return false;
    const auto now=decltype(last)::clock::now();
    return now>=last && now-last<std::chrono::hours(72);
}

// In a thread of its own: true — a newer catalogue is on the card.
bool renew(std::uint64_t least)
{
    Json data;
    if (download::getRequest(NXLINKS_URL,data)!=200 || !validCatalog(data) || data["_revision"]<least) {
        log::warn("catalog: kept local catalogue after failed, outdated or malformed response");
        return false;
    }
    if (replaceFile(kCache,data.dump()) && replaceFile(kVersion,APP_VERSION)) return true;
    log::warn("catalog: could not save catalogue or version");
    return false;
}
} // namespace

Json loadNxLinks()
{
    auto bundled = readJson(kBundle);
    auto cached = readJson(kCache);
    if (!validCatalog(cached)) cached = readJson(std::string(kCache)+".bak");
    minRevision = validCatalog(bundled) ? bundled["_revision"].get<std::uint64_t>() : 1;
    const bool haveCache = validCatalog(cached) && cached["_revision"]>=minRevision;
    const bool current = haveCache && currentVersion();
    if (!started) pending = !current;
    if (haveCache && (current || !validCatalog(bundled) || cached["_revision"]>minRevision)) {
        minRevision=cached["_revision"].get<std::uint64_t>();
        return cached;
    }
    return validCatalog(bundled) ? std::move(bundled) : Json::object();
}

void pollRefresh()
{
    if (!pending) return;
    pending = false;
    started = true;
    refresh.start([least = minRevision] { return renew(least); });
}

void signalShutdown()
{
    pending = false;
    refresh.stop();
}

Json releaseData(const Json& data)
{
    if (!releaseLinks(data,kReleaseRepo).empty()) {
        if (!replaceFile(kFirmware,data.dump())) log::warn("catalog: could not cache release metadata");
        return data;
    }
    auto old = readJson(kFirmware);
    return releaseLinks(old,kReleaseRepo).empty() ? readJson(std::string(kFirmware)+".bak") : old;
}

} // namespace ryazhenka::catalog
