// source/ryz/unpacked.hpp: the note about the unpacked firmware is only good for the very files it was written about.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include "unpacked.hpp"

#include <vector>

int main()
{
    int bad = 0;
    const auto must = [&](bool ok, const char* what) { if (!ok) { ++bad; std::printf("BAD  %s\n", what); } };
    const auto of = [](const std::vector<std::string>& v) { unpacked::Names n; for (auto& s : v) n.Add(s); return n; };
    const std::string a = "0a1b2c3d4e5f60718293a4b5c6d7e8f9.nca", b = "00112233445566778899aabbccddeeff.nca", c = "ffeeddccbbaa99887766554433221100.cnmt.nca";

    const auto was = of({ a, b, c });
    const std::string note = unpacked::Note("23.6.0", was);
    must(was.count == 3 && unpacked::Tag(note, was) == "23.6.0", "the files it was written about");
    must(unpacked::Tag(note, of({ c, a, b })) == "23.6.0", "the card gives them in another order");
    must(unpacked::Tag(note, of({ a, b, c, "desktop.ini", ".nca", "readme.txt" })) == "23.6.0", "what is not a part of a firmware does not count");
    must(unpacked::Tag(note, of({ a, b })).empty(), "one is missing");
    must(unpacked::Tag(note, of({ a, b, "ffeeddccbbaa99887766554433221101.cnmt.nca" })).empty(), "as many, but one is of another firmware");
    must(unpacked::Tag(note, of({})).empty(), "the folder is empty");
    must(unpacked::Tag("23.0.1", was).empty() && unpacked::Tag("", was).empty() && unpacked::Tag("23.0.1 3", was).empty(), "a note without the sum names nothing");
    must(unpacked::Tag(unpacked::Note(std::string(80, 'x'), was), was) == std::string(24, 'x'), "a name that is too long");
    must(!unpacked::Tag(note + "more\n", was).empty(), "a line more does not matter");

    std::puts(bad ? "unpacked: wrong" : "unpacked OK");
    return bad;
}
