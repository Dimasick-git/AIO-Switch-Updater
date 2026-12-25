#pragma once
// A value that takes its time to get — an answer from the network, a large file. It is made in a thread of its own, and the interface
// asks for it once a turn and is never held up.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include <atomic>
#include <functional>
#include <memory>
#include <system_error>
#include <thread>
#include <utility>

namespace ryazhenka {

template <class T> class Later {
    struct Work {
        std::atomic<bool> over{false};
        T value{};
        std::thread thread;
        ~Work() { if (thread.joinable()) thread.join(); }
    };
    std::unique_ptr<Work> work;

public:
    // Being made just now. To ask again meanwhile would hold the caller up: see start.
    bool busy() const { return work && !work->over; }
    // What was asked for before is waited for and dropped. An exception leaves the value empty.
    void start(std::function<T()> make)
    {
        work.reset();
        work = std::make_unique<Work>();
        auto run = [w = work.get(), make = std::move(make)] {
            try { w->value = make(); } catch (...) {}
            w->over = true;
        };
        try { work->thread = std::thread(run); }
        catch (const std::system_error&) { run(); }    // no thread to be had: then at once
    }
    // true — it is here; it is given only once.
    bool take(T& to)
    {
        if (!work || !work->over) return false;
        to = std::move(work->value);
        work.reset();
        return true;
    }
    // Until the thread has ended: before what it works with is closed.
    void stop() { work.reset(); }
};

}  // namespace ryazhenka
