#include "test_framework.hpp"

#include "core/SystemCatalog.hpp"
#include "emulation/CoreInstaller.hpp"
#include "emulation/CoreManager.hpp"

#include <filesystem>
#include <unordered_set>

namespace fs = std::filesystem;

PNDX_TEST(default_16_cores_cover_all_19_systems) {
    const auto& cores = pndx::emulation::CoreInstaller::defaultCores();
    PNDX_EXPECT_EQ(cores.size(), static_cast<size_t>(16));

    std::unordered_set<std::string> covered;
    for (const auto& c : cores) {
        for (const auto& sid : c.systemIds) {
            covered.insert(sid);
        }
    }

    for (const auto& sys : pndx::core::SystemCatalog::all()) {
        PNDX_EXPECT_TRUE(covered.count(sys.id) == 1);
    }
}

PNDX_TEST(core_installer_builds_valid_platform_urls) {
    PNDX_EXPECT_EQ(
        pndx::emulation::CoreInstaller::buildDownloadUrl("snes9x", "macos-arm64"),
        std::string("https://buildbot.libretro.com/nightly/apple/osx/arm64/latest/snes9x_libretro.dylib.zip")
    );
    PNDX_EXPECT_EQ(
        pndx::emulation::CoreInstaller::buildDownloadUrl("snes9x", "linux-x86_64"),
        std::string("https://buildbot.libretro.com/nightly/linux/x86_64/latest/snes9x_libretro.so.zip")
    );
    PNDX_EXPECT_EQ(
        pndx::emulation::CoreInstaller::buildDownloadUrl("snes9x", "windows-x86_64"),
        std::string("https://buildbot.libretro.com/nightly/windows/x86_64/snes9x_libretro.dll.zip")
    );
}

PNDX_TEST(core_manager_scans_multiple_directories_without_duplicates) {
    const fs::path tmpRoot = fs::temp_directory_path() / "pndx_test_coremgr";
    fs::remove_all(tmpRoot);
    const fs::path dirA = tmpRoot / "dirA";
    const fs::path dirB = tmpRoot / "dirB";
    fs::create_directories(dirA);
    fs::create_directories(dirB);

    const fs::path srcCore = PNDX_TEST_CORE_PATH;
    const std::string ext = pndx::emulation::CoreManager::nativeCoreExtension();
    fs::copy_file(srcCore, dirA / ("fceumm_libretro" + ext));
    fs::copy_file(srcCore, dirB / ("fceumm_libretro" + ext));

    pndx::emulation::CoreManager mgr;
    mgr.scanDirectories({dirA.string(), dirB.string()});
    PNDX_EXPECT_EQ(mgr.installedCores().size(), static_cast<size_t>(1));
    PNDX_EXPECT_TRUE(mgr.hasAnyCoreForSystem("nes"));

    fs::remove_all(tmpRoot);
}

int main() {
    return pndx::test::runAll("CoreInstaller & Multi-dir CoreManager");
}
