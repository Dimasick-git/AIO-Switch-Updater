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

// Text label for the currently active palette — using a unicode glyph here
// (e.g. ✓) often didn't render through the bundled fonts, leaving the user
// unable to see which palette was selected. Plain localised text is robust.
// The actual string lives in i18n (menus/ryazhenka/settings/selected).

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
    // --- Palette ---
    this->addView(new brls::Header("menus/ryazhenka/settings/palette_header"_i18n));

    std::vector<std::string> choices{"RyazhaHand"};
    for (int i = 0; i < theme::kPaletteCount; ++i)
        choices.push_back(i18n::getStr(theme::paletteI18nKey(static_cast<theme::PaletteId>(i))));
    palette = new brls::SelectListItem("menus/ryazhenka/settings/theme"_i18n, choices,
        theme::followsHand() ? 0 : 1 + static_cast<int>(theme::current()));
    palette->getValueSelectedEvent()->subscribe([this](int i) {
        theme::applyPalette(i == 0 ? theme::PaletteId::Follow : static_cast<theme::PaletteId>(i - 1));
        refreshPaletteChecks();
        haptics::success();
    });
    addView(palette);
    choices = {"RyazhaHand", onOff(false)};
    for (int i = 1; i <= 8; ++i) choices.push_back(std::to_string(i));
    glass = new brls::SelectListItem("menus/ryazhenka/settings/glass"_i18n, choices, theme::blurChoice()+1);
    glass->getValueSelectedEvent()->subscribe([this](int i) {
        theme::setBlurChoice(i-1);
        refreshPaletteChecks();
    });
    addView(glass);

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

    // --- Haptics ---
    this->addView(new brls::Header("menus/ryazhenka/settings/haptics_header"_i18n));

    this->hapticsToggle = new brls::ListItem("menus/ryazhenka/settings/haptics_toggle"_i18n);
    this->hapticsToggle->setHeight(LISTITEM_HEIGHT);
    this->hapticsToggle->getClickEvent()->subscribe([this](brls::View*) {
        bool next = !haptics::isEnabled();
        haptics::setEnabled(next);
        setConfigKey("haptics_enabled", next);
        if (next)
            haptics::click();  // brief confirmation buzz
        this->refreshHaptics();
    });
    this->addView(this->hapticsToggle);

    this->hapticsStrength = new brls::ListItem("menus/ryazhenka/settings/haptics_strength"_i18n);
    this->hapticsStrength->setHeight(LISTITEM_HEIGHT);
    this->hapticsStrength->getClickEvent()->subscribe([this](brls::View*) {
        // Cycle 33% -> 66% -> 100%.
        float cur = 1.0f;
        try {
            nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
            if (cfg.is_object() && cfg.contains("haptics_strength") && cfg["haptics_strength"].is_number())
                cur = cfg["haptics_strength"].get<float>();
        } catch (...) {}
        float next = cur >= 0.99f ? 0.33f : (cur >= 0.66f ? 1.0f : 0.66f);
        haptics::setStrength(next);
        setConfigKey("haptics_strength", next);
        haptics::pulse(next, 60);  // preview at the new strength
        this->refreshHaptics();
    });
    this->addView(this->hapticsStrength);

    // Audio toggle restored — pulse() now lazy-inits libnx audout the first
    // time setEnabled(true) is called, so flipping this on no longer needs an
    // app restart to take effect.
    brls::ListItem* audioToggle = new brls::ListItem("menus/ryazhenka/settings/audio_toggle"_i18n);
    audioToggle->setHeight(LISTITEM_HEIGHT);
    audioToggle->setSubLabel("menus/ryazhenka/settings/audio_hint"_i18n);
    audioToggle->getClickEvent()->subscribe([audioToggle](brls::View*) {
        bool next = !audio::isEnabled();
        audio::setEnabled(next);
        setConfigKey("ryazhenka_audio_enabled", next);
        if (next) audio::click();  // preview the new "on" state
        audioToggle->setValue(onOff(next));
    });
    audioToggle->setValue(onOff(audio::isEnabled()));
    this->addView(audioToggle);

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
    brls::ListItem* checkUpdates = new brls::ListItem("menus/ryazhenka/settings/check_updates"_i18n);
    checkUpdates->setHeight(LISTITEM_HEIGHT);
    checkUpdates->getClickEvent()->subscribe([](brls::View*) {
        brls::StagedAppletFrame* sf = new brls::StagedAppletFrame();
        sf->setTitle("menus/ryazhenka/settings/check_updates"_i18n);
        sf->addStage(new WorkerPage(sf, "menus/common/downloading"_i18n, []() {
            // Проверка версии не должна зависеть от баннерной картинки: баннер
            // может отсутствовать или быть временно недоступен, хотя release
            // и ZIP пака доступны. Берём tag_name напрямую из GitHub API.
            nlohmann::ordered_json release;
            const long http = download::getRequest(
                ryazhenka::kSigpatchesReleasesUrl,
                release,
                {"Accept: application/vnd.github+json"});
            const bool valid = http == 200 && release.is_object() &&
                               release.contains("tag_name") && release["tag_name"].is_string() &&
                               !release["tag_name"].get<std::string>().empty();
            if (!valid) {
                ryazhenka::log::warn("settings: pack update API failed http=" + std::to_string(http));
                ProgressEvent::instance().setStatusCode(http >= 400 ? http : 408);
                return;
            }

            const std::string remote = release["tag_name"].get<std::string>();
            const std::string installed = ryazhenka::banner::installedPackTag();
            ProgressEvent::instance().setStatusCode(200);
            if (installed.empty()) {
                ProgressEvent::instance().notice = "menus/ryazhenka/settings/check_updates_unknown"_i18n;
            } else if (remote == installed) {
                ProgressEvent::instance().notice = fmt::format("menus/ryazhenka/settings/check_updates_latest"_i18n, remote);
            } else {
                ProgressEvent::instance().notice = fmt::format("menus/ryazhenka/settings/check_updates_available"_i18n, remote, installed);
            }
        }));
        sf->addStage(new ConfirmPage(sf, "menus/ryazhenka/settings/check_updates_done"_i18n));
        brls::Application::pushView(sf);
        haptics::success();
    });
    this->addView(checkUpdates);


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

    this->refreshPaletteChecks();
    this->refreshHaptics();
    this->refreshBackground();
}

void SettingsScreen::refreshPaletteChecks() {
    const auto name = theme::handName();
    std::string label = name.empty() ? "menus/ryazhenka/settings/fallback"_i18n : name;
    if (label.size() > 26) label = "RyazhaHand";
    if (theme::followsHand()) palette->setValue(label, false, false);
    if (theme::blurChoice() < 0)
        glass->setValue("RyazhaHand  ·  " + std::to_string(theme::blurStrength()), false, false);
    detail = name + "/" + std::to_string(theme::blurStrength());
}

void SettingsScreen::draw(NVGcontext* vg, int x, int y, unsigned w, unsigned h,
                          brls::Style* style, brls::FrameContext* ctx) {
    if (detail != theme::handName() + "/" + std::to_string(theme::blurStrength()))
        refreshPaletteChecks();
    brls::List::draw(vg,x,y,w,h,style,ctx);
}

void SettingsScreen::refreshHaptics() {
    this->hapticsToggle->setValue(onOff(haptics::isEnabled()));

    float cur = 1.0f;
    try {
        nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
        if (cfg.is_object() && cfg.contains("haptics_strength") && cfg["haptics_strength"].is_number())
            cur = cfg["haptics_strength"].get<float>();
    } catch (...) {}
    this->hapticsStrength->setValue(std::to_string(static_cast<int>(cur * 100.0f + 0.5f)) + "%");
}

void SettingsScreen::refreshBackground() {
    this->backgroundToggle->setValue(onOff(WaveBackground::isEnabled()));
}

}  // namespace ryazhenka
