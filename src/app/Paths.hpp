#pragma once

#include <string>

namespace pndx::app {

struct AppPaths {
    std::string configDir;
    std::string dataDir;
    std::string coresDir;
    std::string biosDir;
    std::string savesDir;
    std::string statesDir;
    std::string logsDir;
    std::string configFile;
    std::string libraryFile;
    std::string controllersFile;
    std::string logFile;
};

/**
 * @brief Resolves OS-native directories for macOS, Linux (XDG), and Windows.
 */
class Paths {
public:
    static AppPaths resolve(const std::string& customRootOverride = "");
    static bool ensureDirectories(const AppPaths& paths);
};

} // namespace pndx::app
