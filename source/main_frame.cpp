#include "main_frame.hpp"

#include <fstream>
#include <json.hpp>

#include "about_tab.hpp"
#include "ams_tab.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "list_download_tab.hpp"
#include "ryazhenka_theme.hpp"
#include "ryazhenka_catalog.hpp"
#include "ryazhenka_settings_screen.hpp"
#include "tools_tab.hpp"
#include "utils.hpp"

namespace i18n = brls::i18n;
using namespace i18n::literals;
using json = nlohmann::ordered_json;

namespace {
    constexpr const char AppTitle[] = APP_TITLE;
    constexpr const char AppVersion[] = APP_VERSION;
}  // namespace

MainFrame::MainFrame() : ryazhenka::RyazhenkaTabFrame()
{
    this->setIcon("romfs:/gui_icon.png");
    this->setTitle(AppTitle);

    s64 freeStorage;
    // Skip the GitHub "latest release" tag fetch at ctor time. It used to
    // block the UI thread for up to ~30 s on a flaky network and gave the
    // splash its "бесконечная загрузка" feel. The "update available" cue
    // moves to the Settings tab; the footer just shows the running version
    // and free SD storage.
    this->setFooterText(fmt::format("menus/main/footer_text"_i18n,
                                    AppVersion,
                                    R_SUCCEEDED(fs::getFreeStorageSD(freeStorage)) ? (float)freeStorage / 0x40000000 : -1));

    json hideStatus = fs::parseJsonFile(HIDE_TABS_JSON);
    const auto nxlinks = ryazhenka::catalog::loadNxLinks();

    bool erista = util::isErista();
    this->addTab("menus/ryazhenka/pack_tab"_i18n, makeRyazhenkaPackTab());

    if (!util::getBoolValue(hideStatus, "atmosphere"))
        this->addTab("menus/main/update_ams"_i18n, new AmsTab_Regular(nxlinks, erista));

    if (!util::getBoolValue(hideStatus, "cfw"))
        this->addTab("menus/main/update_bootloaders"_i18n, new ListDownloadTab(contentType::bootloaders, nxlinks));

    if (!util::getBoolValue(hideStatus, "firmwares"))
        this->addTab("menus/main/download_firmware"_i18n, new ListDownloadTab(contentType::fw, nxlinks));

    if (!util::getBoolValue(hideStatus, "cheats"))
        this->addTab("menus/main/download_cheats"_i18n, new ListDownloadTab(contentType::cheats));

    if (!util::getBoolValue(hideStatus, "custom"))
        this->addTab("menus/main/custom_downloads"_i18n, new AmsTab_Custom(nxlinks, erista));

    if (!util::getBoolValue(hideStatus, "tools"))
        this->addTab("menus/main/tools"_i18n, new ToolsTab("", util::getValueFromKey(nxlinks, "payloads"), erista, hideStatus));

    // Ryazhenka settings — live palette switch, haptics, animated background.
    // ALWAYS shown (regardless of hide_tabs.json) so the user has a way out
    // when every other tab has been hidden. The Settings screen offers a
    // "Reset hidden tabs" card to undo the hide-tabs.json state.
    this->addTab("menus/ryazhenka/settings_tab"_i18n, new ryazhenka::SettingsScreen());

    if (!util::getBoolValue(hideStatus, "about"))
        this->addTab("menus/main/about"_i18n, new AboutTab());

    // Status / dashboard tab removed at the user's request — the metrics
    // sampler never worked reliably on hardware and the tab kept crashing
    // on focus. The StatusTab class is left in the tree (unused) for now.
    // Keep AppletFrame's B action, which calls RyazhenkaTabFrame::onCancel().
}

void MainFrame::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                     brls::Style* style, brls::FrameContext* ctx)
{
    // Two inset surfaces share the same blurred backdrop. Draw before the
    // content so text, list highlights and the current focus always stay sharp.
    const auto& colors = ryazhenka::theme::currentPalette();
    const auto top = y + style->AppletFrame.headerHeightRegular + 8;
    const int body = int(height) - style->AppletFrame.headerHeightRegular - style->AppletFrame.footerHeight - 16;
    const int split = style->Sidebar.width;
    const auto panel = [&](int left, int width, const ryazhenka::theme::Rgba& fill, int opacity) {
        if (width <= 0 || body <= 0) return;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, left, top, width, body, 19);
        nvgFillColor(vg, nvgRGBA(fill.r, fill.g, fill.b, ryazhenka::theme::blurStrength() ? opacity : 240));
        nvgFill(vg);
        nvgStrokeColor(vg, nvgRGBA(colors.highlight2.r, colors.highlight2.g, colors.highlight2.b, 52));
        nvgStrokeWidth(vg, 1);
        nvgStroke(vg);
    };
    nvgSave(vg);
    panel(x+12, split-18, colors.surface, 173);
    panel(x+split+6, int(width)-split-20, colors.bg, 126);
    nvgRestore(vg);
    ryazhenka::RyazhenkaTabFrame::draw(vg, x, y, width, height, style, ctx);
    ryazhenka::catalog::pollRefresh();
}
