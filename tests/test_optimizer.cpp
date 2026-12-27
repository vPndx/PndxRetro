#include "test_framework.hpp"

#include "core/SystemCatalog.hpp"
#include "optimizer/HardwareProbe.hpp"
#include "optimizer/SmartOptimizer.hpp"

PNDX_TEST(hardware_probe_detects_current_machine) {
    const auto hw = pndx::optimizer::HardwareProbe::detect();
    PNDX_EXPECT_TRUE(!hw.osName.empty());
    PNDX_EXPECT_TRUE(!hw.architecture.empty());
    PNDX_EXPECT_TRUE(hw.cpuLogicalCores >= 1);
    PNDX_EXPECT_TRUE(hw.totalRamMb > 0);
}

PNDX_TEST(optimizer_apple_m1_profile_classification) {
    pndx::optimizer::HardwareInfo m1;
    m1.osName = "macOS";
    m1.architecture = "arm64";
    m1.cpuBrand = "Apple M1";
    m1.cpuLogicalCores = 8;
    m1.totalRamMb = 8192;
    m1.isAppleSilicon = true;
    m1.isLowPowerCpu = false;

    PNDX_EXPECT_TRUE(pndx::optimizer::SmartOptimizer::classifyHardware(m1) ==
                     pndx::optimizer::HardwareTier::High);

    const auto balanced = pndx::optimizer::SmartOptimizer::recommend(m1, pndx::core::OptimizerProfile::Balanced);
    PNDX_EXPECT_EQ(balanced.internalResolutionScale, 2);
    PNDX_EXPECT_TRUE(balanced.vsync);

    const auto maxPerf = pndx::optimizer::SmartOptimizer::recommend(m1, pndx::core::OptimizerProfile::MaxPerformance);
    PNDX_EXPECT_EQ(maxPerf.internalResolutionScale, 3);
    PNDX_EXPECT_EQ(maxPerf.runAheadFrames, 1);

    const auto ps2 = pndx::core::SystemCatalog::findById("ps2").value();
    PNDX_EXPECT_TRUE(pndx::optimizer::SmartOptimizer::assessSystem(m1, ps2) ==
                     pndx::optimizer::SystemCompatibility::Playable);
}

PNDX_TEST(optimizer_acer_a9_9420_safety_limits) {
    pndx::optimizer::HardwareInfo a9;
    a9.osName = "Linux";
    a9.architecture = "x86_64";
    a9.cpuBrand = "AMD A9-9420 RADEON R5";
    a9.cpuLogicalCores = 2;
    a9.totalRamMb = 8192;
    a9.isAppleSilicon = false;
    a9.isLowPowerCpu = true;

    PNDX_EXPECT_TRUE(pndx::optimizer::SmartOptimizer::classifyHardware(a9) ==
                     pndx::optimizer::HardwareTier::Low);

    // Even in MaxPerformance, SmartOptimizer must never enable run-ahead or shaders on Low tier
    const auto maxPerf = pndx::optimizer::SmartOptimizer::recommend(a9, pndx::core::OptimizerProfile::MaxPerformance);
    PNDX_EXPECT_EQ(maxPerf.runAheadFrames, 0);
    PNDX_EXPECT_EQ(maxPerf.shadersEnabled, false);
    PNDX_EXPECT_EQ(maxPerf.internalResolutionScale, 1);

    const auto eco = pndx::optimizer::SmartOptimizer::recommend(a9, pndx::core::OptimizerProfile::Eco);
    PNDX_EXPECT_EQ(eco.frameSkip, 1);
    PNDX_EXPECT_TRUE(eco.audioLatencyMs >= 64);

    const auto snes = pndx::core::SystemCatalog::findById("snes").value();
    const auto ps2 = pndx::core::SystemCatalog::findById("ps2").value();
    PNDX_EXPECT_TRUE(pndx::optimizer::SmartOptimizer::assessSystem(a9, snes) ==
                     pndx::optimizer::SystemCompatibility::Optimal);
    PNDX_EXPECT_TRUE(pndx::optimizer::SmartOptimizer::assessSystem(a9, ps2) ==
                     pndx::optimizer::SystemCompatibility::NotRecommended);
}

int main() {
    return pndx::test::runAll("HardwareProbe & PNDX Smart Optimizer");
}
