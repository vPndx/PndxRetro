#pragma once

#include "emulation/LibretroHost.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pndx::emulation {

/**
 * @brief Discovers and inspects installed Libretro cores on disk.
 */
class CoreManager {
public:
    explicit CoreManager(std::string coresDirectory = "");

    void setCoresDirectory(const std::string& dir);
    const std::string& coresDirectory() const { return coresDirectory_; }

    void scan();
    const std::vector<CoreMetadata>& installedCores() const { return installedCores_; }

    std::optional<CoreMetadata> findCoreForSystem(const std::string& systemId) const;
    bool hasAnyCoreForSystem(const std::string& systemId) const;

    static std::string nativeCoreExtension();

private:
    std::string coresDirectory_;
    std::vector<CoreMetadata> installedCores_;
};

} // namespace pndx::emulation
