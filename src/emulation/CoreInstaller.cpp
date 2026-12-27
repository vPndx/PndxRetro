#include "emulation/CoreInstaller.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace pndx::emulation {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string shellQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') {
            out += "'\\''";
        } else {
            out.push_back(c);
        }
    }
    out.push_back('\'');
    return out;
}

} // namespace

CoreInstaller::~CoreInstaller() {
    wait();
}

const std::vector<CoreCatalogEntry>& CoreInstaller::defaultCores() {
    static const std::vector<CoreCatalogEntry> kCores = {
        {"fceumm",          "FCEUmm (NES)",                    {"nes"}},
        {"snes9x",          "Snes9x (SNES)",                   {"snes"}},
        {"gambatte",        "Gambatte (GB / GBC)",             {"gb", "gbc"}},
        {"mgba",            "mGBA (GBA)",                      {"gba"}},
        {"genesis_plus_gx", "Genesis Plus GX (SMS / MD)",      {"sms", "megadrive"}},
        {"mupen64plus_next","Mupen64Plus-Next (N64)",          {"n64"}},
        {"pcsx_rearmed",    "PCSX-ReARMed (PlayStation 1)",    {"ps1"}},
        {"pcsx2",           "PCSX2 / LRPS2 (PlayStation 2)",   {"ps2"}},
        {"flycast",         "Flycast (Dreamcast)",             {"dreamcast"}},
        {"dolphin",         "Dolphin (GameCube / Wii)",        {"gamecube", "wii"}},
        {"mame2003_plus",   "MAME 2003-Plus (Arcade)",         {"mame"}},
        {"fbneo",           "FinalBurn Neo (Arcade)",          {"fbneo"}},
        {"dosbox_pure",     "DOSBox Pure (MS-DOS)",            {"dos"}},
        {"scummvm",         "ScummVM",                         {"scummvm"}},
        {"vice_x64",        "VICE x64 (Commodore 64)",         {"c64"}},
        {"puae",            "PUAE (Commodore Amiga)",          {"amiga"}}
    };
    return kCores;
}

std::string CoreInstaller::currentPlatformTag() {
#if defined(__APPLE__)
#if defined(__aarch64__) || defined(__arm64__)
    return "macos-arm64";
#else
    return "macos-x86_64";
#endif
#elif defined(_WIN32)
    return "windows-x86_64";
#else
    return "linux-x86_64";
#endif
}

std::string CoreInstaller::buildDownloadUrl(const std::string& coreId, const std::string& platformTag) {
    if (platformTag == "macos-arm64") {
        return "https://buildbot.libretro.com/nightly/apple/osx/arm64/latest/" + coreId + "_libretro.dylib.zip";
    }
    if (platformTag == "macos-x86_64") {
        return "https://buildbot.libretro.com/nightly/apple/osx/x86_64/latest/" + coreId + "_libretro.dylib.zip";
    }
    if (platformTag == "windows-x86_64") {
        return "https://buildbot.libretro.com/nightly/windows/x86_64/" + coreId + "_libretro.dll.zip";
    }
    return "https://buildbot.libretro.com/nightly/linux/x86_64/latest/" + coreId + "_libretro.so.zip";
}

bool CoreInstaller::isCorePresent(const std::string& coreId,
                                  const std::string& destDir,
                                  const std::vector<CoreMetadata>& alreadyInstalled) {
    const std::string expectedFilename = coreId + "_libretro" + CoreManager::nativeCoreExtension();
    std::error_code ec;
    if (fs::exists(fs::path(destDir) / expectedFilename, ec)) {
        return true;
    }
    const std::string idLower = toLowerAscii(coreId);
    for (const auto& meta : alreadyInstalled) {
        if (toLowerAscii(fs::path(meta.filePath).stem().string()).find(idLower) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool CoreInstaller::downloadAndExtract(const std::string& url, const std::string& destDir) {
    std::error_code ec;
    fs::create_directories(destDir, ec);
    const fs::path tmpZip = fs::path(destDir) / "pndx_core_dl.zip";

#if defined(_WIN32)
    const std::string cmd =
        "powershell -NoProfile -Command \"Invoke-WebRequest -Uri '" + url + "' -OutFile '" +
        tmpZip.string() + "'; Expand-Archive -Path '" + tmpZip.string() + "' -DestinationPath '" +
        destDir + "' -Force\"";
#else
    const std::string cmd =
        "curl -fsSL --connect-timeout 15 --max-time 180 -o " + shellQuote(tmpZip.string()) +
        " " + shellQuote(url) +
        " && unzip -oq " + shellQuote(tmpZip.string()) + " -d " + shellQuote(destDir);
#endif
    const int rc = std::system(cmd.c_str());
    fs::remove(tmpZip, ec);
    return rc == 0;
}

bool CoreInstaller::startInstallMissing(const std::string& destDir,
                                        const std::vector<CoreMetadata>& alreadyInstalled) {
    if (running_.load()) {
        return false;
    }
    wait();

    std::vector<CoreCatalogEntry> queue;
    for (const auto& entry : defaultCores()) {
        if (!isCorePresent(entry.coreId, destDir, alreadyInstalled)) {
            queue.push_back(entry);
        }
    }

    if (queue.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        statusMessage_ = "Tous les 16 cores Libretro sont deja installes.";
        finishedJustNow_.store(true);
        return false;
    }

    completedCount_.store(0);
    installedCount_.store(0);
    totalCount_.store(static_cast<int>(queue.size()));
    finishedJustNow_.store(false);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        failedCores_.clear();
        currentCoreName_ = queue.front().displayName;
        statusMessage_ = "Telechargement de " + std::to_string(queue.size()) + " core(s) Libretro...";
    }

    running_.store(true);
    const std::string platform = currentPlatformTag();

    worker_ = std::thread([this, queue = std::move(queue), destDir, platform]() {
        for (const auto& entry : queue) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                currentCoreName_ = entry.displayName;
                statusMessage_ = "Installation: " + entry.displayName + "...";
            }
            const std::string url = buildDownloadUrl(entry.coreId, platform);
            if (downloadAndExtract(url, destDir)) {
                installedCount_.fetch_add(1);
                core::Logger::instance().info("CoreInstaller", "Installe: " + entry.displayName);
            } else {
                std::lock_guard<std::mutex> lock(mutex_);
                failedCores_.push_back(entry.coreId);
                core::Logger::instance().warn("CoreInstaller", "Echec telechargement: " + url);
            }
            completedCount_.fetch_add(1);
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            currentCoreName_.clear();
            const int ok = installedCount_.load();
            const size_t fail = failedCores_.size();
            statusMessage_ = "Termine: " + std::to_string(ok) + " core(s) installe(s)" +
                             (fail > 0 ? (", " + std::to_string(fail) + " echec(s)") : ".");
        }
        running_.store(false);
        finishedJustNow_.store(true);
    });

    return true;
}

void CoreInstaller::wait() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool CoreInstaller::consumeFinishedFlag() {
    return finishedJustNow_.exchange(false);
}

float CoreInstaller::progress() const {
    const int tot = totalCount_.load();
    if (tot <= 0) return 0.0f;
    return static_cast<float>(completedCount_.load()) / static_cast<float>(tot);
}

std::string CoreInstaller::currentCoreName() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return currentCoreName_;
}

std::string CoreInstaller::statusMessage() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return statusMessage_;
}

std::vector<std::string> CoreInstaller::failedCores() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return failedCores_;
}

} // namespace pndx::emulation
