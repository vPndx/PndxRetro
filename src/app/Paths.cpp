#include "app/Paths.hpp"

#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace pndx::app {

namespace {

std::string getEnvStr(const char* name) {
    const char* val = std::getenv(name);
    return val ? std::string(val) : std::string();
}

} // namespace

AppPaths Paths::resolve(const std::string& customRootOverride) {
    fs::path configBase;
    fs::path dataBase;

    if (!customRootOverride.empty()) {
        fs::path root(customRootOverride);
        configBase = root / "config";
        dataBase = root / "data";
    } else {
#if defined(__APPLE__)
        const std::string home = getEnvStr("HOME");
        const fs::path base = home.empty()
            ? fs::temp_directory_path() / "PndxRetro"
            : fs::path(home) / "Library" / "Application Support" / "PndxRetro";
        configBase = base / "config";
        dataBase = base;
#elif defined(_WIN32)
        const std::string appData = getEnvStr("APPDATA");
        const fs::path base = appData.empty()
            ? fs::temp_directory_path() / "PndxRetro"
            : fs::path(appData) / "PndxRetro";
        configBase = base / "config";
        dataBase = base;
#else
        const std::string home = getEnvStr("HOME");
        const std::string xdgConfig = getEnvStr("XDG_CONFIG_HOME");
        const std::string xdgData = getEnvStr("XDG_DATA_HOME");

        if (!xdgConfig.empty()) {
            configBase = fs::path(xdgConfig) / "pndx-retro";
        } else if (!home.empty()) {
            configBase = fs::path(home) / ".config" / "pndx-retro";
        } else {
            configBase = fs::temp_directory_path() / "pndx-retro-config";
        }

        if (!xdgData.empty()) {
            dataBase = fs::path(xdgData) / "pndx-retro";
        } else if (!home.empty()) {
            dataBase = fs::path(home) / ".local" / "share" / "pndx-retro";
        } else {
            dataBase = fs::temp_directory_path() / "pndx-retro-data";
        }
#endif
    }

    AppPaths p;
    p.configDir = configBase.string();
    p.dataDir = dataBase.string();
    p.coresDir = (dataBase / "cores").string();
    p.biosDir = (dataBase / "bios").string();
    p.savesDir = (dataBase / "saves").string();
    p.statesDir = (dataBase / "states").string();
    p.logsDir = (dataBase / "logs").string();
    p.configFile = (configBase / "config.json").string();
    p.libraryFile = (dataBase / "library.json").string();
    p.controllersFile = (configBase / "controllers.json").string();
    p.logFile = (dataBase / "logs" / "pndx-retro.log").string();
    return p;
}

bool Paths::ensureDirectories(const AppPaths& paths) {
    std::error_code ec;
    const std::string dirs[] = {
        paths.configDir,
        paths.dataDir,
        paths.coresDir,
        paths.biosDir,
        paths.savesDir,
        paths.statesDir,
        paths.logsDir
    };
    bool ok = true;
    for (const auto& d : dirs) {
        if (!d.empty()) {
            fs::create_directories(d, ec);
            if (ec) {
                ok = false;
            }
        }
    }
    return ok;
}

} // namespace pndx::app
