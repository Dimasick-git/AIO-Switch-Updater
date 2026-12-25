#pragma once

#include "ryazhenka_catalog_data.hpp"

namespace ryazhenka::catalog {

// The first screen only reads local files.
Json loadNxLinks();
// Once a turn: when the catalogue on the card is old, a thread of its own fetches a newer one for the next time.
void pollRefresh();
// After download::shutdown(): waits for that thread.
void signalShutdown();

inline constexpr char kReleaseRepo[] = "THZoria/NX_Firmware";
// The answer about the releases, kept for the next time; when it is of no use, the last good one. Writes to the card: not for the interface.
Json releaseData(const Json& data);

} // namespace ryazhenka::catalog
