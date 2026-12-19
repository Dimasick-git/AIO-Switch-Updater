#include <filesystem>
#include "download.hpp"

#include <curl/curl.h>
#include <math.h>
#include <mbedtls/base64.h>
#include <switch.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <regex>
#include <string>
#include <thread>

#include "fs.hpp"
#include "progress_event.hpp"
#include "ryazhenka_curl_retry.hpp"
#include "ryazhenka_logger.hpp"
#include "utils.hpp"

namespace i18n = brls::i18n;
using namespace i18n::literals;

constexpr const char API_AGENT[] = "HamletDuFromage";
constexpr int _1MiB = 0x100000;

using json = nlohmann::ordered_json;

namespace download {

    namespace {

        std::chrono::_V2::steady_clock::time_point time_old;
        double dlold;

        typedef struct
        {
            char* memory;
            size_t size;
        } MemoryStruct_t;

        typedef struct
        {
            u_int8_t* data;
            size_t data_size;
            u_int64_t offset;
            FILE* out;
            Aes128CtrContext* aes;
        } ntwrk_struct_t;

        static size_t WriteMemoryCallback(void* contents, size_t size, size_t num_files, void* userp)
        {
            if (ProgressEvent::instance().getInterupt()) {
                return 0;
            }
            ntwrk_struct_t* data_struct = (ntwrk_struct_t*)userp;
            size_t realsize = size * num_files;

            if (realsize + data_struct->offset >= data_struct->data_size) {
                if (!data_struct->out || !data_struct->data ||
                    fwrite(data_struct->data, 1, data_struct->offset, data_struct->out) != data_struct->offset)
                    return 0;
                data_struct->offset = 0;
            }

            // Guard: a single chunk larger than the buffer cannot be handled safely.
            if (realsize > data_struct->data_size) {
                return 0;
            }

            if (data_struct->aes)
                aes128CtrCrypt(data_struct->aes, &data_struct->data[data_struct->offset], contents, realsize);
            else
                memcpy(&data_struct->data[data_struct->offset], contents, realsize);

            data_struct->offset += realsize;
            if (data_struct->offset < data_struct->data_size)
                data_struct->data[data_struct->offset] = 0;
            return realsize;
        }

        int download_progress(void* p, double dltotal, double dlnow, double ultotal, double ulnow)
        {
            if (dltotal <= 0.0) return 0;

            double fractionDownloaded = dlnow / dltotal;
            int counter = (int)(fractionDownloaded * ProgressEvent::instance().getMax());  //20 is the number of increments
            ProgressEvent::instance().setStep(std::min(ProgressEvent::instance().getMax() - 1, counter));
            ProgressEvent::instance().setNow(dlnow);
            ProgressEvent::instance().setTotalCount(dltotal);
            auto time_now = std::chrono::steady_clock::now();
            double elasped_time = ((std::chrono::duration<double>)(time_now - time_old)).count();
            if (elasped_time > 1.2f) {
                ProgressEvent::instance().setSpeed((dlnow - dlold) / elasped_time);
                dlold = dlnow;
                time_old = time_now;
            }
            return 0;
        }

        static size_t WriteMemoryCallback2(void* contents, size_t size, size_t nmemb, void* userp)
        {
            auto& response = *static_cast<std::string*>(userp);
            constexpr size_t pageLimit = 16 * _1MiB;
            if (!size || nmemb > (pageLimit - response.size()) / size) return 0;
            try {
                response.append(static_cast<const char*>(contents), size * nmemb);
                return size * nmemb;
            } catch (...) { return 0; }
        }

        bool checkSize(CURL* curl, const std::string& url)
        {
            curl_off_t dl;
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_USERAGENT, API_AGENT);
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
            curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
            curl_easy_perform(curl);
            auto res = curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &dl);
            if (!res) {
                s64 freeStorage;
                if (R_SUCCEEDED(fs::getFreeStorageSD(freeStorage)) && dl * 2.5 > freeStorage) {
                    return false;
                }
            }
            return true;
        }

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

        std::string mega_url(std::string url)
        {
            std::string id = mega_id(url);

            json request = json::array({{
                {"a", "g"},
                {"g", 1},
                {"p", id},
            }});

            std::string body = request.dump();
            std::string output;

            auto curl = curl_easy_init();
            curl_easy_setopt(curl, CURLOPT_URL, "https://g.api.mega.co.nz/cs");
            curl_easy_setopt(curl, CURLOPT_POST, 1L);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &output);
            curl_easy_setopt(curl, CURLOPT_USERAGENT, API_AGENT);
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
            curl_easy_setopt(
                curl,
                CURLOPT_WRITEFUNCTION,
                +[](void* buffer, size_t size, size_t nmemb, void* userp) -> size_t {
                    std::string* output = reinterpret_cast<std::string*>(userp);
                    size_t actual_size = size * nmemb;
                    output->append(reinterpret_cast<char*>(buffer), actual_size);
                    return actual_size;
                });

            curl_easy_perform(curl);

            json response = json::parse(output);

            curl_easy_cleanup(curl);

            s64 freeStorage;
            s64 fileSize = response[0]["s"];
            if (R_SUCCEEDED(fs::getFreeStorageSD(freeStorage)) && fileSize * 2.5 > freeStorage)
                return "";

            return response[0]["g"];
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

    long downloadFile(const std::string& url, const std::string& output, int api)
    {
        std::vector<std::uint8_t> dummy;
        return downloadFile(url, dummy, output, api);
    }

    long downloadFile(const std::string& url, std::vector<std::uint8_t>& res, const std::string& output, int api)
    {
        // Never truncate an existing archive when opening a new transfer.
        const std::string staging = output.empty() ? "" : output + ".aio-part";
        const char* out = staging.c_str();
        CURL* curl = curl_easy_init();
        ntwrk_struct_t chunk = {0};
        long status_code = 408;
        time_old = std::chrono::steady_clock::now();
        dlold = 0.0f;
        bool can_download = true;
        bool is_mega = (url.find("mega.nz") != std::string::npos);
        std::string real_url = is_mega ? mega_url(url) : url;

        if (is_mega) {
            std::string node_key = mega_node_key(url);
            std::string key = mega_key(node_key);
            std::string iv = mega_iv(node_key);

            chunk.aes = static_cast<Aes128CtrContext*>(malloc(sizeof(Aes128CtrContext)));
            if (!chunk.aes) {
                if (curl) curl_easy_cleanup(curl);
                return 500;
            }
            aes128CtrContextCreate(chunk.aes, key.c_str(), iv.c_str());
        }

        if (curl) {
            FILE* fp = *out ? fopen(out, "wb") : nullptr;
            if (*out && !fp) status_code = 507;
            if (fp || *out == 0) {
                chunk.data = static_cast<u_int8_t*>(malloc(_1MiB));
                if (!chunk.data) {
                    if (fp) { fclose(fp); std::remove(out); }
                    curl_easy_cleanup(curl);
                    free(chunk.aes);
                    return 500;
                }
                chunk.data_size = _1MiB;
                chunk.out = fp;

                if (*out != 0) {
                    can_download = is_mega ? !real_url.empty() : checkSize(curl, url);
                }

                if (can_download) {
                    curl_easy_setopt(curl, CURLOPT_URL, real_url.c_str());
                    curl_easy_setopt(curl, CURLOPT_USERAGENT, API_AGENT);
                    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
                    curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
                    // CRITICAL: checkSize() above ran on this same handle and left
                    // CURLOPT_TIMEOUT=15s on it. Without clearing it here every real
                    // download is hard-capped at 15s — small files squeak through but
                    // anything bigger (the pack, Atmosphere, firmware, cheats
                    // contents.zip) gets aborted mid-transfer, leaving a truncated
                    // file that fails the zip-signature check ("HTTP 406") or reports
                    // a bare timeout ("error 0"). Stalls are still caught by the
                    // LOW_SPEED guard below, so 0 = "no hard cap" is what we want.
                    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);
                    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
                    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
                    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
                    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
                    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &chunk);

                    if (api == OFF) {
                        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
                        curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, download_progress);
                    }
                    // Retry transient network failures (flaky Wi-Fi, dropped
                    // connections, DNS hiccups) up to 3 attempts. The previous
                    // code performed exactly once and never even checked the
                    // CURLcode, so a connection-level failure surfaced as a bare
                    // "server unavailable / timeout" (status 0) with nothing in
                    // the log to explain it. Now the real curl error is logged
                    // and a shaky connection gets a couple more chances.
                    CURLcode cres = CURLE_OK;
                    for (int attempt = 0; attempt < 3; ++attempt) {
                        if (attempt > 0) {
                            // Truncate the partially-written file and reset the
                            // in-memory buffer so the retry starts clean.
                            if (fp) { fp = freopen(out, "wb", fp); chunk.out = fp; }
                            chunk.offset = 0;
                            if (*out != 0 && !fp) { status_code = 507; break; }
                        }
                        cres = curl_easy_perform(curl);
                        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status_code);
                        if (ProgressEvent::instance().getInterupt())
                            break;  // user cancelled — honour it, no retry
                        if (cres == CURLE_OK && status_code < 500)
                            break;  // usable response
                        if (attempt < 2 && ryazhenka::curl::isTransient(cres, status_code)) {
                            ryazhenka::log::warn(
                                std::string("downloadFile: transient rc=") + std::to_string((int)cres) +
                                " (" + curl_easy_strerror(cres) + ") http=" + std::to_string(status_code) + " — retrying");
                            std::this_thread::sleep_for(
                                std::chrono::milliseconds(ryazhenka::kCurlBaseDelayMs * (attempt + 1)));
                            continue;
                        }
                        break;
                    }
                    if (cres != CURLE_OK) {
                        ryazhenka::log::warn(
                            std::string("downloadFile: curl FAILED rc=") + std::to_string((int)cres) +
                            " (" + curl_easy_strerror(cres) + ") http=" + std::to_string(status_code) +
                            " url=" + real_url);
                        // Turn a curl-level failure into a real error code so the
                        // caller (and WorkerPage) treat it as a failure. We must
                        // NOT leave it at 0 — 0 now means "stage did no network"
                        // and is treated as success. 408 maps to the friendly
                        // "server unavailable / timeout" message.
                        if (status_code < 400)
                            status_code = 408;
                    }

                    if (fp && (ferror(fp) || (chunk.offset && fwrite(chunk.data, 1, chunk.offset, fp) != chunk.offset)))
                        status_code = 507;
                    ProgressEvent::instance().setStep(ProgressEvent::instance().getMax());
                }
            }
        }

        if (curl) curl_easy_cleanup(curl);
        if (chunk.out && fclose(chunk.out) != 0) status_code = 507;
        if (!status_code) status_code = 408;
        if (!can_download) {
            status_code = is_mega && real_url.empty() ? 408 : 507;
            res = {};
        }

        if (output.empty()) {
            if (chunk.data && chunk.offset) res.assign(chunk.data, chunk.data + chunk.offset);
            else res.clear();
        } else {
            namespace fsys = std::filesystem;
            std::error_code ec;
            if (status_code == 200 && !ProgressEvent::instance().getInterupt()) {
                const auto length = fsys::file_size(staging, ec);
                if (ec || !length) status_code = 406;
                else {
                    fsys::rename(staging, output, ec);
                    if (ec) {
                        // FAT cannot rename over an existing file.
                        const auto backup = output + ".aio-previous";
                        if (fsys::is_regular_file(output,ec) && !fsys::exists(backup,ec) && !ec) {
                            fsys::rename(output, backup, ec);
                            if (!ec) {
                                fsys::rename(staging, output, ec);
                                std::error_code ignored;
                                if (ec) fsys::rename(backup, output, ignored);
                                else fsys::remove(backup, ignored);
                            }
                        } else status_code = 507;
                    }
                    if (ec) status_code = 507;
                }
            } else if (status_code < 400) status_code = 408;
            fsys::remove(staging,ec);
        }

        free(chunk.data);
        free(chunk.aes);

        return status_code;
    }

    std::string fetchTitle(const std::string& url)
    {
        std::string page;
        if (downloadPage(url,page) != 200) return "-1";
        std::smatch match;
        if (std::regex_search(page,match,std::regex("<title>.+</title>")))
            return match[0].str().substr(match[0].str().find(" ")+1,5);
        return "-1";
    }

    long downloadPage(const std::string& url, std::string& res, const std::vector<std::string>& headers, const std::string& body)
    {
        res.clear();
        CURL* handle = curl_easy_init();
        if (!handle) return 0;
        curl_slist* list = nullptr;
        for (const auto& header : headers) {
            auto* next = curl_slist_append(list, header.c_str());
            if (!next) {
                curl_slist_free_all(list);
                curl_easy_cleanup(handle);
                return 0;
            }
            list = next;
        }
        if (list) curl_easy_setopt(handle, CURLOPT_HTTPHEADER, list);
        if (!body.empty()) curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
        curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, 5L);
        curl_easy_setopt(handle, CURLOPT_TIMEOUT, 15L);
        // Only follow public GET redirects. Never forward custom headers or credentials.
        if (!list && body.empty()) {
            curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 1L);
#if LIBCURL_VERSION_NUM >= 0x075500
            curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
            curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
#endif
            curl_easy_setopt(handle, CURLOPT_MAXREDIRS, 3L);
        }
        curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, WriteMemoryCallback2);
        curl_easy_setopt(handle, CURLOPT_WRITEDATA, &res);
        curl_easy_setopt(handle, CURLOPT_USERAGENT, API_AGENT);
        curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 0L);
        const auto rc = curl_easy_perform(handle);
        long status = 0;
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status);
        curl_easy_cleanup(handle);
        curl_slist_free_all(list);
        if (rc != CURLE_OK || status < 200 || status >= 300) res.clear();
        return rc == CURLE_OK ? status : 0;
    }

    long getRequest(const std::string& url, nlohmann::ordered_json& res, const std::vector<std::string>& headers, const std::string& body)
    {
        std::string request;
        const long status = downloadPage(url, request, headers, body);
        res = request.empty() ? json::object() : json::parse(request, nullptr, false);
        if (res.is_discarded()) res = json::object();
        return status;
    }

    std::vector<std::pair<std::string, std::string>> getLinks(const std::string& url)
    {
        nlohmann::ordered_json request;
        getRequest(url, request);

        return getLinksFromJson(request);
    }

    std::vector<std::pair<std::string, std::string>> getLinksFromJson(const nlohmann::ordered_json& json_object)
    {
        std::vector<std::pair<std::string, std::string>> links;
        if (!json_object.is_object()) return links;
        for (auto it = json_object.begin(); it != json_object.end(); ++it) {
            if (!it.key().empty() && it->is_string() && !it->get_ref<const std::string&>().empty())
                links.emplace_back(it.key(), it->get<std::string>());
        }
        return links;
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

    std::string resolveLatestAssetUrl(const std::string& slug, const std::string& preferExt, const std::string& assetSelector)
    {
        // GitHub /releases/latest returns the most recent non-draft,
        // non-prerelease release with its full asset list. A configured selector
        // is strict: if the expected branded asset is absent, fail visibly rather
        // than installing some other ZIP from the same release.
        const std::string api_url = "https://api.github.com/repos/" + slug + "/releases/latest";
        nlohmann::ordered_json payload;
        const long http = getRequest(api_url, payload);
        if (http != 200) return {};
        if (!payload.contains("assets") || !payload["assets"].is_array()) return {};

        const std::size_t extLen = preferExt.size();
        for (const auto& asset : payload["assets"]) {
            if (!asset.contains("name") || !asset["name"].is_string() ||
                !asset.contains("browser_download_url") || !asset["browser_download_url"].is_string()) continue;
            const auto& name = asset["name"].get_ref<const std::string&>();
            const auto& url = asset["browser_download_url"].get_ref<const std::string&>();
            if (!url.starts_with("https://github.com/") || !url.contains("/releases/download/")) continue;
            if (extLen && !name.ends_with(preferExt)) continue;
            if (matchesAssetSelector(name,assetSelector)) return url;
        }
        return {};
    }

}  // namespace download