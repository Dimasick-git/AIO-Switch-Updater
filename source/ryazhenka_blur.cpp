#include <glad/glad.h>
#include "ryazhenka_theme.hpp"
#include "ryazhenka_background.hpp"
#include <array>
#include <algorithm>

namespace {
struct Level {
    GLuint fb = 0, texture = 0;
    int w = 0, h = 0;
    bool resize(int width, int height) {
        if (fb && w == width && h == height) return true;
        if (!fb) glGenFramebuffers(1,&fb);
        if (!texture) glGenTextures(1,&texture);
        if (!fb || !texture) return false;
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,fb);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
        w=width; h=height;
        return true;
    }
};
std::array<Level,5> levels;
bool disabled = false;

void copy(const Level& src, const Level& dst) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER,src.fb);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,dst.fb);
    glBlitFramebuffer(0,0,src.w,src.h,0,0,dst.w,dst.h,GL_COLOR_BUFFER_BIT,GL_LINEAR);
}
}

void releaseUpdaterGlass() {
    for (auto& level : levels) {
        if (level.fb) glDeleteFramebuffers(1,&level.fb);
        if (level.texture) glDeleteTextures(1,&level.texture);
        level = {};
    }
}

// Called between top-level views only, outside all NanoVG save/restore pairs.
// Downsample and reconstruct on GPU. No CPU framebuffer readback.
void drawUpdaterGlass(NVGcontext* vg, int w, int h, float ratio, float scale, bool modal) {
    const int strength = ryazhenka::theme::blurStrength();
    if (!strength || disabled || w<64 || h<64 || !glBlitFramebuffer) return;
    if (!modal && !ryazhenka::WaveBackground::isEnabled()) return;
    GLint samples=0;
    glGetIntegerv(GL_SAMPLES,&samples);
    if (samples>1) return;
    nvgEndFrame(vg);
    GLint tex=0, read=0, draw=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    const Level screen{GLuint(draw),0,w,h};
    const int count=1+(strength+1)/2;
    // Intermediate strengths interpolate the last scale rather than rounding.
    for (int i=0; i<count; ++i) {
        float divisor = float(1 << (i+1));
        if (i==count-1 && strength%2) divisor *= .72f;
        if (!levels[i].resize(int(w/divisor),int(h/divisor))) {
            disabled=true;
            releaseUpdaterGlass();
            break;
        }
    }
    if (!disabled) {
        for (int i=0; i<count; ++i) copy(i ? levels[i-1] : screen,levels[i]);
        for (int i=count-1; i>=0; --i) copy(levels[i],i ? levels[i-1] : screen);
    }
    glBindTexture(GL_TEXTURE_2D,tex);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
    if (scissor) glEnable(GL_SCISSOR_TEST);
    nvgBeginFrame(vg,w,h,ratio);
    nvgScale(vg,scale,scale);
}
