#include "download.hpp"

#include <curl/curl.h>
#include <mbedtls/base64.h>
#include <switch.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_curl_retry.hpp"
#include "ryazhenka_logger.hpp"

constexpr const char API_AGENT[] = "Ryazhenka-Updater/" APP_VERSION;
constexpr size_t _1MiB = 0x100000;

using json = nlohmann::ordered_json;

namespace download {

    namespace {

        std::atomic<bool> g_halt{false};
        // An address is looked up inside curl_easy_perform, it can only be broken off from outside: the ones being looked up now.
        std::mutex g_lookupMutex;
        std::vector<u32> g_lookups;

        struct Lookup
        {
            const u32 handle = resolverGetCancelHandle();
            Lookup() { std::lock_guard lock(g_lookupMutex); g_lookups.push_back(handle); }
            ~Lookup() { std::lock_guard lock(g_lookupMutex); std::erase(g_lookups, handle); }
        };

        bool insecure(CURLcode rc)
        {
            return rc == CURLE_PEER_FAILED_VERIFICATION || rc == CURLE_SSL_CONNECT_ERROR;
        }

        void common(CURL* curl, const std::string& url)
        {
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_USERAGENT, API_AGENT);
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS | CURLPROTO_HTTP));
            // A page that came over a secure connection never leads to an open one.
            curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
            curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        }

        struct Target
        {
            CURL* curl = nullptr;
            FILE* out = nullptr;
            std::unique_ptr<Aes128CtrContext> aes;
            std::vector<u8> buf;
            size_t fill = 0;
            bool checked = false, disk = true;    // disk = false: no room or the card does not take it
            std::chrono::steady_clock::time_point since;
            curl_off_t before = 0;

            bool flush()
            {
                if (fill && std::fwrite(buf.data(), 1, fill, out) != fill) disk = false;
                fill = 0;
                return disk;
            }
        };

        size_t onBody(char* data, size_t size, size_t count, void* arg)
        {
            auto& t = *static_cast<Target*>(arg);
            size_t len = size * count;
            long code = 0;
            curl_easy_getinfo(t.curl, CURLINFO_RESPONSE_CODE, &code);
            if (code >= 300) return len;    // the text of an error or of a redirect
            if (!t.checked) {
                // The archive and as much again, and a half, for unpacking it.
                t.checked = true;
                curl_off_t all = 0;
                s64 free = 0;
                curl_easy_getinfo(t.curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &all);
                if (all > 0 && R_SUCCEEDED(fs::getFreeStorageSD(free)) && all * 2.5 > free) {
                    t.disk = false;
                    return 0;
                }
            }
            for (const size_t whole = len; len;) {
                const size_t part = std::min(len, t.buf.size() - t.fill);
                const char* from = data + (whole - len);
                if (t.aes) aes128CtrCrypt(t.aes.get(), t.buf.data() + t.fill, from, part);
                else std::memcpy(t.buf.data() + t.fill, from, part);
                t.fill += part;
                len -= part;
                if (t.fill == t.buf.size() && !t.flush()) return 0;
            }
            return size * count;
        }

        int onProgress(void* arg, curl_off_t all, curl_off_t now, curl_off_t, curl_off_t)
        {
            auto& t = *static_cast<Target*>(arg);
            auto& progress = ProgressEvent::instance();
            if (progress.getInterupt() || g_halt) return 1;
            if (all <= 0) return 0;
            progress.setNow(static_cast<double>(now));
            progress.setTotalCount(static_cast<double>(all));
            const auto moment = std::chrono::steady_clock::now();
            const double sec = std::chrono::duration<double>(moment - t.since).count();
            if (now < t.before) t.before = now;
            if (sec > 1.0) {
                progress.setSpeed(static_cast<double>(now - t.before) / sec);
                t.before = now;
                t.since = moment;
            }
            return 0;
        }

        size_t onPage(char* data, size_t size, size_t count, void* arg)
        {
            auto& page = *static_cast<std::string*>(arg);
            const size_t len = size * count;
            if (page.size() + len > 16 * _1MiB) return 0;
            page.append(data, len);
            return len;
        }

        int onHalt(void*, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return g_halt; }

        std::string mega_id(std::string url)
        {
            auto len = url.length();

            if (len < 52)
                throw std::invalid_argument("Invalid URL.");

            bool old_link = url.find("#!") < len;

            /* Start from the last '/' and add 2 characters if old link format starting with '#!' */
            auto init_pos = url.find_last_of('/') + (old_link ? 2 : 0) + 1;

            /* End with the last '#' or "!" if its the old link format */
            auto end_pos = url.find_last_of(old_link ? '!' : '#');

            /* Finally crop the url */
            std::string id = url.substr(init_pos, end_pos - init_pos);

            if (id.length() != 8)
                throw std::invalid_argument("Invalid URL ID.");

            return id;
        }

        std::string mega_url(const std::string& url)
        {
            const json request = json::array({{
                {"a", "g"},
                {"g", 1},
                {"p", mega_id(url)},
            }});
            json answer;
            getRequest("https://g.api.mega.co.nz/cs", answer, {}, request.dump());
            if (!answer.is_array() || answer.empty() || !answer[0].is_object() || !answer[0].contains("g") || !answer[0]["g"].is_string()) return "";
            // Mega hands out an address without encryption: what comes is encrypted by the key of the link itself.
            return answer[0]["g"].get<std::string>();
        }

        std::string mega_node_key(std::string url)
        {
            /* Check if old link format */
            auto len = url.length();

            if (len < 52)
                throw std::invalid_argument("Invalid URL.");

            bool old_link = url.find("#!") < len;

            /* End with the last '#' or "!" if its the old link format */
            auto end_pos = url.find_last_of(old_link ? '!' : '#') + 1;

            /* Crop the URL to get the file key */
            std::string key = url.substr(end_pos, len - end_pos);

            /* Replace URL characters with B64 characters */
            std::replace(key.begin(), key.end(), '_', '/');
            std::replace(key.begin(), key.end(), '-', '+');

            /* Add padding */
            auto key_len = key.length();
            unsigned pad = 4 - key_len % 4;
            key.append(pad, '=');

            /* The encoded key should have 44 characters to produce a 32 byte node key */
            if (key.length() != 44)
                throw std::invalid_argument("Invalid URL key.");

            std::string decoded(key.size() * 3 / 4, 0);
            size_t olen = 0;

            mbedtls_base64_decode(
                reinterpret_cast<unsigned char*>(decoded.data()),
                decoded.size(),
                &olen,
                reinterpret_cast<const unsigned char*>(key.c_str()),
                key.size());

            /**
             * The encoded base64 is (usually?) 43 characters long. With padding it goes
             * to 44. When we calculate the decoded size, we need to allocate 33 bytes.
             * But the last encoded character is padding, and combined with the last 
             * valid character, it should produce a 32 byte node key.
             */
            decoded.resize(olen);
            if (decoded.size() != 32)
                throw std::invalid_argument("Invalid node key.");

            return decoded;
        }

        std::string mega_key(const std::string& node_key)
        {
            std::string key(16, 0);

            reinterpret_cast<uint64_t*>(key.data())[0] =
                reinterpret_cast<const uint64_t*>(node_key.data())[0] ^
                reinterpret_cast<const uint64_t*>(node_key.data())[2];
            reinterpret_cast<uint64_t*>(key.data())[1] =
                reinterpret_cast<const uint64_t*>(node_key.data())[1] ^
                reinterpret_cast<const uint64_t*>(node_key.data())[3];

            return key;
        }

        std::string mega_iv(const std::string& node_key)
        {
            std::string iv(16, 0);
            reinterpret_cast<uint64_t*>(iv.data())[0] =
                reinterpret_cast<const uint64_t*>(node_key.data())[2];

            return iv;
        }
    }  // namespace

    void shutdown()
    {
        g_halt = true;
        std::lock_guard lock(g_lookupMutex);
        for (const u32 handle : g_lookups) resolverCancel(handle);
    }

    long downloadFile(const std::string& url, const std::string& output)
    {
        namespace fsys = std::filesystem;
        if (g_halt) return 499;
        Target t;
        std::string address = url;
        if (url.find("mega.nz") != std::string::npos) {
            const std::string node = mega_node_key(url), key = mega_key(node), iv = mega_iv(node);
            t.aes = std::make_unique<Aes128CtrContext>();
            aes128CtrContextCreate(t.aes.get(), key.data(), iv.data());
            address = mega_url(url);
            if (address.empty()) return 408;
        }
        // Never truncate an existing archive when opening a new transfer.
        const std::string staging = output + ".aio-part";
        t.out = std::fopen(staging.c_str(), "wb");
        if (!t.out) return 507;
        t.curl = curl_easy_init();
        t.buf.resize(_1MiB);
        long code = 0;
        CURLcode rc = CURLE_FAILED_INIT;
        if (t.curl) {
            Lookup lookup;
            common(t.curl, address);
            curl_easy_setopt(t.curl, CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(t.curl, CURLOPT_BUFFERSIZE, 256L * 1024);
            // No limit for the whole: a large archive takes as long as it takes, a stalled one is given up.
            curl_easy_setopt(t.curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
            curl_easy_setopt(t.curl, CURLOPT_LOW_SPEED_TIME, 30L);
            curl_easy_setopt(t.curl, CURLOPT_WRITEFUNCTION, onBody);
            curl_easy_setopt(t.curl, CURLOPT_WRITEDATA, &t);
            curl_easy_setopt(t.curl, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(t.curl, CURLOPT_XFERINFOFUNCTION, onProgress);
            curl_easy_setopt(t.curl, CURLOPT_XFERINFODATA, &t);
            for (int attempt = 0; attempt < 3; ++attempt) {
                if (attempt) {
                    // From the beginning: a file cut short and the counter of the cipher are of no use.
                    t.out = std::freopen(staging.c_str(), "wb", t.out);
                    if (!t.out) break;
                    t.fill = 0;
                    t.checked = false;
                    if (t.aes) {
                        const std::string node = mega_node_key(url), iv = mega_iv(node);
                        aes128CtrContextResetCtr(t.aes.get(), iv.data());
                    }
                }
                t.since = std::chrono::steady_clock::now();
                t.before = 0;
                rc = curl_easy_perform(t.curl);
                curl_easy_getinfo(t.curl, CURLINFO_RESPONSE_CODE, &code);
                if (!t.disk || g_halt || ProgressEvent::instance().getInterupt() || !ryazhenka::curl::isTransient(rc, code)) break;
                ryazhenka::log::warn("download: " + std::string(curl_easy_strerror(rc)) + ", HTTP " + std::to_string(code) + ", again");
                std::this_thread::sleep_for(std::chrono::milliseconds(ryazhenka::kCurlBaseDelayMs * (attempt + 1)));
            }
            curl_easy_cleanup(t.curl);
        }
        if (t.out) {
            t.flush();
            if (std::fclose(t.out) != 0) t.disk = false;
        } else {
            t.disk = false;
        }

        std::error_code ec;
        if (g_halt || ProgressEvent::instance().getInterupt()) code = 499;
        else if (!t.disk) code = 507;
        else if (code >= 500) code = 503;    // the server is down, whatever it says: 500 and 507 are about the card
        else if (rc != CURLE_OK) code = insecure(rc) ? 495 : code >= 400 ? code : 408;
        else if (!code) code = 408;
        else if (code >= 200 && code < 300) {
            const auto length = fsys::file_size(staging, ec);
            code = ec || !length ? 406 : 200;
        }
        if (code == 200) {
            const std::string old = output + ".aio-previous";
            const bool existed = fsys::is_regular_file(output, ec);
            if (existed) {    // FAT does not rename over an existing file
                fsys::remove(old, ec);
                fsys::rename(output, old, ec);
            }
            fsys::rename(staging, output, ec);
            std::error_code ignored;
            if (ec) {
                code = 507;
                if (existed) fsys::rename(old, output, ignored);
            } else if (existed) {
                fsys::remove(old, ignored);
            }
        }
        if (code != 200) {
            ryazhenka::log::warn("download: " + std::to_string(code) + " (" + curl_easy_strerror(rc) + ") " + url);
            fsys::remove(staging, ec);
        }
        return code;
    }

    long downloadPage(const std::string& url, std::string& res, const std::vector<std::string>& headers, const std::string& body)
    {
        res.clear();
        CURL* handle = g_halt ? nullptr : curl_easy_init();
        if (!handle) return 0;
        Lookup lookup;
        curl_slist* list = nullptr;
        for (const auto& header : headers) list = curl_slist_append(list, header.c_str());
        common(handle, url);
        if (list) curl_easy_setopt(handle, CURLOPT_HTTPHEADER, list);
        if (!body.empty()) curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.c_str());
        // Only follow public GET redirects. Never forward custom headers or credentials.
        curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, !list && body.empty() ? 1L : 0L);
        curl_easy_setopt(handle, CURLOPT_TIMEOUT, 60L);
        curl_easy_setopt(handle, CURLOPT_LOW_SPEED_LIMIT, 100L);
        curl_easy_setopt(handle, CURLOPT_LOW_SPEED_TIME, 15L);
        curl_easy_setopt(handle, CURLOPT_ACCEPT_ENCODING, "");
        curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, onPage);
        curl_easy_setopt(handle, CURLOPT_WRITEDATA, &res);
        curl_easy_setopt(handle, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(handle, CURLOPT_XFERINFOFUNCTION, onHalt);
        const auto rc = curl_easy_perform(handle);
        long status = 0;
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status);
        curl_easy_cleanup(handle);
        curl_slist_free_all(list);
        if (rc != CURLE_OK) {
            ryazhenka::log::warn("page: " + std::string(curl_easy_strerror(rc)) + ", HTTP " + std::to_string(status) + " " + url);
            status = insecure(rc) ? 495 : 0;
        }
        if (status < 200 || status >= 300) res.clear();
        return status;
    }

    long getRequest(const std::string& url, nlohmann::ordered_json& res, const std::vector<std::string>& headers, const std::string& body)
    {
        std::string request;
        const long status = downloadPage(url, request, headers, body);
        res = request.empty() ? json::object() : json::parse(request, nullptr, false);
        if (res.is_discarded()) res = json::object();
        return status;
    }

    void latestTags(const std::vector<std::string>& slugs, const std::function<bool(const std::string&, const std::string&)>& got)
    {
        static constexpr char MARK[] = "/releases/tag/";
        CURL* handle = g_halt ? nullptr : curl_easy_init();    // one connection for all of them
        if (!handle) return;
        Lookup lookup;
        for (const auto& slug : slugs) {
            common(handle, "https://github.com/" + slug + "/releases/latest");
            curl_easy_setopt(handle, CURLOPT_NOBODY, 1L);
            curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 0L);
            curl_easy_setopt(handle, CURLOPT_TIMEOUT, 20L);
            curl_easy_setopt(handle, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(handle, CURLOPT_XFERINFOFUNCTION, onHalt);
            const auto rc = curl_easy_perform(handle);
            if (rc != CURLE_OK) {
                ryazhenka::log::warn("latest: " + std::string(curl_easy_strerror(rc)) + " " + slug);
                break;
            }
            const char* to = nullptr;
            curl_easy_getinfo(handle, CURLINFO_REDIRECT_URL, &to);
            const std::string url = to ? to : "";
            const auto at = url.find(MARK);
            std::string tag;
            if (at != std::string::npos) {
                int size = 0;
                if (char* text = curl_easy_unescape(handle, url.c_str() + at + sizeof(MARK) - 1, 0, &size)) { tag.assign(text, static_cast<size_t>(size)); curl_free(text); }
            }
            if (!got(slug, tag) || g_halt) break;
        }
        curl_easy_cleanup(handle);
    }

    static bool matchesAssetSelector(const std::string& name, const std::string& selector)
    {
        if (selector.empty()) return true;
        const auto wildcard = selector.find('*');
        if (wildcard == std::string::npos) return name == selector;
        // One wildcard is enough for stable versioned release assets and avoids
        // turning the catalog into a permissive pattern language.
        if (selector.find('*', wildcard + 1) != std::string::npos) return false;
        const std::string prefix = selector.substr(0, wildcard);
        const std::string suffix = selector.substr(wildcard + 1);
        return name.size() >= prefix.size() + suffix.size() &&
               name.compare(0, prefix.size(), prefix) == 0 &&
               name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    /// The API answers sixty times an hour, and that is shared by everyone behind one address: then the files are read from the page.
    static long listAssets(const std::string& slug, nlohmann::ordered_json& out)
    {
        std::string tag, page;
        latestTags({slug}, [&](const std::string&, const std::string& t) { tag = t; return false; });
        if (tag.empty() || tag.find_first_of("/?#\"<> ") != std::string::npos) return 403;
        const long http = downloadPage("https://github.com/" + slug + "/releases/expanded_assets/" + tag, page);
        if (http != 200) return http;
        const std::string head = "href=\"/" + slug + "/releases/download/" + tag + "/";
        out = {{"assets", json::array()}};
        for (size_t at = 0; (at = page.find(head, at)) != std::string::npos;) {
            at += head.size();
            const std::string name = page.substr(at, page.find('"', at) - at);
            if (name.empty() || name.find_first_of("/%&") != std::string::npos) continue;
            out["assets"].push_back({{"name", name}, {"browser_download_url", "https://github.com/" + slug + "/releases/download/" + tag + "/" + name}});
        }
        return 200;
    }

    std::string resolveLatestAssetUrl(const std::string& slug, const std::string& preferExt, const std::string& assetSelector, long* status)
    {
        // GitHub /releases/latest returns the most recent non-draft,
        // non-prerelease release with its full asset list. A configured selector
        // is strict: if the expected branded asset is absent, fail visibly rather
        // than installing some other ZIP from the same release.
        nlohmann::ordered_json payload;
        long http = getRequest("https://api.github.com/repos/" + slug + "/releases/latest", payload);
        if (http == 403 || http == 429) http = listAssets(slug, payload);
        if (status) *status = http == 200 ? 404 : http ? http : 408;
        if (http != 200 || !payload.contains("assets") || !payload["assets"].is_array()) return {};
        for (const auto& asset : payload["assets"]) {
            if (!asset.contains("name") || !asset["name"].is_string() ||
                !asset.contains("browser_download_url") || !asset["browser_download_url"].is_string()) continue;
            const auto& name = asset["name"].get_ref<const std::string&>();
            const auto& url = asset["browser_download_url"].get_ref<const std::string&>();
            if (!url.starts_with("https://github.com/") || !url.contains("/releases/download/")) continue;
            if (!name.ends_with(preferExt)) continue;
            if (matchesAssetSelector(name, assetSelector)) {
                if (status) *status = 200;
                return url;
            }
        }
        return {};
    }

}  // namespace download
