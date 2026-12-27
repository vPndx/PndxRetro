#include "optimizer/SmartOptimizer.hpp"

namespace pndx::optimizer {

HardwareTier SmartOptimizer::classifyHardware(const HardwareInfo& hw) {
    if (hw.isAppleSilicon || (hw.cpuLogicalCores >= 8 && hw.totalRamMb >= 8000 && !hw.isLowPowerCpu)) {
        return HardwareTier::High;
    }
    if (hw.isLowPowerCpu || hw.cpuLogicalCores <= 2 || hw.totalRamMb < 4096) {
        return HardwareTier::Low;
    }
    return HardwareTier::Mid;
}

OptimizationSettings SmartOptimizer::recommend(const HardwareInfo& hw, core::OptimizerProfile profile) {
    const HardwareTier tier = classifyHardware(hw);
    OptimizationSettings s;
    s.profile = profile;

    if (tier == HardwareTier::Low) {
        // Prioritize stability and zero audio crackling on AMD A9-9420 / modest CPUs
        s.runAheadFrames = 0;
        s.shadersEnabled = false;
        s.threadedVideo = true;
        s.fpsLimit = 60;

        switch (profile) {
            case core::OptimizerProfile::Eco:
                s.internalResolutionScale = 1;
                s.vsync = false;
                s.frameSkip = 1;
                s.audioLatencyMs = 80;
                s.audioBufferSize = 2048;
                s.rationale = "Mode ECO sur materiel modeste: 1x natif, frame-skip adaptatif, sans shaders pour preserver CPU/batterie.";
                break;
            case core::OptimizerProfile::Balanced:
                s.internalResolutionScale = 1;
                s.vsync = true;
                s.frameSkip = 0;
                s.audioLatencyMs = 64;
                s.audioBufferSize = 1536;
                s.rationale = "Mode BALANCED sur materiel modeste: 1x natif, VSync actif, latence audio securisee (64 ms).";
                break;
            case core::OptimizerProfile::MaxPerformance:
                s.internalResolutionScale = 1;
                s.vsync = false;
                s.frameSkip = 1;
                s.audioLatencyMs = 48;
                s.audioBufferSize = 1024;
                s.rationale = "Mode MAX PERFORMANCE sur materiel modeste: 1x natif sans shaders (run-ahead desactive pour garantir la stabilite).";
                break;
        }
        return s;
    }

    if (tier == HardwareTier::Mid) {
        s.threadedVideo = true;
        s.fpsLimit = 60;
        switch (profile) {
            case core::OptimizerProfile::Eco:
                s.internalResolutionScale = 1;
                s.vsync = true;
                s.frameSkip = 0;
                s.shadersEnabled = false;
                s.audioLatencyMs = 64;
                s.audioBufferSize = 1536;
                s.runAheadFrames = 0;
                s.rationale = "Mode ECO intermediaire: rendu 1x, shaders coupes pour reduire la charge GPU.";
                break;
            case core::OptimizerProfile::Balanced:
                s.internalResolutionScale = 2;
                s.vsync = true;
                s.frameSkip = 0;
                s.shadersEnabled = false;
                s.audioLatencyMs = 48;
                s.audioBufferSize = 1024;
                s.runAheadFrames = 0;
                s.rationale = "Mode BALANCED intermediaire: rendu 2x sur systemes compatibles, VSync actif.";
                break;
            case core::OptimizerProfile::MaxPerformance:
                s.internalResolutionScale = 2;
                s.vsync = true;
                s.frameSkip = 0;
                s.shadersEnabled = true;
                s.audioLatencyMs = 32;
                s.audioBufferSize = 512;
                s.runAheadFrames = 1;
                s.rationale = "Mode MAX PERFORMANCE intermediaire: rendu 2x, shaders legers et latence reduite.";
                break;
        }
        return s;
    }

    // HardwareTier::High (Apple Silicon M1+ / Modern 8+ core systems)
    s.threadedVideo = true;
    s.fpsLimit = 60;
    s.vsync = true;
    s.frameSkip = 0;

    switch (profile) {
        case core::OptimizerProfile::Eco:
            s.internalResolutionScale = 1;
            s.shadersEnabled = false;
            s.audioLatencyMs = 48;
            s.audioBufferSize = 1024;
            s.runAheadFrames = 0;
            s.rationale = "Mode ECO sur machine performante: rendu 1x sans shaders pour autonomie maximale.";
            break;
        case core::OptimizerProfile::Balanced:
            s.internalResolutionScale = 2;
            s.shadersEnabled = true;
            s.audioLatencyMs = 32;
            s.audioBufferSize = 512;
            s.runAheadFrames = 0;
            s.rationale = "Mode BALANCED Apple Silicon / Desktop: upscaling 2x, shaders legers et VSync Metal/OpenGL.";
            break;
        case core::OptimizerProfile::MaxPerformance:
            s.internalResolutionScale = 3;
            s.shadersEnabled = true;
            s.audioLatencyMs = 24;
            s.audioBufferSize = 512;
            s.runAheadFrames = 1;
            s.rationale = "Mode MAX PERFORMANCE: upscaling 3x, shaders actifs, latence audio 24 ms et run-ahead 1 frame.";
            break;
    }
    return s;
}

SystemCompatibility SmartOptimizer::assessSystem(const HardwareInfo& hw, const core::SystemDefinition& sys) {
    const HardwareTier tier = classifyHardware(hw);
    if (tier == HardwareTier::High) {
        if (sys.hardwareDemand == core::HardwareDemand::VeryHeavy) {
            return SystemCompatibility::Playable;
        }
        return SystemCompatibility::Optimal;
    }
    if (tier == HardwareTier::Mid) {
        switch (sys.hardwareDemand) {
            case core::HardwareDemand::Light:     return SystemCompatibility::Optimal;
            case core::HardwareDemand::Moderate:  return SystemCompatibility::Playable;
            case core::HardwareDemand::Heavy:     return SystemCompatibility::Demanding;
            case core::HardwareDemand::VeryHeavy: return SystemCompatibility::Demanding;
        }
    }
    // HardwareTier::Low (ex: AMD A9-9420)
    switch (sys.hardwareDemand) {
        case core::HardwareDemand::Light:     return SystemCompatibility::Optimal;
        case core::HardwareDemand::Moderate:  return SystemCompatibility::Playable;
        case core::HardwareDemand::Heavy:     return SystemCompatibility::Demanding;
        case core::HardwareDemand::VeryHeavy: return SystemCompatibility::NotRecommended;
    }
    return SystemCompatibility::Playable;
}

std::string SmartOptimizer::tierToString(HardwareTier tier) {
    switch (tier) {
        case HardwareTier::Low:  return "Modeste (ECO/Stabilite prioritaire)";
        case HardwareTier::Mid:  return "Intermediaire";
        case HardwareTier::High: return "Haute performance";
    }
    return "Inconnu";
}

std::string SmartOptimizer::compatibilityToString(SystemCompatibility compat) {
    switch (compat) {
        case SystemCompatibility::Optimal:        return "Optimal";
        case SystemCompatibility::Playable:       return "Jouable";
        case SystemCompatibility::Demanding:      return "Exigeant";
        case SystemCompatibility::NotRecommended: return "Limite / Non recommande";
    }
    return "Inconnu";
}

} // namespace pndx::optimizer
