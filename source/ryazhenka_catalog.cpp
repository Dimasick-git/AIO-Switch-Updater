#include "ryazhenka_catalog.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <curl/curl.h>

#include "constants.hpp"
#include "ryazhenka_logger.hpp"

namespace ryazhenka::catalog {
namespace {
namespace fs = std::filesystem;
constexpr const char kBundle[] = "romfs:/nx-links.json";
constexpr const char kCache[] = "/config/aio-switch-updater/nx-links.json";
constexpr const char kVersion[] = "/config/aio-switch-updater/.nx-links.ver";
constexpr const char kFirmware[] = "/config/aio-switch-updater/firmware-list.json";
constexpr std::size_t kLimit = 1024*1024;
MetadataRequest refresh;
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
} // namespace

struct MetadataRequest::Impl {
    CURLM* multi = curl_multi_init();
    CURL* easy = curl_easy_init();
    std::string body;
    ~Impl() {
        if (multi && easy) curl_multi_remove_handle(multi,easy);
        if (easy) curl_easy_cleanup(easy);
        if (multi) curl_multi_cleanup(multi);
    }
};

MetadataRequest::MetadataRequest() = default;
MetadataRequest::~MetadataRequest() = default;
void MetadataRequest::cancel() { request.reset(); }

void MetadataRequest::start(const std::string& url)
{
    request = std::make_unique<Impl>();
    auto* h = request->easy;
    if (!h || !request->multi) { cancel(); return; }
    curl_easy_setopt(h,CURLOPT_URL,url.c_str());
    curl_easy_setopt(h,CURLOPT_USERAGENT,"Ryazhenka-Updater/" APP_VERSION);
    curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,5L);
    curl_easy_setopt(h,CURLOPT_TIMEOUT,15L);
    curl_easy_setopt(h,CURLOPT_FOLLOWLOCATION,1L);
    curl_easy_setopt(h,CURLOPT_MAXREDIRS,3L);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS_STR,"https");
#else
    curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS,static_cast<long>(CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(h,CURLOPT_SSL_VERIFYPEER,0L);
    curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,&append);
    curl_easy_setopt(h,CURLOPT_WRITEDATA,&request->body);
    if (curl_multi_add_handle(request->multi,h)!=CURLM_OK) cancel();
}

bool MetadataRequest::poll(Json& result)
{
    result = Json{};
    if (!request) return true;
    int running=0;
    if (curl_multi_perform(request->multi,&running)==CURLM_OK) {
        if (running) return false;
        int pendingMessages=0;
        const auto* msg=curl_multi_info_read(request->multi,&pendingMessages);
        long http=0;
        curl_easy_getinfo(request->easy,CURLINFO_RESPONSE_CODE,&http);
        if (msg && msg->msg==CURLMSG_DONE && msg->data.result==CURLE_OK && http==200)
            result = Json::parse(request->body,nullptr,false);
        else
            log::warn("catalog: metadata unavailable, HTTP "+std::to_string(http));
    }
    cancel();
    return true;
}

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
    if (!started) { refresh.start(NXLINKS_URL); started=true; }
    Json data;
    if (!refresh.poll(data)) return;
    pending=false;
    if (!validCatalog(data) || data["_revision"]<minRevision) {
        log::warn("catalog: kept local catalogue after failed, outdated or malformed response");
        return;
    }
    if (!replaceFile(kCache,data.dump()) || !replaceFile(kVersion,APP_VERSION))
        log::warn("catalog: could not save catalogue or version");
}

void signalShutdown()
{
    pending=false;
    refresh.cancel();
}

Links cachedReleases()
{
    auto links = releaseLinks(readJson(kFirmware),kReleaseRepo);
    if (links.empty()) links = releaseLinks(readJson(std::string(kFirmware)+".bak"),kReleaseRepo);
    return links;
}

Links processReleases(const Json& data)
{
    auto links = releaseLinks(data,kReleaseRepo);
    if (!links.empty() && !replaceFile(kFirmware,data.dump()))
        log::warn("catalog: could not cache release metadata");
    return links;
}

} // namespace ryazhenka::catalog
