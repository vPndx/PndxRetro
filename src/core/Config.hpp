#pragma once

#include <string>
#include <vector>

namespace pndx::core {

enum class OptimizerProfile {
    Eco,
    Balanced,
    MaxPerformance
};

struct AppConfig {
    OptimizerProfile optimizerProfile = OptimizerProfile::Balanced;
    bool vsync = true;
    bool fullscreen = false;
    int fpsLimit = 60;
    int audioLatencyMs = 48;
    float audioVolume = 0.85f;
    std::string language = "fr";
    std::vector<std::string> romDirectories;
    std::string coresDirectory;
    std::string biosDirectory;
    std::string savesDirectory;
    std::string statesDirectory;
    float stickDeadzone = 0.15f;
};

/**
 * @brief Loads and atomically saves JSON configuration.
 */
class ConfigManager {
public:
    static AppConfig load(const std::string& configFilePath, const AppConfig& defaults = {});
    static bool save(const std::string& configFilePath, const AppConfig& config);

    static std::string profileToString(OptimizerProfile profile);
    static OptimizerProfile profileFromString(const std::string& value);
};

} // namespace pndx::core
