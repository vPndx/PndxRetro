#include "emulation/CoreManager.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>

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

void CoreManager::scan() {
    installedCores_.clear();
    if (coresDirectory_.empty()) {
        return;
    }

    std::error_code ec;
    const fs::path dir(coresDirectory_);
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
        return;
    }

    const std::string expectedExt = nativeCoreExtension();
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) {
            continue;
        }
        const std::string ext = toLowerAscii(entry.path().extension().string());
        if (ext != expectedExt) {
            continue;
        }
        if (auto meta = LibretroHost::inspectCore(entry.path().string())) {
            installedCores_.push_back(std::move(*meta));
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

    // First match recommended core filenames / library names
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

    // Fallback: match by supported extensions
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
