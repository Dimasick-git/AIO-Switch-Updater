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
    // no theme: RyazhaHome's orange defaults, sounds on
    assert(!load().themed && load().highlight[0].g==0xB8 && load().sound);
    std::ofstream(path/"config.ini")<<"[ryazhahand]\ncurrent_theme=Amber\nsound_effects=false\n";
    std::ofstream(path/"themes/Amber.ini")<<"\xef\xbb\xbf[theme]\r\nbg_color = #132435\r\ns2_highlight_color_1=#00b4ff ; accent\r\ns2_highlight_color_2=ff00ff\n";
    auto v=load();
    assert(v.themed && v.highlight[0].r==0x00 && v.highlight[0].g==0xB4 && v.highlight[1].r==0xFF && !v.sound);
    assert(v.highlight[2].g==0xE5);  // colour 3 missing in the theme: default kept
    std::ofstream(path/"theme.ini")<<"[theme]\ns2_highlight_color_1=zzzzzz\nhighlight_color_1=#123456";
    auto w=load();
    assert(w.themed && w.highlight[0].r==0x12 && w.highlight[0].b==0x56);  // falls back to highlight_color_1
    fs::remove_all(path);
    if (argc>1) {
        auto sd=hand::load(std::string(argv[1])+"/");
        std::cout<<sd.name<<" accent "<<std::hex<<int(sd.highlight[0].r)<<int(sd.highlight[0].g)<<int(sd.highlight[0].b)<<"\n";
    }
    std::cout<<"OK\n";
}