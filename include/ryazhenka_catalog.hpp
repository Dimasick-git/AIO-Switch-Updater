#pragma once

#include "ryazhenka_catalog_data.hpp"
#include <memory>

namespace ryazhenka::catalog {

// The first screen only reads local files. The next request runs via curl_multi on UI ticks.
Json loadNxLinks();
void pollRefresh();
void signalShutdown();

class MetadataRequest {
    struct Impl;
    std::unique_ptr<Impl> request;
public:
    MetadataRequest();
    ~MetadataRequest();
    void start(const std::string& url);
    bool poll(Json& result); // false while pending, empty result on error
    void cancel();
};

inline constexpr char kReleaseRepo[] = "THZoria/NX_Firmware";
Links cachedReleases();
Links processReleases(const Json& data);

} // namespace ryazhenka::catalog
