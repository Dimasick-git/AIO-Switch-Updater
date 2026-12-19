#pragma once

#include <algorithm>
#include <json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ryazhenka::catalog {

using Json = nlohmann::ordered_json;
using Links = std::vector<std::pair<std::string, std::string>>;

inline bool validText(std::string_view value)
{
    return !value.empty() && value.size() <= 1024 &&
           std::none_of(value.begin(), value.end(), [](unsigned char c) { return c < 0x20 || c == 0x7F; });
}

// The SD path in a catalogue entry is a destination, never an arbitrary script or URL.
inline bool validDestination(std::string_view path, std::string_view category)
{
    if (!validText(path) || path.size() > 240 || path.find_first_of("\\:%*?\"<>|") != path.npos ||
        path.find("..") != path.npos || path.find("//") != path.npos || path.find("/./") != path.npos)
        return false;
    if (category == "payloads")
        return path.starts_with("/bootloader/payloads/") && path.ends_with(".bin") && path.rfind('/') == sizeof("/bootloader/payloads/")-2;
    if (category == "hekate_ipl") return path == "/bootloader/hekate_ctcaer.bin";
    if (category != "custom") return false;
    if (path.ends_with(".ovl")) return path.starts_with("/switch/.overlays/") && path.rfind('/') == sizeof("/switch/.overlays/")-2;
    return path.ends_with(".nro") && path.starts_with("/switch/") && path.find("/.") == path.npos;
}

inline bool validSource(std::string_view src, std::string_view category)
{
    if (!validText(src) || src.find_first_of("\\ \t") != src.npos || src.find("..") != src.npos)
        return false;
    if (src.starts_with("@download_to:")) {
        src.remove_prefix(sizeof("@download_to:")-1);
        const auto sep=src.find(':');
        if (sep==src.npos || !validDestination(src.substr(0,sep),category)) return false;
        src.remove_prefix(sep+1);
    } else if (category=="payloads" || category=="hekate_ipl") return false;
    if (src.starts_with("https://github.com/")) return src.find("/releases/")!=src.npos;
    if (!src.starts_with("@latest_asset:")) return false;
    src.remove_prefix(sizeof("@latest_asset:")-1);
    const auto selector=src.find('#');
    const auto repo=src.substr(0,selector);
    const auto slash=repo.find('/');
    if (slash==repo.npos || !slash || slash+1>=repo.size() || repo.rfind('/')!=slash ||
        repo.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/._-")!=repo.npos)
        return false;
    if (selector==src.npos) return true;
    const auto glob=src.substr(selector+1);
    return !glob.empty() && glob.find_first_of("/#?:") == glob.npos &&
           std::count(glob.begin(),glob.end(),'*')<=1;
}

inline bool validLinks(const Json& obj, std::string_view category)
{
    if (!obj.is_object() || obj.empty() || obj.size()>128) return false;
    for (auto it=obj.begin();it!=obj.end();++it) {
        if (!validText(it.key()) || !it->is_string() ||
            !validSource(it->get_ref<const std::string&>(),category)) return false;
    }
    return true;
}

// A GitHub error object, old link format or broken nested group must never replace a usable catalogue.
inline bool validCatalog(const Json& j)
{
    if (!j.is_object() || !j.contains("_schema_version") || j["_schema_version"]!=2 ||
        !j.contains("_revision") || !j["_revision"].is_number_unsigned() || j["_revision"]<1 ||
        !j.contains("cfws") || !j["cfws"].contains("Atmosphère") ||
        !validLinks(j["cfws"]["Atmosphère"],"cfws") ||
        !j.contains("custom") || !j["custom"].is_object() || j["custom"].empty() || j["custom"].size()>32) return false;
    for (const char* name:{"bootloaders","payloads","hekate_ipl","firmwares"})
        if (!j.contains(name) || !validLinks(j[name],name)) return false;
    for (auto group=j["custom"].begin();group!=j["custom"].end();++group)
        if (!validText(group.key()) || !validLinks(*group,"custom")) return false;
    return true;
}

inline Links releaseLinks(const Json& data, const std::string& slug)
{
    Links result;
    if (!data.is_array()) return result;
    const std::string prefix="https://github.com/"+slug+"/releases/download/";
    for (const auto& rel:data) {
        if (!rel.contains("tag_name") || !rel["tag_name"].is_string() || !rel.contains("assets") ||
            !rel["assets"].is_array() || (rel.contains("draft") && rel["draft"]==true)) continue;
        const auto& tag=rel["tag_name"].get_ref<const std::string&>();
        if (!validText(tag)) continue;
        for (const auto& file:rel["assets"]) {
            if (!file.contains("browser_download_url") || !file["browser_download_url"].is_string()) continue;
            const auto& url=file["browser_download_url"].get_ref<const std::string&>();
            if (!url.starts_with(prefix) || !url.ends_with(".zip") || !validText(url)) continue;
            result.emplace_back(tag,url);
            break;
        }
        if (result.size()>=50) break;
    }
    return result;
}

} // namespace ryazhenka::catalog
