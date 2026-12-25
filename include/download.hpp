#pragma once

#include <functional>
#include <json.hpp>
#include <string>
#include <vector>

namespace download {

    /// Downloads to a file: next to it first, into its place when everything has come. The progress goes to ProgressEvent, its interrupt
    /// stops the download. Returns 200 or what went wrong: the code of the server, 408 — no answer, 495 — no secure connection,
    /// 499 — stopped, 503 — the server is out of order, 507 — no room on the card.
    long downloadFile(const std::string& url, const std::string& output);

    /// The answer as text, up to 16 MB; it is empty unless the code is 2xx. 0 — no answer, 495 — no secure connection.
    long downloadPage(const std::string& url, std::string& res, const std::vector<std::string>& headers = {}, const std::string& body = "");
    long getRequest(const std::string& url, nlohmann::ordered_json& res, const std::vector<std::string>& headers = {}, const std::string& body = "");

    /// Resolve "@latest_asset:OWNER/REPO[#ASSET_OR_GLOB]" into a concrete
    /// browser_download_url by querying api.github.com/repos/<slug>/releases/latest.
    /// When `assetSelector` is supplied, it must match the desired release asset
    /// exactly or by one '*' wildcard; no unrelated asset is used as a fallback.
    /// Only assets matching preferExt (default ".zip") are eligible, including
    /// when a selector is present. Never use a checksum file or unrelated binary.
    /// Returns empty string on any failure (network, parse, selector mismatch); the code of the answer is in `status`.
    std::string resolveLatestAssetUrl(const std::string& slug, const std::string& preferExt = ".zip", const std::string& assetSelector = "", long* status = nullptr);

    /// The tag of the latest release of each repository, from the address its page leads to: this is not counted by the limit of the API.
    /// `got` receives it, empty when there is no release, and returns false to stop. Without a connection the rest is not asked.
    void latestTags(const std::vector<std::string>& slugs, const std::function<bool(const std::string& slug, const std::string& tag)>& got);

    /// The program quits: whatever runs gives up, nothing new begins.
    void shutdown();

}  // namespace download
