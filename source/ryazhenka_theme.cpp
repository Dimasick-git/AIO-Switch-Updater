#include "ryazhenka_audio.hpp"
#include "ryazhenka_haptics.hpp"
#include "ryazhenka_theme.hpp"

#include <algorithm>
#include <chrono>
#include "ryazhenka_hand.hpp"

#include "constants.hpp"
#include "fs.hpp"
#include "ryazhenka_config.hpp"
#include "ryazhenka_logger.hpp"

namespace ryazhenka::theme {

namespace {

constexpr const char kConfigKey[] = "ryazhenka_palette";

hand::Settings imported;
bool follow = true;
int blur = -1;
PaletteId g_current = PaletteId::Ryazhenka;

NVGcolor col(const Rgba& c) {
    return nvgRGBA(c.r, c.g, c.b, c.a);
}

NVGcolor colA(const Rgba& c, std::uint8_t a) {
    return nvgRGBA(c.r, c.g, c.b, a);
}

// Mixes two colours; t=0 -> a, t=1 -> b.
NVGcolor mix(const Rgba& a, const Rgba& b, float t) {
    auto lerp = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(x + (y - x) * t);
    };
    return nvgRGBA(lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), 255);
}

Variant currentVariant() {
    return brls::Application::getThemeVariant() == brls::ThemeVariant::DARK
               ? Variant::Dark
               : Variant::Light;
}

void saveToConfig(PaletteId id) {
    try {
        nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
        if (!cfg.is_object())
            cfg = nlohmann::ordered_json::object();
        cfg[kConfigKey] = paletteToString(id);
        cfg["ryazhenka_follow_theme"] = follow;
        cfg["ryazhenka_blur"] = blur;
        fs::writeJsonToFile(cfg, CONFIG_FILE);
    } catch (...) {
        log::warn("theme: failed to persist palette to config.json");
    }
}

}  // namespace

void writePaletteInto(brls::Theme* t, const Palette& p) {
    // GL clear colour mirrors the window background (read every frame, uncached).
    t->backgroundColor[0] = p.bg.r / 255.0f;
    t->backgroundColor[1] = p.bg.g / 255.0f;
    t->backgroundColor[2] = p.bg.b / 255.0f;
    t->backgroundColorRGB = col(p.bg);

    t->textColor        = col(p.text);
    t->descriptionColor = col(p.textDim);

    t->notificationTextColor = col(p.text);
    t->backdropColor         = nvgRGBA(0, 0, 0, 178);

    t->separatorColor = col(p.separator);

    t->sidebarColor          = colA(p.surface, blurStrength() ? 184 : 255);
    t->activeTabColor        = col(p.accent);
    t->sidebarSeparatorColor = col(p.separator);

    t->highlightBackgroundColor = mix(p.bg, p.surface, 0.5f);
    t->highlightColor1          = col(p.highlight1);
    t->highlightColor2          = col(p.highlight2);

    t->listItemSeparatorColor  = col(p.separator);
    t->listItemValueColor      = col(p.accent);
    t->listItemFaintValueColor = col(p.textDim);

    t->tableEvenBackgroundColor = col(p.surface);
    t->tableBodyTextColor       = col(p.textDim);

    t->dropdownBackgroundColor = colA(p.bg, 245);

    t->nextStageBulletColor = col(p.textDim);

    t->spinnerBarColor = colA(p.accent, 160);

    t->headerRectangleColor = col(p.accent);

    t->buttonPrimaryEnabledBackgroundColor  = col(p.accent);
    t->buttonPrimaryDisabledBackgroundColor = col(p.surface);
    t->buttonPrimaryEnabledTextColor        = col(p.accentText);
    t->buttonPrimaryDisabledTextColor       = col(p.textDim);
    t->buttonBorderedBorderColor            = col(p.accent);
    t->buttonBorderedTextColor              = col(p.text);
    t->buttonRegularBackgroundColor         = col(p.surface);
    t->buttonRegularTextColor               = col(p.text);
    t->buttonRegularBorderColor             = col(p.separator);

    t->dialogColor                = col(p.surface);
    t->dialogBackdrop             = nvgRGBA(0, 0, 0, 154);
    t->dialogButtonColor          = col(p.accent);
    t->dialogButtonSeparatorColor = col(p.separator);

    t->scrollBarColor       = col(p.textDim);
    t->scrollBarAlphaNormal = 0.2f;
    t->scrollBarAlphaFull   = 0.5f;

    t->clickAnimationAlpha = 0.3f;
}

namespace {

struct RyazhenkaLight : brls::Theme {
    RyazhenkaLight() { writePaletteInto(this, getPalette(PaletteId::Ryazhenka, Variant::Light)); }
};

struct RyazhenkaDark : brls::Theme {
    RyazhenkaDark() { writePaletteInto(this, getPalette(PaletteId::Ryazhenka, Variant::Dark)); }
};

}  // namespace

brls::LibraryViewsThemeVariantsWrapper* makeWrapper() {
    return new brls::LibraryViewsThemeVariantsWrapper(new RyazhenkaLight(), new RyazhenkaDark());
}

static void refresh() {
    auto* wrapper = brls::Application::getThemeVariantsWrapper();
    if (!wrapper) return;
    auto apply = [](brls::Theme* t, Variant variant) {
        writePaletteInto(t, follow && imported.valid ? imported.palette : getPalette(g_current, variant));
    };
    apply(wrapper->getLightTheme(), Variant::Light);
    apply(wrapper->getDarkTheme(), Variant::Dark);
}

void tick() {
    using namespace std::chrono;
    static steady_clock::time_point due{};
    auto now = steady_clock::now();
    if (now < due) return;
    due = now + milliseconds(500);
    try {
        auto next = hand::load("sdmc:/config/ryazhahand/");
        audio::configure(next.sound,next.navigation,next.enter,next.back,next.wall);
        haptics::configure(next.vibration,next.buttons,next.touch);
        if (next.valid) imported = std::move(next);
        else imported.strength = next.strength;
        refresh();
    } catch (...) { log::warn("Could not read RyazhaHand preferences"); }
}

void applyPalette(PaletteId id, bool persist) {
    follow = id == PaletteId::Follow;
    if (!follow) g_current = id;
    tick();
    refresh();
    if (persist) saveToConfig(g_current);
}

bool followsHand() { return follow; }
std::string handName() { return imported.name; }
int blurChoice() { return blur; }
int blurStrength() { return blur < 0 ? imported.strength : blur; }
void setBlurChoice(int choice) {
    blur = std::clamp(choice, -1, 8);
    tick();
    refresh();
    saveToConfig(g_current);
}

void loadAndApplyFromConfig() {
    try {
        auto cfg = fs::parseJsonFile(CONFIG_FILE);
        if (cfg.is_object()) {
            if (cfg.contains(kConfigKey) && cfg[kConfigKey].is_string()) {
                g_current = paletteFromString(cfg[kConfigKey].get<std::string>());
                follow = false;
            }
            if (cfg["ryazhenka_follow_theme"].is_boolean())
                follow = cfg["ryazhenka_follow_theme"].get<bool>();
            if (cfg["ryazhenka_blur"].is_number_integer())
                blur = std::clamp(cfg["ryazhenka_blur"].get<int>(), -1, 8);
        }
    } catch (...) {}
    follow = true;
    blur = -1;
    tick();
    refresh();
}

PaletteId current() {
    return g_current;
}

const Palette& currentPalette() {
    return follow && imported.valid ? imported.palette : getPalette(g_current, currentVariant());
}

PaletteId next(PaletteId id) {
    return static_cast<PaletteId>((static_cast<int>(id) + 1) % kPaletteCount);
}

}  // namespace ryazhenka::theme
