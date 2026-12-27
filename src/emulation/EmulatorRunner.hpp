#pragma once

#include "core/Config.hpp"
#include "emulation/LibretroHost.hpp"
#include "input/InputManager.hpp"
#include "library/GameEntry.hpp"

#include <SDL.h>
#include <cstdint>
#include <string>
#include <vector>

namespace pndx::emulation {

/**
 * @brief Live in-app Libretro game runner handling video (SDL_Texture + OpenGL HW FBO),
 *        stereo SDL audio, keyboard/controller input, SRAM auto-saves, and Save States.
 */
class EmulatorRunner {
public:
    EmulatorRunner() = default;
    ~EmulatorRunner();

    EmulatorRunner(const EmulatorRunner&) = delete;
    EmulatorRunner& operator=(const EmulatorRunner&) = delete;

    bool start(const library::GameEntry& game,
               const CoreMetadata& core,
               const core::AppConfig& config,
               const input::InputManager* inputMgr,
               SDL_Renderer* mainRenderer);

    void tick(const core::AppConfig& config, const input::InputManager* inputMgr);
    void renderVideo(SDL_Renderer* renderer, int viewportW, int viewportH, bool smoothFilter);
    void stop();

    void setPaused(bool paused);
    bool isPaused() const { return paused_; }
    bool isRunning() const { return running_; }
    bool usesHwWindow() const { return hwWindow_ != nullptr; }
    SDL_Window* hwWindow() const { return hwWindow_; }

    void resetGame();
    bool saveStateSlot(int slot);
    bool loadStateSlot(int slot);
    void saveAutoRam();
    void updateVolume(float volume);

    const library::GameEntry& activeGame() const { return activeGame_; }
    const CoreMetadata& activeCore() const { return activeCore_; }
    const std::string& lastError() const { return lastError_; }
    const std::string& lastToast() const { return lastToast_; }
    void clearToast() { lastToast_.clear(); }

private:
    bool initAudio(double sampleRate);
    void shutdownAudio();
    void pushAudioSamples(const int16_t* samples, size_t frames);

    bool initHwGl(unsigned width, unsigned height, const std::string& title);
    void shutdownHwGl();
    void presentHwGlFrame();

    void convertLastFrameToArgb();
    void loadAutoRam();
    int16_t queryInput(unsigned port, unsigned device, unsigned index, unsigned id) const;

    static uintptr_t cbGetCurrentFramebuffer();
    static pndx_retro_proc_address_t cbGetProcAddress(const char* sym);

    LibretroHost host_;
    library::GameEntry activeGame_{};
    CoreMetadata activeCore_{};
    core::AppConfig config_{};
    const input::InputManager* inputMgr_ = nullptr;

    bool running_ = false;
    bool paused_ = false;
    float volume_ = 0.85f;
    std::string lastError_;
    std::string lastToast_;

    // Software video output
    SDL_Texture* videoTexture_ = nullptr;
    int texWidth_ = 0;
    int texHeight_ = 0;
    std::vector<uint32_t> argbBuffer_;

    // Audio output
    SDL_AudioDeviceID audioDevice_ = 0;
    int audioSampleRate_ = 44100;

    // Optional OpenGL 3.2 Core HW render window & FBO
    SDL_Window* hwWindow_ = nullptr;
    SDL_GLContext hwGlContext_ = nullptr;
    unsigned hwFbo_ = 0;
    unsigned hwColorTex_ = 0;
    unsigned hwDepthRbo_ = 0;
    unsigned hwWidth_ = 640;
    unsigned hwHeight_ = 480;
};

} // namespace pndx::emulation
