#pragma once
#include <algorithm>
#include <cstring>
#include <vector>

namespace ryazhenka::kip {
using Bytes = std::vector<unsigned char>;

// Only the known rev. 36 format. Any unrecognized layout takes the normal update path.
inline bool sameLoader(const Bytes& installed, const Bytes& incoming, const Bytes& current, const Bytes& factory)
{
    constexpr size_t tableSize = 13392;
    if (current.size() != tableSize || factory.size() != tableSize ||
        installed.size() != incoming.size() || installed.size() < tableSize + 0x100 ||
        std::memcmp(installed.data(), "KIP1Loader", 10) ||
        std::memcmp(current.data(), "CUST\x24\0\0\0", 8) ||
        std::memcmp(factory.data(), current.data(), 8)) return false;
    auto it = std::search(installed.begin() + 0x100, installed.end(), current.begin(), current.end());
    if (it == installed.end()) return false;
    const auto pos = it - installed.begin();
    return std::equal(installed.begin(), it, incoming.begin()) &&
           std::equal(factory.begin(), factory.end(), incoming.begin() + pos) &&
           std::equal(it + tableSize, installed.end(), incoming.begin() + pos + tableSize);
}
}
