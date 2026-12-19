#pragma once

/**
 * @file ryazhenka_touch.hpp
 * @brief Hit-test visible controls on the active Borealis page.
 * @author Dimasick-git
 *
 * A tap must start and end over the same control. A vertical drag moves
 * focus through a scrollable list without activating the selected item.
 */

namespace ryazhenka::touch {

/// Initialises the touch screen polling (libnx hid backend, applet-mode
/// safe — silently no-ops on non-Switch / failed init).
void init();

/// Per-frame tick — call from a hot path that runs every frame. We hang
/// off WaveBackground::preFrame to keep it next to the other tickers.
void tick();

/// Runtime toggle. Persisted by the caller. Default ON.
void setEnabled(bool enabled);
bool isEnabled();

}  // namespace ryazhenka::touch
