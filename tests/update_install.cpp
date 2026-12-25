#include "ryazhenka_update.hpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
    using namespace ryazhenka::update;
    namespace fs = std::filesystem;
    if (argc != 2) { std::cout << "usage: update_install <a built .nro>" << std::endl; return 2; }
    assert(newer("v1.25.10", "1.25.3"));
    assert(!newer("1.25.2", "1.25.3") && !newer("v1.25.3", "1.25.3"));
    assert(!newer("1.26.invalid", "1.25.3"));
    assert(validEntry("a") && validEntry("switch/a/") && validEntry("atmosphere/package3"));
    for (auto bad : {"", "/", "a//b", "a/./b", "a/../b", "sdmc:/test", "a\\b"}) assert(!validEntry(bad));
    auto dir = fs::temp_directory_path() / "aio-update-install-test";
    fs::remove_all(dir);           // of a run that broke off
    assert(fs::create_directory(dir));
    auto dest = (dir / "test.nro").string(), src = dest + ".new";
    std::ofstream(dest) << "old";
    std::ofstream(src) << std::string(1024, 'x');
    assert(!installNro(src, dest, 1024) && fs::file_size(dest) == 3);
    assert(nroVersion(dest).empty() && nroVersion(src).empty() && nroVersion((dir / "none").string()).empty());
    fs::copy_file(argv[1], src, fs::copy_options::overwrite_existing);
    assert(newer(nroVersion(src), "1.25.9"));      // the version as the console reads it: newer() takes no other than three numbers
    auto size = fs::file_size(src);
    assert(!installNro(src, dest, size+1) && fs::file_size(dest) == 3);
    std::ofstream(dest+".aio-prev") << "backup";
    assert(!installNro(src, dest, size) && fs::file_size(dest) == 3);
    fs::remove(dest+".aio-prev");
    assert(installNro(src, dest, size) && fs::file_size(dest) == size && !fs::exists(src));
    assert(!stageHelper(src, dest) && fs::file_size(dest) == size);
    std::ofstream(src) << "helper";
    assert(stageHelper(src, dest));
    assert(fs::file_size(dest) == 6 && fs::file_size(dest+".aio") == size);
    assert(!stageHelper(src, dest) && fs::file_size(dest+".aio") == size);
    unstageHelper(src, dest);
    assert(fs::file_size(dest) == size && !fs::exists(dest+".aio"));
    unstageHelper(src, dest);
    assert(fs::file_size(dest) == size);
    assert(stageHelper(src, dest));
    std::ofstream(dest) << "a newer payload";
    unstageHelper(src, dest);
    assert(fs::file_size(dest) == 15 && !fs::exists(dest+".aio"));
    fs::remove(src);
    fs::remove(dest);
    fs::remove(dir);
    std::cout << "update install OK" << std::endl;
}
