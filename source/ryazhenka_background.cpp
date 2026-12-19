#include "ryazhenka_background.hpp"

#include <cmath>

#include "constants.hpp"
#include "fs.hpp"
#include "ryazhenka_haptics.hpp"
#include "ryazhenka_theme.hpp"
#include "ryazhenka_touch.hpp"

namespace ryazhenka {

namespace {

constexpr float kTwoPi = 6.28318530718f;

bool g_enabled = true;

NVGcolor col(const theme::Rgba& c, std::uint8_t a) {
    return nvgRGBA(c.r, c.g, c.b, a);
}

}  // namespace

void WaveBackground::setEnabled(bool enabled) {
    g_enabled = enabled;
}

bool WaveBackground::isEnabled() {
    return g_enabled;
}

WaveBackground::WaveBackground() {
    // Backgrounds don't take focus and never need layout invalidation for their
    // own sake; we repaint every frame regardless. Honour the persisted toggle.
    try {
        nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
        if (cfg.is_object() && cfg.contains("ryazhenka_background") &&
            cfg["ryazhenka_background"].is_boolean())
            g_enabled = cfg["ryazhenka_background"].get<bool>();
    } catch (...) {
        // keep default (enabled)
    }
}

void WaveBackground::preFrame() {
    // Advance the phase by real time so the waves drift at a constant speed
    // independent of frame rate. delta is in milliseconds.
    float delta = brls::menu_animation_get_delta_time();
    phase_ += delta * 0.0012f;
    if (phase_ > kTwoPi * 1024.0f)
        phase_ -= kTwoPi * 1024.0f;  // keep the float bounded over long sessions

    // The background is the one view guaranteed to run every frame, so we drive
    // the (non-blocking) haptics scheduler and the touch poll from here.
    theme::tick();
    haptics::tick();
    touch::tick();
}

void WaveBackground::postFrame() {}

void WaveBackground::layout(NVGcontext* /*vg*/, brls::Style* /*style*/, brls::FontStash* /*stash*/) {}

void WaveBackground::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                          brls::Style* /*style*/, brls::FrameContext* /*ctx*/) {
    const auto& pal = theme::currentPalette();

    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);

    // Subtle vertical wash over the cleared background to add depth.
    NVGpaint wash = nvgLinearGradient(vg, fx, fy, fx, fy + h,
                                      col(pal.bg, 0), col(pal.waveA, 26));
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, w, h);
    nvgFillPaint(vg, wash);
    nvgFill(vg);

    if (!g_enabled)
        return;  // flat palette wash only

    // Blur the procedural sources in the same NanoVG frame. In album mode
    // the driver may not have room for a second framebuffer or flush.
    const float blur = static_cast<float>(theme::blurStrength());
    // Broad, low-contrast pools of theme colour behind the glass.
    for (int i=0; i<2; ++i) {
        const float cx = fx + w * (i ? .88f : .14f) + std::sin(phase_ * .28f) * 36;
        const float cy = fy + h * (i ? .61f : .24f);
        const auto& tint = i ? pal.waveB : pal.waveA;
        nvgBeginPath(vg);
        nvgRect(vg, fx, fy, w, h);
        nvgFillPaint(vg, nvgRadialGradient(vg, cx, cy, 5, h*(.42f + .024f*blur), col(tint,51), col(tint,0)));
        nvgFill(vg);
    }

    struct Layer {
        float amp;     // peak height in px
        float len;     // wavelength in px
        float speed;   // phase multiplier
        float yFrac;   // baseline as a fraction of height
        std::uint8_t alpha;
        const theme::Rgba& colour;
    };
    const Layer layers[3] = {
        {26.0f, 520.0f, 0.6f, 0.78f, 56, pal.waveA},
        {18.0f, 360.0f, 0.9f, 0.85f, 46, pal.waveB},
        {12.0f, 240.0f, 1.4f, 0.92f, 36, pal.glow},
    };

    for (const auto& L : layers) {
        const float baseY = fy + h * L.yFrac;
        // Convolve the moving edge with a small binomial kernel.
        // This keeps the text and controls sharp without touching GL state.
        constexpr float weights[] = {1.f/16, 4.f/16, 6.f/16, 4.f/16, 1.f/16};
        const int taps = blur > 0 ? 5 : 1;
        NVGpaint fill = nvgLinearGradient(vg, fx, baseY - L.amp, fx, fy + h,
                                          col(L.colour, L.alpha), col(L.colour, 0));
        nvgSave(vg);
        for (int i = 0; i < taps; ++i) {
            const float offset = (i-2) * blur * 2.4f;
            nvgGlobalAlpha(vg, taps == 1 ? 1.f : weights[i]);
            nvgBeginPath(vg);
            nvgMoveTo(vg, fx, fy + h);
            for (float px = 0.0f; px < w + 24.0f; px += 24.0f) {
                const float yy = baseY + offset + std::sin((px / L.len) * kTwoPi + phase_ * L.speed) * L.amp;
                nvgLineTo(vg, fx + px, yy);
            }
            nvgLineTo(vg, fx + w, fy + h);
            nvgClosePath(vg);
            nvgFillPaint(vg, fill);
            nvgFill(vg);
        }
        nvgRestore(vg);
    }

    // Drifting motes for a touch of life.
    for (int i = 0; i < 18; ++i) {
        const float mx = std::fmod(static_cast<float>(i) * 97.0f + phase_ * 9.0f, w);
        const float my = std::fmod(h * 0.18f + std::sin(phase_ * 0.5f + static_cast<float>(i)) * 36.0f +
                                       static_cast<float>(i) * 11.0f,
                                   h);
        nvgBeginPath(vg);
        const float radius = 1.6f + blur * 1.5f;
        nvgCircle(vg, fx + mx, fy + my, radius);
        nvgFillPaint(vg, nvgRadialGradient(vg, fx+mx, fy+my, .5f, radius,
                                            col(pal.glow, 60), col(pal.glow, 0)));
        nvgFill(vg);
    }
}

}  // namespace ryazhenka
