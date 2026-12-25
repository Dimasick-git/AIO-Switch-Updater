/*
 * Ryazhenka Updater — a large file over HTTPS (see wire.hpp).
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#ifndef RYZ_HOST
#include "wire.hpp"
#include <algorithm>
#include <cstdio>
#include <curl/curl.h>

namespace rel {

void Common(void *h, const std::string &url) {
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_USERAGENT, "Ryazhenka-Updater");
    curl_easy_setopt(h, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 12L);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1024L);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
}
namespace {
struct Stream { const Sink &sink; Reply r; };
size_t OnLoadHead(char *p, size_t size, size_t n, void *arg) {
    Stream &w = *(Stream *)arg;
    const std::string line(p, size * n);
    if (line.compare(0, 5, "HTTP/") == 0) {
        const size_t sp = line.find(' ');
        w.r.code = sp == std::string::npos ? 0 : atoi(line.c_str() + sp + 1);
        w.r.from = 0;
    } else if (line.size() > 14 && (line[0] | 32) == 'c' && (line[8] | 32) == 'r') {
        unsigned long long from = 0;
        if (sscanf(line.c_str() + 14, " bytes %llu-", &from) == 1 && (line.compare(0, 14, "Content-Range:") == 0 || line.compare(0, 14, "content-range:") == 0)) w.r.from = from;
    }
    return size * n;
}
size_t OnLoadBody(char *p, size_t size, size_t n, void *arg) {
    Stream &w = *(Stream *)arg;
    if (w.r.code >= 300 && w.r.code < 400) return size * n;       /* the body of a redirect */
    const size_t k = size * n;
    return k && !w.sink(w.r, (const u8 *)p, k) ? 0 : k;
}
}
Reply Wire::Serve(const std::string &url, u64 from, const Sink &sink, const Halt &stop) {
    Stream w{ sink, {} };
    CURL *h = curl_easy_init();
    CURLM *m = curl_multi_init();
    if (!h || !m) { if (h) curl_easy_cleanup(h); if (m) curl_multi_cleanup(m); return w.r; }
    const std::string range = std::to_string(from) + "-";
    Common(h, url);
    curl_easy_setopt(h, CURLOPT_BUFFERSIZE, 256L << 10);
    if (from) curl_easy_setopt(h, CURLOPT_RANGE, range.c_str());
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, OnLoadHead);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &w);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, OnLoadBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &w);
    bool over = curl_multi_add_handle(m, h) != CURLM_OK;
    while (!over && !stop()) {
        const u32 handle = resolverGetCancelHandle();
        { std::lock_guard<std::mutex> l(mx); dns = handle; }
        int live = 0, left = 0, fds = 0;
        if (curl_multi_perform(m, &live) != CURLM_OK) break;
        while (const CURLMsg *msg = curl_multi_info_read(m, &left)) if (msg->msg == CURLMSG_DONE) { w.r.whole = msg->data.result == CURLE_OK; over = true; }
        if (!over && (curl_multi_wait(m, nullptr, 0, 100, &fds) != CURLM_OK || !fds)) svcSleepThread(5000000);
    }
    { std::lock_guard<std::mutex> l(mx); dns = 0; }
    curl_multi_remove_handle(m, h);
    curl_easy_cleanup(h);
    curl_multi_cleanup(m);
    return w.r;
}
void Wire::Break() {
    u32 handle = 0;
    { std::lock_guard<std::mutex> l(mx); handle = dns; }
    if (handle) resolverCancel(handle);
}

}
#endif
