/*
 * Ryazhenka Updater — drawing on the video chip (deko3d): the layer of RyazhaHome without what only HOME needs. There is one
 * shader, what it does is told by the vertices. The processor touches the memory of a slot and of a picture only when the last
 * list that used them is behind.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#include "gfx.hpp"
#include "base.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deko3d.h>
#include <vector>

namespace gfx {
namespace {

struct Pool {
    DkMemBlock blk = nullptr; u8 *cpu = nullptr; DkGpuAddr gpu = 0; u32 size = 0, used = 0;
    /* raw — memory of ours: deko3d takes a lack of its own for a fatal error */
    bool Create(DkDevice dev, u32 bytes, u32 flags, void *raw = nullptr) {
        size = (bytes + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1);
        DkMemBlockMaker mm; dkMemBlockMakerDefaults(&mm, dev, size); mm.flags = flags; mm.storage = raw;
        blk = dkMemBlockCreate(&mm); used = 0;
        if (!blk) return false;
        cpu = (flags & DkMemBlockFlags_CpuAccessMask) ? (u8 *)dkMemBlockGetCpuAddr(blk) : nullptr;
        gpu = dkMemBlockGetGpuAddr(blk);
        return true;
    }
    s64 Alloc(u32 bytes, u32 align) { const u32 o = (used + align - 1) & ~(align - 1); if (o + bytes > size) return -1; used = o + bytes; return o; }
    void Destroy() { if (blk) dkMemBlockDestroy(blk); *this = Pool(); }
};
struct DkshHeader { u32 magic, header_sz, control_sz, code_sz, programs_off, num_programs; };
struct Vtx { float x, y, u, v, lx, ly, sw, sh, rad, thick, soft, mode; u8 black[4], white[4], mul[4], pad[4]; };
static_assert(sizeof(Vtx) == 64);

/* slots of commands and vertices: the frames of the screen and after them the passes into pictures of our own */
constexpr int kFb = 2, kOff = 4, kSlots = kFb + kOff;
constexpr u32 kMaxImages = 1024, kSamplers = 9, kVtxFb = 4 * 6000, kVtxOff = 4 * 3000, kCmdFb = 1 << 20, kCmdOff = 1 << 19;
constexpr int kAtlasW = 2048, kAtlasH = 1024;

DkDevice g_dev;
DkQueue g_queue;
DkSwapchain g_swap;
DkCmdBuf g_cmd;
Pool g_fbMem, g_code, g_data, g_cmdMem, g_tgtMem, g_pic;
DkImage g_fb[kFb];
DkShader g_vsh, g_fsh;
base::Blob g_vshFile, g_fshFile;              /* deko3d keeps looking into them */
DkFence g_fence[kSlots];
u64 g_sub[kSlots] = {}, g_submits = 0, g_done = 0, g_kicked = 0;      /* every list has a number, the chip takes them in turn */
struct TexInfo { DkImage img; int w, h; u8 *cpu; u32 stride; u64 used = 0; };       /* used — the last list with this picture */
std::vector<TexInfo> g_tex;
s64 g_imgDesc, g_smpDesc, g_ubo, g_vtxAt[kSlots];
int g_white = -1, g_atlas = -1;
bool g_pixels = false, g_descs = false;       /* new pictures, new descriptors: the chip has to forget the old ones */
void *g_picRaw = nullptr;                     /* the pictures of the pool; their numbers pass from one opening to the next */
std::vector<int> g_picIds; size_t g_picUsed = 0;

int g_slot = -1, g_off = 0, g_vpW = W, g_vpH = H;
bool g_offscreen = false;
Vtx *g_vtx = nullptr; u32 g_nv = 0, g_drawn = 0, g_vtxMax = kVtxFb;
int g_curTex = -2, g_curSmp = -1; Blend g_curBlend; bool g_blendSet = false;
struct ClipR { int x0, y0, x1, y1; };
std::vector<ClipR> g_clip;
struct Wheel { float anchor[4][4], misc[4]; } g_wheel{};
bool g_wheelNew = true;
float g_clear[3] = { 0, 0, 0 };
u64 g_frame = 0;

void Kick() { dkQueueFlush(g_queue); g_kicked = g_submits; }
void WaitSlot(int s) {
    if (g_sub[s] <= g_done) return;
    if (g_sub[s] > g_kicked) Kick();          /* what has not been started would never end */
    dkFenceWait(&g_fence[s], -1);
    g_done = g_sub[s];
}
void WaitUse(int id) {
    const u64 n = g_tex[id].used;
    if (n <= g_done || n > g_submits) return;
    int best = -1;
    for (int i = 0; i < kSlots; i++) if (g_sub[i] >= n && (best < 0 || g_sub[i] < g_sub[best])) best = i;
    if (best >= 0) WaitSlot(best);
}
void StartList(int slot) {
    g_slot = slot;
    dkCmdBufClear(g_cmd);
    if (slot < kFb) dkCmdBufAddMemory(g_cmd, g_cmdMem.blk, slot * kCmdFb, kCmdFb);
    else dkCmdBufAddMemory(g_cmd, g_cmdMem.blk, kFb * kCmdFb + (slot - kFb) * kCmdOff, kCmdOff);
}
DkBlendFactor Factor(u8 f) {
    static constexpr DkBlendFactor all[] = { DkBlendFactor_Zero, DkBlendFactor_One, DkBlendFactor_DstColor, DkBlendFactor_InvDstColor, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha,
        DkBlendFactor_DstAlpha, DkBlendFactor_InvDstAlpha, DkBlendFactor_SrcColor, DkBlendFactor_InvSrcColor };
    return f < 10 ? all[f] : DkBlendFactor_One;
}
DkBlendOp Op(u8 o) { return o >= 1 && o <= 5 ? (DkBlendOp)o : DkBlendOp_Add; }
bool LoadShader(DkShader *sh, base::Blob &file, const char *path) {
    file = base::ReadFile(path);
    DkshHeader h;
    if (file.size() < sizeof(h)) { base::Log("gfx: no %s", path); return false; }
    memcpy(&h, file.data(), sizeof(h));
    const s64 at = g_code.Alloc(h.code_sz, DK_SHADER_CODE_ALIGNMENT);
    if (at < 0 || (u64)h.control_sz + h.code_sz > file.size()) return false;
    memcpy(g_code.cpu + at, file.data() + h.control_sz, h.code_sz);
    DkShaderMaker sm; dkShaderMakerDefaults(&sm, g_code.blk, (u32)at);
    sm.control = file.data(); sm.programId = 0;
    dkShaderInitialize(sh, &sm);
    return true;
}
/* reuse — the number left from a closed pool, -1 — a new one */
int AddImage(const DkImageLayout &lay, Pool &mem, u32 at, int w, int h, u32 stride, int reuse = -1) {
    if (reuse < 0 && g_tex.size() >= kMaxImages) return -1;
    TexInfo t{}; t.w = w; t.h = h; t.cpu = mem.cpu ? mem.cpu + at : nullptr; t.stride = stride;
    dkImageInitialize(&t.img, &lay, mem.blk, at);
    DkImageView view; dkImageViewDefaults(&view, &t.img);
    const int id = reuse >= 0 ? reuse : (int)g_tex.size();
    dkImageDescriptorInitialize((DkImageDescriptor *)(g_data.cpu + g_imgDesc) + id, &view, false, false);
    if (reuse >= 0) g_tex[id] = t; else g_tex.push_back(t);
    g_descs = true;
    return id;
}
int CreatePitch(int w, int h, DkImageFormat fmt, u32 bpp, Pool &mem, int reuse = -1) {
    DkImageLayoutMaker lm; dkImageLayoutMakerDefaults(&lm, g_dev);
    lm.flags = DkImageFlags_PitchLinear; lm.format = fmt;
    lm.dimensions[0] = (u32)w; lm.dimensions[1] = (u32)h; lm.pitchStride = ((u32)w * bpp + 31) & ~31u;
    DkImageLayout lay; dkImageLayoutInitialize(&lay, &lm);
    const u32 size = (u32)dkImageLayoutGetSize(&lay);
    const s64 at = mem.Alloc(size, dkImageLayoutGetAlignment(&lay));
    if (at < 0) return -1;
    memset(mem.cpu + at, 0, size);
    return AddImage(lay, mem, (u32)at, w, h, lm.pitchStride, reuse);
}
void Flush() {
    if (g_nv == g_drawn) return;
    dkCmdBufDraw(g_cmd, DkPrimitive_Quads, g_nv - g_drawn, 1, g_drawn, 0);
    g_drawn = g_nv;
}
void ApplyClip() {
    DkScissor sc{ 0, 0, (u32)g_vpW, (u32)g_vpH };
    if (!g_clip.empty()) {                    /* a picture may be smaller than the frame: the clip shrinks with it */
        const ClipR &c = g_clip.back();
        const int x0 = std::clamp(c.x0, 0, W), x1 = std::clamp(c.x1, x0, W), y0 = std::clamp(c.y0, 0, H), y1 = std::clamp(c.y1, y0, H);
        const int a = x0 * g_vpW / W, b = (x1 * g_vpW + W - 1) / W, d = y0 * g_vpH / H, e = (y1 * g_vpH + H - 1) / H;
        sc = DkScissor{ (u32)a, (u32)d, (u32)(x1 > x0 ? b - a : 0), (u32)(y1 > y0 ? e - d : 0) };
    }
    dkCmdBufSetScissors(g_cmd, 0, &sc, 1);
}
u8 ToU8(float f) { return (u8)lrintf(std::clamp(f, 0.f, 1.f) * 255.f); }

void SetupFrame(const DkImage &to) {
    DkImageView view; dkImageViewDefaults(&view, &to);
    dkCmdBufBindRenderTarget(g_cmd, &view, nullptr);
    DkViewport vp{ 0, 0, (float)g_vpW, (float)g_vpH, 0, 1 };
    dkCmdBufSetViewports(g_cmd, 0, &vp, 1);
    g_clip.clear(); ApplyClip();
    const float clear[4] = { g_clear[0], g_clear[1], g_clear[2], 1 };
    dkCmdBufClearColor(g_cmd, 0, DkColorMask_RGBA, clear);
    DkShader const *sh[] = { &g_vsh, &g_fsh };
    dkCmdBufBindShaders(g_cmd, DkStageFlag_GraphicsMask, sh, 2);
    DkRasterizerState rs; dkRasterizerStateDefaults(&rs); rs.cullMode = DkFace_None; dkCmdBufBindRasterizerState(g_cmd, &rs);
    DkColorState cs; dkColorStateDefaults(&cs); cs.blendEnableMask = 1; dkCmdBufBindColorState(g_cmd, &cs);
    DkColorWriteState cw; dkColorWriteStateDefaults(&cw); dkCmdBufBindColorWriteState(g_cmd, &cw);
    DkDepthStencilState ds; dkDepthStencilStateDefaults(&ds); ds.depthTestEnable = ds.depthWriteEnable = false; dkCmdBufBindDepthStencilState(g_cmd, &ds);
    dkCmdBufBindImageDescriptorSet(g_cmd, g_data.gpu + g_imgDesc, kMaxImages);
    dkCmdBufBindSamplerDescriptorSet(g_cmd, g_data.gpu + g_smpDesc, kSamplers);
    if (g_pixels || g_descs) {
        dkCmdBufBarrier(g_cmd, DkBarrier_None, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache | (g_descs ? DkInvalidateFlags_Descriptors : 0));
        g_pixels = g_descs = false;
    }
    dkCmdBufBindUniformBuffer(g_cmd, DkStage_Fragment, 0, g_data.gpu + g_ubo, sizeof(Wheel));
    if (g_wheelNew) { dkCmdBufPushConstants(g_cmd, g_data.gpu + g_ubo, sizeof(Wheel), 0, sizeof(Wheel), &g_wheel); g_wheelNew = false; }
    static const DkVtxAttribState attrs[] = {
        { 0, 0, offsetof(Vtx, x), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 }, { 0, 0, offsetof(Vtx, u), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Vtx, lx), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 }, { 0, 0, offsetof(Vtx, sw), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Vtx, rad), DkVtxAttribSize_4x32, DkVtxAttribType_Float, 0 }, { 0, 0, offsetof(Vtx, black), DkVtxAttribSize_4x8, DkVtxAttribType_Unorm, 0 },
        { 0, 0, offsetof(Vtx, white), DkVtxAttribSize_4x8, DkVtxAttribType_Unorm, 0 }, { 0, 0, offsetof(Vtx, mul), DkVtxAttribSize_4x8, DkVtxAttribType_Unorm, 0 },
    };
    static const DkVtxBufferState buf = { sizeof(Vtx), 0 };
    dkCmdBufBindVtxAttribState(g_cmd, attrs, 8);
    dkCmdBufBindVtxBufferState(g_cmd, &buf, 1);
    g_vtxMax = g_slot < kFb ? kVtxFb : kVtxOff;
    dkCmdBufBindVtxBuffer(g_cmd, 0, g_data.gpu + g_vtxAt[g_slot], g_vtxMax * sizeof(Vtx));
    g_vtx = (Vtx *)(g_data.cpu + g_vtxAt[g_slot]);
    g_nv = g_drawn = 0; g_curTex = -2; g_curSmp = -1; g_blendSet = false;
}
bool Known(int id) { return id >= 0 && id < (int)g_tex.size(); }

}  // namespace

Quad Rect(float cx, float cy, float w, float h) {
    Quad q;
    const float x0 = cx - w / 2, x1 = cx + w / 2, y0 = cy - h / 2, y1 = cy + h / 2;
    q.x[0] = q.x[3] = x0; q.x[1] = q.x[2] = x1; q.y[0] = q.y[1] = y0; q.y[2] = q.y[3] = y1;
    q.lx[1] = q.lx[2] = q.sw = w; q.ly[2] = q.ly[3] = q.sh = h;
    return q;
}

bool Init() {
    constexpr u32 kShared = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    DkDeviceMaker dm; dkDeviceMakerDefaults(&dm);
    g_dev = dkDeviceCreate(&dm);
    if (!g_dev) return false;
    DkImageLayoutMaker lm; dkImageLayoutMakerDefaults(&lm, g_dev);
    lm.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_HwCompression;
    lm.format = DkImageFormat_RGBA8_Unorm; lm.dimensions[0] = W; lm.dimensions[1] = H;
    DkImageLayout lay; dkImageLayoutInitialize(&lay, &lm);
    const u32 al = dkImageLayoutGetAlignment(&lay), one = ((u32)dkImageLayoutGetSize(&lay) + al - 1) & ~(al - 1);
    if (!g_fbMem.Create(g_dev, one * kFb, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image)) return false;
    DkImage const *fbs[kFb];
    for (int i = 0; i < kFb; i++) { dkImageInitialize(&g_fb[i], &lay, g_fbMem.blk, i * one); fbs[i] = &g_fb[i]; }
    DkSwapchainMaker sm; dkSwapchainMakerDefaults(&sm, g_dev, nwindowGetDefault(), fbs, kFb);
    if (!(g_swap = dkSwapchainCreate(&sm))) return false;
    DkQueueMaker qm; dkQueueMakerDefaults(&qm, g_dev); qm.flags = DkQueueFlags_Graphics;
    if (!(g_queue = dkQueueCreate(&qm))) return false;
    if (!g_cmdMem.Create(g_dev, kCmdFb * kFb + kCmdOff * kOff, kShared)) return false;
    DkCmdBufMaker cm; dkCmdBufMakerDefaults(&cm, g_dev);
    if (!(g_cmd = dkCmdBufCreate(&cm))) return false;
    if (!g_code.Create(g_dev, 128 * 1024, kShared | DkMemBlockFlags_Code)) return false;
    if (!LoadShader(&g_vsh, g_vshFile, "romfs:/shaders/quad_vsh.dksh") || !LoadShader(&g_fsh, g_fshFile, "romfs:/shaders/quad_fsh.dksh")) return false;
    /* the vertices, the descriptors, the letters; 1 MB more for small pictures */
    if (!g_data.Create(g_dev, (kFb * kVtxFb + kOff * kVtxOff) * (u32)sizeof(Vtx) + kAtlasW * kAtlasH + 0x100000, kShared | DkMemBlockFlags_Image)) return false;
    g_imgDesc = g_data.Alloc(kMaxImages * sizeof(DkImageDescriptor), DK_IMAGE_DESCRIPTOR_ALIGNMENT);
    g_smpDesc = g_data.Alloc(kSamplers * sizeof(DkSamplerDescriptor), DK_SAMPLER_DESCRIPTOR_ALIGNMENT);
    g_ubo = g_data.Alloc(sizeof(Wheel), DK_UNIFORM_BUF_ALIGNMENT);
    for (int i = 0; i < kSlots; i++) g_vtxAt[i] = g_data.Alloc((i < kFb ? kVtxFb : kVtxOff) * sizeof(Vtx), 256);
    static constexpr DkWrapMode wraps[3] = { DkWrapMode_ClampToEdge, DkWrapMode_Repeat, DkWrapMode_MirroredRepeat };
    for (u32 i = 0; i < kSamplers; i++) {
        DkSampler s; dkSamplerDefaults(&s);
        s.minFilter = s.magFilter = DkFilter_Linear;
        s.wrapMode[0] = wraps[i / 3]; s.wrapMode[1] = wraps[i % 3]; s.wrapMode[2] = DkWrapMode_ClampToEdge;
        dkSamplerDescriptorInitialize((DkSamplerDescriptor *)(g_data.cpu + g_smpDesc) + i, &s);
    }
    g_white = CreatePitch(8, 8, DkImageFormat_RGBA8_Unorm, 4, g_data);
    if (g_white >= 0) memset(g_tex[g_white].cpu, 0xFF, g_tex[g_white].stride * 8);
    g_atlas = CreatePitch(kAtlasW, kAtlasH, DkImageFormat_R8_Unorm, 1, g_data);
    base::Log("gfx: ready, %u of %u KB", g_data.used / 1024, g_data.size / 1024);
    return g_white >= 0 && g_atlas >= 0;
}
void Exit() {
    if (!g_dev) return;
    if (g_queue) { PoolClose(); dkQueueWaitIdle(g_queue); dkQueueDestroy(g_queue); }
    if (g_cmd) dkCmdBufDestroy(g_cmd);
    if (g_swap) dkSwapchainDestroy(g_swap);
    for (Pool *p : { &g_tgtMem, &g_data, &g_code, &g_cmdMem, &g_fbMem }) p->Destroy();
    dkDeviceDestroy(g_dev);
    g_dev = nullptr;
}

int CreateRgba(int w, int h, const u8 *rgba) {
    const int id = CreatePitch(w, h, DkImageFormat_RGBA8_Unorm, 4, g_data);
    if (id >= 0 && rgba) UpdateRgba(id, rgba);
    return id;
}
void UpdateRgba(int id, const u8 *rgba) { if (Known(id)) UpdateRgbaRect(id, g_tex[id].w, g_tex[id].h, rgba); }
void UpdateRgbaRect(int id, int w, int h, const u8 *rgba) {
    if (!Known(id) || !rgba || w <= 0 || h <= 0) return;
    TexInfo &t = g_tex[id];
    if (!t.cpu || t.stride < (u32)t.w * 4) return;
    WaitUse(id);
    const int cw = std::min(w, t.w), ch = std::min(h, t.h);
    if (cw == w && t.stride == (u32)w * 4) memcpy(t.cpu, rgba, (size_t)t.stride * ch);
    else for (int y = 0; y < ch; y++) memcpy(t.cpu + (size_t)y * t.stride, rgba + (size_t)y * w * 4, (size_t)cw * 4);
    g_pixels = true;
}

bool PoolOpen(u32 bytes) {
    if (g_picRaw) return true;
    const u32 size = (bytes + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1);
    void *raw = aligned_alloc(DK_MEMBLOCK_ALIGNMENT, size);
    if (!raw) { base::Log("gfx: no memory for the pictures (%u KB)", size / 1024); return false; }
    if (!g_pic.Create(g_dev, size, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, raw)) { free(raw); return false; }
    g_picRaw = raw; g_picUsed = 0;
    return true;
}
void PoolClose() {
    if (!g_picRaw) return;
    dkQueueWaitIdle(g_queue);
    DkImageView white; dkImageViewDefaults(&white, &g_tex[g_white].img);
    for (int id : g_picIds) {                 /* the memory goes back to the heap: no descriptor may look at it */
        dkImageDescriptorInitialize((DkImageDescriptor *)(g_data.cpu + g_imgDesc) + id, &white, false, false);
        TexInfo t{}; t.img = g_tex[g_white].img; t.w = t.h = 1;
        g_tex[id] = t;
    }
    g_descs = true; g_picUsed = 0;
    g_pic.Destroy();
    free(g_picRaw); g_picRaw = nullptr;
}
int PoolCreate(int w, int h) {
    if (!g_picRaw || w <= 0 || h <= 0) return -1;
    const bool again = g_picUsed < g_picIds.size();
    const int id = CreatePitch(w, h, DkImageFormat_RGBA8_Unorm, 4, g_pic, again ? g_picIds[g_picUsed] : -1);
    if (id < 0) return -1;
    if (!again) g_picIds.push_back(id);
    g_picUsed++; g_pixels = true;
    return id;
}

u32 FreeData() { return g_data.size - g_data.used; }
int TexW(int id) { return Known(id) ? g_tex[id].w : 1; }
int TexH(int id) { return Known(id) ? g_tex[id].h : 1; }
int AtlasTex() { return g_atlas; }
u8 *AtlasPixels(int *stride, int *w, int *h) { const TexInfo &t = g_tex[g_atlas]; *stride = (int)t.stride; *w = t.w; *h = t.h; return t.cpu; }
void AtlasDirty() { g_pixels = true; }
void AtlasWait() { WaitUse(g_atlas); }
void SetWheel(const float anchors[4][3], float rot) {
    for (int i = 0; i < 4; i++) { memcpy(g_wheel.anchor[i], anchors[i], sizeof(float) * 3); g_wheel.anchor[i][3] = 1; }
    g_wheel.misc[0] = rot; g_wheelNew = true;
}

void SetClear(float r, float g, float b) { g_clear[0] = r; g_clear[1] = g; g_clear[2] = b; }
u64 FrameNo() { return g_frame; }
bool Begin() {
    const int slot = dkQueueAcquireImage(g_queue, g_swap);
    if (slot < 0) return false;
    ++g_frame;
    WaitSlot(slot);
    StartList(slot);
    g_offscreen = false; g_vpW = W; g_vpH = H;
    SetupFrame(g_fb[slot]);
    return true;
}
/* laid out in blocks, as the frames of the screen are: a flat one came out black */
int CreateTarget(int w, int h) {
    if (!g_tgtMem.blk && !g_tgtMem.Create(g_dev, 0x600000, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image)) return -1;
    DkImageLayoutMaker lm; dkImageLayoutMakerDefaults(&lm, g_dev);
    lm.flags = DkImageFlags_UsageRender; lm.format = DkImageFormat_RGBA8_Unorm;
    lm.dimensions[0] = (u32)w; lm.dimensions[1] = (u32)h;
    DkImageLayout lay; dkImageLayoutInitialize(&lay, &lm);
    const s64 at = g_tgtMem.Alloc((u32)dkImageLayoutGetSize(&lay), dkImageLayoutGetAlignment(&lay));
    return at < 0 ? -1 : AddImage(lay, g_tgtMem, (u32)at, w, h, 0);
}
bool BeginTarget(int id) {
    if (!Known(id) || g_slot >= 0) return false;
    const int slot = kFb + g_off;
    g_off = (g_off + 1) % kOff;
    WaitSlot(slot);
    StartList(slot);
    g_offscreen = true; g_vpW = g_tex[id].w; g_vpH = g_tex[id].h;
    SetupFrame(g_tex[id].img);
    return true;
}
void End() {
    if (g_slot < 0) return;
    Flush();
    if (g_offscreen) dkCmdBufBarrier(g_cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);      /* the next lists read this picture */
    dkCmdBufSignalFence(g_cmd, &g_fence[g_slot], false);
    g_sub[g_slot] = ++g_submits;
    dkQueueSubmitCommands(g_queue, dkCmdBufFinishList(g_cmd));
    if (g_offscreen) { Kick(); g_offscreen = false; g_vpW = W; g_vpH = H; }
    else { dkQueuePresentImage(g_queue, g_swap, g_slot); g_kicked = g_submits; }
    g_slot = -1;
}

/* ---- the transform and the transparency of what follows ---- */
namespace { Xform g_x; float g_alpha = 1; void Look() { g_x.on = fabsf(g_x.s - 1) > 1e-4f || fabsf(g_x.tx) > 0.01f || fabsf(g_x.ty) > 0.01f; } }
void SetXform(float s, float px, float py, float tx, float ty) { g_x = { s, px, py, tx, ty, false }; Look(); }
void ResetXform() { g_x.on = false; g_x.s = 1; g_x.tx = g_x.ty = 0; }
void XformShift(float dx, float dy) { g_x.tx += dx * g_x.s; g_x.ty += dy * g_x.s; Look(); }
Xform XformNow() { return g_x; }
void XformSet(const Xform &x) { g_x = x; }
void XformScale(float s, float cx, float cy) {
    if (!g_x.on) { g_x.px = cx; g_x.py = cy; }
    g_x.tx += (cx - g_x.px) * g_x.s * (1 - s); g_x.ty += (cy - g_x.py) * g_x.s * (1 - s); g_x.s *= s;
    Look();
}
float AlphaMul() { return g_alpha; }
void SetAlphaMul(float a) { g_alpha = a; }

void Draw(const Quad &q0) {
    if (g_slot < 0 || g_nv + 4 > g_vtxMax) return;
    Quad q = q0;
    if (g_alpha < 0.999f) { q.mul[3] *= g_alpha; q.black[3] *= g_alpha; q.white[3] *= g_alpha; }
    if (g_x.on) for (int i = 0; i < 4; i++) { q.x[i] = g_x.px + (q.x[i] - g_x.px) * g_x.s + g_x.tx; q.y[i] = g_x.py + (q.y[i] - g_x.py) * g_x.s + g_x.ty; }
    const int tex = Known(q.tex) ? q.tex : g_white, smp = q.sampler >= 0 && q.sampler < (int)kSamplers ? q.sampler : 8;
    if (tex != g_curTex || smp != g_curSmp) {
        Flush();
        dkCmdBufBindTexture(g_cmd, DkStage_Fragment, 0, dkMakeTextureHandle((u32)tex, (u32)smp));
        g_curTex = tex; g_curSmp = smp;
        g_tex[tex].used = g_submits + 1;
    }
    if (!g_blendSet || !(q.blend == g_curBlend)) {
        Flush();
        const Blend &b = q.blend;
        DkBlendState bs; dkBlendStateDefaults(&bs);
        bs.colorBlendOp = b.custom ? Op(b.op) : DkBlendOp_Add;
        bs.srcColorBlendFactor = b.custom ? Factor(b.src) : DkBlendFactor_SrcAlpha;
        bs.dstColorBlendFactor = b.custom ? Factor(b.dst) : DkBlendFactor_InvSrcAlpha;
        const bool own = b.custom && b.customA;
        bs.alphaBlendOp = own ? Op(b.opA) : bs.colorBlendOp;
        bs.srcAlphaBlendFactor = own ? Factor(b.srcA) : b.custom ? bs.srcColorBlendFactor : DkBlendFactor_One;
        bs.dstAlphaBlendFactor = own ? Factor(b.dstA) : bs.dstColorBlendFactor;
        dkCmdBufBindBlendState(g_cmd, 0, &bs);
        g_curBlend = b; g_blendSet = true;
    }
    for (int i = 0; i < 4; i++) {
        Vtx v;                                /* put together here and copied at once: the memory of the chip is slow to touch */
        v.x = q.x[i]; v.y = q.y[i]; v.u = q.u[i]; v.v = q.v[i]; v.lx = q.lx[i]; v.ly = q.ly[i]; v.sw = q.sw; v.sh = q.sh;
        v.rad = q.rad; v.thick = q.thick; v.soft = q.soft; v.mode = (float)q.mode;
        for (int c = 0; c < 4; c++) { v.black[c] = ToU8(q.black[c]); v.white[c] = ToU8(q.white[c]); v.mul[c] = ToU8(q.mul[c]); v.pad[c] = 0; }
        g_vtx[g_nv++] = v;
    }
}

void PushClip(int y0, int y1) { PushClipRect(0, y0, W, y1); }
void PushClipRect(int x0, int y0, int x1, int y1) { Flush(); g_clip.push_back({ x0, y0, x1, y1 }); ApplyClip(); }
void PopClip() { Flush(); if (!g_clip.empty()) g_clip.pop_back(); ApplyClip(); }

}
