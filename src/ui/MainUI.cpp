#include "ui/MainUI.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <imgui.h>

namespace pndx::ui {

namespace {

void copyToBuffer(char* dst, size_t dstSize, const std::string& src) {
    if (dstSize == 0) return;
    std::snprintf(dst, dstSize, "%s", src.c_str());
}

ImVec4 colorForCompat(optimizer::SystemCompatibility c) {
    switch (c) {
        case optimizer::SystemCompatibility::Optimal:        return PndxPalette::StatusGreen;
        case optimizer::SystemCompatibility::Playable:       return PndxPalette::AccentCyan;
        case optimizer::SystemCompatibility::Demanding:      return PndxPalette::StatusYellow;
        case optimizer::SystemCompatibility::NotRecommended: return PndxPalette::StatusRed;
    }
    return PndxPalette::TextMuted;
}

std::string currentClockStr() {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", tmBuf.tm_hour, tmBuf.tm_min);
    return std::string(buf);
}

bool systemNeedsRequiredBiosMissing(const std::string& systemId, const bios::BiosManager* biosMgr) {
    if (!biosMgr) return false;
    for (const auto& entry : biosMgr->entries()) {
        if (entry.systemId == systemId && entry.status == bios::BiosStatus::MissingRequired) {
            return true;
        }
    }
    return false;
}

} // namespace

void MainUI::initialize(AppContext& ctx) {
    copyToBuffer(coresDirBuf_.data(), coresDirBuf_.size(), ctx.config.coresDirectory);
    copyToBuffer(biosDirBuf_.data(), biosDirBuf_.size(), ctx.config.biosDirectory);
    copyToBuffer(savesDirBuf_.data(), savesDirBuf_.size(), ctx.config.savesDirectory);
    copyToBuffer(backupDirBuf_.data(), backupDirBuf_.size(), ctx.paths.dataDir + "/saves_backup");

    if (ctx.library && ctx.library->games().empty()) {
        ribbonFilter_ = HomeRibbonFilter::Consoles;
    } else {
        ribbonFilter_ = HomeRibbonFilter::AllGames;
    }
}

void MainUI::pushFpsSample(float fps) {
    fpsHistory_[fpsHistoryOffset_] = fps;
    fpsHistoryOffset_ = (fpsHistoryOffset_ + 1) % fpsHistory_.size();
}

std::string MainUI::pickFolderNative() {
#if defined(__APPLE__)
    const char* cmd = "osascript -e 'POSIX path of (choose folder with prompt \"Choisissez un dossier de ROMs\")' 2>/dev/null";
    FILE* pipe = popen(cmd, "r");
#elif defined(__linux__)
    const char* cmd = "zenity --file-selection --directory --title=\"Choisissez un dossier de ROMs\" 2>/dev/null || kdialog --getexistingdirectory ~ 2>/dev/null";
    FILE* pipe = popen(cmd, "r");
#else
    FILE* pipe = nullptr;
#endif
    if (!pipe) return {};
    char buf[1024]{};
    std::string out;
    while (std::fgets(buf, sizeof(buf), pipe) != nullptr) {
        out += buf;
    }
    pclose(pipe);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();
    }
    return out;
}

void MainUI::addRomFolderPath(const std::string& dir, AppContext& ctx) {
    if (dir.empty() || !ctx.library) return;
    if (std::find(ctx.config.romDirectories.begin(), ctx.config.romDirectories.end(), dir) ==
        ctx.config.romDirectories.end()) {
        ctx.config.romDirectories.push_back(dir);
        core::ConfigManager::save(ctx.paths.configFile, ctx.config);
    }
    const size_t count = ctx.library->scanDirectories(ctx.config.romDirectories);
    ctx.library->save();
    if (count > 0) {
        ribbonFilter_ = HomeRibbonFilter::AllGames;
        selectedTileIdx_ = 0;
    }
    statusBanner_ = "Dossier ajoute et scanne : " + std::to_string(count) + " jeu(x) detecte(s).";
}

void MainUI::addRomFolderWithPicker(AppContext& ctx) {
    const std::string picked = pickFolderNative();
    if (!picked.empty()) {
        addRomFolderPath(picked, ctx);
    } else {
        statusBanner_ = "Selection annulee. Vous pouvez aussi saisir le chemin manuellement.";
    }
}

void MainUI::launchGame(const library::GameEntry& game, AppContext& ctx) {
    if (!ctx.runner || !ctx.coreManager) return;

    const auto coreOpt = ctx.coreManager->findCoreForSystem(game.systemId);
    if (!coreOpt) {
        statusBanner_ = "Core manquant pour '" + game.systemId + "'. Allez dans Emulateurs -> Installer les cores.";
        return;
    }

    if (ctx.runner->start(game, *coreOpt, ctx.config, ctx.inputManager, ctx.renderer)) {
        if (ctx.library) {
            ctx.library->markPlayed(game.id);
            ctx.library->save();
        }
        statusBanner_.clear();
    } else {
        statusBanner_ = "Echec lancement: " + ctx.runner->lastError();
    }
}

void MainUI::handleNavigationKey(SDL_Keycode key, AppContext& ctx) {
    if (ctx.runner && ctx.runner->isRunning()) {
        if (key == SDLK_ESCAPE) {
            const bool nextPaused = !ctx.runner->isPaused();
            ctx.runner->setPaused(nextPaused);
            if (nextPaused && ctx.mainWindow) {
                SDL_RaiseWindow(ctx.mainWindow);
            } else if (!nextPaused && ctx.runner->hwWindow()) {
                SDL_RaiseWindow(ctx.runner->hwWindow());
            }
        }
        return;
    }

    if (ImGui::IsAnyItemActive()) return;

    if (activeSection_ == NavSection::Home) {
        if (key == SDLK_LEFT) {
            selectedTileIdx_ = std::max(0, selectedTileIdx_ - 1);
        } else if (key == SDLK_RIGHT) {
            ++selectedTileIdx_;
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (ribbonFilter_ != HomeRibbonFilter::Consoles && ctx.library) {
                std::vector<library::GameEntry> list;
                if (ribbonFilter_ == HomeRibbonFilter::AllGames) list = ctx.library->games();
                else if (ribbonFilter_ == HomeRibbonFilter::Favorites) list = ctx.library->favoriteGames();
                else list = ctx.library->recentGames(20);
                if (!list.empty() && selectedTileIdx_ >= 0 && selectedTileIdx_ < static_cast<int>(list.size())) {
                    launchGame(list[static_cast<size_t>(selectedTileIdx_)], ctx);
                }
            }
        }
    }
}

void MainUI::pollControllerNavigation(AppContext& ctx) {
    if (!ctx.inputManager || ctx.inputManager->controllers().empty()) return;
    if (ctx.runner && ctx.runner->isRunning() && !ctx.runner->isPaused()) return;

    const auto& pad = ctx.inputManager->controllers().front();
    const bool leftNow = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT] || (pad.leftX < -0.55f);
    const bool rightNow = pad.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] || (pad.leftX > 0.55f);
    const bool aNow = pad.buttons[SDL_CONTROLLER_BUTTON_A];
    const bool yNow = pad.buttons[SDL_CONTROLLER_BUTTON_Y];

    if (activeSection_ == NavSection::Home && (!ctx.runner || !ctx.runner->isRunning())) {
        if (leftNow && !prevPadLeft_) selectedTileIdx_ = std::max(0, selectedTileIdx_ - 1);
        if (rightNow && !prevPadRight_) ++selectedTileIdx_;
        if (aNow && !prevPadA_ && ribbonFilter_ != HomeRibbonFilter::Consoles && ctx.library) {
            std::vector<library::GameEntry> list;
            if (ribbonFilter_ == HomeRibbonFilter::AllGames) list = ctx.library->games();
            else if (ribbonFilter_ == HomeRibbonFilter::Favorites) list = ctx.library->favoriteGames();
            else list = ctx.library->recentGames(20);
            if (!list.empty() && selectedTileIdx_ >= 0 && selectedTileIdx_ < static_cast<int>(list.size())) {
                launchGame(list[static_cast<size_t>(selectedTileIdx_)], ctx);
            }
        }
        if (yNow && !prevPadY_) {
            activeSection_ = NavSection::Systems;
        }
    }

    prevPadLeft_ = leftNow;
    prevPadRight_ = rightNow;
    prevPadA_ = aNow;
    prevPadY_ = yNow;
}

void MainUI::render(AppContext& ctx) {
    pushFpsSample(ctx.currentFps);
    pollControllerNavigation(ctx);

    // Refresh CoreManager automatically when background installer finishes
    if (ctx.coreInstaller && ctx.coreInstaller->consumeFinishedFlag()) {
        if (ctx.coreManager) ctx.coreManager->scan();
        statusBanner_ = ctx.coreInstaller->statusMessage();
    }

    // In-game rendering path (video drawn behind ImGui by Application)
    if (ctx.runner && ctx.runner->isRunning()) {
        renderInGameOverlay(ctx);
        return;
    }

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);

    const ImGuiWindowFlags rootFlags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 16.0f));
    ImGui::Begin("PndxPs4Root", nullptr, rootFlags);
    ImGui::PopStyleVar();

    renderTopBar(ctx);
    ImGui::Spacing();

    if (ctx.coreInstaller && ctx.coreInstaller->isRunning()) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.04f, 0.20f, 0.44f, 0.92f));
        ImGui::BeginChild("InstallerProgress", ImVec2(0.0f, 52.0f), true);
        ImGui::Text("Installation des emulateurs : %s", ctx.coreInstaller->statusMessage().c_str());
        ImGui::ProgressBar(ctx.coreInstaller->progress(), ImVec2(-1.0f, 10.0f));
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::Spacing();
    } else if (!statusBanner_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::AccentGlow);
        ImGui::TextWrapped("%s", statusBanner_.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::SmallButton("OK")) {
            statusBanner_.clear();
        }
        ImGui::Spacing();
    }

    ImGui::BeginChild("Ps4Content", ImVec2(0.0f, 0.0f), false);
    switch (activeSection_) {
        case NavSection::Home:              renderPs4Home(ctx); break;
        case NavSection::GameLibrary:       renderGameLibrary(ctx); break;
        case NavSection::Systems:           renderSystems(ctx); break;
        case NavSection::Controllers:       renderControllers(ctx); break;
        case NavSection::BiosManager:       renderBiosManager(ctx); break;
        case NavSection::PerformanceCenter: renderPerformanceCenter(ctx); break;
        case NavSection::Settings:          renderSettings(ctx); break;
    }
    ImGui::EndChild();

    ImGui::End();
}

void MainUI::renderTopBar(AppContext& ctx) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.02f, 0.07f, 0.16f, 0.72f));
    ImGui::BeginChild("Ps4TopBar", ImVec2(0.0f, 52.0f), false);

    if (Theme::titleFont()) ImGui::PushFont(Theme::titleFont());
    ImGui::TextColored(PndxPalette::AccentGlow, "PNDX");
    ImGui::SameLine(0.0f, 4.0f);
    ImGui::Text("RETRO");
    if (Theme::titleFont()) ImGui::PopFont();

    ImGui::SameLine(180.0f);
    const struct {
        NavSection sec;
        const char* label;
    } navs[] = {
        {NavSection::Home,              "Accueil"},
        {NavSection::GameLibrary,       "Bibliotheque"},
        {NavSection::Systems,           "Emulateurs"},
        {NavSection::Controllers,       "Manettes"},
        {NavSection::BiosManager,       "BIOS"},
        {NavSection::PerformanceCenter, "Performance"},
        {NavSection::Settings,          "Parametres"}
    };

    for (size_t i = 0; i < sizeof(navs) / sizeof(navs[0]); ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 6.0f);
        const bool active = (activeSection_ == navs[i].sec);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.48f, 0.90f, 0.95f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.15f, 0.30f, 0.55f));
        }
        if (ImGui::Button(navs[i].label, ImVec2(0.0f, 34.0f))) {
            activeSection_ = navs[i].sec;
        }
        ImGui::PopStyleColor();
    }

    const size_t padCount = ctx.inputManager ? ctx.inputManager->connectedCount() : 0;
    const size_t coreCount = ctx.coreManager ? ctx.coreManager->installedCores().size() : 0;
    const std::string clockStr = currentClockStr();
    const float rightAnchor = std::max(720.0f, ImGui::GetWindowWidth() - 320.0f);
    ImGui::SameLine(rightAnchor);
    ImGui::TextColored(PndxPalette::TextMuted, "Cores:%zu | Pads:%zu | %s | %.0f FPS",
                       coreCount, padCount, clockStr.c_str(), ctx.currentFps);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void MainUI::renderPs4Home(AppContext& ctx) {
    // Sub-ribbon filter bar
    const struct {
        HomeRibbonFilter f;
        const char* label;
    } filters[] = {
        {HomeRibbonFilter::AllGames,  "Mes Jeux"},
        {HomeRibbonFilter::Favorites, "Favoris"},
        {HomeRibbonFilter::Recents,   "Recents"},
        {HomeRibbonFilter::Consoles,  "Consoles (19)"}
    };
    for (size_t i = 0; i < 4; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 8.0f);
        const bool sel = (ribbonFilter_ == filters[i].f);
        if (sel) ImGui::PushStyleColor(ImGuiCol_Button, PndxPalette::AccentCyan);
        if (ImGui::Button(filters[i].label, ImVec2(128.0f, 30.0f))) {
            ribbonFilter_ = filters[i].f;
            selectedTileIdx_ = 0;
        }
        if (sel) ImGui::PopStyleColor();
    }

    ImGui::SameLine();
    if (ImGui::Button("+ Dossier ROMs (Finder/Parcourir)")) {
        addRomFolderWithPicker(ctx);
    }
    if (ctx.coreManager && ctx.coreManager->installedCores().size() < 16) {
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.56f, 0.34f, 0.90f));
        if (ImGui::Button("Installer tous les emulateurs")) {
            if (ctx.coreInstaller) {
                ctx.coreInstaller->startInstallMissing(ctx.config.coresDirectory, ctx.coreManager->installedCores());
            }
        }
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();

    // Build tile list for current filter
    std::vector<library::GameEntry> gameTiles;
    const auto& systemTiles = core::SystemCatalog::all();
    bool showingGames = (ribbonFilter_ != HomeRibbonFilter::Consoles);

    if (showingGames && ctx.library) {
        if (ribbonFilter_ == HomeRibbonFilter::AllGames) gameTiles = ctx.library->games();
        else if (ribbonFilter_ == HomeRibbonFilter::Favorites) gameTiles = ctx.library->favoriteGames();
        else gameTiles = ctx.library->recentGames(20);
    }

    const int tileCount = showingGames
        ? static_cast<int>(gameTiles.size())
        : static_cast<int>(systemTiles.size());

    if (showingGames && tileCount == 0) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, PndxPalette::BgPanel);
        ImGui::BeginChild("Ps4EmptyHome", ImVec2(0.0f, 290.0f), true);
        ImGui::Spacing();
        if (Theme::titleFont()) ImGui::PushFont(Theme::titleFont());
        ImGui::TextColored(PndxPalette::AccentGlow, "Ajoutez simplement votre dossier de ROMs pour jouer");
        if (Theme::titleFont()) ImGui::PopFont();
        ImGui::Spacing();
        ImGui::TextWrapped(
            "Votre bibliotheque est actuellement vide. Tous vos emulateurs (%zu core(s) detectes) sont prets a lancer vos jeux "
            "des que vous indiquez un dossier de ROMs.",
            ctx.coreManager ? ctx.coreManager->installedCores().size() : size_t{0}
        );
        ImGui::Spacing();
        if (ImGui::Button("Parcourir un dossier de ROMs...", ImVec2(260.0f, 42.0f))) {
            addRomFolderWithPicker(ctx);
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(340.0f);
        ImGui::InputTextWithHint("##HomeRomPath", "Ou collez un chemin (ex: /Users/.../ROMs)",
                                 newRomDirBuf_.data(), newRomDirBuf_.size());
        ImGui::SameLine();
        if (ImGui::Button("Scanner ce chemin", ImVec2(160.0f, 42.0f))) {
            addRomFolderPath(newRomDirBuf_.data(), ctx);
            newRomDirBuf_[0] = '\0';
        }
        ImGui::Spacing();
        if (ImGui::Button("Voir les 19 consoles disponibles")) {
            ribbonFilter_ = HomeRibbonFilter::Consoles;
            selectedTileIdx_ = 0;
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        return;
    }

    selectedTileIdx_ = std::clamp(selectedTileIdx_, 0, std::max(0, tileCount - 1));

    // Horizontal PS4 Tile Carousel
    const float ribbonHeight = 278.0f;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::BeginChild("Ps4Carousel", ImVec2(0.0f, ribbonHeight), false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float availW = ImGui::GetContentRegionAvail().x;
    const float stride = 216.0f;
    const float targetScroll = std::max(0.0f, static_cast<float>(selectedTileIdx_) * stride - availW * 0.34f);
    animatedScrollX_ += (targetScroll - animatedScrollX_) * 0.22f;

    // Horizontal mouse wheel scrolling
    if (ImGui::IsWindowHovered()) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel > 0.1f) selectedTileIdx_ = std::max(0, selectedTileIdx_ - 1);
        else if (wheel < -0.1f) selectedTileIdx_ = std::min(tileCount - 1, selectedTileIdx_ + 1);
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();

    for (int i = 0; i < tileCount; ++i) {
        const bool isSel = (i == selectedTileIdx_);
        const float tileW = isSel ? 222.0f : 186.0f;
        const float tileH = isSel ? 222.0f : 186.0f;
        const float x = origin.x + 18.0f + static_cast<float>(i) * stride - animatedScrollX_ - (isSel ? 12.0f : 0.0f);
        const float y = origin.y + (isSel ? 10.0f : 32.0f);

        if (x + tileW < origin.x - 40.0f || x > origin.x + availW + 40.0f) {
            continue;
        }

        const std::string& sysId = showingGames
            ? gameTiles[static_cast<size_t>(i)].systemId
            : systemTiles[static_cast<size_t>(i)].id;
        const auto sysOpt = core::SystemCatalog::findById(sysId);
        const std::string monogram = sysOpt ? sysOpt->shortName : sysId;
        const std::string title = showingGames
            ? gameTiles[static_cast<size_t>(i)].title
            : systemTiles[static_cast<size_t>(i)].name;

        const bool hasCore = ctx.coreManager && ctx.coreManager->hasAnyCoreForSystem(sysId);
        const bool missingBios = systemNeedsRequiredBiosMissing(sysId, ctx.biosManager);

        // Drop shadow
        dl->AddRectFilled(
            ImVec2(x + 6.0f, y + 10.0f),
            ImVec2(x + tileW + 6.0f, y + tileH + 10.0f),
            IM_COL32(0, 0, 0, 120), 14.0f
        );

        // Card fill
        const ImU32 baseCol = Theme::systemTileColor(sysId);
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + tileW, y + tileH), baseCol, 14.0f);
        dl->AddRectFilledMultiColor(
            ImVec2(x, y + tileH * 0.48f),
            ImVec2(x + tileW, y + tileH),
            IM_COL32(5, 12, 28, 0),
            IM_COL32(5, 12, 28, 0),
            IM_COL32(4, 10, 22, 225),
            IM_COL32(4, 10, 22, 225)
        );

        // Console monogram
        if (Theme::titleFont()) {
            dl->AddText(Theme::titleFont(), isSel ? 30.0f : 24.0f,
                        ImVec2(x + 16.0f, y + 20.0f),
                        IM_COL32(255, 255, 255, 235), monogram.c_str());
        } else {
            dl->AddText(ImVec2(x + 16.0f, y + 22.0f), IM_COL32(255, 255, 255, 235), monogram.c_str());
        }

        // Status pill
        const char* badgeText = !hasCore ? "CORE ABSENT" : (missingBios ? "BIOS REQUIS" : "PRET");
        const ImU32 badgeCol = !hasCore
            ? IM_COL32(220, 170, 40, 225)
            : (missingBios ? IM_COL32(225, 85, 65, 225) : IM_COL32(34, 195, 115, 225));
        dl->AddRectFilled(ImVec2(x + tileW - 96.0f, y + 14.0f),
                          ImVec2(x + tileW - 12.0f, y + 36.0f), badgeCol, 6.0f);
        dl->AddText(ImVec2(x + tileW - 88.0f, y + 17.0f), IM_COL32(10, 18, 28, 255), badgeText);

        // Tile title at bottom
        dl->AddText(ImGui::GetFont(), 15.0f, ImVec2(x + 14.0f, y + tileH - 42.0f),
                    IM_COL32(248, 252, 255, 255), title.c_str(), nullptr, tileW - 24.0f);

        // Selection glow border
        if (isSel) {
            dl->AddRect(ImVec2(x - 3.0f, y - 3.0f), ImVec2(x + tileW + 3.0f, y + tileH + 3.0f),
                        IM_COL32(125, 225, 255, 140), 16.0f, 0, 5.0f);
            dl->AddRect(ImVec2(x, y), ImVec2(x + tileW, y + tileH),
                        IM_COL32(255, 255, 255, 245), 14.0f, 0, 2.5f);
        }

        // Clickable invisible button for mouse selection / launch
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##Ps4Tile", ImVec2(tileW, tileH))) {
            if (isSel && showingGames) {
                launchGame(gameTiles[static_cast<size_t>(i)], ctx);
            } else {
                selectedTileIdx_ = i;
            }
        }
        ImGui::PopID();
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();

    // PS4 Action Panel below active tile
    ImGui::PushStyleColor(ImGuiCol_ChildBg, PndxPalette::BgPanel);
    ImGui::BeginChild("Ps4ActionDeck", ImVec2(0.0f, 0.0f), true);

    if (showingGames) {
        const auto& activeGame = gameTiles[static_cast<size_t>(selectedTileIdx_)];
        const auto sysOpt = core::SystemCatalog::findById(activeGame.systemId);
        const auto coreOpt = ctx.coreManager ? ctx.coreManager->findCoreForSystem(activeGame.systemId) : std::nullopt;
        const bool missingBios = systemNeedsRequiredBiosMissing(activeGame.systemId, ctx.biosManager);

        if (Theme::titleFont()) ImGui::PushFont(Theme::titleFont());
        ImGui::Text("%s", activeGame.title.c_str());
        if (Theme::titleFont()) ImGui::PopFont();

        ImGui::TextColored(PndxPalette::TextMuted, "%s  |  Core: %s  |  Parties: %d",
                           sysOpt ? sysOpt->name.c_str() : activeGame.systemId.c_str(),
                           coreOpt ? coreOpt->libraryName.c_str() : "Non installe",
                           activeGame.playCount);

        if (missingBios) {
            ImGui::TextColored(PndxPalette::StatusYellow,
                "Attention: un BIOS requis manque dans %s (verifiez l'onglet BIOS).",
                ctx.config.biosDirectory.c_str());
        }

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.94f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.10f, 0.62f, 1.00f, 1.00f));
        if (ImGui::Button("DEMARRER", ImVec2(220.0f, 48.0f))) {
            launchGame(activeGame, ctx);
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        if (ImGui::Button(activeGame.favorite ? "Retirer des favoris" : "Ajouter aux favoris", ImVec2(190.0f, 48.0f))) {
            ctx.library->toggleFavorite(activeGame.id);
            ctx.library->save();
        }
        ImGui::SameLine();
        if (ImGui::Button("Precedent (<-)", ImVec2(130.0f, 48.0f))) {
            selectedTileIdx_ = std::max(0, selectedTileIdx_ - 1);
        }
        ImGui::SameLine();
        if (ImGui::Button("Suivant (->)", ImVec2(130.0f, 48.0f))) {
            selectedTileIdx_ = std::min(tileCount - 1, selectedTileIdx_ + 1);
        }
    } else {
        const auto& sys = systemTiles[static_cast<size_t>(selectedTileIdx_)];
        const auto coreOpt = ctx.coreManager ? ctx.coreManager->findCoreForSystem(sys.id) : std::nullopt;
        const auto compat = optimizer::SmartOptimizer::assessSystem(ctx.hardware, sys);

        if (Theme::titleFont()) ImGui::PushFont(Theme::titleFont());
        ImGui::Text("%s (%d)", sys.name.c_str(), sys.releaseYear);
        if (Theme::titleFont()) ImGui::PopFont();

        ImGui::TextColored(colorForCompat(compat), "Compatibilite sur ce PC : %s",
                           optimizer::SmartOptimizer::compatibilityToString(compat).c_str());
        ImGui::Text("Emulateur Libretro : %s",
                    coreOpt ? (coreOpt->libraryName + " " + coreOpt->libraryVersion).c_str() : "Non installe");
        ImGui::TextWrapped("%s", sys.notes.c_str());

        ImGui::Spacing();
        if (ImGui::Button("Ajouter un dossier de ROMs", ImVec2(240.0f, 44.0f))) {
            addRomFolderWithPicker(ctx);
        }
        ImGui::SameLine();
        if (ImGui::Button("Precedent (<-)", ImVec2(130.0f, 44.0f))) {
            selectedTileIdx_ = std::max(0, selectedTileIdx_ - 1);
        }
        ImGui::SameLine();
        if (ImGui::Button("Suivant (->)", ImVec2(130.0f, 44.0f))) {
            selectedTileIdx_ = std::min(tileCount - 1, selectedTileIdx_ + 1);
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void MainUI::renderInGameOverlay(AppContext& ctx) {
    if (!ctx.runner) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();

    // Subtle top-right hint when playing
    if (!ctx.runner->isPaused()) {
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - 280.0f, vp->Pos.y + 12.0f));
        ImGui::SetNextWindowBgAlpha(0.45f);
        ImGui::Begin("InGameHint", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
        ImGui::Text("ESC : Quick Menu PS4  |  %.0f FPS", ctx.currentFps);
        ImGui::End();
        return;
    }

    // PS4 Quick Menu sliding left drawer
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(ImVec2(370.0f, vp->Size.y));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.025f, 0.085f, 0.200f, 0.94f));
    ImGui::Begin("PS4 Quick Menu", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoTitleBar);

    if (Theme::titleFont()) ImGui::PushFont(Theme::titleFont());
    ImGui::TextColored(PndxPalette::AccentGlow, "MENU RAPIDE PS4");
    if (Theme::titleFont()) ImGui::PopFont();
    ImGui::TextWrapped("%s (%s)", ctx.runner->activeGame().title.c_str(),
                       ctx.runner->activeCore().libraryName.c_str());
    ImGui::Separator();
    ImGui::Spacing();

    if (!ctx.runner->lastToast().empty()) {
        ImGui::TextColored(PndxPalette::StatusGreen, "%s", ctx.runner->lastToast().c_str());
        ImGui::Spacing();
    }

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.94f, 1.00f));
    if (ImGui::Button("Reprendre la partie", ImVec2(-1.0f, 44.0f))) {
        ctx.runner->setPaused(false);
        if (ctx.runner->hwWindow()) SDL_RaiseWindow(ctx.runner->hwWindow());
    }
    ImGui::PopStyleColor();

    ImGui::Spacing();
    ImGui::Text("Sauvegarde rapide (Save States)");
    for (int slot = 1; slot <= 3; ++slot) {
        if (ImGui::Button(("Sauver Slot " + std::to_string(slot)).c_str(), ImVec2(160.0f, 34.0f))) {
            ctx.runner->saveStateSlot(slot);
        }
        ImGui::SameLine();
        if (ImGui::Button(("Charger Slot " + std::to_string(slot)).c_str(), ImVec2(160.0f, 34.0f))) {
            ctx.runner->loadStateSlot(slot);
        }
    }

    ImGui::Spacing();
    if (ImGui::SliderFloat("Volume", &ctx.config.audioVolume, 0.0f, 1.0f, "%.2f")) {
        ctx.runner->updateVolume(ctx.config.audioVolume);
    }

    if (ImGui::Button("Redemarrer le jeu", ImVec2(-1.0f, 38.0f))) {
        ctx.runner->resetGame();
        ctx.runner->setPaused(false);
    }

    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.18f, 0.22f, 0.95f));
    if (ImGui::Button("Quitter vers l'accueil PS4", ImVec2(-1.0f, 42.0f))) {
        ctx.runner->stop();
    }
    ImGui::PopStyleColor();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("Controles Clavier: Fleches, Z(B), X(A), A(Y), S(X), Q(L), W(R), Entree(Start), Tab(Select)");

    ImGui::End();
    ImGui::PopStyleColor();
}

void MainUI::renderGameLibrary(AppContext& ctx) {
    if (!ctx.library) return;

    ImGui::Text("Repertoires de ROMs (%zu configures)", ctx.config.romDirectories.size());
    if (ImGui::Button("Parcourir un dossier (Finder / Explorateur)")) {
        addRomFolderWithPicker(ctx);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(340.0f);
    ImGui::InputTextWithHint("##NewRomDir", "Chemin d'un dossier de ROMs", newRomDirBuf_.data(), newRomDirBuf_.size());
    ImGui::SameLine();
    if (ImGui::Button("Ajouter et Scanner")) {
        addRomFolderPath(newRomDirBuf_.data(), ctx);
        newRomDirBuf_[0] = '\0';
    }
    ImGui::SameLine();
    if (ImGui::Button("Rescanner tout")) {
        const size_t count = ctx.library->scanDirectories(ctx.config.romDirectories);
        ctx.library->save();
        statusBanner_ = "Bibliotheque mise a jour: " + std::to_string(count) + " jeu(x).";
    }

    ImGui::Spacing();
    ImGui::InputTextWithHint("##SearchGames", "Rechercher un titre...", searchBuf_.data(), searchBuf_.size());
    ImGui::SameLine();
    ImGui::Checkbox("Favoris uniquement", &favoritesOnly_);

    const auto& allSystems = core::SystemCatalog::all();
    std::string selectedSysId = "all";
    if (selectedSystemFilterIdx_ > 0 && selectedSystemFilterIdx_ <= static_cast<int>(allSystems.size())) {
        selectedSysId = allSystems[static_cast<size_t>(selectedSystemFilterIdx_ - 1)].id;
    }
    const char* currentSysLabel = (selectedSystemFilterIdx_ == 0)
        ? "Tous les systemes"
        : allSystems[static_cast<size_t>(selectedSystemFilterIdx_ - 1)].shortName.c_str();
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::BeginCombo("Systeme", currentSysLabel)) {
        if (ImGui::Selectable("Tous les systemes", selectedSystemFilterIdx_ == 0)) {
            selectedSystemFilterIdx_ = 0;
        }
        for (size_t i = 0; i < allSystems.size(); ++i) {
            const bool sel = (selectedSystemFilterIdx_ == static_cast<int>(i + 1));
            if (ImGui::Selectable(allSystems[i].name.c_str(), sel)) {
                selectedSystemFilterIdx_ = static_cast<int>(i + 1);
            }
        }
        ImGui::EndCombo();
    }

    ImGui::Separator();
    const auto filtered = ctx.library->filter(searchBuf_.data(), selectedSysId, favoritesOnly_);

    if (filtered.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("Aucun jeu trouve. Ajoutez un dossier contenant vos ROMs puis cliquez sur Scanner.");
        return;
    }

    if (ImGui::BeginTable("GamesTable", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
                          ImVec2(0.0f, 360.0f))) {
        ImGui::TableSetupColumn("Titre", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Systeme", ImGuiTableColumnFlags_WidthFixed, 95.0f);
        ImGui::TableSetupColumn("Ext", ImGuiTableColumnFlags_WidthFixed, 65.0f);
        ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, 145.0f);
        ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, 210.0f);
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < filtered.size(); ++i) {
            const auto& g = filtered[i];
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(i));

            ImGui::TableSetColumnIndex(0);
            const bool isSel = (selectedGameIdx_ == static_cast<int>(i));
            if (ImGui::Selectable(g.title.c_str(), isSel)) {
                selectedGameIdx_ = static_cast<int>(i);
            }

            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%s", g.systemId.c_str());

            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%s", g.extension.c_str());

            ImGui::TableSetColumnIndex(3);
            const auto coreOpt = ctx.coreManager ? ctx.coreManager->findCoreForSystem(g.systemId) : std::nullopt;
            if (coreOpt) {
                ImGui::TextColored(PndxPalette::StatusGreen, "%s", coreOpt->libraryName.c_str());
            } else {
                ImGui::TextColored(PndxPalette::StatusYellow, "Core absent");
            }

            ImGui::TableSetColumnIndex(4);
            if (ImGui::SmallButton("Jouer")) {
                launchGame(g, ctx);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(g.favorite ? "Retirer Fav" : "Favori")) {
                ctx.library->toggleFavorite(g.id);
                ctx.library->save();
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void MainUI::renderSystems(AppContext& ctx) {
    ImGui::Text("19 systemes & 16 cores Libretro officiels (%zu detectes)",
                ctx.coreManager ? ctx.coreManager->installedCores().size() : size_t{0});
    ImGui::TextDisabled("Dossier utilisateur: %s", ctx.config.coresDirectory.c_str());

    if (ImGui::Button("Installer / Mettre a jour tous les emulateurs (16 cores)", ImVec2(390.0f, 36.0f))) {
        if (ctx.coreInstaller && ctx.coreManager) {
            ctx.coreInstaller->startInstallMissing(ctx.config.coresDirectory, ctx.coreManager->installedCores());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Rescanner les cores", ImVec2(170.0f, 36.0f))) {
        if (ctx.coreManager) ctx.coreManager->scan();
        statusBanner_ = "Scan des cores effectue.";
    }
    ImGui::Spacing();

    if (ImGui::BeginTable("SystemsTable", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn("Console", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Annee", ImGuiTableColumnFlags_WidthFixed, 60.0f);
        ImGui::TableSetupColumn("Compatibilite machine", ImGuiTableColumnFlags_WidthFixed, 175.0f);
        ImGui::TableSetupColumn("Etat", ImGuiTableColumnFlags_WidthFixed, 185.0f);
        ImGui::TableSetupColumn("Cores recommandes", ImGuiTableColumnFlags_WidthFixed, 210.0f);
        ImGui::TableHeadersRow();

        for (const auto& sys : core::SystemCatalog::all()) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%s (%s)", sys.name.c_str(), sys.shortName.c_str());

            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", sys.releaseYear);

            ImGui::TableSetColumnIndex(2);
            const auto compat = optimizer::SmartOptimizer::assessSystem(ctx.hardware, sys);
            ImGui::TextColored(colorForCompat(compat), "%s",
                               optimizer::SmartOptimizer::compatibilityToString(compat).c_str());

            ImGui::TableSetColumnIndex(3);
            const auto installed = ctx.coreManager ? ctx.coreManager->findCoreForSystem(sys.id) : std::nullopt;
            const bool missingBios = systemNeedsRequiredBiosMissing(sys.id, ctx.biosManager);
            if (!installed) {
                ImGui::TextColored(PndxPalette::StatusYellow, "Core absent");
            } else if (missingBios) {
                ImGui::TextColored(PndxPalette::AccentAmber, "Pret (BIOS requis)");
            } else {
                ImGui::TextColored(PndxPalette::StatusGreen, "PRET (%s)", installed->libraryName.c_str());
            }

            ImGui::TableSetColumnIndex(4);
            std::string recs;
            for (size_t i = 0; i < sys.recommendedCores.size(); ++i) {
                if (i > 0) recs += ", ";
                recs += sys.recommendedCores[i];
            }
            ImGui::TextUnformatted(recs.c_str());
        }
        ImGui::EndTable();
    }
}

void MainUI::renderControllers(AppContext& ctx) {
    ImGui::Text("PNDX INPUT DETECTION — USB, Bluetooth, Clavier & Souris");
    ImGui::TextDisabled("Branchement / debranchement a chaud actif via SDL2.");
    ImGui::Spacing();

    if (ctx.inputManager) {
        float dz = ctx.inputManager->globalDeadzone();
        if (ImGui::SliderFloat("Zone morte globale (sticks)", &dz, 0.0f, 0.45f, "%.2f")) {
            ctx.inputManager->setGlobalDeadzone(dz);
            ctx.config.stickDeadzone = dz;
        }
        ImGui::SameLine();
        if (ImGui::Button("Sauvegarder profils manettes")) {
            ctx.inputManager->saveProfiles();
            core::ConfigManager::save(ctx.paths.configFile, ctx.config);
            statusBanner_ = "Profils controleurs enregistres.";
        }
    }

    ImGui::Separator();
    ImGui::Text("Clavier actif: Fleches (D-Pad), Z/X/A/S (B/A/Y/X), Q/W (L/R), Entree (Start), Tab (Select), ESC (Menu PS4)");
    ImGui::Spacing();

    if (!ctx.inputManager || ctx.inputManager->controllers().empty()) {
        ImGui::TextColored(PndxPalette::StatusYellow,
                           "Aucune manette detectee actuellement. Connectez une manette USB ou Bluetooth.");
        return;
    }

    for (const auto& pad : ctx.inputManager->controllers()) {
        ImGui::BeginChild(("Pad_" + std::to_string(pad.instanceId)).c_str(), ImVec2(0.0f, 175.0f), true);
        ImGui::TextColored(PndxPalette::AccentGlow, "%s [%s]", pad.name.c_str(), pad.brand.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("GUID: %s | Deadzone: %.2f", pad.guid.c_str(), pad.deadzone);

        if (pad.hasRumble) {
            ImGui::SameLine();
            if (ImGui::SmallButton(("Tester vibrations##" + std::to_string(pad.instanceId)).c_str())) {
                ctx.inputManager->triggerRumble(pad.instanceId, 0.7f, 0.7f, 300);
            }
        }

        ImGui::Text("Stick G: (%.2f, %.2f)   Stick D: (%.2f, %.2f)   Gachettes L2/R2: (%.2f, %.2f)",
                    pad.leftX, pad.leftY, pad.rightX, pad.rightY, pad.triggerLeft, pad.triggerRight);

        ImGui::ProgressBar((pad.leftX + 1.0f) * 0.5f, ImVec2(180.0f, 14.0f), "LX");
        ImGui::SameLine();
        ImGui::ProgressBar((pad.leftY + 1.0f) * 0.5f, ImVec2(180.0f, 14.0f), "LY");

        const struct {
            SDL_GameControllerButton btn;
            const char* label;
        } btns[] = {
            {SDL_CONTROLLER_BUTTON_A, "A/Croix"},
            {SDL_CONTROLLER_BUTTON_B, "B/Rond"},
            {SDL_CONTROLLER_BUTTON_X, "X/Carre"},
            {SDL_CONTROLLER_BUTTON_Y, "Y/Triangle"},
            {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, "LB/L1"},
            {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, "RB/R1"},
            {SDL_CONTROLLER_BUTTON_START, "Start"},
            {SDL_CONTROLLER_BUTTON_BACK, "Select"}
        };

        ImGui::Spacing();
        for (size_t i = 0; i < sizeof(btns) / sizeof(btns[0]); ++i) {
            if (i > 0) ImGui::SameLine();
            const bool pressed = pad.buttons[static_cast<size_t>(btns[i].btn)];
            ImGui::PushStyleColor(ImGuiCol_Button,
                                  pressed ? PndxPalette::StatusGreen : PndxPalette::BgCard);
            ImGui::SmallButton(btns[i].label);
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }
}

void MainUI::renderBiosManager(AppContext& ctx) {
    if (!ctx.biosManager) return;

    ImGui::Text("Dossier BIOS surveille: %s", ctx.biosManager->biosDirectory().c_str());
    ImGui::TextColored(PndxPalette::TextMuted,
                       "Note legale: PNDX RETRO ne telecharge ni ne distribue aucun BIOS proprietaire.");
    if (ImGui::Button("Verifier les BIOS locaux (SHA-256)")) {
        ctx.biosManager->scan();
        statusBanner_ = "Audit BIOS mis a jour.";
    }
    ImGui::Spacing();

    if (ImGui::BeginTable("BiosTable", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn("Systeme", ImGuiTableColumnFlags_WidthFixed, 150.0f);
        ImGui::TableSetupColumn("Fichier", ImGuiTableColumnFlags_WidthFixed, 180.0f);
        ImGui::TableSetupColumn("Statut", ImGuiTableColumnFlags_WidthFixed, 180.0f);
        ImGui::TableSetupColumn("SHA-256 local", ImGuiTableColumnFlags_WidthFixed, 160.0f);
        ImGui::TableSetupColumn("Description", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        for (const auto& b : ctx.biosManager->entries()) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%s", b.systemName.c_str());

            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%s", b.filename.c_str());

            ImGui::TableSetColumnIndex(2);
            ImVec4 col = PndxPalette::TextMuted;
            if (b.status == bios::BiosStatus::PresentVerified ||
                b.status == bios::BiosStatus::PresentUnverifiedHash) {
                col = PndxPalette::StatusGreen;
            } else if (b.status == bios::BiosStatus::MissingRequired ||
                       b.status == bios::BiosStatus::PresentHashMismatch) {
                col = PndxPalette::StatusRed;
            } else {
                col = PndxPalette::StatusYellow;
            }
            ImGui::TextColored(col, "%s", bios::BiosManager::statusToString(b.status).c_str());

            ImGui::TableSetColumnIndex(3);
            if (!b.actualSha256.empty()) {
                ImGui::Text("%.14s...", b.actualSha256.c_str());
            } else {
                ImGui::TextDisabled("-");
            }

            ImGui::TableSetColumnIndex(4);
            ImGui::TextWrapped("%s", b.description.c_str());
        }
        ImGui::EndTable();
    }
}

void MainUI::renderPerformanceCenter(AppContext& ctx) {
    optimizer::HardwareProbe::refreshDynamicMetrics(ctx.hardware);
    const auto tier = optimizer::SmartOptimizer::classifyHardware(ctx.hardware);

    ImGui::Columns(2, "PerfCols", false);
    ImGui::Text("Sonde materielle");
    ImGui::BulletText("OS / Arch: %s (%s)", ctx.hardware.osName.c_str(), ctx.hardware.architecture.c_str());
    ImGui::BulletText("CPU: %s (%d threads)", ctx.hardware.cpuBrand.c_str(), ctx.hardware.cpuLogicalCores);
    ImGui::BulletText("GPU / Renderer: %s", ctx.hardware.gpuRendererName.c_str());
    ImGui::BulletText("RAM disponible: %llu Mo / %llu Mo",
                      static_cast<unsigned long long>(ctx.hardware.availableRamMb),
                      static_cast<unsigned long long>(ctx.hardware.totalRamMb));
    if (ctx.hardware.cpuTemperatureCelsius) {
        ImGui::BulletText("Temperature CPU: %.1f C", *ctx.hardware.cpuTemperatureCelsius);
    } else {
        ImGui::BulletText("Temperature CPU: Non exposee par l'OS sans elevation");
    }
    ImGui::BulletText("Classification: %s", optimizer::SmartOptimizer::tierToString(tier).c_str());

    ImGui::NextColumn();
    ImGui::Text("Frequence d'affichage temps reel: %.1f FPS", ctx.currentFps);
    ImGui::PlotLines("##FpsPlot", fpsHistory_.data(), static_cast<int>(fpsHistory_.size()),
                     static_cast<int>(fpsHistoryOffset_), "FPS", 0.0f, 120.0f, ImVec2(-1.0f, 100.0f));
    ImGui::Columns(1);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(PndxPalette::AccentGlow, "PNDX SMART OPTIMIZER — Profils adaptatifs");
    const core::OptimizerProfile profiles[] = {
        core::OptimizerProfile::Eco,
        core::OptimizerProfile::Balanced,
        core::OptimizerProfile::MaxPerformance
    };
    const char* profileNames[] = {"ECO", "BALANCED", "MAX PERFORMANCE"};

    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine();
        const bool active = (ctx.config.optimizerProfile == profiles[i]);
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, PndxPalette::AccentAmber);
        if (ImGui::Button(profileNames[i], ImVec2(170.0f, 36.0f))) {
            ctx.config.optimizerProfile = profiles[i];
            ctx.activeOptimization = optimizer::SmartOptimizer::recommend(ctx.hardware, profiles[i]);
            ctx.config.vsync = ctx.activeOptimization.vsync;
            ctx.config.fpsLimit = ctx.activeOptimization.fpsLimit;
            ctx.config.audioLatencyMs = ctx.activeOptimization.audioLatencyMs;
            core::ConfigManager::save(ctx.paths.configFile, ctx.config);
            statusBanner_ = std::string("Profil ") + profileNames[i] + " applique et sauvegarde.";
        }
        if (active) ImGui::PopStyleColor();
    }

    ImGui::Spacing();
    const auto& opt = ctx.activeOptimization;
    ImGui::TextWrapped("%s", opt.rationale.c_str());
    ImGui::Spacing();

    if (ImGui::BeginTable("OptParams", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        auto row = [](const char* k, const std::string& v) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(k);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(v.c_str());
        };
        row("Resolution interne", std::to_string(opt.internalResolutionScale) + "x");
        row("VSync", opt.vsync ? "Active" : "Desactive");
        row("Frame skipping", opt.frameSkip > 0 ? "Adaptatif (" + std::to_string(opt.frameSkip) + ")" : "Desactive");
        row("Shaders", opt.shadersEnabled ? "Actives (legers)" : "Desactives");
        row("Video multithread", opt.threadedVideo ? "Active" : "Desactive");
        row("Latence audio", std::to_string(opt.audioLatencyMs) + " ms (buffer " + std::to_string(opt.audioBufferSize) + ")");
        row("Run-ahead latence", std::to_string(opt.runAheadFrames) + " frame(s)");
        row("Limite FPS", std::to_string(opt.fpsLimit) + " FPS");
        ImGui::EndTable();
    }
}

void MainUI::renderSettings(AppContext& ctx) {
    if (ImGui::BeginTabBar("SettingsTabs")) {
        if (ImGui::BeginTabItem("General & Chemins")) {
            ImGui::InputText("Dossier Cores", coresDirBuf_.data(), coresDirBuf_.size());
            ImGui::InputText("Dossier BIOS", biosDirBuf_.data(), biosDirBuf_.size());
            ImGui::InputText("Dossier Sauvegardes", savesDirBuf_.data(), savesDirBuf_.size());

            ImGui::Checkbox("VSync", &ctx.config.vsync);
            ImGui::SliderInt("Limite FPS", &ctx.config.fpsLimit, 30, 120);
            ImGui::SliderFloat("Volume audio", &ctx.config.audioVolume, 0.0f, 1.0f, "%.2f");
            ImGui::SliderInt("Latence audio (ms)", &ctx.config.audioLatencyMs, 16, 128);

            if (ImGui::Button("Enregistrer les parametres")) {
                ctx.config.coresDirectory = coresDirBuf_.data();
                ctx.config.biosDirectory = biosDirBuf_.data();
                ctx.config.savesDirectory = savesDirBuf_.data();
                core::ConfigManager::save(ctx.paths.configFile, ctx.config);
                if (ctx.coreManager) {
                    ctx.coreManager->setCoresDirectory(ctx.config.coresDirectory);
                    ctx.coreManager->scan();
                }
                if (ctx.biosManager) {
                    ctx.biosManager->setBiosDirectory(ctx.config.biosDirectory);
                    ctx.biosManager->scan();
                }
                statusBanner_ = "Parametres enregistres dans " + ctx.paths.configFile;
            }

            ImGui::Separator();
            ImGui::Text("Sauvegardes (Export / Import non destructif)");
            ImGui::InputText("Dossier backup", backupDirBuf_.data(), backupDirBuf_.size());
            if (ImGui::Button("Exporter les sauvegardes")) {
                size_t copied = 0;
                if (library::GameLibrary::exportSaves(ctx.config.savesDirectory, backupDirBuf_.data(), copied)) {
                    statusBanner_ = "Export termine: " + std::to_string(copied) + " fichier(s) copie(s).";
                } else {
                    statusBanner_ = "Dossier source de sauvegardes vide ou introuvable.";
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Importer depuis backup")) {
                size_t copied = 0;
                if (library::GameLibrary::importSaves(backupDirBuf_.data(), ctx.config.savesDirectory, copied)) {
                    statusBanner_ = "Import termine: " + std::to_string(copied) + " fichier(s) copie(s).";
                } else {
                    statusBanner_ = "Dossier backup introuvable.";
                }
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Journaux systeme")) {
            const auto entries = core::Logger::instance().recentEntries();
            ImGui::Text("Fichier log: %s (%zu entrees en memoire)", ctx.paths.logFile.c_str(), entries.size());
            ImGui::BeginChild("LogsBox", ImVec2(0.0f, 340.0f), true);
            for (const auto& e : entries) {
                ImGui::Text("[%s] [%s] [%s] %s",
                            e.timestamp.c_str(),
                            core::Logger::levelToString(e.level).c_str(),
                            e.category.c_str(),
                            e.message.c_str());
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

} // namespace pndx::ui
