#pragma once

#include "app/Paths.hpp"
#include "bios/BiosManager.hpp"
#include "core/Config.hpp"
#include "emulation/CoreInstaller.hpp"
#include "emulation/CoreManager.hpp"
#include "emulation/EmulatorRunner.hpp"
#include "input/InputManager.hpp"
#include "library/GameLibrary.hpp"
#include "optimizer/HardwareProbe.hpp"
#include "optimizer/SmartOptimizer.hpp"

#include <SDL.h>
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

enum class HomeRibbonFilter {
    AllGames = 0,
    Favorites,
    Recents,
    Consoles
};

struct AppContext {
    app::AppPaths paths;
    core::AppConfig config;
    optimizer::HardwareInfo hardware;
    optimizer::OptimizationSettings activeOptimization;
    library::GameLibrary* library = nullptr;
    emulation::CoreManager* coreManager = nullptr;
    emulation::CoreInstaller* coreInstaller = nullptr;
    emulation::EmulatorRunner* runner = nullptr;
    bios::BiosManager* biosManager = nullptr;
    input::InputManager* inputManager = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Window* mainWindow = nullptr;
    float currentFps = 60.0f;
    float elapsedSeconds = 0.0f;
};

/**
 * @brief PS4-inspired dynamic interface with horizontal game carousel, one-click core install,
 *        native folder picker, and in-game sliding Quick Menu.
 */
class MainUI {
public:
    void initialize(AppContext& ctx);
    void render(AppContext& ctx);
    void handleNavigationKey(SDL_Keycode key, AppContext& ctx);

private:
    void renderTopBar(AppContext& ctx);
    void renderPs4Home(AppContext& ctx);
    void renderInGameOverlay(AppContext& ctx);
    void renderGameLibrary(AppContext& ctx);
    void renderSystems(AppContext& ctx);
    void renderControllers(AppContext& ctx);
    void renderBiosManager(AppContext& ctx);
    void renderPerformanceCenter(AppContext& ctx);
    void renderSettings(AppContext& ctx);

    void launchGame(const library::GameEntry& game, AppContext& ctx);
    void addRomFolderWithPicker(AppContext& ctx);
    void addRomFolderPath(const std::string& dir, AppContext& ctx);
    void pollControllerNavigation(AppContext& ctx);
    void pushFpsSample(float fps);

    static std::string pickFolderNative();

    NavSection activeSection_ = NavSection::Home;
    HomeRibbonFilter ribbonFilter_ = HomeRibbonFilter::AllGames;
    int selectedTileIdx_ = 0;
    float animatedScrollX_ = 0.0f;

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

    // Controller edge-detection state for PS4 menu navigation
    bool prevPadLeft_ = false;
    bool prevPadRight_ = false;
    bool prevPadA_ = false;
    bool prevPadY_ = false;
};

} // namespace pndx::ui
