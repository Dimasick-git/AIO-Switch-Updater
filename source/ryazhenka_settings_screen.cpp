#include "ryazhenka_settings_screen.hpp"

#include <algorithm>
#include <filesystem>

#include "confirm_page.hpp"
#include "constants.hpp"
#include "download.hpp"
#include "fs.hpp"
#include "ryazhenka_audio.hpp"
#include "ryazhenka_background.hpp"
#include "ryazhenka_banner.hpp"
#include "ryazhenka_catalog.hpp"
#include "ryazhenka_config.hpp"
#include "ryazhenka_haptics.hpp"
#include "ryazhenka_logger.hpp"
#include "ryazhenka_theme.hpp"
#include "ryazhenka_touch.hpp"
#include "progress_event.hpp"
#include "utils.hpp"
#include "worker_page.hpp"

namespace i18n = brls::i18n;
using namespace i18n::literals;

namespace ryazhenka {

namespace {

void setConfigKey(const char* key, const nlohmann::ordered_json& value) {
    try {
        nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
        if (!cfg.is_object())
            cfg = nlohmann::ordered_json::object();
        cfg[key] = value;
        fs::writeJsonToFile(cfg, CONFIG_FILE);
    } catch (...) {
        // best effort
    }
}

std::string onOff(bool on) {
    return on ? "menus/ryazhenka/settings/on"_i18n : "menus/ryazhenka/settings/off"_i18n;
}

}  // namespace

SettingsScreen::SettingsScreen() {
    this->addView(new brls::Header("menus/ryazhenka/settings/palette_header"_i18n));
    this->backgroundToggle = new brls::ListItem("menus/ryazhenka/settings/background_toggle"_i18n);
    this->backgroundToggle->setHeight(LISTITEM_HEIGHT);
    this->backgroundToggle->getClickEvent()->subscribe([this](brls::View*) {
        bool next = !WaveBackground::isEnabled();
        WaveBackground::setEnabled(next);
        setConfigKey("ryazhenka_background", next);
        haptics::click();
        this->refreshBackground();
    });
    this->addView(this->backgroundToggle);

    brls::ListItem* touchToggle = new brls::ListItem("menus/ryazhenka/settings/touch_toggle"_i18n);
    touchToggle->setHeight(LISTITEM_HEIGHT);
    touchToggle->setSubLabel("menus/ryazhenka/settings/touch_hint"_i18n);
    touchToggle->getClickEvent()->subscribe([touchToggle](brls::View*) {
        bool next = !touch::isEnabled();
        touch::setEnabled(next);
        setConfigKey("ryazhenka_touch_enabled", next);
        touchToggle->setValue(onOff(next));
        haptics::click();
    });
    touchToggle->setValue(onOff(touch::isEnabled()));
    this->addView(touchToggle);

    this->addView(new brls::Header("menus/ryazhenka/settings/cache_header"_i18n));
    brls::ListItem* clearBanner = new brls::ListItem("menus/ryazhenka/settings/clear_banner"_i18n);
    clearBanner->setHeight(LISTITEM_HEIGHT);
    clearBanner->getClickEvent()->subscribe([](brls::View*) {
        std::error_code ec;
        std::filesystem::remove(kBannerCachePath, ec);
        haptics::success();
    });
    this->addView(clearBanner);

    brls::ListItem* refreshBanner = new brls::ListItem("menus/ryazhenka/settings/refresh_banner"_i18n);
    refreshBanner->setHeight(LISTITEM_HEIGHT);
    refreshBanner->getClickEvent()->subscribe([](brls::View*) {
        // Visible staged frame so the user can see the fetch actually happen
        // (the previous fire-and-forget refreshAsync looked like a no-op when
        // it failed — that was the "banner refresh выдаёт ошибку" report).
        brls::StagedAppletFrame* sf = new brls::StagedAppletFrame();
        sf->setTitle("menus/ryazhenka/settings/refresh_banner"_i18n);
        sf->addStage(new WorkerPage(sf, "menus/common/downloading"_i18n, []() {
            const bool ok = ryazhenka::banner::fetchNow();
            // WorkerPage treats statusCode 0 / >399 as a failure and shows the
            // red error dialog. fetchNow() doesn't touch ProgressEvent, so
            // without this the banner downloaded fine yet the user still got an
            // "HTTP 406" error popup. Report the real outcome instead.
            ProgressEvent::instance().setStatusCode(ok ? 200 : 500);
            if (!ok)
                ryazhenka::log::warn("settings: banner fetchNow returned false");
        }));
        sf->addStage(new ConfirmPage(sf, "menus/common/all_done"_i18n));
        brls::Application::pushView(sf);
        haptics::success();
    });
    this->addView(refreshBanner);

    // --- Reset / recovery ---
    this->addView(new brls::Header("menus/ryazhenka/settings/reset_header"_i18n));

    // Emergency: if the user hid every tab via Tools → Hide tabs, this is the
    // only way back. Just delete hide_tabs.json — defaults are "everything
    // visible". Effect on next launch (or after relaunch).
    brls::ListItem* resetHidden = new brls::ListItem("menus/ryazhenka/settings/reset_hidden_tabs"_i18n);
    resetHidden->setHeight(LISTITEM_HEIGHT);
    resetHidden->getClickEvent()->subscribe([](brls::View*) {
        std::error_code ec;
        std::filesystem::remove(HIDE_TABS_JSON, ec);
        haptics::success();
        util::showDialogBoxInfo("menus/ryazhenka/settings/reset_restart"_i18n);
    });
    this->addView(resetHidden);

    this->refreshBackground();
}

void SettingsScreen::refreshBackground() {
    this->backgroundToggle->setValue(onOff(WaveBackground::isEnabled()));
}

}  // namespace ryazhenka
