#pragma once

#include <optional>
#include <string>
#include <vector>

namespace pndx::core {

enum class HardwareDemand {
    Light,      // 8-bit / 16-bit / early computers
    Moderate,   // GBA, PS1, N64 (2D/early 3D)
    Heavy,      // Dreamcast, N64 heavy, Arcade 3D
    VeryHeavy   // PS2, GameCube, Wii
};

struct BiosRequirement {
    std::string filename;
    std::string description;
    bool required = false;
    std::string knownSha256; // Optional reference hash when canonical
};

struct SystemDefinition {
    std::string id;
    std::string name;
    std::string shortName;
    std::string manufacturer;
    int releaseYear = 0;
    std::vector<std::string> extensions; // lowercase with leading dot
    std::vector<std::string> recommendedCores;
    std::vector<BiosRequirement> biosRequirements;
    HardwareDemand hardwareDemand = HardwareDemand::Light;
    std::string notes;
};

/**
 * @brief Catalog of the 19 target emulation systems and their technical metadata.
 */
class SystemCatalog {
public:
    static const std::vector<SystemDefinition>& all();
    static std::optional<SystemDefinition> findById(const std::string& id);
    static std::optional<SystemDefinition> findByExtension(const std::string& extension);
    static std::string demandToString(HardwareDemand demand);
};

} // namespace pndx::core
