// include/ryazhenka_later.hpp: what is made in a thread comes once, the newest question counts, and nobody is held up.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include "ryazhenka_later.hpp"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace std::chrono_literals;

int main()
{
    int bad = 0;
    const auto must = [&](bool ok, const char* what) { if (!ok) { ++bad; std::printf("BAD  %s\n", what); } };
    ryazhenka::Later<std::vector<int>> later;
    std::vector<int> got{9};
    must(!later.busy() && !later.take(got) && got.size() == 1, "nothing was asked for");

    std::atomic<bool> go{false};
    later.start([&] { while (!go) std::this_thread::sleep_for(1ms); return std::vector<int>{1, 2, 3}; });
    must(later.busy() && !later.take(got), "it is being made, and the caller goes on");
    go = true;
    while (!later.take(got)) std::this_thread::sleep_for(1ms);
    must(got.size() == 3 && !later.busy() && !later.take(got), "it is given once");

    later.start([]() -> std::vector<int> { throw std::string("no answer"); });
    while (!later.take(got)) std::this_thread::sleep_for(1ms);
    must(got.empty(), "an exception leaves it empty");

    std::atomic<bool> ended{false};
    later.start([&] { std::this_thread::sleep_for(20ms); ended = true; return std::vector<int>{4}; });
    later.stop();
    must(ended && !later.busy() && !later.take(got), "stop waits for the thread and drops the value");

    later.start([] { std::this_thread::sleep_for(20ms); return std::vector<int>{5}; });
    later.start([] { return std::vector<int>{6}; });
    while (!later.take(got)) std::this_thread::sleep_for(1ms);
    must(got == std::vector<int>{6}, "the last question counts");

    ended = false;
    { ryazhenka::Later<bool> left; left.start([&] { std::this_thread::sleep_for(20ms); ended = true; return true; }); }
    must(ended, "the end of the object waits for the thread");

    std::puts(bad ? "later: BAD" : "later: ok");
    return bad;
}
