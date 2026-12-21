#include "ryazhenka_haptics.hpp"
#include "ryazhenka_touch.hpp"

#include <atomic>
#include <cstdlib>
#include <borealis.hpp>

#ifdef __SWITCH__
#include <switch.h>
#endif

#include "constants.hpp"
#include "fs.hpp"
#include "ryazhenka_logger.hpp"

namespace ryazhenka::touch {

namespace {

std::atomic<bool> g_enabled{true};

#ifdef __SWITCH__

using App = brls::Application;
using View = brls::View;

bool g_inited = false;
bool g_waitForRelease = true;

struct Point {
    int x, y;
};

struct Hit {
    View* control = nullptr;
    brls::ScrollView* list = nullptr;
};

struct Gesture {
    bool down = false;
    bool dragged = false;
    unsigned finger = 0;
    Point start{}, last{};
    int scrollY = 0;
    View* focus = nullptr;
    Hit hit{};
};

Gesture gesture;

bool contains(View* view, Point p) {
    if (!view || view->isHidden() || view->getAlpha() < 0.95f)
        return false;
    const int x = p.x - view->getX(), y = p.y - view->getY();
    return x >= 0 && y >= 0 && static_cast<unsigned>(x) < view->getWidth()
        && static_cast<unsigned>(y) < view->getHeight();
}

bool acceptsTap(View* view) {
    if (auto* button = dynamic_cast<brls::Button*>(view))
        if (button->getState() == brls::ButtonState::DISABLED)
            return false;
    for (const auto& action : view->getActions())
        if (action.key == brls::Key::A && action.available)
            return view->getDefaultFocus() == view;
    return false;
}

// Bounds are absolute in this Borealis version. Clip at each scroll viewport
// before looking at its translated children: offscreen rows are never targets.
Hit hitTree(View* view, Point p) {
    if (!contains(view, p))
        return {};
    if (auto* scroll = dynamic_cast<brls::ScrollView*>(view)) {
        Hit result = hitTree(scroll->getContentView(), p);
        if (!result.list)
            result.list = scroll;
        return result;
    }
    if (auto* box = dynamic_cast<brls::BoxLayout*>(view)) {
        for (size_t i = box->getViewsCount(); i > 0; --i) {
            Hit result = hitTree(box->getChild(i - 1), p);
            if (result.control || result.list)
                return result;
        }
        return {};
    }
    return {acceptsTap(view) ? view : nullptr, nullptr};
}

Hit hitAt(View* focus, Point p) {
    if (!focus)
        return {};
    // Walk only the active page. Behind a modal, neither the sidebar nor
    // the stale focus saved by Borealis should receive a touch.
    View* tree = focus;
    for (View* parent = focus->getParent(); parent; parent = parent->getParent()) {
        if (parent->isHidden() || parent->getAlpha() < 0.95f)
            return {};
        if (dynamic_cast<brls::BoxLayout*>(parent) || dynamic_cast<brls::ScrollView*>(parent))
            tree = parent;
    }
    Hit result = hitTree(tree, p);
    // DialoguePage owns a pair of buttons directly, outside a BoxLayout.
    if (!result.control && tree == focus && dynamic_cast<brls::Button*>(focus) && focus->hasParent()) {
        auto* parent = focus->getParent();
        for (auto dir : {brls::FocusDirection::LEFT, brls::FocusDirection::RIGHT}) {
            View* next = parent->getNextFocus(dir, focus);
            if (next && next->getParent() == parent && dynamic_cast<brls::Button*>(next) &&
                contains(next, p) && acceptsTap(next))
                return {next, nullptr};
        }
    }
    return result;
}

void release(const Gesture& tap) {
    View* focus = App::getCurrentFocus();
    if (tap.dragged || !tap.hit.control || focus != tap.focus)
        return;
    auto* target = hitAt(focus, tap.last).control;
    if (target != tap.hit.control)
        return;
    // Tap a tab to show its pane. Only an explicit tap on a content row can
    // activate the row, including the first time the pane gains focus.
    bool tab = dynamic_cast<brls::SidebarItem*>(target) != nullptr;
    App::giveFocus(target);
    if (!tab && App::getCurrentFocus() == target)
        App::onGamepadButtonPressed(GLFW_GAMEPAD_BUTTON_A, false);
}

void drag(Point p) {
    const int dx = p.x - gesture.start.x;
    const int dy = p.y - gesture.start.y;
    constexpr int slop = 18;
    if (dx * dx + dy * dy > slop * slop)
        gesture.dragged = true; // sticky, even if the finger returns to its origin
    if (!gesture.hit.list || !gesture.dragged || std::abs(dx) >= std::abs(dy))
        return;
    constexpr int step = 52;
    const int delta = gesture.scrollY - p.y;
    if (std::abs(delta) < step)
        return;

    auto* focus = App::getCurrentFocus();
    auto* list = hitAt(focus, gesture.start).list;
    if (list != gesture.hit.list || !list->getContentView())
        return;
    gesture.scrollY += delta > 0 ? -step : step;
    auto* content = list->getContentView();
    // First movement from the sidebar enters the list. Keep every subsequent
    // movement inside the same viewport and let ScrollView animate normally.
    View* next = nullptr;
    if (focus->getParent() == content)
        next = content->getNextFocus(delta > 0 ? brls::FocusDirection::DOWN : brls::FocusDirection::UP, focus);
    else
        next = list->getDefaultFocus();
    if (next) {
        App::giveFocus(next);
        gesture.focus = App::getCurrentFocus();
    }
}

void sample(const HidTouchScreenState& state) {
    if (state.count == 0) {
        Gesture completed = gesture;
        gesture = {};
        g_waitForRelease = false;
        if (completed.down)
            release(completed);
        return;
    }
    if (g_waitForRelease)
        return;

    const auto& t = state.touches[0];
    View* focus = App::getCurrentFocus();
    const unsigned w = App::contentWidth, h = App::contentHeight;
    if (!focus || !w || !h || state.count != 1 || t.x >= 1280 || t.y >= 720 ||
        (gesture.down && (gesture.finger != t.finger_id || gesture.focus != focus))) {
        gesture = {};
        g_waitForRelease = true;
        return;
    }

    Point p{static_cast<int>(t.x * w / 1280), static_cast<int>(t.y * h / 720)};
    if (!gesture.down) {
        gesture.down = true;
        gesture.finger = t.finger_id;
        gesture.start = p;
        gesture.scrollY = p.y;
        gesture.focus = focus;
        gesture.hit = hitAt(focus, p);
    } else {
        drag(p);
    }
    gesture.last = p;
}

#endif  // __SWITCH__

}  // namespace

void init() {
    try {
        nlohmann::ordered_json cfg = fs::parseJsonFile(CONFIG_FILE);
        if (cfg.is_object() && cfg.contains("ryazhenka_touch_enabled") &&
            cfg["ryazhenka_touch_enabled"].is_boolean())
            g_enabled.store(cfg["ryazhenka_touch_enabled"].get<bool>());
    } catch (...) { /* keep default */ }

#ifdef __SWITCH__
    // GLFW configures its own input. Explicitly activate libnx's touch feed.
    hidInitializeTouchScreen();
    g_inited = true;
    log::info(std::string("touch: ready enabled=") + (g_enabled.load() ? "yes" : "no"));
#else
    log::info("touch: stub (non-switch build)");
#endif
}

void tick() {
    if (!g_enabled.load())
        return;
#ifdef __SWITCH__
    if (!g_inited)
        return;

    HidTouchScreenState state{};
    if (!hidGetTouchScreenStates(&state, 1))
        return;

    haptics::setTouchInput(true);
    sample(state);
    haptics::setTouchInput(false);
#endif
}

void setEnabled(bool enabled) {
    if (g_enabled.exchange(enabled) == enabled)
        return;
#ifdef __SWITCH__
    gesture = {};
    g_waitForRelease = true;
#endif
}
bool isEnabled() { return g_enabled.load(); }

}  // namespace ryazhenka::touch
