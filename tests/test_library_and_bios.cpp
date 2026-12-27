#include "test_framework.hpp"

#include "bios/BiosManager.hpp"
#include "bios/Sha256.hpp"
#include "library/GameLibrary.hpp"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

PNDX_TEST(sha256_nist_vectors) {
    PNDX_EXPECT_EQ(
        pndx::bios::Sha256::hashString(""),
        std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
    );
    PNDX_EXPECT_EQ(
        pndx::bios::Sha256::hashString("abc"),
        std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    );
}

PNDX_TEST(game_library_scan_filter_favorites_and_save_backup) {
    const fs::path root = fs::temp_directory_path() / "pndx_test_lib";
    fs::remove_all(root);
    fs::create_directories(root / "roms" / "nintendo");
    fs::create_directories(root / "saves");
    fs::create_directories(root / "backup");

    {
        std::ofstream f1(root / "roms" / "nintendo" / "Super_Mario_World (USA).sfc");
        f1 << "ROMDATA";
        std::ofstream f2(root / "roms" / "Sonic (Europe).md");
        f2 << "MDROM";
        std::ofstream f3(root / "roms" / "notes.txt");
        f3 << "ignore me";
        std::ofstream s1(root / "saves" / "mario.srm");
        s1 << "SAVE";
    }

    const std::string libPath = (root / "library.json").string();
    pndx::library::GameLibrary lib(libPath);
    const size_t scanned = lib.scanDirectories({(root / "roms").string()});
    PNDX_EXPECT_EQ(scanned, static_cast<size_t>(2));

    const auto snesGames = lib.filter("", "snes", false);
    PNDX_EXPECT_EQ(snesGames.size(), static_cast<size_t>(1));
    PNDX_EXPECT_EQ(snesGames[0].title, std::string("Super Mario World"));

    PNDX_EXPECT_TRUE(lib.toggleFavorite(snesGames[0].id));
    PNDX_EXPECT_TRUE(lib.markPlayed(snesGames[0].id));
    PNDX_EXPECT_TRUE(lib.save());

    pndx::library::GameLibrary reloaded(libPath);
    PNDX_EXPECT_TRUE(reloaded.load());
    PNDX_EXPECT_EQ(reloaded.favoriteGames().size(), static_cast<size_t>(1));
    PNDX_EXPECT_EQ(reloaded.recentGames(5).size(), static_cast<size_t>(1));

    size_t copied = 0;
    PNDX_EXPECT_TRUE(pndx::library::GameLibrary::exportSaves(
        (root / "saves").string(), (root / "backup").string(), copied));
    PNDX_EXPECT_EQ(copied, static_cast<size_t>(1));
    PNDX_EXPECT_TRUE(fs::exists(root / "backup" / "mario.srm"));

    fs::remove_all(root);
}

PNDX_TEST(bios_manager_detects_present_and_missing) {
    const fs::path root = fs::temp_directory_path() / "pndx_test_bios";
    fs::remove_all(root);
    fs::create_directories(root);

    {
        std::ofstream ps1(root / "scph5501.bin", std::ios::binary);
        ps1 << "DUMMY_BIOS_PAYLOAD";
    }

    pndx::bios::BiosManager mgr(root.string());
    mgr.scan();

    PNDX_EXPECT_EQ(mgr.countPresent(), 1);
    PNDX_EXPECT_TRUE(mgr.countMissingRequired() >= 1);

    bool foundPs1 = false;
    for (const auto& entry : mgr.entries()) {
        if (entry.filename == "scph5501.bin") {
            foundPs1 = true;
            PNDX_EXPECT_TRUE(entry.status == pndx::bios::BiosStatus::PresentUnverifiedHash);
            PNDX_EXPECT_EQ(entry.actualSha256.size(), static_cast<size_t>(64));
        }
    }
    PNDX_EXPECT_TRUE(foundPs1);

    fs::remove_all(root);
}

int main() {
    return pndx::test::runAll("GameLibrary & BiosManager");
}
