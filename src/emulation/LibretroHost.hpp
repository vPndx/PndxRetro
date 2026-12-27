#pragma once

#include "emulation/LibretroTypes.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace pndx::emulation {

struct CoreMetadata {
    std::string filePath;
    std::string libraryName;
    std::string libraryVersion;
    std::vector<std::string> validExtensions;
    bool needFullpath = false;
    int apiVersion = 0;
};

struct VideoFrame {
    unsigned width = 0;
    unsigned height = 0;
    size_t pitch = 0;
    pndx_retro_pixel_format pixelFormat = PNDX_RETRO_PIXEL_FORMAT_0RGB1555;
    std::vector<uint8_t> pixels;
};

/**
 * @brief Dynamic loader and runtime host for Libretro v1 cores (.dylib / .so / .dll).
 */
class LibretroHost {
public:
    using InputStateProvider = std::function<int16_t(unsigned port, unsigned device, unsigned index, unsigned id)>;

    LibretroHost() = default;
    ~LibretroHost();

    LibretroHost(const LibretroHost&) = delete;
    LibretroHost& operator=(const LibretroHost&) = delete;

    static std::optional<CoreMetadata> inspectCore(const std::string& corePath);

    bool loadCore(const std::string& corePath);
    bool loadGame(const std::string& romPath);
    void runFrame();
    void reset();
    void unload();

    std::vector<uint8_t> serializeState();
    bool unserializeState(const std::vector<uint8_t>& state);

    void setSystemDirectory(const std::string& dir);
    void setSaveDirectory(const std::string& dir);
    void setInputProvider(InputStateProvider provider);

    bool isCoreLoaded() const { return handle_ != nullptr; }
    bool isGameLoaded() const { return gameLoaded_; }
    const CoreMetadata& metadata() const { return metadata_; }
    const pndx_retro_system_av_info& avInfo() const { return avInfo_; }
    const VideoFrame& lastFrame() const { return lastFrame_; }
    const std::vector<int16_t>& lastAudioSamples() const { return lastAudioSamples_; }
    const std::string& lastError() const { return lastError_; }

private:
    struct Symbols {
        unsigned (*retro_api_version)() = nullptr;
        void (*retro_init)() = nullptr;
        void (*retro_deinit)() = nullptr;
        void (*retro_set_environment)(pndx_retro_environment_t) = nullptr;
        void (*retro_set_video_refresh)(pndx_retro_video_refresh_t) = nullptr;
        void (*retro_set_audio_sample)(pndx_retro_audio_sample_t) = nullptr;
        void (*retro_set_audio_sample_batch)(pndx_retro_audio_sample_batch_t) = nullptr;
        void (*retro_set_input_poll)(pndx_retro_input_poll_t) = nullptr;
        void (*retro_set_input_state)(pndx_retro_input_state_t) = nullptr;
        void (*retro_get_system_info)(pndx_retro_system_info*) = nullptr;
        void (*retro_get_system_av_info)(pndx_retro_system_av_info*) = nullptr;
        bool (*retro_load_game)(const pndx_retro_game_info*) = nullptr;
        void (*retro_unload_game)() = nullptr;
        void (*retro_run)() = nullptr;
        void (*retro_reset)() = nullptr;
        size_t (*retro_serialize_size)() = nullptr;
        bool (*retro_serialize)(void*, size_t) = nullptr;
        bool (*retro_unserialize)(const void*, size_t) = nullptr;
    };

    bool handleEnvironment(unsigned cmd, void* data);
    void handleVideoRefresh(const void* data, unsigned width, unsigned height, size_t pitch);
    void handleAudioSample(int16_t left, int16_t right);
    size_t handleAudioBatch(const int16_t* data, size_t frames);
    void handleInputPoll();
    int16_t handleInputState(unsigned port, unsigned device, unsigned index, unsigned id);

    static bool cbEnvironment(unsigned cmd, void* data);
    static void cbVideoRefresh(const void* data, unsigned width, unsigned height, size_t pitch);
    static void cbAudioSample(int16_t left, int16_t right);
    static size_t cbAudioBatch(const int16_t* data, size_t frames);
    static void cbInputPoll();
    static int16_t cbInputState(unsigned port, unsigned device, unsigned index, unsigned id);

    static std::vector<std::string> splitExtensions(const char* extList);

    void* handle_ = nullptr;
    Symbols sym_{};
    CoreMetadata metadata_{};
    pndx_retro_system_av_info avInfo_{};
    pndx_retro_pixel_format pixelFormat_ = PNDX_RETRO_PIXEL_FORMAT_0RGB1555;

    std::string systemDir_;
    std::string saveDir_;
    std::string lastError_;

    bool coreInitialized_ = false;
    bool gameLoaded_ = false;
    bool supportNoGame_ = false;

    std::vector<uint8_t> loadedRomBuffer_;
    VideoFrame lastFrame_;
    std::vector<int16_t> lastAudioSamples_;
    InputStateProvider inputProvider_;
};

} // namespace pndx::emulation
