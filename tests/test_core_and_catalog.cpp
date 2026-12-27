#include "test_framework.hpp"

#include "app/Paths.hpp"
#include "core/Config.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"

#include <filesystem>

namespace fs = std::filesystem;

PNDX_TEST(system_catalog_contains_all_19_systems) {
    const auto& all = pndx::core::SystemCatalog::all();
    PNDX_EXPECT_EQ(all.size(), static_cast<size_t>(19));

    const char* expectedIds[] = {
        "nes", "snes", "gb", "gbc", "gba", "sms", "megadrive", "n64",
        "ps1", "ps2", "dreamcast", "gamecube", "wii", "mame", "fbneo",
        "dos", "scummvm", "c64", "amiga"
    };
    for (const char* id : expectedIds) {
        PNDX_EXPECT_TRUE(pndx::core::SystemCatalog::findById(id).has_value());
    }
}

PNDX_TEST(system_catalog_extension_lookup) {
    auto nes = pndx::core::SystemCatalog::findByExtension(".NES");
    PNDX_EXPECT_TRUE(nes.has_value());
    PNDX_EXPECT_EQ(nes->id, std::string("nes"));

    auto md = pndx::core::SystemCatalog::findByExtension("md");
    PNDX_EXPECT_TRUE(md.has_value());
    PNDX_EXPECT_EQ(md->id, std::string("megadrive"));

    auto unknown = pndx::core::SystemCatalog::findByExtension(".xyz123");
    PNDX_EXPECT_TRUE(!unknown.has_value());
}

PNDX_TEST(config_save_and_load_roundtrip) {
    const fs::path tmpRoot = fs::temp_directory_path() / "pndx_test_cfg";
    fs::remove_all(tmpRoot);
    const auto paths = pndx::app::Paths::resolve(tmpRoot.string());
    PNDX_EXPECT_TRUE(pndx::app::Paths::ensureDirectories(paths));

    pndx::core::AppConfig cfg;
    cfg.optimizerProfile = pndx::core::OptimizerProfile::Eco;
    cfg.vsync = false;
    cfg.fpsLimit = 50;
    cfg.audioLatencyMs = 80;
    cfg.romDirectories = {"/tmp/roms1", "/tmp/roms2"};
    cfg.coresDirectory = paths.coresDir;
    cfg.biosDirectory = paths.biosDir;
    cfg.stickDeadzone = 0.22f;

    PNDX_EXPECT_TRUE(pndx::core::ConfigManager::save(paths.configFile, cfg));
    const auto loaded = pndx::core::ConfigManager::load(paths.configFile);

    PNDX_EXPECT_TRUE(loaded.optimizerProfile == pndx::core::OptimizerProfile::Eco);
    PNDX_EXPECT_EQ(loaded.vsync, false);
    PNDX_EXPECT_EQ(loaded.fpsLimit, 50);
    PNDX_EXPECT_EQ(loaded.audioLatencyMs, 80);
    PNDX_EXPECT_EQ(loaded.romDirectories.size(), static_cast<size_t>(2));

    fs::remove_all(tmpRoot);
}

PNDX_TEST(logger_writes_recent_entries) {
    auto& log = pndx::core::Logger::instance();
    log.setConsoleOutput(false);
    log.clearRecent();
    log.info("Test", "Message de diagnostic");
    const auto entries = log.recentEntries();
    PNDX_EXPECT_EQ(entries.size(), static_cast<size_t>(1));
    PNDX_EXPECT_EQ(entries[0].category, std::string("Test"));
}

int main() {
    return pndx::test::runAll("Core & SystemCatalog");
}
