#include "emulation/CoreManager.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"

#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unordered_set>

namespace fs = std::filesystem;

namespace pndx::emulation {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

CoreManager::CoreManager(std::string coresDirectory)
    : coresDirectory_(std::move(coresDirectory)) {}

void CoreManager::setCoresDirectory(const std::string& dir) {
    coresDirectory_ = dir;
}

std::string CoreManager::nativeCoreExtension() {
#if defined(__APPLE__)
    return ".dylib";
#elif defined(_WIN32)
    return ".dll";
#else
    return ".so";
#endif
}

std::string CoreManager::executableCoresDirectory() {
    char* base = SDL_GetBasePath();
    if (!base) {
        return {};
    }
    fs::path p(base);
    SDL_free(base);
    return (p / "cores").string();
}

void CoreManager::scan() {
    std::vector<std::string> dirs;
    if (!coresDirectory_.empty()) {
        dirs.push_back(coresDirectory_);
    }
    const std::string bundled = executableCoresDirectory();
    if (!bundled.empty() && bundled != coresDirectory_) {
        dirs.push_back(bundled);
    }
    scanDirectories(dirs);
}

void CoreManager::scanDirectories(const std::vector<std::string>& directories) {
    installedCores_.clear();
    std::unordered_set<std::string> seenStems;
    const std::string expectedExt = nativeCoreExtension();

    for (const auto& dirStr : directories) {
        if (dirStr.empty()) continue;

        std::error_code ec;
        const fs::path dir(dirStr);
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
            continue;
        }

        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            const std::string ext = toLowerAscii(entry.path().extension().string());
            if (ext != expectedExt) {
                continue;
            }
            const std::string stemLower = toLowerAscii(entry.path().stem().string());
            if (seenStems.count(stemLower)) {
                continue;
            }
            if (auto meta = LibretroHost::inspectCore(entry.path().string())) {
                seenStems.insert(stemLower);
                installedCores_.push_back(std::move(*meta));
            } else {
                core::Logger::instance().warn(
                    "CoreManager",
                    "Core non inspectable (ignore): " + entry.path().filename().string()
                );
            }
        }
    }

    core::Logger::instance().info(
        "CoreManager",
        "Cores Libretro detectes: " + std::to_string(installedCores_.size())
    );
}

std::optional<CoreMetadata> CoreManager::findCoreForSystem(const std::string& systemId) const {
    auto sysOpt = core::SystemCatalog::findById(systemId);
    if (!sysOpt) {
        return std::nullopt;
    }

    for (const auto& rec : sysOpt->recommendedCores) {
        const std::string recLower = toLowerAscii(rec);
        for (const auto& core : installedCores_) {
            const std::string stemLower = toLowerAscii(fs::path(core.filePath).stem().string());
            const std::string libLower = toLowerAscii(core.libraryName);
            if (stemLower.find(recLower) != std::string::npos ||
                libLower.find(recLower) != std::string::npos) {
                return core;
            }
        }
    }

    for (const auto& core : installedCores_) {
        for (const auto& coreExt : core.validExtensions) {
            for (const auto& sysExt : sysOpt->extensions) {
                if (coreExt == sysExt) {
                    return core;
                }
            }
        }
    }
    return std::nullopt;
}

bool CoreManager::hasAnyCoreForSystem(const std::string& systemId) const {
    return findCoreForSystem(systemId).has_value();
}

} // namespace pndx::emulation
