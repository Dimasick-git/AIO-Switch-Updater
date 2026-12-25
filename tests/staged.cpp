// The two files that wait for the restart: only what the last installation has left may be put in place.
#include "ryazhenka_staged.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
namespace st = ryazhenka::staged;

static int g_bad = 0;
static void must(bool ok, const char* what) { if (!ok) { ++g_bad; std::cout << "BAD  " << what << "\n"; } }

int main()
{
    const fs::path dir = fs::temp_directory_path() / "aio-staged-test";
    fs::remove_all(dir);
    fs::create_directories(dir / "atmosphere");
    const std::string root = dir.generic_string() + "/";
    const std::string pkg = root + "atmosphere/package3", rom = root + "atmosphere/stratosphere.romfs", mark = root + st::kNote;
    auto put = [](const std::string& path, const char* text) { std::ofstream(path, std::ios::binary) << text; };
    auto has = [](const std::string& path) { return fs::exists(path); };
    auto helper = [](const std::string& path) { fs::rename(path + ".aio", path); };

    must(!st::waiting(root), "an empty card waits for nothing");
    put(pkg, "old p"); put(rom, "old r");
    must(!st::waiting(root), "no files wait");

    put(pkg + ".aio", "older p"); put(rom + ".aio", "older r");
    must(!st::waiting(root), "files an older version of the program has left are not offered");
    st::dropStale(root);
    must(!has(pkg + ".aio") && !has(rom + ".aio") && has(pkg) && has(rom), "they are removed before the restart");

    put(pkg + ".aio", "new p"); put(rom + ".aio", "new r");
    must(st::note(root) && has(mark), "the installation leaves a note");
    must(st::waiting(root), "after an installation the restart is offered");
    st::dropStale(root);
    must(has(pkg + ".aio") && has(rom + ".aio"), "what waits is not removed");

    helper(pkg);
    must(st::waiting(root), "the helper was cut off after the first file: the second one still waits");
    helper(rom);
    must(!st::waiting(root), "both are in place: nothing waits");

    put(pkg + ".aio", "newer p"); put(rom + ".aio", "newer r");
    must(!st::waiting(root), "the note of the installation before does not count");
    must(st::note(root) && st::waiting(root), "the next installation");
    put(pkg, "by hand"); put(rom, "by hand too");
    must(!st::waiting(root), "the card was filled by hand since: nothing is offered");
    st::dropStale(root);
    must(!has(pkg + ".aio") && !has(rom + ".aio"), "and the helper does not find it");

    put(pkg + ".aio", "x p"); put(rom + ".aio", "x r");
    st::note(root);
    put(rom, "only this one by hand");
    must(st::waiting(root), "one of the two still fits");
    st::dropStale(root);
    must(has(pkg + ".aio") && !has(rom + ".aio"), "only the other one is dropped");
    helper(pkg);

    put(pkg + ".aio", "x p"); put(rom + ".aio", "y r");
    must(st::note(root) && !has(pkg + ".aio") && has(rom + ".aio") && st::waiting(root), "the same file as in use does not wait");
    helper(rom);
    put(pkg + ".aio", "x p"); put(rom + ".aio", "y r");
    must(st::note(root) && !st::waiting(root) && !has(mark) && !has(pkg + ".aio"), "the same version once more: nothing waits, no note");

    fs::remove(pkg);
    put(pkg + ".aio", "first p");
    must(st::note(root) && st::waiting(root), "a card without the firmware");
    put(pkg + ".aio", "other p");
    must(!st::waiting(root), "the waiting file itself was changed");

    fs::remove_all(dir);
    std::cout << (g_bad ? "staged FAILED\n" : "staged OK\n");
    return g_bad ? EXIT_FAILURE : EXIT_SUCCESS;
}
