// Run from repo root with the path to an optional RyazhaHand config directory.
#include "ryazhenka_hand.hpp"
#include "ryazhenka_catalog_data.hpp"
#include "progress_event.hpp"
#include <thread>
#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>

int main(int argc, char** argv) {
    using namespace ryazhenka;
    using namespace ryazhenka::catalog;
    Json j;
    std::ifstream("nx-links/nx-links.json") >> j;
    assert(validCatalog(j));
    j["_revision"]=0;
    assert(!validCatalog(j));
    assert(!validCatalog(Json::object()));
    assert(!validDestination("/bootloader/payloads/../../bad.bin","payloads"));
    assert(validDestination("/bootloader/payloads/test.bin","payloads"));
    auto& event = ProgressEvent::instance();
    event.reset();
    std::thread worker([&] {
        event.setStep(1);
        event.setStatusCode(507);
        event.notice = "full";
    });
    worker.join();
    assert(event.getStatusCode()==507 && event.getStep()<event.getMax() && event.notice=="full");
    event.setInterupt(true);
    event.reset();
    assert(!event.getInterupt() && event.notice.empty() && !event.getStatusCode());
    namespace fs = std::filesystem;
    auto path=fs::temp_directory_path()/("aio-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(path));
    fs::create_directory(path/"themes");
    auto load=[&] {return hand::load(path.string()+"/");};
    assert(!load().valid && load().strength==5);
    std::ofstream(path/"config.ini")<<"[ryazhahand]\ncurrent_theme=Amber\nglass_strength=24\n";
    std::ofstream(path/"themes/Amber.ini")<<"\xef\xbb\xbf[theme]\r\nbg_color = #132435\r\ntext_color=ffffff\ns2_highlight_color_1=#ffb84d ; accent\n";
    auto v=load();
    assert(v.valid && v.palette.accent.g==184 && v.strength==8);
    std::ofstream(path/"glass_off.flag")<<"";
    assert(load().strength==0);
    std::ofstream(path/"theme.ini")<<"[theme]\nbg_color=zzzzzz\ntext_color=#222222";
    assert(!load().valid);
    fs::remove_all(path);
    if (argc>1) {
        auto sd=hand::load(std::string(argv[1])+"/");
        assert(sd.valid);
        std::cout<<sd.name<<" blur "<<sd.strength<<" accent "<<std::hex<<int(sd.palette.accent.r)<<int(sd.palette.accent.g)<<int(sd.palette.accent.b)<<"\n";
    }
    std::cout<<"OK\n";
}