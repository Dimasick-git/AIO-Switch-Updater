#include <minizip/unzip.h>
#include <array>
#include "ryazhenka_audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#ifdef __SWITCH__
#include <switch.h>
#endif

#include "constants.hpp"
#include "fs.hpp"
#include "ryazhenka_logger.hpp"
#include "utils.hpp"

namespace ryazhenka::audio {

namespace {

constexpr int kSampleRate = 48000;
constexpr int kChannels = 2;
constexpr std::size_t kAlignment = 0x1000;
// 0x5000 = 20480 bytes = ~107 ms of 48 kHz s16 stereo. Multiple of 0x1000 so
// it satisfies libnx audout's buffer-size alignment requirement.
constexpr std::size_t kBufferBytes = 0x5000;
constexpr std::size_t kSamplesPerBuffer =
    kBufferBytes / (sizeof(std::int16_t) * kChannels);

bool g_initialized = false;
// Default ON: the user asked for UI sound out of the box. init() still honours
// an explicit ryazhenka_audio_enabled:false in config.json if the user turned
// it off, so this only affects fresh configs.
bool g_enabled = true;
bool navigationEnabled = true, enterEnabled = true, backEnabled = true, wallEnabled = true;
bool ready = false;

#ifdef __SWITCH__

struct Effect {
    AudioOutBuffer hdr[2];
    void* mem[2] = {nullptr, nullptr};
    int next = 0;
};

Effect g_focus, g_click, g_success, g_error, g_back;

// RyazhaHand ships mono PCM. Parse RIFF chunks (including LIST/JUNK)
// rather than assuming a fixed 44-byte header. Fall back to the built-in tone.
bool loadSound(unzFile zip, const char* name, Effect& effect) {
    if (!zip || unzLocateFile(zip,name,2)!=UNZ_OK || unzOpenCurrentFile(zip)!=UNZ_OK) return false;
    std::array<unsigned char, 16384> bytes;
    int n=unzReadCurrentFile(zip,bytes.data(),bytes.size());
    if (unzCloseCurrentFile(zip)!=UNZ_OK || n<44 ||
        std::memcmp(bytes.data(),"RIFF",4) || std::memcmp(bytes.data()+8,"WAVE",4)) return false;
    auto u16at=[&](size_t i){return bytes[i] | (bytes[i+1]<<8);};
    auto u32at=[&](size_t i){return unsigned(u16at(i)) | (unsigned(u16at(i+2))<<16);};
    bool pcm=false;
    for (size_t i=12; i+8<=size_t(n); ) {
        const auto len=u32at(i+4);
        if (len>size_t(n)-i-8) break;
        if (!std::memcmp(bytes.data()+i,"fmt ",4) && len>=16)
            pcm=u16at(i+8)==1 && u16at(i+10)==1 && u32at(i+12)==48000 && u16at(i+22)==16;
        if (pcm && !std::memcmp(bytes.data()+i,"data",4) && len>=2 && !(len%2) && len<=kBufferBytes/2) {
            for (int b=0;b<2;++b) {
                auto* dst=static_cast<int16_t*>(effect.mem[b]);
                for (size_t j=0;j<len/2;++j) dst[2*j]=dst[2*j+1]=int16_t(u16at(i+8+j*2));
                effect.hdr[b].data_size=len*2;
            }
            return true;
        }
        i+=8+len+(len&1);
    }
    return false;
}

// Single sine tone with an attack-decay envelope. Volume in [0, 1].
void fillSine(std::int16_t* dst, std::size_t samples, float freqHz, float volume) {
    constexpr float kTwoPi = 6.28318530718f;
    const float dt = 1.0f / static_cast<float>(kSampleRate);
    for (std::size_t i = 0; i < samples; ++i) {
        const float life = static_cast<float>(i) / static_cast<float>(samples);
        float env;
        if (life < 0.08f)       env = life / 0.08f;          // 8% attack
        else if (life > 0.35f)  env = std::max(0.0f, (1.0f - life) / 0.65f);  // 65% decay
        else                    env = 1.0f;
        const float s = std::sin(kTwoPi * freqHz * (i * dt)) * env * volume;
        const auto v = static_cast<std::int16_t>(s * 32760.0f);
        dst[i * 2 + 0] = v;
        dst[i * 2 + 1] = v;
    }
}

// Two-tone chord with the same envelope.
void fillChord(std::int16_t* dst, std::size_t samples,
               float f1, float f2, float volume) {
    constexpr float kTwoPi = 6.28318530718f;
    const float dt = 1.0f / static_cast<float>(kSampleRate);
    for (std::size_t i = 0; i < samples; ++i) {
        const float life = static_cast<float>(i) / static_cast<float>(samples);
        float env;
        if (life < 0.05f)       env = life / 0.05f;
        else if (life > 0.3f)   env = std::max(0.0f, (1.0f - life) / 0.7f);
        else                    env = 1.0f;
        const float t = i * dt;
        const float s = (std::sin(kTwoPi * f1 * t) + std::sin(kTwoPi * f2 * t))
                        * 0.5f * env * volume;
        const auto v = static_cast<std::int16_t>(s * 32760.0f);
        dst[i * 2 + 0] = v;
        dst[i * 2 + 1] = v;
    }
}

bool allocBuffersForEffect(Effect& e) {
    for (int i = 0; i < 2; ++i) {
        // C-style aligned_alloc — same call libultrahand uses for its DMA
        // playback buffer, so we know it's available in devkitPro's newlib.
        void* p = aligned_alloc(kAlignment, kBufferBytes);
        if (!p)
            return false;
        e.mem[i] = p;
        std::memset(p, 0, kBufferBytes);
        std::memset(&e.hdr[i], 0, sizeof(AudioOutBuffer));
        e.hdr[i].buffer      = p;
        e.hdr[i].buffer_size = kBufferBytes;
        e.hdr[i].data_size   = kBufferBytes;
    }
    return true;
}

void freeBuffersForEffect(Effect& e) {
    for (int i = 0; i < 2; ++i) {
        free(e.mem[i]);  // paired with aligned_alloc above
        e.mem[i] = nullptr;
    }
}

void playEffect(Effect& e) {
    if (!g_initialized || !g_enabled)
        return;

    // Reclaim every buffer audout has finished playing. This is the whole
    // reason UI sound "only worked once": audout keeps each appended buffer on
    // an internal released list after it finishes, and a buffer that is still
    // on that list cannot be appended again. Without draining it here the four
    // pre-baked effect buffers all ended up stuck "released-but-not-reclaimed"
    // after the first couple of plays and every later append silently failed.
    // audoutGetReleasedAudioOutBuffer does NOT block (it just returns whatever
    // is ready, count may be 0), so it is safe to call from the UI thread.
    // Bounded to 8 (the total buffer count) so we can never spin here even if
    // the libnx return semantics surprise us. audoutGetReleasedAudioOutBuffer
    // is the non-blocking poll (audoutWaitPlayFinish is the blocking variant),
    // so this returns count==0 and breaks once the released list is drained.
    for (int guard = 0; guard < 8; ++guard) {
        AudioOutBuffer* released = nullptr;
        u32 releasedCount = 0;
        if (R_FAILED(audoutGetReleasedAudioOutBuffer(&released, &releasedCount)) ||
            releasedCount == 0)
            break;
        // Nothing to do with the pointer — our buffers are statically owned;
        // reclaiming simply takes them off audout's released list so they can
        // be re-appended below.
    }

    // Round-robin between the two pre-baked buffers. If the chosen one is still
    // queued (effect retriggered faster than its ~107 ms playback), the append
    // returns an error code — we ignore it; the sound plays on the next press.
    (void)audoutAppendAudioOutBuffer(&e.hdr[e.next]);
    e.next = (e.next + 1) % 2;
}

#endif  // __SWITCH__

}  // namespace

// Brings libnx audout up + renders the four tone buffers. Safe to call from
// init() (boot path) OR from setEnabled(true) (user toggled on after launch).
// No-op when already initialised or when applet mode forbids audout.
static void doInit() {
    if (g_initialized)
        return;
#ifdef __SWITCH__
    Result rc = audoutInitialize();
    if (R_FAILED(rc)) {
        log::warn("audio: audoutInitialize failed");
        return;
    }
    rc = audoutStartAudioOut();
    if (R_FAILED(rc)) {
        log::warn("audio: audoutStartAudioOut failed");
        audoutExit();
        return;
    }

    bool ok = true;
    ok = ok && allocBuffersForEffect(g_focus);
    ok = ok && allocBuffersForEffect(g_click);
    ok = ok && allocBuffersForEffect(g_success);
    ok = ok && allocBuffersForEffect(g_error);
    ok = ok && allocBuffersForEffect(g_back);
    if (!ok) {
        log::warn("audio: aligned_alloc failed");
        freeBuffersForEffect(g_focus);
        freeBuffersForEffect(g_click);
        freeBuffersForEffect(g_success);
        freeBuffersForEffect(g_error);
    freeBuffersForEffect(g_back);
        audoutStopAudioOut();
        audoutExit();
        return;
    }

    fillSine (static_cast<std::int16_t*>(g_focus.mem[0]),   kSamplesPerBuffer, 880.0f, 0.16f);
    std::memcpy(g_focus.mem[1],   g_focus.mem[0],   kBufferBytes);
    fillChord(static_cast<std::int16_t*>(g_click.mem[0]),   kSamplesPerBuffer, 660.0f, 880.0f, 0.20f);
    std::memcpy(g_click.mem[1],   g_click.mem[0],   kBufferBytes);
    fillChord(static_cast<std::int16_t*>(g_success.mem[0]), kSamplesPerBuffer, 880.0f, 1318.5f, 0.22f);
    std::memcpy(g_success.mem[1], g_success.mem[0], kBufferBytes);
    fillChord(static_cast<std::int16_t*>(g_error.mem[0]),   kSamplesPerBuffer, 220.0f, 311.0f, 0.20f);
    std::memcpy(g_error.mem[1],   g_error.mem[0],   kBufferBytes);

    for(int i=0; i<2; ++i) std::memcpy(g_back.mem[i], g_click.mem[i], kBufferBytes);
    if (auto zip=unzOpen("sdmc:/config/ryazhahand/sounds/default.zip")) {
        loadSound(zip,"move.wav",g_focus);
        loadSound(zip,"enter.wav",g_click);
        loadSound(zip,"exit.wav",g_back);
        loadSound(zip,"on.wav",g_success);
        loadSound(zip,"wall.wav",g_error);
        unzClose(zip);
    }
    g_initialized = true;
    log::info("audio: libnx audout ready");
#else
    log::info("audio: stub (non-switch build)");
#endif
}

void configure(bool enabled, bool navigation, bool enter, bool back, bool wall) {
    navigationEnabled=navigation;
    enterEnabled=enter;
    backEnabled=back;
    wallEnabled=wall;
    if (g_enabled!=enabled) setEnabled(enabled);
}
void init() {
    ready = true;
    if (g_enabled) doInit();
}

void back() {
#ifdef __SWITCH__
    if (backEnabled) playEffect(g_back);
#endif
}

void exit() {
#ifdef __SWITCH__
    if (!g_initialized)
        return;
    audoutStopAudioOut();
    audoutExit();
    freeBuffersForEffect(g_focus);
    freeBuffersForEffect(g_click);
    freeBuffersForEffect(g_success);
    freeBuffersForEffect(g_error);
    freeBuffersForEffect(g_back);
    g_initialized = false;
#endif
}

void focus()   {
#ifdef __SWITCH__
    if (navigationEnabled) playEffect(g_focus);
#endif
}
void click()   {
#ifdef __SWITCH__
    if (enterEnabled) playEffect(g_click);
#endif
}
void success() {
#ifdef __SWITCH__
    if (enterEnabled) playEffect(g_success);
#endif
}
void error()   {
#ifdef __SWITCH__
    if (wallEnabled) playEffect(g_error);
#endif
}

void setEnabled(bool enabled) {
    g_enabled = enabled;
    // Lazy init when the user turns sound on mid-session — without this they
    // had to relaunch the app for the audout setup to actually run.
    if (enabled && ready)
        doInit();
}
bool isEnabled() { return g_enabled; }

}  // namespace ryazhenka::audio
