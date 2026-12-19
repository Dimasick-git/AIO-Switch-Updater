#pragma once

#include <borealis.hpp>

#include "ryazhenka_tab_frame.hpp"

class MainFrame : public ryazhenka::RyazhenkaTabFrame
{
private:
    //RefreshTask *refreshTask;

public:
    MainFrame();
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;
};
