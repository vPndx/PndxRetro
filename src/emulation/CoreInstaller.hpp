#pragma once

#include "emulation/CoreManager.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace pndx::emulation {

struct CoreCatalogEntry {
    std::string coreId;
    std::string displayName;
    std::vector<std::string> systemIds;
};

/**
 * @brief Downloads and installs official open-source Libretro cores for all 19 supported systems.
 */
class CoreInstaller {
public:
    CoreInstaller() = default;
    ~CoreInstaller();

    CoreInstaller(const CoreInstaller&) = delete;
    CoreInstaller& operator=(const CoreInstaller&) = delete;

    static const std::vector<CoreCatalogEntry>& defaultCores();
    static std::string currentPlatformTag();
    static std::string buildDownloadUrl(const std::string& coreId, const std::string& platformTag);

    bool startInstallMissing(const std::string& destDir, const std::vector<CoreMetadata>& alreadyInstalled);
    void wait();

    bool isRunning() const { return running_.load(); }
    bool consumeFinishedFlag();
    float progress() const;
    std::string currentCoreName() const;
    std::string statusMessage() const;
    int installedCount() const { return installedCount_.load(); }
    int totalCount() const { return totalCount_.load(); }
    std::vector<std::string> failedCores() const;

private:
    static bool isCorePresent(const std::string& coreId, const std::string& destDir,
                              const std::vector<CoreMetadata>& alreadyInstalled);
    static bool downloadAndExtract(const std::string& url, const std::string& destDir);

    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> finishedJustNow_{false};
    std::atomic<int> completedCount_{0};
    std::atomic<int> installedCount_{0};
    std::atomic<int> totalCount_{0};

    mutable std::mutex mutex_;
    std::string currentCoreName_;
    std::string statusMessage_;
    std::vector<std::string> failedCores_;
};

} // namespace pndx::emulation
