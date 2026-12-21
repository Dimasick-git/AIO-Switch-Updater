#include "ryazhenka_kip.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace ryazhenka::kip;
Bytes load(const char* path) {
    std::ifstream f(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}
int main(int argc, char** argv) {
    Bytes installed(20000, 0), current(13392, 0), factory(13392, 0);
    std::memcpy(installed.data(), "KIP1Loader", 10);
    std::memcpy(current.data(), "CUST\x24\0\0\0", 8);
    factory = current;
    current[12] = 1;
    Bytes incoming = installed;
    std::copy(current.begin(), current.end(), installed.begin() + 512);
    std::copy(factory.begin(), factory.end(), incoming.begin() + 512);
    if (argc == 5) {
        installed = load(argv[1]); incoming = load(argv[2]);
        current = load(argv[3]); factory = load(argv[4]);
    }
    assert(sameLoader(installed, incoming, current, factory));
    assert(!sameLoader(installed, incoming, {}, factory));
    assert(!sameLoader(installed, incoming, current, {}));
    assert(!sameLoader(installed, incoming, factory, current));
    incoming.back() ^= 1;
    assert(!sameLoader(installed, incoming, current, factory));
    incoming.back() ^= 1;
    incoming[12] ^= 1;
    assert(!sameLoader(installed, incoming, current, factory));
    incoming.pop_back();
    assert(!sameLoader(installed, incoming, current, factory));
}
