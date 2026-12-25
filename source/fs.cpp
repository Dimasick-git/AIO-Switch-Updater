#include "fs.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs {

    bool replaceFile(const std::string& fresh, const std::string& path)
    {
        std::error_code ec;
        const std::string old = path + ".aio-prev";
        const bool existed = std::filesystem::is_regular_file(path, ec);
        if (existed) {
            std::filesystem::remove(old, ec);
            std::filesystem::rename(path, old, ec);
            if (ec) return false;
        }
        std::filesystem::rename(fresh, path, ec);
        std::error_code ignored;
        if (ec) {
            if (existed) std::filesystem::rename(old, path, ignored);
            return false;
        }
        if (existed) std::filesystem::remove(old, ignored);
        return true;
    }

    bool removeDir(const std::string& path)
    {
        FsFileSystem* sd = fsdevGetDeviceFileSystem("sdmc");
        if (!sd) return false;
        char name[FS_MAX_PATH] = "";
        std::snprintf(name, sizeof name, "%s", path.c_str());
        for (size_t n = std::char_traits<char>::length(name); n > 1 && name[n - 1] == '/';) name[--n] = 0;
        return R_SUCCEEDED(fsFsDeleteDirectoryRecursively(sd, name));
    }

    nlohmann::ordered_json parseJsonFile(const std::string& path)
    {
        std::ifstream file(path);
        const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        auto json = nlohmann::ordered_json::parse(content, nullptr, false);
        return json.is_discarded() ? nlohmann::ordered_json::object() : json;
    }

    bool writeJsonToFile(const nlohmann::ordered_json& data, const std::string& path)
    {
        return writeFile(path, data.dump(4));
    }

    bool writeFile(const std::string& path, const std::string& data)
    {
        const std::string fresh = path + ".aio-new";
        FILE* f = std::fopen(fresh.c_str(), "wb");
        if (!f) return false;
        const bool written = std::fwrite(data.data(), 1, data.size(), f) == data.size();
        if (std::fclose(f) == 0 && written && replaceFile(fresh, path)) return true;
        std::remove(fresh.c_str());
        return false;
    }

    bool copyFile(const std::string& from, const std::string& to)
    {
        FILE* in = std::fopen(from.c_str(), "rb");
        if (!in) return false;
        const std::string fresh = to + ".aio-new";
        FILE* out = std::fopen(fresh.c_str(), "wb");
        bool ok = out != nullptr;
        if (ok) {
            std::vector<char> buf(256 * 1024);
            size_t n = 0;
            while (ok && (n = std::fread(buf.data(), 1, buf.size(), in)) > 0) ok = std::fwrite(buf.data(), 1, n, out) == n;
            ok = !std::ferror(in) && ok;
            ok = std::fclose(out) == 0 && ok;
        }
        std::fclose(in);
        if (ok && replaceFile(fresh, to)) return true;
        std::remove(fresh.c_str());
        return false;
    }

    void createTree(const std::string& path)
    {
        std::error_code ec;
        for (size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1))
            std::filesystem::create_directory(path.substr(0, at), ec);
    }

    std::string copyFiles(const std::string& path)
    {
        std::string failed;
        std::ifstream in(path);
        std::string line;
        while (in && std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            const size_t bar = line.find('|');
            if (bar == std::string::npos || !copyFile(line.substr(0, bar), line.substr(bar + 1))) failed += (failed.empty() ? "" : "\n") + line;
        }
        return failed;
    }

    std::set<std::string> readLineByLine(const std::string& path)
    {
        std::set<std::string> res;
        std::ifstream in(path);
        std::string line;
        while (in && std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) res.insert(line);
        }
        return res;
    }

    Result getFreeStorageSD(s64& free)
    {
        return nsGetFreeSpaceSize(NcmStorageId_SdCard, &free);
    }

}  // namespace fs
