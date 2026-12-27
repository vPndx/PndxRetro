#include "test_framework.hpp"

#include "emulation/CoreManager.hpp"
#include "emulation/LibretroHost.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

PNDX_TEST(libretro_host_inspect_run_savestate_and_sram) {
    const std::string corePath = PNDX_TEST_CORE_PATH;
    PNDX_EXPECT_TRUE(fs::exists(corePath));

    auto meta = pndx::emulation::LibretroHost::inspectCore(corePath);
    PNDX_EXPECT_TRUE(meta.has_value());
    PNDX_EXPECT_EQ(meta->libraryName, std::string("PNDX Test Core"));
    PNDX_EXPECT_EQ(meta->apiVersion, 1);
    PNDX_EXPECT_EQ(meta->validExtensions.size(), static_cast<size_t>(2));

    const fs::path tmpDir = fs::temp_directory_path() / "pndx_test_host";
    fs::remove_all(tmpDir);
    fs::create_directories(tmpDir);
    const fs::path fakeRom = tmpDir / "demo.nes";
    {
        std::ofstream rom(fakeRom, std::ios::binary);
        rom << "NES_DUMMY";
    }

    pndx::emulation::LibretroHost host;
    PNDX_EXPECT_TRUE(host.loadCore(corePath));
    PNDX_EXPECT_TRUE(host.loadGame(fakeRom.string()));

    bool buttonAPressed = false;
    host.setInputProvider([&](unsigned port, unsigned device, unsigned, unsigned id) -> int16_t {
        if (port == 0 && device == PNDX_RETRO_DEVICE_JOYPAD && id == 0 && buttonAPressed) {
            return 1;
        }
        return 0;
    });

    host.runFrame();
    PNDX_EXPECT_TRUE(host.consumeNewFrame());
    PNDX_EXPECT_EQ(host.lastFrame().width, 64u);
    PNDX_EXPECT_EQ(host.lastFrame().height, 64u);
    PNDX_EXPECT_EQ(host.lastFrame().pixels.size(), static_cast<size_t>(64 * 64 * 4));
    PNDX_EXPECT_EQ(host.lastAudioSamples().size(), static_cast<size_t>(4));

    // Verify SRAM roundtrip
    auto sram = host.getSaveRam();
    PNDX_EXPECT_EQ(sram.size(), static_cast<size_t>(16));
    PNDX_EXPECT_EQ(sram[0], static_cast<uint8_t>(1));

    std::vector<uint8_t> customSram(16, 0x42);
    PNDX_EXPECT_TRUE(host.setSaveRam(customSram));
    auto updatedSram = host.getSaveRam();
    PNDX_EXPECT_EQ(updatedSram[5], static_cast<uint8_t>(0x42));

    uint32_t firstPixel = 0;
    std::memcpy(&firstPixel, host.lastFrame().pixels.data(), sizeof(uint32_t));
    PNDX_EXPECT_EQ(firstPixel, 0x00FF9F1Cu);

    const auto state = host.serializeState();
    PNDX_EXPECT_EQ(state.size(), sizeof(uint32_t));

    buttonAPressed = true;
    host.runFrame();
    std::memcpy(&firstPixel, host.lastFrame().pixels.data(), sizeof(uint32_t));
    PNDX_EXPECT_EQ(firstPixel, 0x0000D1FFu);

    PNDX_EXPECT_TRUE(host.unserializeState(state));
    host.unload();
    PNDX_EXPECT_TRUE(!host.isCoreLoaded());

    fs::remove_all(tmpDir);
}

int main() {
    return pndx::test::runAll("LibretroHost Integration");
}
