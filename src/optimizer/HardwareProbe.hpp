#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace pndx::optimizer {

struct HardwareInfo {
    std::string osName;
    std::string architecture;
    std::string cpuBrand;
    int cpuLogicalCores = 1;
    uint64_t totalRamMb = 0;
    uint64_t availableRamMb = 0;
    std::string gpuRendererName = "Non detecte";
    bool gpuHardwareAccelerated = false;
    std::optional<double> cpuTemperatureCelsius;
    bool isAppleSilicon = false;
    bool isLowPowerCpu = false;
};

/**
 * @brief Probes real CPU, RAM, OS, GPU, and thermal sensors (when available).
 */
class HardwareProbe {
public:
    static HardwareInfo detect(const std::string& rendererName = "", bool rendererAccelerated = false);
    static void refreshDynamicMetrics(HardwareInfo& info);
};

} // namespace pndx::optimizer
