#include "core/Config.hpp"
#include "core/Logger.hpp"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace pndx::core {

AppConfig ConfigManager::load(const std::string& configFilePath, const AppConfig& defaults) {
    AppConfig cfg = defaults;
    std::error_code ec;
    if (configFilePath.empty() || !fs::exists(configFilePath, ec)) {
        return cfg;
    }

    try {
        std::ifstream in(configFilePath);
        if (!in.is_open()) {
            return cfg;
        }
        nlohmann::json j;
        in >> j;

        if (j.contains("optimizerProfile") && j["optimizerProfile"].is_string()) {
            cfg.optimizerProfile = profileFromString(j["optimizerProfile"].get<std::string>());
        }
        if (j.contains("vsync") && j["vsync"].is_boolean()) {
            cfg.vsync = j["vsync"].get<bool>();
        }
        if (j.contains("fullscreen") && j["fullscreen"].is_boolean()) {
            cfg.fullscreen = j["fullscreen"].get<bool>();
        }
        if (j.contains("fpsLimit") && j["fpsLimit"].is_number_integer()) {
            cfg.fpsLimit = j["fpsLimit"].get<int>();
        }
        if (j.contains("audioLatencyMs") && j["audioLatencyMs"].is_number_integer()) {
            cfg.audioLatencyMs = j["audioLatencyMs"].get<int>();
        }
        if (j.contains("audioVolume") && j["audioVolume"].is_number()) {
            cfg.audioVolume = j["audioVolume"].get<float>();
        }
        if (j.contains("language") && j["language"].is_string()) {
            cfg.language = j["language"].get<std::string>();
        }
        if (j.contains("romDirectories") && j["romDirectories"].is_array()) {
            cfg.romDirectories.clear();
            for (const auto& item : j["romDirectories"]) {
                if (item.is_string()) {
                    cfg.romDirectories.push_back(item.get<std::string>());
                }
            }
        }
        if (j.contains("coresDirectory") && j["coresDirectory"].is_string() && !j["coresDirectory"].get<std::string>().empty()) {
            cfg.coresDirectory = j["coresDirectory"].get<std::string>();
        }
        if (j.contains("biosDirectory") && j["biosDirectory"].is_string() && !j["biosDirectory"].get<std::string>().empty()) {
            cfg.biosDirectory = j["biosDirectory"].get<std::string>();
        }
        if (j.contains("savesDirectory") && j["savesDirectory"].is_string() && !j["savesDirectory"].get<std::string>().empty()) {
            cfg.savesDirectory = j["savesDirectory"].get<std::string>();
        }
        if (j.contains("statesDirectory") && j["statesDirectory"].is_string() && !j["statesDirectory"].get<std::string>().empty()) {
            cfg.statesDirectory = j["statesDirectory"].get<std::string>();
        }
        if (j.contains("stickDeadzone") && j["stickDeadzone"].is_number()) {
            cfg.stickDeadzone = j["stickDeadzone"].get<float>();
        }
    } catch (const std::exception& ex) {
        Logger::instance().warn("Config", std::string("Erreur lecture configuration: ") + ex.what());
    }
    return cfg;
}

bool ConfigManager::save(const std::string& configFilePath, const AppConfig& config) {
    if (configFilePath.empty()) {
        return false;
    }

    try {
        std::error_code ec;
        fs::path target(configFilePath);
        if (target.has_parent_path()) {
            fs::create_directories(target.parent_path(), ec);
        }

        nlohmann::json j{
            {"optimizerProfile", profileToString(config.optimizerProfile)},
            {"vsync", config.vsync},
            {"fullscreen", config.fullscreen},
            {"fpsLimit", config.fpsLimit},
            {"audioLatencyMs", config.audioLatencyMs},
            {"audioVolume", config.audioVolume},
            {"language", config.language},
            {"romDirectories", config.romDirectories},
            {"coresDirectory", config.coresDirectory},
            {"biosDirectory", config.biosDirectory},
            {"savesDirectory", config.savesDirectory},
            {"statesDirectory", config.statesDirectory},
            {"stickDeadzone", config.stickDeadzone}
        };

        const fs::path tmpPath(configFilePath + ".tmp");
        {
            std::ofstream out(tmpPath);
            if (!out.is_open()) {
                return false;
            }
            out << j.dump(2) << '\n';
        }
        fs::rename(tmpPath, target, ec);
        if (ec) {
            fs::remove(tmpPath, ec);
            return false;
        }
        return true;
    } catch (const std::exception& ex) {
        Logger::instance().error("Config", std::string("Erreur sauvegarde configuration: ") + ex.what());
        return false;
    }
}

std::string ConfigManager::profileToString(OptimizerProfile profile) {
    switch (profile) {
        case OptimizerProfile::Eco:            return "ECO";
        case OptimizerProfile::Balanced:       return "BALANCED";
        case OptimizerProfile::MaxPerformance: return "MAX_PERFORMANCE";
    }
    return "BALANCED";
}

OptimizerProfile ConfigManager::profileFromString(const std::string& value) {
    if (value == "ECO") return OptimizerProfile::Eco;
    if (value == "MAX_PERFORMANCE" || value == "MAX PERFORMANCE") return OptimizerProfile::MaxPerformance;
    return OptimizerProfile::Balanced;
}

} // namespace pndx::core
