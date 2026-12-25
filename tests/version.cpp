// The version of Ryazhenka is found in package3, and no damaged file breaks the search. Files named on the command line are read
// too: version <package3> <expected, - — none> …
#include "ryazhenka_version.hpp"

#include <cstdio>
#include <iostream>
#include <random>

using Bytes = std::vector<std::uint8_t>;
static int g_bad = 0, g_all = 0;
static void must(bool ok, const std::string& what) { ++g_all; if (!ok) { ++g_bad; std::cout << "BAD  " << what << "\n"; } }

static std::string of(const Bytes& file, int* reads = nullptr)
{
    return ryazhenka::version::of([&](std::uint64_t at, void* to, std::size_t size) {
        if (reads) ++*reads;
        if (at > file.size() || size > file.size() - at) return false;
        std::memcpy(to, file.data() + at, size);
        return true;
    });
}
static void put(Bytes& to, std::size_t at, std::uint32_t v) { std::memcpy(&to[at], &v, 4); }

// Packed as the system does it, with copies of what has already been there where they are long enough
static Bytes pack(const Bytes& d)
{
    Bytes back;    // the packed bytes from the last one to the first one
    std::size_t out = d.size();
    while (out) {
        const std::size_t control = back.size();
        back.push_back(0);
        for (int bit = 7; bit >= 0 && out; --bit) {
            std::size_t best = 0, away = 0;
            for (std::size_t off = 3; off < 0x1002 && out + off <= d.size(); ++off) {
                std::size_t n = 0;
                while (n < 18 && n < off && n < out && out + off - 1 - n < d.size() && d[out - 1 - n] == d[out - 1 - n + off]) ++n;
                if (n > best) { best = n; away = off; }
            }
            if (best >= 3) {
                const std::size_t pair = (best - 3) << 12 | (away - 3);
                back.push_back(static_cast<std::uint8_t>(pair >> 8)); back.push_back(static_cast<std::uint8_t>(pair));
                back[control] |= static_cast<std::uint8_t>(1 << bit);
                out -= best;
            } else back.push_back(d[--out]);
        }
    }
    Bytes r(back.rbegin(), back.rend());
    const std::uint32_t packed = static_cast<std::uint32_t>(r.size() + 12);
    r.resize(r.size() + 12);
    put(r, r.size() - 12, packed); put(r, r.size() - 8, 12); put(r, r.size() - 4, static_cast<std::uint32_t>(d.size()) > packed ? static_cast<std::uint32_t>(d.size()) - packed : 0);
    return r;
}

// A package3 with two KIPs, the second of them is ams.mitm with these constants
static Bytes forge(const std::string& text, bool packed, const char* name = "ams_mitm")
{
    Bytes plain(3000, 0);
    for (std::size_t i = 0; i < plain.size(); ++i) plain[i] = static_cast<std::uint8_t>("atmosphere settings "[i % 20]);
    std::memcpy(&plain[1200], text.c_str(), text.size() + 1);
    const Bytes data = packed ? pack(plain) : plain;
    Bytes f(0x9000, 0xEE);
    std::fill(f.begin(), f.begin() + 0x400, std::uint8_t{0});
    put(f, 4, 0x20);
    std::memcpy(&f[0x20], "FSS0", 4); put(f, 0x2C, 0x40); put(f, 0x30, 3);
    const auto item = [&](int i, std::uint32_t at, std::uint8_t type, const char* n) { put(f, 0x40 + i * 0x20, at); f[0x48 + i * 0x20] = type; std::strncpy(reinterpret_cast<char*>(&f[0x50 + i * 0x20]), n, 16); };
    item(0, 0x500, 1, "exosphere"); item(1, 0x600, 6, "Loader"); item(2, 0x4000, 6, name);
    std::memcpy(&f[0x4000], "KIP1ams.mitm", 12);
    f[0x401F] = packed ? 0x7F : 0;
    put(f, 0x4028, 0x700); put(f, 0x4034, static_cast<std::uint32_t>(plain.size())); put(f, 0x4038, static_cast<std::uint32_t>(data.size()));
    std::copy(data.begin(), data.end(), f.begin() + 0x4100 + 0x700);
    return f;
}

int main(int argc, char** argv)
{
    for (bool packed : {false, true}) {
        const std::string how = packed ? " (packed)" : " (plain)";
        int reads = 0;
        must(of(forge("%s|RYZ v8.1.5|%c", packed), &reads) == "v8.1.5" && reads == 3, "the version" + how);
        must(of(forge("%s|RYZ v10.20.30|%c", packed)) == "v10.20.30", "a long version" + how);
        must(of(forge("%s|AMS 1.12.3|%c", packed)).empty(), "Atmosphère of somebody else" + how);
        must(of(forge("%s|RYZ vNext|%c", packed)).empty(), "no number" + how);
        must(of(forge("%s|RYZ v8.1.5|%c", packed, "ams_other")).empty(), "no ams.mitm" + how);
    }
    must(of({}).empty() && of(Bytes(100, 1)).empty() && of(Bytes(1 << 16, 0)).empty() && of(Bytes(1 << 16, 0xFF)).empty(), "not a package3");

    // damage: cut anywhere, bytes changed anywhere. Whatever comes out, nothing is read or written outside
    const Bytes good = forge("%s|RYZ v8.1.5|%c", true);
    for (std::size_t n = 0; n < good.size(); n += 37) of(Bytes(good.begin(), good.begin() + static_cast<long>(n)));
    std::mt19937 dice(8);
    for (int round = 0; round < 60000; ++round) {
        Bytes f = good;
        const bool body = round % 3 != 0;
        for (int k = 1 + static_cast<int>(dice() % 6); k; --k) f[body ? 0x4800 + dice() % 0x700 : dice() % 0x400] = static_cast<std::uint8_t>(dice());
        const std::string s = of(f);
        must(s.empty() || (s[0] == 'v' && s.size() <= 16), "damaged: " + s);
    }
    for (int round = 0; round < 20000; ++round) {      // the numbers at the end of the packed data, on which everything hangs
        Bytes f = good;
        const std::size_t end = 0x4800 + ryazhenka::version::detail::word(&f[0x4038]);
        put(f, end - 12 + dice() % 3 * 4, dice() >> dice() % 32);
        of(f);
    }

    for (int i = 1; i + 1 < argc; i += 2) {
        std::string want = argv[i + 1], got;
        if (want == "-") want.clear();
        if (std::FILE* f = std::fopen(argv[i], "rb")) {
            got = ryazhenka::version::of([f](std::uint64_t at, void* to, std::size_t size) { return !std::fseek(f, static_cast<long>(at), SEEK_SET) && std::fread(to, 1, size, f) == size; });
            std::fclose(f);
        }
        must(got == want, std::string(argv[i]) + ": «" + got + "» instead of «" + want + "»");
    }
    std::cout << (g_bad ? "" : "OK  ") << g_all - g_bad << " of " << g_all << "\n";
    return g_bad != 0;
}
