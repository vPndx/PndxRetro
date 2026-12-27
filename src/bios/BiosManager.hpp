#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pndx::bios {

enum class BiosStatus {
    PresentVerified,
    PresentUnverifiedHash,
    PresentHashMismatch,
    MissingRequired,
    MissingOptional
};

struct BiosAuditEntry {
    std::string systemId;
    std::string systemName;
    std::string filename;
    std::string description;
    bool required = false;
    BiosStatus status = BiosStatus::MissingOptional;
    std::string fullPath;
    std::string actualSha256;
    std::string expectedSha256;
    uint64_t sizeBytes = 0;
};

/**
 * @brief Audits local user-supplied BIOS files against SystemCatalog requirements.
 */
class BiosManager {
public:
    explicit BiosManager(std::string biosDirectory = "");

    void setBiosDirectory(const std::string& dir);
    const std::string& biosDirectory() const { return biosDirectory_; }

    void scan();
    const std::vector<BiosAuditEntry>& entries() const { return entries_; }

    int countPresent() const;
    int countMissingRequired() const;

    static std::string statusToString(BiosStatus status);

private:
    std::string biosDirectory_;
    std::vector<BiosAuditEntry> entries_;
};

} // namespace pndx::bios
