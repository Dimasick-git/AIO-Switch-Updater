#pragma once
#include "ryazhenka_palette.hpp"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <map>
#include <string>
#include <cmath>

namespace ryazhenka::hand {
using namespace theme;
using Ini = std::map<std::string, std::string>;

inline std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \r\t");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \r\t") - a + 1);
}

inline Ini read(const std::string& path, const std::string& section) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() > 65536) return {};
    f.seekg(0);
    Ini ini;
    bool active = false;
    for (std::string line; std::getline(f, line);) {
        if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
        line = trim(line.substr(0,line.find(';')));
        if (line.empty() || line.front() == '#') continue;
        if (line.front() == '[') active = line == "[" + section + "]";
        else if (active) {
            auto pos = line.find('=');
            if (pos != line.npos) ini[trim(line.substr(0,pos))] = trim(line.substr(pos+1));
        }
    }
    return ini;
}

inline int number(const std::string& s, int fallback, int base=10) {
    int n;
    auto result = std::from_chars(s.data(),s.data()+s.size(),n,base);
    return result.ec==std::errc{} && result.ptr==s.data()+s.size() ? n : fallback;
}

inline Rgba blend(Rgba a, Rgba b, int weight) {
    auto mix = [weight](int x,int y){return uint8_t((x*(100-weight)+y*weight)/100);};
    return {mix(a.r,b.r),mix(a.g,b.g),mix(a.b,b.b)};
}

inline float light(Rgba c) {
    auto channel=[](float n){n/=255;return n<=.04045f?n/12.92f:std::pow((n+.055f)/1.055f,2.4f);};
    return .2126f*channel(c.r)+.7152f*channel(c.g)+.0722f*channel(c.b);
}
inline Rgba readable(Rgba c, Rgba bg, float ratio) {
    float a=light(c)+.05f,b=light(bg)+.05f;
    if (std::max(a,b)>=ratio*std::min(a,b)) return c;
    return b>.229f ? Rgba{0,0,0} : Rgba{255,255,255};
}

struct Settings {
    int strength = 5;
    bool sound = true, navigation = true, enter = true, back = true, wall = true;
    bool vibration = true, buttons = true, touch = true;
    std::string name;
    Palette palette{};
    bool valid = false;
};
inline Settings load(const std::string& dir) {
    Settings out;
    auto config=read(dir+"config.ini","ryazhahand");
    auto enabled=[&](const char* key) {
        auto s=config[key];
        return s!="false" && s!="0" && s!="off";
    };
    out.sound=enabled("sound_effects");
    out.navigation=enabled("sound_navigation");
    out.enter=enabled("sound_enter");
    out.back=enabled("sound_exit");
    out.wall=enabled("sound_wall");
    out.vibration=enabled("haptic_feedback");
    out.buttons=enabled("button_haptics");
    out.touch=enabled("touch_haptics");
    out.strength=std::clamp(number(config["glass_strength"],5),0,8);
    if (config["glass_blur"]=="false" || config["glass_blur"]=="0" ||
        std::ifstream(dir+"glass_off.flag")) out.strength=0;
    auto name=config["current_theme"];
    auto ini=read(dir+"theme.ini","theme");
    if (name.size()>128 || name.find_first_of("/\\:")!=name.npos ||
        name.find("..")!=name.npos || name.find('\0')!=name.npos) name.clear();
    if (ini.empty() && !name.empty()) {
        auto file=name;
        if (file.size()<4 || file.substr(file.size()-4)!=".ini") file+=".ini";
        ini=read(dir+"themes/"+file,"theme");
    }
    auto color=[&](const char* key,Rgba fallback) {
        auto s=ini[key];
        if (!s.empty() && s.front()=='#') s.erase(0,1);
        auto n=s.size()==6?number(s,-1,16):-1;
        return n<0 ? fallback : Rgba{uint8_t(n>>16),uint8_t(n>>8),uint8_t(n)};
    };
    auto& p=out.palette;
    p.bg=color("bg_color",{0,0,0,0});
    p.text=color("text_color",{0,0,0,0});
    if (!p.bg.a || !p.text.a) return out;
    p.text=readable(p.text,p.bg,4.5f);
    p.surface=color("table_bg_color",blend(p.bg,p.text,8));
    if ((light(p.surface)>.5f) != (light(p.bg)>.5f)) p.surface=blend(p.bg,p.surface,15);
    p.textDim=readable(blend(p.bg,p.text,72),p.surface,3);
    p.highlight1=color("highlight_color_1",color("click_color",p.text));
    p.highlight2=color("highlight_color_2",p.highlight1);
    if (config["switch_2_style"]!="false") {
        p.highlight1=color("s2_highlight_color_1",p.highlight1);
        p.highlight2=color("s2_highlight_color_2",p.highlight2);
    }
    p.accent=readable(p.highlight1,p.surface,3);
    p.accentText=readable(p.bg,p.accent,4.5f);
    p.cardBg=p.surface;
    p.cardBg.a=uint8_t(150+std::clamp(number(ini["table_bg_alpha"],12),0,15)*6);
    p.cardBorder=p.highlight2; p.cardBorder.a=80;
    p.separator=blend(p.surface,p.text,17);
    p.waveA=p.glow=p.highlight1;
    p.waveB=p.highlight2;
    out.valid=true;
    out.name=name.empty() ? "RyazhaHand" : name;
    return out;
}
} // namespace ryazhenka::hand
