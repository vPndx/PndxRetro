#pragma once

#include "core/Config.hpp"
#include "core/SystemCatalog.hpp"
#include "optimizer/HardwareProbe.hpp"

#include <string>

namespace pndx::optimizer {

enum class HardwareTier {
    Low,    // Ex: Acer Aspire 3 AMD A9-9420 / Radeon R5
    Mid,    // 4-core CPU / integrated GPU
    High    // Ex: Apple M1/M2/M3/M4 or 8+ core modern desktop
};

enum class SystemCompatibility {
    Optimal,
    Playable,
    Demanding,
    NotRecommended
};

struct OptimizationSettings {
    core::OptimizerProfile profile = core::OptimizerProfile::Balanced;
    int internalResolutionScale = 1; // 1x, 2x, 3x
    bool vsync = true;
    int frameSkip = 0;               // 0 = disabled, 1 = adaptive skip
    bool shadersEnabled = false;
    int audioLatencyMs = 48;
    int audioBufferSize = 1024;
    bool threadedVideo = true;
    int runAheadFrames = 0;          // Always 0 on Low tier for stability
    int fpsLimit = 60;
    std::string rationale;
};

/**
 * @brief PNDX SMART OPTIMIZER: adapts emulation parameters to detected hardware capabilities.
 */
class SmartOptimizer {
public:
    static HardwareTier classifyHardware(const HardwareInfo& hw);
    static OptimizationSettings recommend(const HardwareInfo& hw, core::OptimizerProfile profile);
    static SystemCompatibility assessSystem(const HardwareInfo& hw, const core::SystemDefinition& sys);

    static std::string tierToString(HardwareTier tier);
    static std::string compatibilityToString(SystemCompatibility compat);
};

} // namespace pndx::optimizer
