#include "app/Application.hpp"
#include "app/Paths.hpp"
#include "bios/BiosManager.hpp"
#include "core/Config.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"
#include "emulation/CoreInstaller.hpp"
#include "emulation/CoreManager.hpp"
#include "emulation/EmulatorRunner.hpp"
#include "input/InputManager.hpp"
#include "library/GameLibrary.hpp"
#include "optimizer/HardwareProbe.hpp"
#include "optimizer/SmartOptimizer.hpp"
#include "ui/MainUI.hpp"
#include "ui/Theme.hpp"

#include <SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_sdlrenderer2.h>

#include <chrono>
#include <iostream>

namespace pndx::app {

namespace {

core::AppConfig buildDefaultConfig(const AppPaths& paths) {
    core::AppConfig def;
    def.coresDirectory = paths.coresDir;
    def.biosDirectory = paths.biosDir;
    def.savesDirectory = paths.savesDir;
    def.statesDirectory = paths.statesDir;
    return def;
}

} // namespace

int Application::runDiagnostics(const std::string& customRoot) {
    const AppPaths paths = Paths::resolve(customRoot);
    Paths::ensureDirectories(paths);
    core::Logger::instance().setConsoleOutput(false);
    core::Logger::instance().setLogFile(paths.logFile);

    const core::AppConfig cfg = core::ConfigManager::load(paths.configFile, buildDefaultConfig(paths));
    const optimizer::HardwareInfo hw = optimizer::HardwareProbe::detect();
    const auto tier = optimizer::SmartOptimizer::classifyHardware(hw);
    const auto opt = optimizer::SmartOptimizer::recommend(hw, cfg.optimizerProfile);

    emulation::CoreManager coreMgr(cfg.coresDirectory);
    coreMgr.scan();

    bios::BiosManager biosMgr(cfg.biosDirectory);
    biosMgr.scan();

    library::GameLibrary gameLib(paths.libraryFile);
    gameLib.load();

    std::cout << "=== PNDX RETRO v" << PNDX_RETRO_VERSION << " — DIAGNOSTIC SYSTEME ===\n";
    std::cout << "OS / Arch        : " << hw.osName << " (" << hw.architecture << ")\n";
    std::cout << "CPU              : " << hw.cpuBrand << " (" << hw.cpuLogicalCores << " threads)\n";
    std::cout << "RAM              : " << hw.availableRamMb << " Mo libres / " << hw.totalRamMb << " Mo total\n";
    std::cout << "GPU              : " << hw.gpuRendererName << "\n";
    std::cout << "Niveau materiel  : " << optimizer::SmartOptimizer::tierToString(tier) << "\n";
    std::cout << "Profil actif     : " << core::ConfigManager::profileToString(opt.profile)
              << " (" << opt.internalResolutionScale << "x, VSync=" << (opt.vsync ? "ON" : "OFF")
              << ", Latence=" << opt.audioLatencyMs << "ms)\n";
    std::cout << "Dossier Config   : " << paths.configDir << "\n";
    std::cout << "Dossier Cores    : " << cfg.coresDirectory << " (et " << emulation::CoreManager::executableCoresDirectory()
              << ") -> " << coreMgr.installedCores().size() << " core(s) detecte(s)\n";
    for (const auto& c : coreMgr.installedCores()) {
        std::cout << "  - " << c.libraryName << " (" << c.libraryVersion << ") [" << c.filePath << "]\n";
    }
    std::cout << "Dossier BIOS     : " << cfg.biosDirectory << " (" << biosMgr.countPresent() << " present(s), "
              << biosMgr.countMissingRequired() << " requis manquant(s))\n";
    std::cout << "Systemes supportes : " << core::SystemCatalog::all().size() << "\n";
    std::cout << "Jeux indexes       : " << gameLib.games().size() << "\n";
    return 0;
}

int Application::runGui(bool smokeUiMode, const std::string& customRoot) {
    const AppPaths paths = Paths::resolve(customRoot);
    Paths::ensureDirectories(paths);

    core::Logger::instance().setLogFile(paths.logFile);
    core::Logger::instance().info("App", std::string("Demarrage PNDX RETRO v") + PNDX_RETRO_VERSION);

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC) != 0) {
        core::Logger::instance().error("App", std::string("Erreur SDL_Init: ") + SDL_GetError());
        return 1;
    }

    const Uint32 winFlags = smokeUiMode
        ? (SDL_WINDOW_HIDDEN | SDL_WINDOW_ALLOW_HIGHDPI)
        : (SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);

    SDL_Window* window = SDL_CreateWindow(
        "PNDX RETRO",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        800,
        winFlags
    );
    if (!window) {
        core::Logger::instance().error("App", std::string("Erreur SDL_CreateWindow: ") + SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        core::Logger::instance().error("App", std::string("Erreur SDL_CreateRenderer: ") + SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_RendererInfo rInfo{};
    if (SDL_GetRendererInfo(renderer, &rInfo) == 0) {
        core::Logger::instance().info("Renderer", std::string("Backend SDL_Renderer: ") + (rInfo.name ? rInfo.name : "unknown"));
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr;

    ui::Theme::apply();
    ui::Theme::loadFonts();

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    ui::AppContext ctx;
    ctx.paths = paths;
    ctx.config = core::ConfigManager::load(paths.configFile, buildDefaultConfig(paths));

    const bool isAccel = (rInfo.flags & SDL_RENDERER_ACCELERATED) != 0;
    const std::string rName = rInfo.name ? std::string(rInfo.name) : std::string("SDL_Renderer");
    ctx.hardware = optimizer::HardwareProbe::detect(rName, isAccel);
    ctx.activeOptimization = optimizer::SmartOptimizer::recommend(ctx.hardware, ctx.config.optimizerProfile);

    library::GameLibrary gameLib(paths.libraryFile);
    gameLib.load();
    emulation::CoreManager coreMgr(ctx.config.coresDirectory);
    coreMgr.scan();
    emulation::CoreInstaller coreInstaller;
    emulation::EmulatorRunner runner;
    bios::BiosManager biosMgr(ctx.config.biosDirectory);
    biosMgr.scan();
    input::InputManager inputMgr;
    inputMgr.initialize(paths.controllersFile);
    inputMgr.setGlobalDeadzone(ctx.config.stickDeadzone);

    ctx.library = &gameLib;
    ctx.coreManager = &coreMgr;
    ctx.coreInstaller = &coreInstaller;
    ctx.runner = &runner;
    ctx.biosManager = &biosMgr;
    ctx.inputManager = &inputMgr;
    ctx.renderer = renderer;
    ctx.mainWindow = window;

    ui::MainUI mainUi;
    mainUi.initialize(ctx);

    bool running = true;
    int frameCount = 0;
    const auto startTime = std::chrono::steady_clock::now();
    auto lastTime = startTime;

    while (running) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            inputMgr.handleSdlEvent(event);
            if (event.type == SDL_QUIT) {
                running = false;
            }
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE) {
                if (runner.hwWindow() && event.window.windowID == SDL_GetWindowID(runner.hwWindow())) {
                    runner.stop();
                } else if (event.window.windowID == SDL_GetWindowID(window)) {
                    running = false;
                }
            }
            if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                mainUi.handleNavigationKey(event.key.keysym.sym, ctx);
            }
        }

        inputMgr.poll();

        if (runner.isRunning() && !runner.isPaused()) {
            runner.tick(ctx.config, &inputMgr);
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - lastTime).count();
        lastTime = now;
        ctx.currentFps = (dt > 0.0001f) ? (1.0f / dt) : 60.0f;
        ctx.elapsedSeconds = std::chrono::duration<float>(now - startTime).count();

        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        if (!runner.isRunning() || runner.usesHwWindow()) {
            const bool ecoMode = (ctx.config.optimizerProfile == core::OptimizerProfile::Eco);
            ui::Theme::renderPs4WaveBackground(ctx.elapsedSeconds, ecoMode);
        }

        mainUi.render(ctx);

        ImGui::Render();
        SDL_RenderSetScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 5, 17, 38, 255);
        SDL_RenderClear(renderer);

        if (runner.isRunning() && !runner.usesHwWindow()) {
            int outW = 0;
            int outH = 0;
            SDL_GetRendererOutputSize(renderer, &outW, &outH);
            const bool smooth = (ctx.config.optimizerProfile != core::OptimizerProfile::Eco);
            runner.renderVideo(renderer, outW, outH, smooth);
        }

        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);

        ++frameCount;
        if (smokeUiMode && frameCount >= 3) {
            running = false;
        }
    }

    runner.stop();
    coreInstaller.wait();
    core::ConfigManager::save(paths.configFile, ctx.config);
    inputMgr.shutdown();

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    core::Logger::instance().info("App", "Fermeture propre de PNDX RETRO.");
    return 0;
}

} // namespace pndx::app
