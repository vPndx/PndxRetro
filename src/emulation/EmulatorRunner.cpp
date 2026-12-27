#include "emulation/EmulatorRunner.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace pndx::emulation {

namespace {

EmulatorRunner* g_activeHwRunner = nullptr;

// Minimal portable OpenGL 3.2 Core definitions loaded dynamically via SDL_GL_GetProcAddress
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLenum = unsigned int;
using GLbitfield = unsigned int;

constexpr GLenum kGlTexture2D             = 0x0DE1;
constexpr GLenum kGlRgba                  = 0x1908;
constexpr GLenum kGlRgba8                 = 0x8058;
constexpr GLenum kGlUnsignedByte          = 0x1401;
constexpr GLenum kGlLinear                = 0x2601;
constexpr GLenum kGlTextureMagFilter      = 0x2800;
constexpr GLenum kGlTextureMinFilter      = 0x2801;
constexpr GLenum kGlFramebuffer           = 0x8D40;
constexpr GLenum kGlRenderbuffer          = 0x8D41;
constexpr GLenum kGlReadFramebuffer       = 0x8CA8;
constexpr GLenum kGlDrawFramebuffer       = 0x8CA9;
constexpr GLenum kGlColorAttachment0      = 0x8CE0;
constexpr GLenum kGlDepthStencilAttach    = 0x821A;
constexpr GLenum kGlDepth24Stencil8       = 0x88F0;
constexpr GLenum kGlFramebufferComplete   = 0x8CD5;
constexpr GLbitfield kGlColorBufferBit    = 0x00004000;

struct GlProcs {
    void (*glGenFramebuffers)(GLsizei, GLuint*) = nullptr;
    void (*glDeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
    void (*glBindFramebuffer)(GLenum, GLuint) = nullptr;
    void (*glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
    void (*glFramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint) = nullptr;
    GLenum (*glCheckFramebufferStatus)(GLenum) = nullptr;
    void (*glBlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum) = nullptr;
    void (*glGenRenderbuffers)(GLsizei, GLuint*) = nullptr;
    void (*glDeleteRenderbuffers)(GLsizei, const GLuint*) = nullptr;
    void (*glBindRenderbuffer)(GLenum, GLuint) = nullptr;
    void (*glRenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei) = nullptr;
    void (*glGenTextures)(GLsizei, GLuint*) = nullptr;
    void (*glDeleteTextures)(GLsizei, const GLuint*) = nullptr;
    void (*glBindTexture)(GLenum, GLuint) = nullptr;
    void (*glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void (*glTexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void (*glViewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (*glClearColor)(float, float, float, float) = nullptr;
    void (*glClear)(GLbitfield) = nullptr;

    template <typename Fn>
    static bool load(const char* name, Fn& out) {
        out = reinterpret_cast<Fn>(SDL_GL_GetProcAddress(name));
        return out != nullptr;
    }

    bool loadAll() {
        return load("glGenFramebuffers", glGenFramebuffers) &&
               load("glDeleteFramebuffers", glDeleteFramebuffers) &&
               load("glBindFramebuffer", glBindFramebuffer) &&
               load("glFramebufferTexture2D", glFramebufferTexture2D) &&
               load("glFramebufferRenderbuffer", glFramebufferRenderbuffer) &&
               load("glCheckFramebufferStatus", glCheckFramebufferStatus) &&
               load("glBlitFramebuffer", glBlitFramebuffer) &&
               load("glGenRenderbuffers", glGenRenderbuffers) &&
               load("glDeleteRenderbuffers", glDeleteRenderbuffers) &&
               load("glBindRenderbuffer", glBindRenderbuffer) &&
               load("glRenderbufferStorage", glRenderbufferStorage) &&
               load("glGenTextures", glGenTextures) &&
               load("glDeleteTextures", glDeleteTextures) &&
               load("glBindTexture", glBindTexture) &&
               load("glTexImage2D", glTexImage2D) &&
               load("glTexParameteri", glTexParameteri) &&
               load("glViewport", glViewport) &&
               load("glClearColor", glClearColor) &&
               load("glClear", glClear);
    }
};

GlProcs g_gl;

} // namespace

EmulatorRunner::~EmulatorRunner() {
    stop();
}

uintptr_t EmulatorRunner::cbGetCurrentFramebuffer() {
    return g_activeHwRunner ? static_cast<uintptr_t>(g_activeHwRunner->hwFbo_) : 0;
}

pndx_retro_proc_address_t EmulatorRunner::cbGetProcAddress(const char* sym) {
    return reinterpret_cast<pndx_retro_proc_address_t>(SDL_GL_GetProcAddress(sym));
}

bool EmulatorRunner::start(const library::GameEntry& game,
                           const CoreMetadata& core,
                           const core::AppConfig& config,
                           const input::InputManager* inputMgr,
                           SDL_Renderer* mainRenderer) {
    (void)mainRenderer;
    stop();
    lastError_.clear();
    lastToast_.clear();

    activeGame_ = game;
    activeCore_ = core;
    config_ = config;
    inputMgr_ = inputMgr;
    volume_ = config.audioVolume;

    host_.setSystemDirectory(config.biosDirectory);
    host_.setSaveDirectory(config.savesDirectory);
    host_.setHwCallbacks(&EmulatorRunner::cbGetCurrentFramebuffer, &EmulatorRunner::cbGetProcAddress);
    host_.setInputProvider([this](unsigned port, unsigned device, unsigned index, unsigned id) {
        return queryInput(port, device, index, id);
    });
    host_.setAudioCallback([this](const int16_t* samples, size_t frames) {
        pushAudioSamples(samples, frames);
    });

    if (!host_.loadCore(core.filePath)) {
        lastError_ = host_.lastError();
        return false;
    }

    if (!host_.loadGame(game.filePath)) {
        lastError_ = host_.lastError();
        host_.unload();
        return false;
    }

    host_.setControllerPortDevice(0, PNDX_RETRO_DEVICE_JOYPAD);
    loadAutoRam();

    const auto& av = host_.avInfo();
    const double sr = av.timing.sample_rate > 8000.0 ? av.timing.sample_rate : 44100.0;
    initAudio(sr);

    if (host_.usesHwRender()) {
        const unsigned w = av.geometry.max_width > 0 ? av.geometry.max_width : 640;
        const unsigned h = av.geometry.max_height > 0 ? av.geometry.max_height : 480;
        if (!initHwGl(w, h, "PNDX RETRO — " + game.title)) {
            host_.unload();
            shutdownAudio();
            return false;
        }
        g_activeHwRunner = this;
        SDL_GL_MakeCurrent(hwWindow_, hwGlContext_);
        host_.triggerHwContextReset();
    }

    running_ = true;
    paused_ = false;
    core::Logger::instance().info("Runner", "Session demarree: " + game.title + " (" + core.libraryName + ")");
    return true;
}

void EmulatorRunner::tick(const core::AppConfig& config, const input::InputManager* inputMgr) {
    if (!running_ || paused_) {
        return;
    }
    config_ = config;
    inputMgr_ = inputMgr;
    volume_ = config.audioVolume;

    if (hwWindow_ && hwGlContext_) {
        SDL_GL_MakeCurrent(hwWindow_, hwGlContext_);
        if (g_gl.glBindFramebuffer) {
            g_gl.glBindFramebuffer(kGlFramebuffer, hwFbo_);
        }
    }

    host_.runFrame();

    if (hwWindow_ && hwGlContext_ && host_.consumeNewFrame()) {
        presentHwGlFrame();
    }
}

void EmulatorRunner::renderVideo(SDL_Renderer* renderer, int viewportW, int viewportH, bool smoothFilter) {
    if (!running_ || !renderer || hwWindow_) {
        return;
    }

    if (host_.consumeNewFrame()) {
        convertLastFrameToArgb();
        const auto& vf = host_.lastFrame();
        if (vf.width > 0 && vf.height > 0 && !argbBuffer_.empty()) {
            const int w = static_cast<int>(vf.width);
            const int h = static_cast<int>(vf.height);
            if (!videoTexture_ || texWidth_ != w || texHeight_ != h) {
                if (videoTexture_) {
                    SDL_DestroyTexture(videoTexture_);
                }
                SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, smoothFilter ? "1" : "0");
                videoTexture_ = SDL_CreateTexture(
                    renderer,
                    SDL_PIXELFORMAT_ARGB8888,
                    SDL_TEXTUREACCESS_STREAMING,
                    w, h
                );
                texWidth_ = w;
                texHeight_ = h;
            }
            if (videoTexture_) {
                SDL_UpdateTexture(videoTexture_, nullptr, argbBuffer_.data(), w * static_cast<int>(sizeof(uint32_t)));
            }
        }
    }

    if (!videoTexture_ || texWidth_ <= 0 || texHeight_ <= 0 || viewportW <= 0 || viewportH <= 0) {
        return;
    }

    float aspect = host_.avInfo().geometry.aspect_ratio;
    if (aspect <= 0.01f) {
        aspect = static_cast<float>(texWidth_) / static_cast<float>(texHeight_);
    }

    const float viewAspect = static_cast<float>(viewportW) / static_cast<float>(viewportH);
    SDL_Rect dst{};
    if (viewAspect > aspect) {
        dst.h = viewportH;
        dst.w = static_cast<int>(static_cast<float>(viewportH) * aspect);
        dst.x = (viewportW - dst.w) / 2;
        dst.y = 0;
    } else {
        dst.w = viewportW;
        dst.h = static_cast<int>(static_cast<float>(viewportW) / aspect);
        dst.x = 0;
        dst.y = (viewportH - dst.h) / 2;
    }

    SDL_RenderCopy(renderer, videoTexture_, nullptr, &dst);
}

void EmulatorRunner::stop() {
    if (running_) {
        saveAutoRam();
    }
    running_ = false;
    paused_ = false;

    if (hwWindow_ && hwGlContext_) {
        SDL_GL_MakeCurrent(hwWindow_, hwGlContext_);
        host_.triggerHwContextDestroy();
        shutdownHwGl();
    }
    if (g_activeHwRunner == this) {
        g_activeHwRunner = nullptr;
    }

    host_.setAudioCallback(nullptr);
    host_.unload();
    shutdownAudio();

    if (videoTexture_) {
        SDL_DestroyTexture(videoTexture_);
        videoTexture_ = nullptr;
    }
    texWidth_ = 0;
    texHeight_ = 0;
    argbBuffer_.clear();
}

void EmulatorRunner::setPaused(bool paused) {
    paused_ = paused;
    if (paused_) {
        saveAutoRam();
        if (audioDevice_ != 0) {
            SDL_ClearQueuedAudio(audioDevice_);
            SDL_PauseAudioDevice(audioDevice_, 1);
        }
    } else if (audioDevice_ != 0) {
        SDL_PauseAudioDevice(audioDevice_, 0);
    }
}

void EmulatorRunner::resetGame() {
    if (running_) {
        host_.reset();
        lastToast_ = "Jeu reinitialise.";
    }
}

bool EmulatorRunner::saveStateSlot(int slot) {
    if (!running_) return false;
    const auto data = host_.serializeState();
    if (data.empty()) {
        lastToast_ = "Save state non supporte par ce core.";
        return false;
    }
    std::error_code ec;
    fs::create_directories(config_.statesDirectory, ec);
    const fs::path p = fs::path(config_.statesDirectory) /
                       (activeGame_.id + ".slot" + std::to_string(slot) + ".state");
    std::ofstream out(p, std::ios::binary);
    if (!out.is_open()) return false;
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    lastToast_ = "Sauvegarde rapide Slot " + std::to_string(slot) + " enregistree.";
    return out.good();
}

bool EmulatorRunner::loadStateSlot(int slot) {
    if (!running_) return false;
    const fs::path p = fs::path(config_.statesDirectory) /
                       (activeGame_.id + ".slot" + std::to_string(slot) + ".state");
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in.is_open()) {
        lastToast_ = "Aucune sauvegarde rapide dans le Slot " + std::to_string(slot) + ".";
        return false;
    }
    const auto sz = in.tellg();
    if (sz <= 0) return false;
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(data.data()), sz);
    const bool ok = host_.unserializeState(data);
    lastToast_ = ok ? ("Slot " + std::to_string(slot) + " charge.")
                    : "Echec du chargement du state.";
    return ok;
}

void EmulatorRunner::saveAutoRam() {
    if (!running_ || config_.savesDirectory.empty()) return;
    const auto sram = host_.getSaveRam();
    if (sram.empty()) return;
    std::error_code ec;
    fs::create_directories(config_.savesDirectory, ec);
    const fs::path p = fs::path(config_.savesDirectory) / (activeGame_.id + ".srm");
    std::ofstream out(p, std::ios::binary);
    if (out.is_open()) {
        out.write(reinterpret_cast<const char*>(sram.data()), static_cast<std::streamsize>(sram.size()));
    }
}

void EmulatorRunner::loadAutoRam() {
    if (config_.savesDirectory.empty()) return;
    const fs::path p = fs::path(config_.savesDirectory) / (activeGame_.id + ".srm");
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in.is_open()) return;
    const auto sz = in.tellg();
    if (sz <= 0) return;
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> sram(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(sram.data()), sz);
    host_.setSaveRam(sram);
}

void EmulatorRunner::updateVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}

bool EmulatorRunner::initAudio(double sampleRate) {
    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            return false;
        }
    }
    SDL_AudioSpec desired{};
    desired.freq = static_cast<int>(sampleRate);
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = nullptr;

    SDL_AudioSpec obtained{};
    audioDevice_ = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
    if (audioDevice_ == 0) {
        core::Logger::instance().warn("Runner", std::string("Audio indisponible: ") + SDL_GetError());
        return false;
    }
    audioSampleRate_ = obtained.freq > 0 ? obtained.freq : desired.freq;
    SDL_PauseAudioDevice(audioDevice_, 0);
    return true;
}

void EmulatorRunner::shutdownAudio() {
    if (audioDevice_ != 0) {
        SDL_ClearQueuedAudio(audioDevice_);
        SDL_CloseAudioDevice(audioDevice_);
        audioDevice_ = 0;
    }
}

void EmulatorRunner::pushAudioSamples(const int16_t* samples, size_t frames) {
    if (audioDevice_ == 0 || !samples || frames == 0 || paused_) return;

    const Uint32 maxBytes = static_cast<Uint32>((audioSampleRate_ * 4 * 120) / 1000);
    if (SDL_GetQueuedAudioSize(audioDevice_) > maxBytes) {
        SDL_ClearQueuedAudio(audioDevice_);
    }

    if (volume_ >= 0.99f) {
        SDL_QueueAudio(audioDevice_, samples, static_cast<Uint32>(frames * 2 * sizeof(int16_t)));
        return;
    }

    std::vector<int16_t> scaled(frames * 2);
    for (size_t i = 0; i < frames * 2; ++i) {
        scaled[i] = static_cast<int16_t>(static_cast<float>(samples[i]) * volume_);
    }
    SDL_QueueAudio(audioDevice_, scaled.data(), static_cast<Uint32>(scaled.size() * sizeof(int16_t)));
}

bool EmulatorRunner::initHwGl(unsigned width, unsigned height, const std::string& title) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    hwWidth_ = std::max(320u, width);
    hwHeight_ = std::max(240u, height);

    hwWindow_ = SDL_CreateWindow(
        title.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        static_cast<int>(hwWidth_),
        static_cast<int>(hwHeight_),
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!hwWindow_) {
        lastError_ = std::string("Impossible d'ouvrir la fenetre OpenGL 3D: ") + SDL_GetError();
        return false;
    }

    hwGlContext_ = SDL_GL_CreateContext(hwWindow_);
    if (!hwGlContext_) {
        lastError_ = std::string("Impossible de creer le contexte OpenGL 3.2 Core: ") + SDL_GetError();
        SDL_DestroyWindow(hwWindow_);
        hwWindow_ = nullptr;
        return false;
    }

    SDL_GL_MakeCurrent(hwWindow_, hwGlContext_);
    SDL_GL_SetSwapInterval(config_.vsync ? 1 : 0);

    if (!g_gl.loadAll()) {
        lastError_ = "Fonctions OpenGL 3.2 FBO indisponibles.";
        shutdownHwGl();
        return false;
    }

    g_gl.glGenFramebuffers(1, &hwFbo_);
    g_gl.glBindFramebuffer(kGlFramebuffer, hwFbo_);

    g_gl.glGenTextures(1, &hwColorTex_);
    g_gl.glBindTexture(kGlTexture2D, hwColorTex_);
    g_gl.glTexImage2D(kGlTexture2D, 0, static_cast<GLint>(kGlRgba8),
                      static_cast<GLsizei>(hwWidth_), static_cast<GLsizei>(hwHeight_),
                      0, kGlRgba, kGlUnsignedByte, nullptr);
    g_gl.glTexParameteri(kGlTexture2D, kGlTextureMinFilter, static_cast<GLint>(kGlLinear));
    g_gl.glTexParameteri(kGlTexture2D, kGlTextureMagFilter, static_cast<GLint>(kGlLinear));
    g_gl.glFramebufferTexture2D(kGlFramebuffer, kGlColorAttachment0, kGlTexture2D, hwColorTex_, 0);

    g_gl.glGenRenderbuffers(1, &hwDepthRbo_);
    g_gl.glBindRenderbuffer(kGlRenderbuffer, hwDepthRbo_);
    g_gl.glRenderbufferStorage(kGlRenderbuffer, kGlDepth24Stencil8,
                               static_cast<GLsizei>(hwWidth_), static_cast<GLsizei>(hwHeight_));
    g_gl.glFramebufferRenderbuffer(kGlFramebuffer, kGlDepthStencilAttach, kGlRenderbuffer, hwDepthRbo_);

    if (g_gl.glCheckFramebufferStatus(kGlFramebuffer) != kGlFramebufferComplete) {
        lastError_ = "FBO OpenGL incomplet pour le rendu materiel.";
        shutdownHwGl();
        return false;
    }
    g_gl.glBindFramebuffer(kGlFramebuffer, 0);
    return true;
}

void EmulatorRunner::shutdownHwGl() {
    if (hwGlContext_) {
        if (hwWindow_) SDL_GL_MakeCurrent(hwWindow_, hwGlContext_);
        if (hwDepthRbo_ && g_gl.glDeleteRenderbuffers) g_gl.glDeleteRenderbuffers(1, &hwDepthRbo_);
        if (hwColorTex_ && g_gl.glDeleteTextures) g_gl.glDeleteTextures(1, &hwColorTex_);
        if (hwFbo_ && g_gl.glDeleteFramebuffers) g_gl.glDeleteFramebuffers(1, &hwFbo_);
        hwDepthRbo_ = 0;
        hwColorTex_ = 0;
        hwFbo_ = 0;
        SDL_GL_DeleteContext(hwGlContext_);
        hwGlContext_ = nullptr;
    }
    if (hwWindow_) {
        SDL_DestroyWindow(hwWindow_);
        hwWindow_ = nullptr;
    }
}

void EmulatorRunner::presentHwGlFrame() {
    if (!hwWindow_ || !hwGlContext_) return;
    int drawW = 0;
    int drawH = 0;
    SDL_GL_GetDrawableSize(hwWindow_, &drawW, &drawH);
    const unsigned srcW = host_.lastFrame().width > 0 ? std::min(host_.lastFrame().width, hwWidth_) : hwWidth_;
    const unsigned srcH = host_.lastFrame().height > 0 ? std::min(host_.lastFrame().height, hwHeight_) : hwHeight_;

    g_gl.glBindFramebuffer(kGlReadFramebuffer, hwFbo_);
    g_gl.glBindFramebuffer(kGlDrawFramebuffer, 0);
    g_gl.glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    g_gl.glClear(kGlColorBufferBit);

    const bool flipY = !host_.hwRenderCallback().bottom_left_origin;
    g_gl.glBlitFramebuffer(
        0, flipY ? static_cast<GLint>(srcH) : 0,
        static_cast<GLint>(srcW), flipY ? 0 : static_cast<GLint>(srcH),
        0, 0, drawW, drawH,
        kGlColorBufferBit, kGlLinear
    );
    g_gl.glBindFramebuffer(kGlFramebuffer, 0);
    SDL_GL_SwapWindow(hwWindow_);
}

void EmulatorRunner::convertLastFrameToArgb() {
    const auto& vf = host_.lastFrame();
    if (vf.width == 0 || vf.height == 0 || vf.pixels.empty()) return;

    const size_t total = static_cast<size_t>(vf.width) * static_cast<size_t>(vf.height);
    argbBuffer_.resize(total);

    for (unsigned y = 0; y < vf.height; ++y) {
        const uint8_t* row = vf.pixels.data() + static_cast<size_t>(y) * vf.pitch;
        uint32_t* dst = argbBuffer_.data() + static_cast<size_t>(y) * vf.width;

        if (vf.pixelFormat == PNDX_RETRO_PIXEL_FORMAT_XRGB8888) {
            const auto* src = reinterpret_cast<const uint32_t*>(row);
            for (unsigned x = 0; x < vf.width; ++x) {
                dst[x] = 0xFF000000u | (src[x] & 0x00FFFFFFu);
            }
        } else if (vf.pixelFormat == PNDX_RETRO_PIXEL_FORMAT_RGB565) {
            const auto* src = reinterpret_cast<const uint16_t*>(row);
            for (unsigned x = 0; x < vf.width; ++x) {
                const uint16_t p = src[x];
                const uint32_t r = ((p >> 11) & 0x1Fu) * 255u / 31u;
                const uint32_t g = ((p >> 5) & 0x3Fu) * 255u / 63u;
                const uint32_t b = (p & 0x1Fu) * 255u / 31u;
                dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        } else { // 0RGB1555
            const auto* src = reinterpret_cast<const uint16_t*>(row);
            for (unsigned x = 0; x < vf.width; ++x) {
                const uint16_t p = src[x];
                const uint32_t r = ((p >> 10) & 0x1Fu) * 255u / 31u;
                const uint32_t g = ((p >> 5) & 0x1Fu) * 255u / 31u;
                const uint32_t b = (p & 0x1Fu) * 255u / 31u;
                dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
}

int16_t EmulatorRunner::queryInput(unsigned port, unsigned device, unsigned index, unsigned id) const {
    if (paused_) return 0;

    if (device == PNDX_RETRO_DEVICE_ANALOG) {
        if (inputMgr_ && port < inputMgr_->controllers().size()) {
            const auto& pad = inputMgr_->controllers()[port];
            float val = 0.0f;
            if (index == PNDX_RETRO_DEVICE_INDEX_ANALOG_LEFT) {
                val = (id == PNDX_RETRO_DEVICE_ID_ANALOG_X) ? pad.leftX : pad.leftY;
            } else if (index == PNDX_RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
                val = (id == PNDX_RETRO_DEVICE_ID_ANALOG_X) ? pad.rightX : pad.rightY;
            }
            return static_cast<int16_t>(std::clamp(val, -1.0f, 1.0f) * 32767.0f);
        }
        return 0;
    }

    if (device != PNDX_RETRO_DEVICE_JOYPAD) {
        return 0;
    }

    bool pressed = false;

    // Controller mapping (port 0..N)
    if (inputMgr_ && port < inputMgr_->controllers().size()) {
        const auto& pad = inputMgr_->controllers()[port];
        switch (id) {
            case PNDX_RETRO_DEVICE_ID_JOYPAD_B:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_A]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_A:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_B]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_Y:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_X]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_X:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_Y]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_SELECT: pressed = pad.buttons[SDL_CONTROLLER_BUTTON_BACK]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_START:  pressed = pad.buttons[SDL_CONTROLLER_BUTTON_START]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_UP:     pressed = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP] || (pad.leftY < -0.5f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_DOWN:   pressed = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] || (pad.leftY > 0.5f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_LEFT:   pressed = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT] || (pad.leftX < -0.5f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_RIGHT:  pressed = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] || (pad.leftX > 0.5f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_L:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_R:      pressed = pad.buttons[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_L2:     pressed = (pad.triggerLeft > 0.4f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_R2:     pressed = (pad.triggerRight > 0.4f); break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_L3:     pressed = pad.buttons[SDL_CONTROLLER_BUTTON_LEFTSTICK]; break;
            case PNDX_RETRO_DEVICE_ID_JOYPAD_R3:     pressed = pad.buttons[SDL_CONTROLLER_BUTTON_RIGHTSTICK]; break;
            default: break;
        }
    }

    // Keyboard fallback on port 0
    if (!pressed && port == 0) {
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        if (keys) {
            switch (id) {
                case PNDX_RETRO_DEVICE_ID_JOYPAD_UP:     pressed = keys[SDL_SCANCODE_UP] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_DOWN:   pressed = keys[SDL_SCANCODE_DOWN] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_LEFT:   pressed = keys[SDL_SCANCODE_LEFT] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_RIGHT:  pressed = keys[SDL_SCANCODE_RIGHT] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_B:      pressed = keys[SDL_SCANCODE_Z] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_A:      pressed = keys[SDL_SCANCODE_X] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_Y:      pressed = keys[SDL_SCANCODE_A] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_X:      pressed = keys[SDL_SCANCODE_S] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_L:      pressed = keys[SDL_SCANCODE_Q] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_R:      pressed = keys[SDL_SCANCODE_W] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_START:  pressed = keys[SDL_SCANCODE_RETURN] != 0; break;
                case PNDX_RETRO_DEVICE_ID_JOYPAD_SELECT: pressed = (keys[SDL_SCANCODE_RSHIFT] != 0 || keys[SDL_SCANCODE_TAB] != 0); break;
                default: break;
            }
        }
    }

    return pressed ? 1 : 0;
}

} // namespace pndx::emulation
