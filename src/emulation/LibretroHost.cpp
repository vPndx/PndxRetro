#include "emulation/LibretroHost.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace pndx::emulation {

namespace {

thread_local LibretroHost* t_activeHost = nullptr;

struct ActiveHostGuard {
    LibretroHost* previous;
    explicit ActiveHostGuard(LibretroHost* current) : previous(t_activeHost) {
        t_activeHost = current;
    }
    ~ActiveHostGuard() {
        t_activeHost = previous;
    }
};

void* openDynamicLib(const std::string& path, std::string& errOut) {
#if defined(_WIN32)
    HMODULE mod = LoadLibraryA(path.c_str());
    if (!mod) {
        errOut = "LoadLibraryA failed";
    }
    return reinterpret_cast<void*>(mod);
#else
    dlerror();
    void* handle = dlopen(path.c_str(), RTLD_LAZY | RTLD_LOCAL);
    if (!handle) {
        const char* err = dlerror();
        errOut = err ? err : "dlopen failed";
    }
    return handle;
#endif
}

void closeDynamicLib(void* handle) {
    if (!handle) return;
#if defined(_WIN32)
    FreeLibrary(reinterpret_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}

template <typename Fn>
bool loadSymbol(void* handle, const char* name, Fn& outFn) {
#if defined(_WIN32)
    FARPROC sym = GetProcAddress(reinterpret_cast<HMODULE>(handle), name);
    outFn = reinterpret_cast<Fn>(sym);
#else
    void* sym = dlsym(handle, name);
    outFn = reinterpret_cast<Fn>(sym);
#endif
    return outFn != nullptr;
}

} // namespace

LibretroHost::~LibretroHost() {
    unload();
}

std::vector<std::string> LibretroHost::splitExtensions(const char* extList) {
    std::vector<std::string> out;
    if (!extList) return out;
    std::stringstream ss(extList);
    std::string token;
    while (std::getline(ss, token, '|')) {
        std::transform(token.begin(), token.end(), token.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (!token.empty()) {
            out.push_back("." + token);
        }
    }
    return out;
}

std::optional<CoreMetadata> LibretroHost::inspectCore(const std::string& corePath) {
    std::string err;
    void* handle = openDynamicLib(corePath, err);
    if (!handle) {
        return std::nullopt;
    }

    unsigned (*apiVersionFn)() = nullptr;
    void (*sysInfoFn)(pndx_retro_system_info*) = nullptr;
    if (!loadSymbol(handle, "retro_api_version", apiVersionFn) ||
        !loadSymbol(handle, "retro_get_system_info", sysInfoFn)) {
        closeDynamicLib(handle);
        return std::nullopt;
    }

    pndx_retro_system_info info{};
    sysInfoFn(&info);

    CoreMetadata meta;
    meta.filePath = corePath;
    meta.apiVersion = static_cast<int>(apiVersionFn());
    meta.libraryName = info.library_name ? info.library_name : "Unknown Core";
    meta.libraryVersion = info.library_version ? info.library_version : "0.0";
    meta.validExtensions = splitExtensions(info.valid_extensions);
    meta.needFullpath = info.need_fullpath;

    closeDynamicLib(handle);
    return meta;
}

bool LibretroHost::loadCore(const std::string& corePath) {
    unload();
    lastError_.clear();

    handle_ = openDynamicLib(corePath, lastError_);
    if (!handle_) {
        core::Logger::instance().error("LibretroHost", "Impossible de charger le core: " + lastError_);
        return false;
    }

    const bool ok =
        loadSymbol(handle_, "retro_api_version", sym_.retro_api_version) &&
        loadSymbol(handle_, "retro_init", sym_.retro_init) &&
        loadSymbol(handle_, "retro_deinit", sym_.retro_deinit) &&
        loadSymbol(handle_, "retro_set_environment", sym_.retro_set_environment) &&
        loadSymbol(handle_, "retro_set_video_refresh", sym_.retro_set_video_refresh) &&
        loadSymbol(handle_, "retro_set_audio_sample", sym_.retro_set_audio_sample) &&
        loadSymbol(handle_, "retro_set_audio_sample_batch", sym_.retro_set_audio_sample_batch) &&
        loadSymbol(handle_, "retro_set_input_poll", sym_.retro_set_input_poll) &&
        loadSymbol(handle_, "retro_set_input_state", sym_.retro_set_input_state) &&
        loadSymbol(handle_, "retro_get_system_info", sym_.retro_get_system_info) &&
        loadSymbol(handle_, "retro_get_system_av_info", sym_.retro_get_system_av_info) &&
        loadSymbol(handle_, "retro_load_game", sym_.retro_load_game) &&
        loadSymbol(handle_, "retro_unload_game", sym_.retro_unload_game) &&
        loadSymbol(handle_, "retro_run", sym_.retro_run) &&
        loadSymbol(handle_, "retro_reset", sym_.retro_reset);

    // Optional serialization symbols
    loadSymbol(handle_, "retro_serialize_size", sym_.retro_serialize_size);
    loadSymbol(handle_, "retro_serialize", sym_.retro_serialize);
    loadSymbol(handle_, "retro_unserialize", sym_.retro_unserialize);

    if (!ok) {
        lastError_ = "Symboles Libretro obligatoires manquants dans " + corePath;
        core::Logger::instance().error("LibretroHost", lastError_);
        unload();
        return false;
    }

    const unsigned api = sym_.retro_api_version();
    if (api != PNDX_RETRO_API_VERSION) {
        lastError_ = "Version ABI Libretro incompatible: " + std::to_string(api);
        unload();
        return false;
    }

    pndx_retro_system_info info{};
    sym_.retro_get_system_info(&info);
    metadata_.filePath = corePath;
    metadata_.apiVersion = static_cast<int>(api);
    metadata_.libraryName = info.library_name ? info.library_name : "Unknown Core";
    metadata_.libraryVersion = info.library_version ? info.library_version : "0.0";
    metadata_.validExtensions = splitExtensions(info.valid_extensions);
    metadata_.needFullpath = info.need_fullpath;

    ActiveHostGuard guard(this);
    sym_.retro_set_environment(&LibretroHost::cbEnvironment);
    sym_.retro_set_video_refresh(&LibretroHost::cbVideoRefresh);
    sym_.retro_set_audio_sample(&LibretroHost::cbAudioSample);
    sym_.retro_set_audio_sample_batch(&LibretroHost::cbAudioBatch);
    sym_.retro_set_input_poll(&LibretroHost::cbInputPoll);
    sym_.retro_set_input_state(&LibretroHost::cbInputState);
    sym_.retro_init();
    coreInitialized_ = true;

    core::Logger::instance().info(
        "LibretroHost",
        "Core charge: " + metadata_.libraryName + " v" + metadata_.libraryVersion
    );
    return true;
}

bool LibretroHost::loadGame(const std::string& romPath) {
    if (!coreInitialized_) {
        lastError_ = "Core non initialise";
        return false;
    }
    if (gameLoaded_) {
        ActiveHostGuard guard(this);
        sym_.retro_unload_game();
        gameLoaded_ = false;
    }

    loadedRomBuffer_.clear();
    pndx_retro_game_info gameInfo{};
    gameInfo.path = romPath.c_str();

    if (!metadata_.needFullpath && !romPath.empty()) {
        std::ifstream in(romPath, std::ios::binary | std::ios::ate);
        if (!in.is_open()) {
            lastError_ = "Impossible d'ouvrir la ROM: " + romPath;
            return false;
        }
        const auto sz = in.tellg();
        in.seekg(0, std::ios::beg);
        loadedRomBuffer_.resize(static_cast<size_t>(sz));
        if (sz > 0) {
            in.read(reinterpret_cast<char*>(loadedRomBuffer_.data()), sz);
        }
        gameInfo.data = loadedRomBuffer_.data();
        gameInfo.size = loadedRomBuffer_.size();
    }

    ActiveHostGuard guard(this);
    if (!sym_.retro_load_game(&gameInfo)) {
        lastError_ = "retro_load_game a refuse le fichier: " + romPath;
        return false;
    }
    sym_.retro_get_system_av_info(&avInfo_);
    gameLoaded_ = true;
    return true;
}

void LibretroHost::runFrame() {
    if (!coreInitialized_ || !gameLoaded_) {
        return;
    }
    lastAudioSamples_.clear();
    ActiveHostGuard guard(this);
    sym_.retro_run();
}

void LibretroHost::reset() {
    if (!coreInitialized_ || !gameLoaded_) {
        return;
    }
    ActiveHostGuard guard(this);
    sym_.retro_reset();
}

std::vector<uint8_t> LibretroHost::serializeState() {
    if (!coreInitialized_ || !gameLoaded_ || !sym_.retro_serialize_size || !sym_.retro_serialize) {
        return {};
    }
    ActiveHostGuard guard(this);
    const size_t sz = sym_.retro_serialize_size();
    if (sz == 0) {
        return {};
    }
    std::vector<uint8_t> state(sz);
    if (!sym_.retro_serialize(state.data(), sz)) {
        return {};
    }
    return state;
}

bool LibretroHost::unserializeState(const std::vector<uint8_t>& state) {
    if (!coreInitialized_ || !gameLoaded_ || !sym_.retro_unserialize || state.empty()) {
        return false;
    }
    ActiveHostGuard guard(this);
    return sym_.retro_unserialize(state.data(), state.size());
}

void LibretroHost::unload() {
    if (coreInitialized_) {
        ActiveHostGuard guard(this);
        if (gameLoaded_ && sym_.retro_unload_game) {
            sym_.retro_unload_game();
        }
        if (sym_.retro_deinit) {
            sym_.retro_deinit();
        }
    }
    gameLoaded_ = false;
    coreInitialized_ = false;
    loadedRomBuffer_.clear();
    sym_ = Symbols{};
    if (handle_) {
        closeDynamicLib(handle_);
        handle_ = nullptr;
    }
}

void LibretroHost::setSystemDirectory(const std::string& dir) { systemDir_ = dir; }
void LibretroHost::setSaveDirectory(const std::string& dir) { saveDir_ = dir; }
void LibretroHost::setInputProvider(InputStateProvider provider) { inputProvider_ = std::move(provider); }

bool LibretroHost::handleEnvironment(unsigned cmd, void* data) {
    switch (cmd) {
        case PNDX_RETRO_ENVIRONMENT_GET_CAN_DUPE:
            if (data) *static_cast<bool*>(data) = true;
            return true;
        case PNDX_RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            if (data) {
                pixelFormat_ = *static_cast<const pndx_retro_pixel_format*>(data);
                return true;
            }
            return false;
        case PNDX_RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            if (data) {
                *static_cast<const char**>(data) = systemDir_.empty() ? nullptr : systemDir_.c_str();
                return !systemDir_.empty();
            }
            return false;
        case PNDX_RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            if (data) {
                *static_cast<const char**>(data) = saveDir_.empty() ? nullptr : saveDir_.c_str();
                return !saveDir_.empty();
            }
            return false;
        case PNDX_RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
            if (data) {
                supportNoGame_ = *static_cast<const bool*>(data);
                return true;
            }
            return false;
        case PNDX_RETRO_ENVIRONMENT_SET_GEOMETRY:
            if (data) {
                avInfo_.geometry = *static_cast<const pndx_retro_game_geometry*>(data);
                return true;
            }
            return false;
        case PNDX_RETRO_ENVIRONMENT_GET_OVERSCAN:
            if (data) *static_cast<bool*>(data) = false;
            return true;
        case PNDX_RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            if (data) *static_cast<bool*>(data) = false;
            return true;
        default:
            return false;
    }
}

void LibretroHost::handleVideoRefresh(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (!data || width == 0 || height == 0 || pitch == 0) {
        return;
    }
    lastFrame_.width = width;
    lastFrame_.height = height;
    lastFrame_.pitch = pitch;
    lastFrame_.pixelFormat = pixelFormat_;
    lastFrame_.pixels.resize(static_cast<size_t>(height) * pitch);
    std::memcpy(lastFrame_.pixels.data(), data, lastFrame_.pixels.size());
}

void LibretroHost::handleAudioSample(int16_t left, int16_t right) {
    lastAudioSamples_.push_back(left);
    lastAudioSamples_.push_back(right);
}

size_t LibretroHost::handleAudioBatch(const int16_t* data, size_t frames) {
    if (data && frames > 0) {
        lastAudioSamples_.insert(lastAudioSamples_.end(), data, data + frames * 2);
    }
    return frames;
}

void LibretroHost::handleInputPoll() {}

int16_t LibretroHost::handleInputState(unsigned port, unsigned device, unsigned index, unsigned id) {
    if (inputProvider_) {
        return inputProvider_(port, device, index, id);
    }
    return 0;
}

bool LibretroHost::cbEnvironment(unsigned cmd, void* data) {
    return t_activeHost ? t_activeHost->handleEnvironment(cmd, data) : false;
}

void LibretroHost::cbVideoRefresh(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (t_activeHost) t_activeHost->handleVideoRefresh(data, width, height, pitch);
}

void LibretroHost::cbAudioSample(int16_t left, int16_t right) {
    if (t_activeHost) t_activeHost->handleAudioSample(left, right);
}

size_t LibretroHost::cbAudioBatch(const int16_t* data, size_t frames) {
    return t_activeHost ? t_activeHost->handleAudioBatch(data, frames) : 0;
}

void LibretroHost::cbInputPoll() {
    if (t_activeHost) t_activeHost->handleInputPoll();
}

int16_t LibretroHost::cbInputState(unsigned port, unsigned device, unsigned index, unsigned id) {
    return t_activeHost ? t_activeHost->handleInputState(port, device, index, id) : 0;
}

} // namespace pndx::emulation
