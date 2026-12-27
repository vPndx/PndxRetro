#include "bios/BiosManager.hpp"
#include "bios/Sha256.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace fs = std::filesystem;

namespace pndx::bios {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string findFileCaseInsensitive(const fs::path& dir, const std::string& filename) {
    std::error_code ec;
    const fs::path direct = dir / filename;
    if (fs::exists(direct, ec) && fs::is_regular_file(direct, ec)) {
        return direct.string();
    }
    const std::string targetLower = toLowerAscii(filename);
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
        return {};
    }
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec)) {
            if (toLowerAscii(entry.path().filename().string()) == targetLower) {
                return entry.path().string();
            }
        }
    }
    return {};
}

} // namespace

BiosManager::BiosManager(std::string biosDirectory)
    : biosDirectory_(std::move(biosDirectory)) {}

void BiosManager::setBiosDirectory(const std::string& dir) {
    biosDirectory_ = dir;
}

void BiosManager::scan() {
    entries_.clear();
    const fs::path dir(biosDirectory_);

    for (const auto& sys : core::SystemCatalog::all()) {
        for (const auto& req : sys.biosRequirements) {
            BiosAuditEntry item;
            item.systemId = sys.id;
            item.systemName = sys.name;
            item.filename = req.filename;
            item.description = req.description;
            item.required = req.required;
            item.expectedSha256 = toLowerAscii(req.knownSha256);

            const std::string foundPath = biosDirectory_.empty()
                ? std::string()
                : findFileCaseInsensitive(dir, req.filename);

            if (foundPath.empty()) {
                item.status = req.required ? BiosStatus::MissingRequired : BiosStatus::MissingOptional;
            } else {
                item.fullPath = foundPath;
                std::error_code ec;
                item.sizeBytes = fs::file_size(foundPath, ec);
                if (auto hash = Sha256::hashFile(foundPath)) {
                    item.actualSha256 = *hash;
                }
                if (item.expectedSha256.empty()) {
                    item.status = BiosStatus::PresentUnverifiedHash;
                } else if (item.actualSha256 == item.expectedSha256) {
                    item.status = BiosStatus::PresentVerified;
                } else {
                    item.status = BiosStatus::PresentHashMismatch;
                }
            }
            entries_.push_back(std::move(item));
        }
    }

    core::Logger::instance().info(
        "BiosManager",
        "Scan BIOS termine: " + std::to_string(countPresent()) + " present(s), " +
        std::to_string(countMissingRequired()) + " requis manquant(s)."
    );
}

int BiosManager::countPresent() const {
    int count = 0;
    for (const auto& e : entries_) {
        if (e.status == BiosStatus::PresentVerified ||
            e.status == BiosStatus::PresentUnverifiedHash ||
            e.status == BiosStatus::PresentHashMismatch) {
            ++count;
        }
    }
    return count;
}

int BiosManager::countMissingRequired() const {
    int count = 0;
    for (const auto& e : entries_) {
        if (e.status == BiosStatus::MissingRequired) {
            ++count;
        }
    }
    return count;
}

std::string BiosManager::statusToString(BiosStatus status) {
    switch (status) {
        case BiosStatus::PresentVerified:       return "Present (SHA-256 verifie)";
        case BiosStatus::PresentUnverifiedHash: return "Present (fichier detecte)";
        case BiosStatus::PresentHashMismatch:   return "Present (hash different)";
        case BiosStatus::MissingRequired:       return "Manquant (requis)";
        case BiosStatus::MissingOptional:       return "Manquant (optionnel)";
    }
    return "Inconnu";
}

} // namespace pndx::bios
