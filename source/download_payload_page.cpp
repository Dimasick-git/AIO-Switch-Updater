#include "download_payload_page.hpp"

#include "list_download_tab.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "progress_event.hpp"
#include "utils.hpp"
#include "worker_page.hpp"

namespace i18n = brls::i18n;
using namespace i18n::literals;
DownloadPayloadPage::DownloadPayloadPage(const nlohmann::ordered_json& payloads) : AppletFrame(true, true)
{
    this->setTitle("menus/payloads/dl_payloads"_i18n);
    list = new brls::List();
    label = new brls::Label(
        brls::LabelStyle::DESCRIPTION,
        "menus/payloads/select"_i18n + std::string(BOOTLOADER_PL_PATH) + ".",
        true);
    list->addView(label);

    auto links = download::getLinksFromJson(payloads);
    if (links.size()) {
        ListDownloadTab::appendLinks(*list,contentType::payloads,links);
    }
    else {
        notFound = new brls::Label(
            brls::LabelStyle::DESCRIPTION,
            "menus/main/links_not_found"_i18n,
            true);
        notFound->setHorizontalAlign(NVG_ALIGN_CENTER);
        list->addView(notFound);
        brls::ListItem* back = new brls::ListItem("menus/common/back"_i18n);
        back->getClickEvent()->subscribe([](brls::View* view) {
            brls::Application::popView();
        });
        list->addView(back);
    }
    this->setContentView(list);
}