// source/ryz/rel_load.hpp: a large archive that comes in pieces. The server here is our own: it breaks off, knows no ranges, refuses, gives another
// file; the program is closed in the middle. What is on the card goes on from the same place, and only a whole file gets its name.
// Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
#include "rel_load.hpp"

#include <cstdio>
#include <filesystem>

using namespace rel;
namespace fs = std::filesystem;

static int bad = 0;
static void must(bool ok, const char* what) { if (!ok) { ++bad; std::printf("BAD  %s\n", what); } }

static const std::string FILE_ = (fs::temp_directory_path() / "aio-load-test.zip").string(), PART = FILE_ + ".part";
static std::vector<u8> card(const std::string& p)
{
    std::vector<u8> v;
    if (FILE* f = std::fopen(p.c_str(), "rb")) { u8 b[4096]; std::size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + n); std::fclose(f); }
    return v;
}
static void clean() { load::Remove(FILE_); load::Remove(PART); }

struct Server {
    std::vector<u8> file;
    bool ranges = true;
    int code = 0;                         // answers so, whatever is asked
    u64 cut = 0;                          // breaks off after so many bytes
    std::vector<u64> asked;               // from where, every time
    Reply operator()(u64 from, const Sink& sink)
    {
        asked.push_back(from);
        Reply r;
        const u8 page[16] = {};
        if (code) { r.code = code; r.whole = true; sink(r, page, sizeof page); return r; }
        u64 at = r.from = ranges ? from : 0, sent = 0;
        r.code = r.from ? 206 : 200;
        while (at < file.size()) {
            const auto n = std::min<u64>(37 * 1024, file.size() - at);
            if (cut && sent + n > cut) return r;
            g_ns += 4000000;              // 9 MB a second
            if (!sink(r, file.data() + at, n)) return r;
            at += n; sent += n;
        }
        r.whole = true;
        return r;
    }
};
static std::string sum(const std::vector<u8>& v) { Sha256 s; s.Add(v.data(), v.size()); return s.Hex(); }

struct Run { Outcome out; u64 last = 0; int waits = 0; };
static Run run(Server& s, const std::string& sha, u64 closeAt = ~0ull)
{
    Run r;
    r.out = Download([&](u64 from, const Sink& k) { return s(from, k); }, FILE_, s.file.size(), sha, [&] { return r.last >= closeAt; }, [&](u64 n) { r.last = n; },
                     [&](int) { ++r.waits; return true; });
    return r;
}

int main()
{
    Server s;
    for (u32 i = 0, x = 7; i < 5 * 1024 * 1024 + 123; ++i) { x = x * 1664525u + 1013904223u; s.file.push_back(static_cast<u8>(x >> 24)); }
    const std::string sha = sum(s.file);
    clean();
    // an empty message and "abc", as the standard has them
    must(sum({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" && sum({'a', 'b', 'c'}) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "the sum itself");

    // the firmware of an old release: GitHub knows no sum, the size is all there is
    for (const std::string& known : {sha, std::string()}) {
        const Run r = run(s, known);
        must(r.out.got == Got::Ok && card(FILE_) == s.file && !fs::exists(PART), "it is there");
        clean();
    }
    must(run(s, "abc").out.got == Got::Bad, "half a sum is none");

    // the program is closed in the middle, twice, and opened again
    for (const std::string& known : {sha, std::string()}) {
        s.asked.clear();
        must(run(s, known, 1 << 20).out.got == Got::Stopped, "closed");
        const u64 first = fs::file_size(PART);
        must(first >= 1 << 20 && first < s.file.size() && !fs::exists(FILE_), "what has come stays, without the name");
        must(run(s, known, 3 << 20).out.got == Got::Stopped, "closed again");
        const u64 second = fs::file_size(PART);
        must(run(s, known).out.got == Got::Ok && card(FILE_) == s.file, "whole at last");
        must(s.asked == std::vector<u64>{0, first, second} && second > first, "nothing is asked for twice");
        clean();
    }
    // the connection breaks off again and again
    {
        s.cut = 500 * 1024; s.asked.clear();          // six times that is not the whole file
        const Run r = run(s, sha);
        must(r.out.got == Got::Net && r.waits == 5 && fs::file_size(PART) == 6 * (s.cut / (37 * 1024)) * 37 * 1024, "it gives up for now, keeps everything");
        s.cut = 0;
        must(run(s, sha).out.got == Got::Ok && card(FILE_) == s.file, "and goes on later");
        clean();
    }
    // a server that knows no ranges starts over: the beginning is not kept twice
    {
        run(s, sha, 1 << 20);
        s.ranges = false;
        must(run(s, sha).out.got == Got::Ok && card(FILE_) == s.file, "from the beginning");
        s.ranges = true;
        clean();
    }
    // it is not there any more
    {
        run(s, sha, 1 << 20);
        const u64 had = fs::file_size(PART);
        s.code = 404;
        const Run r = run(s, sha);
        must(r.out.got == Got::Server && r.out.code == 404 && fs::file_size(PART) == had && !fs::exists(FILE_), "404 is told, nothing is lost");
        s.code = 0;
        clean();
    }
    // another file under the same address
    {
        must(run(s, sum({1, 2, 3})).out.got == Got::Bad && !fs::exists(FILE_) && !fs::exists(PART), "a wrong sum gets no name");
        Server longer = s; longer.file.push_back(0);
        const auto r = Download([&](u64 from, const Sink& k) { return longer(from, k); }, FILE_, s.file.size(), "", [] { return false; }, [](u64) {}, [](int) { return true; });
        must(r.got != Got::Ok && !fs::exists(FILE_), "longer than promised gets no name either");
        clean();
    }
    // the speed
    {
        Pace p(1000);
        int shown = 0;
        u64 at = 1000;
        for (int i = 0; i < 40; ++i) { g_ns += 100000000; shown += p.Step(at += 1000000, false); }
        must(p.rate > 9000000 && p.rate < 11000000, "10 MB a second");
        must(shown >= 10 && shown <= 20, "shown a few times a second");
        must(p.Step(at, true), "the last one is always shown");
        p.Step(0, false); g_ns += 2100000000; p.Step(4200000, false);
        must(p.rate == 2000000, "from the beginning: not a huge number");
    }
    std::puts(bad ? "load: FAILED" : "load OK");
    return bad != 0;
}
