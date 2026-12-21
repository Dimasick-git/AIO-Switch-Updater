#include <switch.h>
#include <array>
#include <memory>
#include <nanovg_dk.h>

namespace {
constexpr unsigned width = 1280, height = 720;
struct Screen {
    dk::UniqueDevice device;
    dk::UniqueQueue queue;
    std::unique_ptr<CMemPool> images, code, data;
    dk::UniqueCmdBuf cmd;
    CMemPool::Handle commands, stencilMem, targets[2];
    dk::Image stencil, colors[2];
    dk::UniqueSwapchain chain;
    std::unique_ptr<nvg::DkRenderer> renderer;
    int slot = 0;

    NVGcontext* open() {
        device = dk::DeviceMaker{}.create();
        if (!device) return nullptr;
        queue = dk::QueueMaker{device}.setFlags(DkQueueFlags_Graphics).create();
        if (!queue) return nullptr;
        images = std::make_unique<CMemPool>(device, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, 4*1024*1024);
        const auto flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_CpuUncached;
        code = std::make_unique<CMemPool>(device, flags | DkMemBlockFlags_Code, 128*1024);
        data = std::make_unique<CMemPool>(device, flags, 1024*1024);
        cmd = dk::CmdBufMaker{device}.create();
        commands = data->allocate(0x4000);
        if (!cmd || !commands) return nullptr;
        dk::ImageLayout depth, color;
        dk::ImageLayoutMaker{device}.setFlags(DkImageFlags_UsageRender)
            .setFormat(DkImageFormat_S8).setDimensions(width,height).initialize(depth);
        dk::ImageLayoutMaker{device}.setFlags(DkImageFlags_UsageRender | DkImageFlags_UsagePresent)
            .setFormat(DkImageFormat_RGBA8_Unorm).setDimensions(width,height).initialize(color);
        stencilMem = images->allocate(depth.getSize(),depth.getAlignment());
        if (!stencilMem) return nullptr;
        stencil.initialize(depth,stencilMem.getMemBlock(),stencilMem.getOffset());
        std::array<DkImage const*,2> list{};
        for (unsigned i=0; i<2; ++i) {
            targets[i] = images->allocate(color.getSize(),color.getAlignment());
            if (!targets[i]) return nullptr;
            colors[i].initialize(color,targets[i].getMemBlock(),targets[i].getOffset());
            list[i] = &colors[i];
        }
        chain = dk::SwapchainMaker{device,nwindowGetDefault(),list}.create();
        if (!chain) return nullptr;
        renderer = std::make_unique<nvg::DkRenderer>(width,height,device,queue,*images,*code,*data);
        return nvgCreateDk(renderer.get(),NVG_ANTIALIAS | NVG_STENCIL_STROKES);
    }

    void begin(const float* rgb) {
        slot = queue.acquireImage(chain);
        // Reuse command memory only after the preceding submission has finished.
        queue.waitIdle();
        cmd.clear();
        cmd.addMemory(commands.getMemBlock(),commands.getOffset(),commands.getSize());
        dk::ImageView target{colors[slot]}, mask{stencil};
        cmd.bindRenderTargets(&target,&mask);
        cmd.setViewports(0,{{0,0,width,height,0,1}});
        cmd.setScissors(0,{{0,0,width,height}});
        cmd.clearColor(0,DkColorMask_RGBA,rgb[0],rgb[1],rgb[2],1.f);
        cmd.clearDepthStencil(true,1.f,0xff,0);
        cmd.bindRasterizerState(dk::RasterizerState{});
        cmd.bindColorState(dk::ColorState{});
        cmd.bindColorWriteState(dk::ColorWriteState{});
        queue.submitCommands(cmd.finishList());
    }
};
std::unique_ptr<Screen> screen;
}

NVGcontext* updaterVideoInit() {
    screen = std::make_unique<Screen>();
    return screen->open();
}
void updaterVideoBegin(const float* rgb) { screen->begin(rgb); }
void updaterVideoPresent() { screen->queue.presentImage(screen->chain,screen->slot); }
void updaterVideoExit(NVGcontext* vg) {
    if (!screen) return;
    if (screen->queue) screen->queue.waitIdle();
    if (vg) nvgDeleteDk(vg);
    screen.reset();
}
