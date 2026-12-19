#include "ryazhenka_tab_frame.hpp"

#include <cstdlib>

namespace ryazhenka {

RyazhenkaTabFrame::RyazhenkaTabFrame()
    : brls::AppletFrame(false, true) {
    // Mirror brls::TabFrame's structure: a horizontal box with the sidebar on
    // the left and the active tab's pane on the right.
    this->sidebar = new brls::Sidebar();
    this->sidebar->setBackground(brls::ViewBackground::NONE);

    this->layoutBox = new brls::BoxLayout(brls::BoxLayoutOrientation::HORIZONTAL);
    this->layoutBox->addView(this->sidebar);

    this->setContentView(this->layoutBox);
    this->registerAction("", brls::Key::L, [this] { return this->stepTab(-1); }, true);
    this->registerAction("", brls::Key::R, [this] { return this->stepTab(1); }, true);
}

void RyazhenkaTabFrame::addTab(std::string label, brls::View* view) {
    brls::SidebarItem* item = this->sidebar->addItem(label, view);
    item->getFocusEvent()->subscribe([this](brls::View* v) {
        if (auto* si = dynamic_cast<brls::SidebarItem*>(v))
            this->switchToView(si->getAssociatedView());
    });

    // Show the first tab eagerly so the right pane isn't empty before any
    // sidebar item ever gets focus.
    if (!this->currentPane)
        this->switchToView(view);
}

void RyazhenkaTabFrame::addSeparator() {
    this->sidebar->addSeparator();
}

void RyazhenkaTabFrame::switchToView(brls::View* view) {
    if (this->currentPane == view)
        return;

    if (this->currentPane) {
        // removeView calls willDisappear. The sidebar owns the pane, so free
        // only the old BoxLayout index before addView assigns a fresh one.
        brls::menu_animation_ctx_tag tag = (uintptr_t)&this->currentPane->alpha;
        brls::menu_animation_kill_by_tag(&tag);
        this->layoutBox->removeView(1, false);
        std::free(this->currentPane->getParentUserData());
        this->currentPane->setParent(nullptr);
    }

    this->currentPane = view;
    if (view) {
        // addView() calls view->willAppear(true).
        this->layoutBox->addView(view, true, true);

        // Fade the new pane in over ~180 ms via View::alpha. Cheap (one
        // nvgGlobalAlpha applied inside View::frame()) and matches the
        // RyazhenkaCard focus-glow timing for a consistent feel.
        view->alpha = 0.0f;
        brls::menu_animation_ctx_tag tag = (uintptr_t)&view->alpha;
        brls::menu_animation_kill_by_tag(&tag);

        brls::menu_animation_ctx_entry_t entry;
        entry.easing_enum  = brls::EASING_OUT_QUAD;
        entry.tag          = tag;
        entry.duration     = 180.0f;
        entry.target_value = 1.0f;
        entry.subject      = &view->alpha;
        entry.cb           = [](void*) {};
        entry.tick         = [](void*) {};
        entry.userdata     = nullptr;
        brls::menu_animation_push(&entry);
    }
}

brls::View* RyazhenkaTabFrame::getDefaultFocus() {
    // Open on the tabs, even when the first pane contains actionable links.
    return this->sidebar->getDefaultFocus();
}

bool RyazhenkaTabFrame::stepTab(int direction) {
    const int count = static_cast<int>(this->sidebar->getViewsCount());
    int current = -1;
    for (int i = 0; i < count; ++i) {
        auto* item = dynamic_cast<brls::SidebarItem*>(this->sidebar->getChild(i));
        if (item && item->isActive()) {
            current = i;
            break;
        }
    }
    if (current < 0)
        return false;
    for (int step = 1; step < count; ++step) {
        const int index = (current + count + direction * step) % count;
        auto* item = dynamic_cast<brls::SidebarItem*>(this->sidebar->getChild(index));
        if (item && !item->isHidden() && item->getDefaultFocus()) {
            brls::Application::giveFocus(item);
            break;
        }
    }
    return true;
}

bool RyazhenkaTabFrame::onCancel() {
    // This is the app root. B from a pane returns to the selected tab, and
    // B on the sidebar must never pop back to the launch splash.
    if (!this->sidebar->isChildFocused()) {
        if (auto* item = this->sidebar->getDefaultFocus())
            brls::Application::giveFocus(item);
    }
    return true;
}

RyazhenkaTabFrame::~RyazhenkaTabFrame() {
    // Content view (layoutBox + sidebar) is owned by AppletFrame and freed by
    // its dtor; the current pane was inserted there too, so don't double-free.
    this->switchToView(nullptr);
}

}  // namespace ryazhenka
