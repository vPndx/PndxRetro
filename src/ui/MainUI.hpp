#pragma once

#include "app/Paths.hpp"
#include "bios/BiosManager.hpp"
#include "core/Config.hpp"
#include "emulation/CoreManager.hpp"
#include "input/InputManager.hpp"
#include "library/GameLibrary.hpp"
#include "optimizer/HardwareProbe.hpp"
#include "optimizer/SmartOptimizer.hpp"

#include <array>
#include <string>

namespace pndx::ui {

enum class NavSection {
    Home = 0,
    GameLibrary,
    Systems,
    Controllers,
    BiosManager,
    PerformanceCenter,
    Settings
};

struct AppContext {
    app::AppPaths paths;
    core::AppConfig config;
    optimizer::HardwareInfo hardware;
    optimizer::OptimizationSettings activeOptimization;
    library::GameLibrary* library = nullptr;
    emulation::CoreManager* coreManager = nullptr;
    bios::BiosManager* biosManager = nullptr;
    input::InputManager* inputManager = nullptr;
    float currentFps = 0.0f;
};

/**
 * @brief Main PNDX RETRO UI implementing all 7 sections backed by real modules.
 */
class MainUI {
public:
    void initialize(AppContext& ctx);
    void render(AppContext& ctx);

private:
    void renderSidebar();
    void renderTopBar(const AppContext& ctx);
    void renderHome(AppContext& ctx);
    void renderGameLibrary(AppContext& ctx);
    void renderSystems(AppContext& ctx);
    void renderControllers(AppContext& ctx);
    void renderBiosManager(AppContext& ctx);
    void renderPerformanceCenter(AppContext& ctx);
    void renderSettings(AppContext& ctx);

    void pushFpsSample(float fps);

    NavSection activeSection_ = NavSection::Home;
    std::array<char, 512> newRomDirBuf_{};
    std::array<char, 256> searchBuf_{};
    std::array<char, 512> coresDirBuf_{};
    std::array<char, 512> biosDirBuf_{};
    std::array<char, 512> savesDirBuf_{};
    std::array<char, 512> backupDirBuf_{};

    int selectedSystemFilterIdx_ = 0;
    bool favoritesOnly_ = false;
    int selectedGameIdx_ = -1;
    std::string statusBanner_;
    std::array<float, 120> fpsHistory_{};
    size_t fpsHistoryOffset_ = 0;
};

} // namespace pndx::ui
