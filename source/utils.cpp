#include "utils.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "current_cfw.hpp"
#include "download.hpp"
#include "extract.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "reboot_payload.h"

namespace util {

    const char* archivePath(contentType type)
    {
        switch (type) {
            case contentType::custom: return CUSTOM_FILENAME;
            case contentType::cheats: return CHEATS_FILENAME;
            case contentType::fw: return FIRMWARE_FILENAME;
            case contentType::app: return APP_FILENAME;
            case contentType::bootloaders: return BOOTLOADER_FILENAME;
            case contentType::ams_cfw: return AMS_FILENAME;
            default: return "";
        }
    }

    bool isArchive(const std::string& path)
    {
        char mark[4] = {};
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        const bool ok = std::fread(mark, 1, sizeof mark, f) == sizeof mark && !std::memcmp(mark, "PK\3\4", sizeof mark);
        std::fclose(f);
        return ok;
    }

    void downloadArchive(const std::string& url, contentType type)
    {
        fs::createTree(DOWNLOAD_PATH);
        ProgressEvent::instance().setStatusCode(download::downloadFile(url, archivePath(type)));
    }

    void extractArchive(contentType type, bool keep)
    {
        const std::string archive = archivePath(type);
        if (!isArchive(archive)) {
            ProgressEvent::instance().setStatusCode(406);
            return;
        }
        if (type == contentType::app) {
            romfsExit();    // it keeps the running .nro open
            extract::updateApplication(archive);
            romfsInit();
        } else if (type == contentType::fw) {
            extractFirmware(archive);
        } else {
            std::error_code ec;
            const auto size = std::filesystem::file_size(archive, ec);
            if (extract::extract(archive, {.root = ROOT_PATH, .id = archive + " " + std::to_string(size), .keep = keep})) fs::copyFiles(COPY_FILES_TXT);
        }
    }

    void extractFirmware(const std::string& archive)
    {
        if (!isArchive(archive)) {
            ProgressEvent::instance().setStatusCode(406);
            return;
        }
        fs::removeDir(FIRMWARE_PATH);    // Daybreak takes the whole folder: nothing of another version may stay there, nor half of this one
        fs::createTree(FIRMWARE_PATH);
        if (!extract::extract(archive, {.root = FIRMWARE_PATH, .id = {}, .keep = false})) fs::removeDir(FIRMWARE_PATH);
    }

    std::vector<std::string> fetchPayloads()
    {
        std::vector<std::string> found;
        for (const char* folder : {ROOT_PATH, PAYLOAD_PATH, BOOTLOADER_PATH, BOOTLOADER_PL_PATH, AMS_PATH, REINX_PATH, SXOS_PATH}) {
            std::error_code ec;
            for (std::filesystem::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec)) {
                const std::string path = i->path().string();
                if (path.ends_with(".bin") && path != FUSEE_SECONDARY && path != FUSEE_MTC && !i->path().filename().string().starts_with("exosphere")) found.push_back(path);
            }
        }
        return found;
    }

    void shutDown(bool reboot)
    {
        if (R_FAILED(spsmInitialize())) return;
        spsmShutdown(reboot);
        spsmExit();
    }

    void rebootToPayload(const std::string& path)
    {
        reboot_to_payload(path.c_str(), CurrentCfw::running_cfw != CFW::ams);
    }

    std::string getAppPath()
    {
        // «sdmc:/switch/…/aio-switch-updater.nro», possibly in quotes.
        if (envHasArgv()) {
            const std::string argv = static_cast<const char*>(envGetArgv());
            const size_t end = argv.find("aio-switch-updater.nro"), begin = argv.find("/switch/");
            if (begin != std::string::npos && end != std::string::npos && begin < end) return argv.substr(begin, end + 22 - begin);
        }
        return NRO_PATH;
    }

    bool isErista()
    {
        SetSysProductModel model = SetSysProductModel_Invalid;
        setsysGetProductModel(&model);
        return model == SetSysProductModel_Nx || model == SetSysProductModel_Copper;
    }

    bool isApplet()
    {
        const AppletType type = appletGetAppletType();
        return type != AppletType_Application && type != AppletType_SystemApplication;
    }

    std::string getContentsPath()
    {
        switch (CurrentCfw::running_cfw) {
            case CFW::rnx: return REINX_CONTENTS;
            case CFW::sxos: return SXOS_TITLES;
            default: return AMS_CONTENTS;
        }
    }

    bool openWebBrowser(const std::string& url)
    {
        if (isApplet()) return false;
        WebCommonConfig conf;
        WebCommonReply out;
        if (R_FAILED(webPageCreate(&conf, url.c_str()))) return false;
        webConfigSetJsExtension(&conf, true);
        webConfigSetPageCache(&conf, true);
        webConfigSetBootLoadingIcon(&conf, true);
        webConfigSetWhitelist(&conf, ".*");
        return R_SUCCEEDED(webConfigShow(&conf, &out));
    }

}  // namespace util
