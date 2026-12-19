#include "ams_tab.hpp"


#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

#include "confirm_page.hpp"
#include "list_download_tab.hpp"
#include "current_cfw.hpp"
#include "dialogue_page.hpp"
#include "download.hpp"
#include "extract.hpp"
#include "fs.hpp"
#include "utils.hpp"
#include "worker_page.hpp"
namespace i18n = brls::i18n;
using namespace i18n::literals;

namespace {

std::string resolveReleaseMarker(const std::string& value) {
    constexpr std::string_view kLatest = "@latest_asset:";
    if (value.rfind(kLatest, 0) == 0) {
        const std::string repoAndAsset = value.substr(kLatest.size());
        const auto selectorPos = repoAndAsset.find('#');
        const std::string repo = repoAndAsset.substr(0, selectorPos);
        const std::string selector = selectorPos == std::string::npos ? "" : repoAndAsset.substr(selectorPos + 1);
        return download::resolveLatestAssetUrl(repo, ".zip", selector);
    }
    return value;
}

}  // namespace

AmsTab::AmsTab(const nlohmann::ordered_json& nxlinks, const bool erista) : brls::List()
{
    this->erista = erista;
    this->nxlinks = nxlinks;
    this->hekate = util::getValueFromKey(nxlinks, "bootloaders");
}

void AmsTab::RegisterListItemAction(brls::ListItem* listItem) {}

bool AmsTab::CreateDownloadItems(const nlohmann::ordered_json& cfw_links, bool hekate, bool ams)
{
    std::vector<std::pair<std::string, std::string>> links;
    links = download::getLinksFromJson(cfw_links);
    if (links.size()) {
        std::string hekate_url;
        std::string text_hekate;
        if (hekate && !this->hekate.empty()) {
            const auto hekate_links = download::getLinksFromJson(this->hekate);
            if (!hekate_links.empty()) {
                hekate_url = hekate_links.front().second;
                text_hekate = "menus/common/download"_i18n + hekate_links.front().first;
            }
        }

        for (const auto& link : links) {
            const bool pack = link.first.contains("[PACK]");
            const bool ryazhenkaOnly = link.first.find("только для Ряженки") != std::string::npos;
            std::string url = link.second;
            std::string text("menus/common/download"_i18n + link.first + "menus/common/from"_i18n + url);
            if (ryazhenkaOnly)
                text += "\n\nВНИМАНИЕ: это обновление предназначено только для пользователей прошивки Ряженка.";
            listItem = new brls::ListItem(link.first);
            listItem->setHeight(LISTITEM_HEIGHT);
            listItem->getClickEvent()->subscribe([this, text, text_hekate, url, hekate_url, hekate, pack, ams, ryazhenkaOnly](brls::View* view) {
                if (!erista && !std::filesystem::exists(MARIKO_PAYLOAD_PATH)) {
                    util::showDialogBoxInfo("menus/errors/mariko_payload_missing"_i18n);
                    return;
                }
                const std::string resolvedUrl = resolveReleaseMarker(url);
                if (resolvedUrl.empty()) {
                    util::showDialogBoxInfo(fmt::format("menus/errors/no_internet_url"_i18n, url));
                    return;
                }
                // Hekate-RYZ is paired only with the branded Ryazhenka entry;
                // selecting original Atmosphere must never replace a user's bootloader.
                const bool installHekate = hekate && ryazhenkaOnly && !pack && !hekate_url.empty();
                const std::string resolvedHekate = installHekate ? resolveReleaseMarker(hekate_url) : std::string{};
                if (installHekate && resolvedHekate.empty()) {
                    util::showDialogBoxInfo(fmt::format("menus/errors/no_internet_url"_i18n, hekate_url));
                    return;
                }
                CreateStagedFrames(text, resolvedUrl, erista, ams, installHekate,
                                   text_hekate, resolvedHekate);
            });
            this->RegisterListItemAction(listItem);
            this->addView(listItem);
        }
        return true;
    }
    return false;
}

void AmsTab::CreateStagedFrames(const std::string& text, const std::string& url, bool erista, bool ams, bool hekate, const std::string& text_hekate, const std::string& hekate_url)
{
    brls::StagedAppletFrame* stagedFrame = new brls::StagedAppletFrame();
    stagedFrame->setTitle(this->type == contentType::ams_cfw ? "menus/ams_update/getting_ams"_i18n : "menus/ams_update/custom_download"_i18n);
    stagedFrame->addStage(
        new ConfirmPage(stagedFrame, text));
    stagedFrame->addStage(
        new WorkerPage(stagedFrame, "menus/common/downloading"_i18n, [&, url]() { util::downloadArchive(url, this->type); }));
    stagedFrame->addStage(
        new WorkerPage(stagedFrame, "menus/common/extracting"_i18n, [&]() { util::extractArchive(this->type); }));
    if (hekate) {
        stagedFrame->addStage(
            new DialoguePage_ams(stagedFrame, text_hekate, erista));
        stagedFrame->addStage(
            new WorkerPage(stagedFrame, "menus/common/downloading"_i18n, [hekate_url]() { util::downloadArchive(hekate_url, contentType::bootloaders); }));
        stagedFrame->addStage(
            new WorkerPage(stagedFrame, "menus/common/extracting"_i18n, []() { util::extractArchive(contentType::bootloaders); }));
    }
    if (ams)
        stagedFrame->addStage(new ConfirmPage_AmsUpdate(stagedFrame, "menus/ams_update/reboot_rcm"_i18n, erista));
    else
        stagedFrame->addStage(new ConfirmPage_Done(stagedFrame, "menus/common/all_done"_i18n));
    brls::Application::pushView(stagedFrame);
}

AmsTab_Regular::AmsTab_Regular(const nlohmann::ordered_json& nxlinks, const bool erista) : AmsTab(nxlinks, erista)
{
    this->CreateLists();
}

bool AmsTab_Regular::CreateDownloadItems(const nlohmann::ordered_json& cfw_links, bool hekate, bool ams)
{
    if (!AmsTab::CreateDownloadItems(cfw_links, hekate, ams)) {
        brls::Label* description = new brls::Label(
            brls::LabelStyle::SMALL,
            "menus/main/links_not_found"_i18n,
            true);
        description->setHorizontalAlign(NVG_ALIGN_CENTER);
        this->addView(description);
        return true;
    }
    return false;
}

void AmsTab_Regular::CreateLists()
{
    this->type = contentType::ams_cfw;
    auto cfws = util::getValueFromKey(this->nxlinks, "cfws");

    this->addView(new brls::Label(brls::LabelStyle::DESCRIPTION, "menus/main/ams_text"_i18n + (CurrentCfw::running_cfw == CFW::ams ? "\n" + "menus/ams_update/current_ams"_i18n + CurrentCfw::getAmsInfo() : "") + (erista ? "\n" + "menus/ams_update/erista_rev"_i18n : "\n" + "menus/ams_update/mariko_rev"_i18n), true));
    CreateDownloadItems(util::getValueFromKey(cfws, "Atmosphère"));

    // DeepSea builder removed: builder.teamneptune.net is no longer reachable
    // and the workflow had no other Ryazhenka-specific use. Atmosphere builds
    // are still surfaced above via the cfws["Atmosphere"] entries.
}

std::string AmsTab_Regular::GetRepoName(const std::string& repo)
{
    return repo.substr(repo.find("/") + 1, repo.length());
}

AmsTab_Custom::AmsTab_Custom(const nlohmann::ordered_json& nxlinks, const bool erista) : AmsTab(nxlinks, erista)
{
    this->custom_packs = fs::parseJsonFile(CUSTOM_PACKS_PATH);
    this->CreateLists();
}

void AmsTab_Custom::CreateLists()
{
    // Keep the packaged catalogue separate from user-defined links and their delete actions.
    const auto groups=util::getValueFromKey(this->nxlinks,"custom");
    if (groups.is_object()) {
        for (auto it=groups.begin();it!=groups.end();++it) {
            const auto links=download::getLinksFromJson(*it);
            if (links.empty()) continue;
            this->addView(new brls::Header(it.key()));
            ListDownloadTab::appendLinks(*this,contentType::custom,links);
        }
    }
    this->addView(new brls::Label(
        brls::LabelStyle::DESCRIPTION,
        fmt::format("menus/ams_update/custom_packs_label"_i18n, CUSTOM_PACKS_PATH),
        true));

    this->type = contentType::ams_cfw;
    this->addView(new brls::Label(
        brls::LabelStyle::DESCRIPTION,
        "menus/ams_update/custom_packs_ams"_i18n,
        true));
    CreateDownloadItems(util::getValueFromKey(this->custom_packs, "ams"), true);
    this->AddLinkCreator();

    this->type = contentType::custom;
    this->addView(new brls::Label(
        brls::LabelStyle::DESCRIPTION,
        "menus/ams_update/custom_packs_misc"_i18n,
        true));
    CreateDownloadItems(util::getValueFromKey(this->custom_packs, "misc"), false, false);
    this->AddLinkCreator();
}

void AmsTab_Custom::AddLinkCreator()
{
    std::string category = this->type == contentType::ams_cfw ? "ams" : "misc";
    listItem = new brls::ListItem("menus/ams_update/add_custom_link"_i18n);
    listItem->setHeight(LISTITEM_HEIGHT);
    listItem->getClickEvent()->subscribe([this, category](brls::View* view) {
        std::string title, link;
        brls::Swkbd::openForText([&title](std::string text) { title = text; }, "Enter title", "", 256, "", 0, "Submit", "Title");
        brls::Swkbd::openForText([&link](std::string text) { link = text; }, "Enter direct link", "", 256, "", 0, "Submit", "https://site/download.zip");
        auto links = util::getValueFromKey(this->custom_packs, category);
        links[title] = link;
        this->custom_packs[category] = links;
        fs::writeJsonToFile(this->custom_packs, CUSTOM_PACKS_PATH);
        util::restartApp();
    });
    this->addView(listItem);
}

void AmsTab_Custom::RegisterListItemAction(brls::ListItem* listItem)
{
    std::string label = listItem->getLabel();
    std::string category = this->type == contentType::ams_cfw ? "ams" : "misc";
    listItem->registerAction("menus/ams_update/delete_custom_link"_i18n, brls::Key::X, [this, label, category] {
        auto& links = this->custom_packs.at(category);
        links.erase(label);
        fs::writeJsonToFile(this->custom_packs, CUSTOM_PACKS_PATH);
        util::restartApp();
        return true;
    });
}

bool UnTogglableListItem::onClick()
{
    return true;
}
