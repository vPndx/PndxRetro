#include "ui/MainUI.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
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

} // namespace

void MainUI::initialize(AppContext& ctx) {
    copyToBuffer(coresDirBuf_.data(), coresDirBuf_.size(), ctx.config.coresDirectory);
    copyToBuffer(biosDirBuf_.data(), biosDirBuf_.size(), ctx.config.biosDirectory);
    copyToBuffer(savesDirBuf_.data(), savesDirBuf_.size(), ctx.config.savesDirectory);
    copyToBuffer(backupDirBuf_.data(), backupDirBuf_.size(), ctx.paths.dataDir + "/saves_backup");
}

void MainUI::pushFpsSample(float fps) {
    fpsHistory_[fpsHistoryOffset_] = fps;
    fpsHistoryOffset_ = (fpsHistoryOffset_ + 1) % fpsHistory_.size();
}

void MainUI::render(AppContext& ctx) {
    pushFpsSample(ctx.currentFps);

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);

    const ImGuiWindowFlags rootFlags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("PndxRetroRoot", nullptr, rootFlags);
    ImGui::PopStyleVar();

    renderSidebar();
    ImGui::SameLine(0.0f, 0.0f);

    ImGui::BeginChild("MainContentArea", ImVec2(0.0f, 0.0f), false);
    renderTopBar(ctx);
    ImGui::Separator();
    ImGui::Spacing();

    if (!statusBanner_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::AccentCyan);
        ImGui::TextWrapped("%s", statusBanner_.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::SmallButton("Fermer")) {
            statusBanner_.clear();
        }
        ImGui::Spacing();
    }

    switch (activeSection_) {
        case NavSection::Home:              renderHome(ctx); break;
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

void MainUI::renderSidebar() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, PndxPalette::BgPanel);
    ImGui::BeginChild("Sidebar", ImVec2(230.0f, 0.0f), true);

    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::AccentCyan);
    ImGui::Text("PNDX RETRO");
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::TextMuted);
    ImGui::Text("v%s  |  Multi-Emulation", PNDX_RETRO_VERSION);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    struct NavItem {
        NavSection section;
        const char* label;
    };
    const NavItem items[] = {
        {NavSection::Home,              "HOME"},
        {NavSection::GameLibrary,       "GAME LIBRARY"},
        {NavSection::Systems,           "SYSTEMS"},
        {NavSection::Controllers,       "CONTROLLERS"},
        {NavSection::BiosManager,       "BIOS MANAGER"},
        {NavSection::PerformanceCenter, "PERFORMANCE CENTER"},
        {NavSection::Settings,          "SETTINGS"}
    };

    for (const auto& item : items) {
        const bool selected = (activeSection_ == item.section);
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.52f, 0.68f, 0.70f));
        }
        if (ImGui::Button(item.label, ImVec2(-1.0f, 38.0f))) {
            activeSection_ = item.section;
        }
        if (selected) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 56.0f);
    ImGui::Separator();
    ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::TextMuted);
    ImGui::TextWrapped("Libretro ABI v1 | SDL2");
    ImGui::PopStyleColor();

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void MainUI::renderTopBar(const AppContext& ctx) {
    ImGui::BeginChild("TopBar", ImVec2(0.0f, 44.0f), false);
    const char* titles[] = {
        "Accueil", "Bibliotheque de jeux", "Systemes & Emulateurs",
        "Controleurs (PNDX INPUT)", "Gestionnaire BIOS",
        "Centre de performances (PNDX SMART OPTIMIZER)", "Parametres"
    };
    ImGui::Text("%s", titles[static_cast<int>(activeSection_)]);

    const std::string profileStr = core::ConfigManager::profileToString(ctx.config.optimizerProfile);
    const size_t padCount = ctx.inputManager ? ctx.inputManager->connectedCount() : 0;

    ImGui::SameLine(ImGui::GetWindowWidth() - 420.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::AccentAmber);
    ImGui::Text("Profil: %s", profileStr.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::Text("| Manettes: %zu | %.0f FPS", padCount, ctx.currentFps);
    ImGui::EndChild();
}

void MainUI::renderHome(AppContext& ctx) {
    ImGui::Text("Bienvenue sur PNDX RETRO");
    ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::TextMuted);
    ImGui::TextWrapped(
        "Plateforme unifiee pour organiser vos ROMs, verifier vos BIOS, calibrer vos manettes et "
        "adapter automatiquement les parametres d'emulation a votre materiel (%s, %s).",
        ctx.hardware.cpuBrand.c_str(),
        ctx.hardware.architecture.c_str()
    );
    ImGui::PopStyleColor();
    ImGui::Spacing();

    const size_t gameCount = ctx.library ? ctx.library->games().size() : 0;
    const size_t coreCount = ctx.coreManager ? ctx.coreManager->installedCores().size() : 0;
    const size_t padCount = ctx.inputManager ? ctx.inputManager->connectedCount() : 0;
    const int missingBios = ctx.biosManager ? ctx.biosManager->countMissingRequired() : 0;

    if (ImGui::BeginTable("HomeStats", 4, ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Jeux indexes");
        ImGui::PushStyleColor(ImGuiCol_Text, PndxPalette::AccentCyan);
        ImGui::Text("%zu", gameCount);
        ImGui::PopStyleColor();

        ImGui::TableSetColumnIndex(1);
        ImGui::Text("Cores Libretro detectes");
        ImGui::PushStyleColor(ImGuiCol_Text, coreCount > 0 ? PndxPalette::StatusGreen : PndxPalette::StatusYellow);
        ImGui::Text("%zu", coreCount);
        ImGui::PopStyleColor();

        ImGui::TableSetColumnIndex(2);
        ImGui::Text("Manettes actives");
        ImGui::Text("%zu", padCount);

        ImGui::TableSetColumnIndex(3);
        ImGui::Text("BIOS requis manquants");
        ImGui::PushStyleColor(ImGuiCol_Text, missingBios == 0 ? PndxPalette::StatusGreen : PndxPalette::StatusYellow);
        ImGui::Text("%d", missingBios);
        ImGui::PopStyleColor();
        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("Acces rapide");
    if (ImGui::Button("Ouvrir la bibliotheque")) activeSection_ = NavSection::GameLibrary;
    ImGui::SameLine();
    if (ImGui::Button("Rescanner les cores & BIOS")) {
        if (ctx.coreManager) ctx.coreManager->scan();
        if (ctx.biosManager) ctx.biosManager->scan();
        statusBanner_ = "Cores Libretro et BIOS reanalyses.";
    }
    ImGui::SameLine();
    if (ImGui::Button("PNDX SMART OPTIMIZER")) activeSection_ = NavSection::PerformanceCenter;
    ImGui::SameLine();
    if (ImGui::Button("Configurer les manettes")) activeSection_ = NavSection::Controllers;

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ctx.library) {
        const auto recents = ctx.library->recentGames(5);
        const auto favs = ctx.library->favoriteGames();

        ImGui::Columns(2, "HomeLists", false);
        ImGui::Text("Sessions recentes (%zu)", recents.size());
        if (recents.empty()) {
            ImGui::TextDisabled("Aucune session enregistree pour le moment.");
        } else {
            for (const auto& g : recents) {
                ImGui::BulletText("%s [%s] (%d parties)", g.title.c_str(), g.systemId.c_str(), g.playCount);
            }
        }
        ImGui::NextColumn();
        ImGui::Text("Favoris (%zu)", favs.size());
        if (favs.empty()) {
            ImGui::TextDisabled("Aucun favori ajoute. Marquez vos jeux dans GAME LIBRARY.");
        } else {
            for (size_t i = 0; i < std::min<size_t>(5, favs.size()); ++i) {
                ImGui::BulletText("%s [%s]", favs[i].title.c_str(), favs[i].systemId.c_str());
            }
        }
        ImGui::Columns(1);
    }
}

void MainUI::renderGameLibrary(AppContext& ctx) {
    if (!ctx.library) return;

    ImGui::Text("Repertoires de ROMs (%zu configures)", ctx.config.romDirectories.size());
    ImGui::InputTextWithHint("##NewRomDir", "Chemin d'un dossier de ROMs (ex: ~/ROMs)", newRomDirBuf_.data(), newRomDirBuf_.size());
    ImGui::SameLine();
    if (ImGui::Button("Ajouter et Scanner")) {
        const std::string dir(newRomDirBuf_.data());
        if (!dir.empty()) {
            if (std::find(ctx.config.romDirectories.begin(), ctx.config.romDirectories.end(), dir) ==
                ctx.config.romDirectories.end()) {
                ctx.config.romDirectories.push_back(dir);
                core::ConfigManager::save(ctx.paths.configFile, ctx.config);
            }
            const size_t count = ctx.library->scanDirectories(ctx.config.romDirectories);
            ctx.library->save();
            statusBanner_ = "Scan termine: " + std::to_string(count) + " jeu(x) detecte(s).";
            newRomDirBuf_[0] = '\0';
        }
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
        ImGui::TextDisabled("Aucun jeu trouve. Ajoutez un dossier contenant vos ROMs legales puis cliquez sur Scanner.");
        return;
    }

    if (ImGui::BeginTable("GamesTable", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY,
                          ImVec2(0.0f, 360.0f))) {
        ImGui::TableSetupColumn("Titre", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Systeme", ImGuiTableColumnFlags_WidthFixed, 100.0f);
        ImGui::TableSetupColumn("Ext", ImGuiTableColumnFlags_WidthFixed, 70.0f);
        ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, 140.0f);
        ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, 150.0f);
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < filtered.size(); ++i) {
            const auto& g = filtered[i];
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(i));

            ImGui::TableSetColumnIndex(0);
            const bool isSel = (selectedGameIdx_ == static_cast<int>(i));
            if (ImGui::Selectable(g.title.c_str(), isSel, ImGuiSelectableFlags_SpanAllColumns)) {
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
            if (ImGui::SmallButton(g.favorite ? "Retirer Fav" : "Favori")) {
                ctx.library->toggleFavorite(g.id);
                ctx.library->save();
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    if (selectedGameIdx_ >= 0 && selectedGameIdx_ < static_cast<int>(filtered.size())) {
        const auto& sel = filtered[static_cast<size_t>(selectedGameIdx_)];
        ImGui::Spacing();
        ImGui::Text("Selection: %s (%s)", sel.title.c_str(), sel.filePath.c_str());
        const auto coreOpt = ctx.coreManager ? ctx.coreManager->findCoreForSystem(sel.systemId) : std::nullopt;
        if (!coreOpt) {
            ImGui::TextColored(PndxPalette::StatusYellow,
                "Aucun core Libretro installe dans '%s' pour '%s'.",
                ctx.config.coresDirectory.c_str(), sel.systemId.c_str());
        } else {
            ImGui::TextColored(PndxPalette::AccentCyan,
                "Core pret (%s %s) — Le runner video/audio plein ecran in-app arrive en Phase 3.",
                coreOpt->libraryName.c_str(), coreOpt->libraryVersion.c_str());
        }
    }
}

void MainUI::renderSystems(AppContext& ctx) {
    ImGui::Text("19 systemes pris en charge par l'architecture PNDX RETRO");
    ImGui::TextDisabled("Dossier des cores: %s (extension attendue: %s)",
                        ctx.config.coresDirectory.c_str(),
                        emulation::CoreManager::nativeCoreExtension().c_str());
    if (ImGui::Button("Rescanner les cores Libretro")) {
        if (ctx.coreManager) ctx.coreManager->scan();
        statusBanner_ = "Scan des cores effectue.";
    }
    ImGui::Spacing();

    if (ImGui::BeginTable("SystemsTable", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn("Console", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Annee", ImGuiTableColumnFlags_WidthFixed, 60.0f);
        ImGui::TableSetupColumn("Compatibilite machine", ImGuiTableColumnFlags_WidthFixed, 175.0f);
        ImGui::TableSetupColumn("Etat core", ImGuiTableColumnFlags_WidthFixed, 165.0f);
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
            if (installed) {
                ImGui::TextColored(PndxPalette::StatusGreen, "Installe (%s)", installed->libraryName.c_str());
            } else {
                ImGui::TextColored(PndxPalette::TextMuted, "Non installe");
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
    ImGui::Text("Peripheriques permanents: Clavier + Souris (navigation ImGui active)");
    ImGui::Spacing();

    if (!ctx.inputManager || ctx.inputManager->controllers().empty()) {
        ImGui::TextColored(PndxPalette::StatusYellow,
                           "Aucune manette detectee actuellement. Connectez une manette USB ou Bluetooth.");
        return;
    }

    for (const auto& pad : ctx.inputManager->controllers()) {
        ImGui::BeginChild(("Pad_" + std::to_string(pad.instanceId)).c_str(), ImVec2(0.0f, 175.0f), true);
        ImGui::TextColored(PndxPalette::AccentCyan, "%s [%s]", pad.name.c_str(), pad.brand.c_str());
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

    ImGui::TextColored(PndxPalette::AccentCyan, "PNDX SMART OPTIMIZER — Profils adaptatifs");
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

            ImGui::Spacing();
            ImGui::TextDisabled("Fonctions planifiees (Phases 3-5): telechargement de jaquettes, runner plein ecran in-app, auto-update.");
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
