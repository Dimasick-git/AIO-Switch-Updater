#pragma once
// Which Ryazhenka is on the card. Atmosphère tells its version («23.6.0|RYZ v8.1.5|E») to the HOME menu and to nobody else, every
// other program hears only «23.6.0». So it is read from where Atmosphère itself has it: the constants of ams.mitm inside
// atmosphere/package3 — three small reads, 8 KB together. The file stays as it is while the console runs, a newer one waits beside.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace ryazhenka::version {

using Read = std::function<bool(std::uint64_t at, void* to, std::size_t size)>;    // false — there are not so many bytes there

namespace detail {

using Bytes = std::vector<std::uint8_t>;
inline constexpr std::size_t kLimit = 1 << 20;    // the constants take 12 KB, more than this is not them

inline std::uint32_t word(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, sizeof v); return v; }

// A section of a KIP is packed backwards: the end of it tells how. Empty — the data is damaged
inline Bytes unpack(Bytes d)
{
    if (d.size() < 12) return {};
    const std::size_t end = d.size(), packed = word(&d[end - 12]), tail = word(&d[end - 8]), more = word(&d[end - 4]);
    if (packed > end || tail > packed || more > kLimit) return {};
    d.resize(end + more);
    const std::size_t base = end - packed, total = packed + more;
    std::size_t in = packed - tail, out = total;
    while (out) {
        if (!in) return {};
        std::uint8_t control = d[base + --in];
        for (int bit = 0; bit < 8 && out; ++bit, control <<= 1) {
            if (!(control & 0x80)) {
                if (!in) return {};
                --in; --out;
                d[base + out] = d[base + in];
                continue;
            }
            if (in < 2) return {};
            in -= 2;
            const std::size_t pair = d[base + in] | d[base + in + 1] << 8, back = (pair & 0xFFF) + 3, n = std::min((pair >> 12) + 3, out);
            out -= n;
            if (out + n + back > total) return {};
            for (std::size_t i = 0; i < n; ++i) d[base + out + i] = d[base + out + i + back];
        }
    }
    return d;
}

}  // namespace detail

// «v8.1.5»; empty — another Atmosphère, no file or a damaged one
inline std::string of(const Read& read)
{
    using namespace detail;
    std::uint8_t head[0x400], kip[0x100];
    if (!read(0, head, sizeof head)) return "";
    const std::size_t meta = word(head + 4);
    if (meta > sizeof head - 0x20 || std::memcmp(head + meta, "FSS0", 4)) return "";
    const std::size_t table = word(head + meta + 0xC), count = word(head + meta + 0x10);
    for (std::size_t i = 0; i < count && table <= sizeof head && table + (i + 1) * 0x20 <= sizeof head; ++i) {
        const std::uint8_t* const item = head + table + i * 0x20;
        if (item[8] != 6 || std::memcmp(item + 0x10, "ams_mitm", 9)) continue;
        const std::uint64_t at = word(item);
        if (!read(at, kip, sizeof kip) || std::memcmp(kip, "KIP1", 4)) return "";
        const std::size_t code = word(kip + 0x28), size = word(kip + 0x38);
        if (!size || size > kLimit) return "";
        Bytes data(size);
        if (!read(at + sizeof kip + code, data.data(), size)) return "";
        if (kip[0x1F] & 2) data = unpack(std::move(data));
        static constexpr char kMark[] = "RYZ v";
        auto it = std::search(data.begin(), data.end(), kMark, kMark + 5);
        if (it == data.end()) return "";
        std::string tag = "v";
        for (it += 5; it != data.end() && tag.size() < 16 && ((*it >= '0' && *it <= '9') || *it == '.'); ++it) tag += static_cast<char>(*it);
        return tag.size() > 1 ? tag : "";
    }
    return "";
}

}  // namespace ryazhenka::version
