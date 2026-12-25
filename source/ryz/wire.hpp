/*
 * Ryazhenka Updater — a large file over HTTPS, from any place of it: where rel_load.hpp takes its bytes on the console.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <mutex>
#include <string>
#include "rel_load.hpp"

namespace rel {

void Common(void *curl, const std::string &url);              ///< what every request of the program has: only https, no endless waiting

/* one for every thread that downloads */
class Wire {
    std::mutex mx;
    u32 dns = 0;                              /* the address is looked up inside curl_multi_perform: it can only be broken off from outside */
public:
    Reply Serve(const std::string &url, u64 from, const Sink &sink, const Halt &stop);
    void Break();                             ///< from another thread, when stop() is true already
};

}
