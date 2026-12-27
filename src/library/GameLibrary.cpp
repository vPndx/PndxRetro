#include "library/GameLibrary.hpp"
#include "bios/Sha256.hpp"
#include "core/Logger.hpp"
#include "core/SystemCatalog.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <unordered_map>

namespace fs = std::filesystem;

namespace pndx::library {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool copyDirectoryTree(const fs::path& src, const fs::path& dst, size_t& filesCopied) {
    filesCopied = 0;
    std::error_code ec;
    if (!fs::exists(src, ec) || !fs::is_directory(src, ec)) {
        return false;
    }
    fs::create_directories(dst, ec);
    if (ec) {
        return false;
    }

    for (const auto& entry : fs::recursive_directory_iterator(src, ec)) {
        if (ec) return false;
        const fs::path rel = fs::relative(entry.path(), src, ec);
        if (ec) return false;
        const fs::path target = dst / rel;
        if (entry.is_directory(ec)) {
            fs::create_directories(target, ec);
        } else if (entry.is_regular_file(ec)) {
            if (target.has_parent_path()) {
                fs::create_directories(target.parent_path(), ec);
            }
            fs::copy_file(entry.path(), target, fs::copy_options::overwrite_existing, ec);
            if (ec) return false;
            ++filesCopied;
        }
    }
    return true;
}

} // namespace

GameLibrary::GameLibrary(std::string libraryFilePath)
    : libraryFilePath_(std::move(libraryFilePath)) {}

void GameLibrary::setLibraryFilePath(const std::string& path) {
    libraryFilePath_ = path;
}

bool GameLibrary::load() {
    games_.clear();
    std::error_code ec;
    if (libraryFilePath_.empty() || !fs::exists(libraryFilePath_, ec)) {
        return false;
    }

    try {
        std::ifstream in(libraryFilePath_);
        if (!in.is_open()) {
            return false;
        }
        nlohmann::json j;
        in >> j;
        if (!j.contains("games") || !j["games"].is_array()) {
            return false;
        }

        for (const auto& item : j["games"]) {
            GameEntry g;
            g.id = item.value("id", "");
            g.title = item.value("title", "");
            g.filePath = item.value("filePath", "");
            g.systemId = item.value("systemId", "");
            g.extension = item.value("extension", "");
            g.sizeBytes = item.value("sizeBytes", uint64_t{0});
            g.favorite = item.value("favorite", false);
            g.playCount = item.value("playCount", 0);
            g.lastPlayedEpoch = item.value("lastPlayedEpoch", int64_t{0});
            g.coverPath = item.value("coverPath", "");
            if (!g.filePath.empty() && !g.systemId.empty()) {
                games_.push_back(std::move(g));
            }
        }
        return true;
    } catch (const std::exception& ex) {
        core::Logger::instance().warn("GameLibrary", std::string("Erreur lecture bibliotheque: ") + ex.what());
        return false;
    }
}

bool GameLibrary::save() const {
    if (libraryFilePath_.empty()) {
        return false;
    }
    try {
        std::error_code ec;
        fs::path target(libraryFilePath_);
        if (target.has_parent_path()) {
            fs::create_directories(target.parent_path(), ec);
        }

        nlohmann::json arr = nlohmann::json::array();
        for (const auto& g : games_) {
            arr.push_back({
                {"id", g.id},
                {"title", g.title},
                {"filePath", g.filePath},
                {"systemId", g.systemId},
                {"extension", g.extension},
                {"sizeBytes", g.sizeBytes},
                {"favorite", g.favorite},
                {"playCount", g.playCount},
                {"lastPlayedEpoch", g.lastPlayedEpoch},
                {"coverPath", g.coverPath}
            });
        }

        nlohmann::json root{{"games", arr}};
        const fs::path tmpPath(libraryFilePath_ + ".tmp");
        {
            std::ofstream out(tmpPath);
            if (!out.is_open()) {
                return false;
            }
            out << root.dump(2) << '\n';
        }
        fs::rename(tmpPath, target, ec);
        if (ec) {
            fs::remove(tmpPath, ec);
            return false;
        }
        return true;
    } catch (const std::exception& ex) {
        core::Logger::instance().error("GameLibrary", std::string("Erreur sauvegarde bibliotheque: ") + ex.what());
        return false;
    }
}

size_t GameLibrary::scanDirectories(const std::vector<std::string>& directories) {
    // Preserve user metadata (favorites, play history) across scans
    std::unordered_map<std::string, GameEntry> previousByPath;
    for (const auto& g : games_) {
        previousByPath[g.filePath] = g;
    }

    std::vector<GameEntry> discovered;
    std::unordered_map<std::string, bool> seenPaths;

    for (const auto& dirStr : directories) {
        if (dirStr.empty()) continue;
        std::error_code ec;
        const fs::path dir(dirStr);
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
            continue;
        }

        for (const auto& entry : fs::recursive_directory_iterator(
                 dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;

            const std::string ext = toLowerAscii(entry.path().extension().string());
            if (ext.empty()) continue;

            auto sysOpt = core::SystemCatalog::findByExtension(ext);
            if (!sysOpt) continue;

            const std::string fullPath = entry.path().string();
            if (seenPaths.count(fullPath)) continue;
            seenPaths[fullPath] = true;

            GameEntry g;
            g.id = makeGameId(fullPath);
            g.title = cleanTitleFromFilename(entry.path().stem().string());
            g.filePath = fullPath;
            g.systemId = sysOpt->id;
            g.extension = ext;
            g.sizeBytes = fs::file_size(entry.path(), ec);

            auto prevIt = previousByPath.find(fullPath);
            if (prevIt != previousByPath.end()) {
                g.favorite = prevIt->second.favorite;
                g.playCount = prevIt->second.playCount;
                g.lastPlayedEpoch = prevIt->second.lastPlayedEpoch;
                g.coverPath = prevIt->second.coverPath;
            }
            discovered.push_back(std::move(g));
        }
    }

    std::sort(discovered.begin(), discovered.end(), [](const GameEntry& a, const GameEntry& b) {
        return toLowerAscii(a.title) < toLowerAscii(b.title);
    });

    games_ = std::move(discovered);
    core::Logger::instance().info(
        "GameLibrary",
        "Scan termine: " + std::to_string(games_.size()) + " jeu(x) detecte(s)."
    );
    return games_.size();
}

std::vector<GameEntry> GameLibrary::filter(const std::string& searchQuery,
                                           const std::string& systemIdFilter,
                                           bool favoritesOnly) const {
    const std::string queryLower = toLowerAscii(searchQuery);
    const std::string sysLower = toLowerAscii(systemIdFilter);
    std::vector<GameEntry> result;

    for (const auto& g : games_) {
        if (favoritesOnly && !g.favorite) continue;
        if (!sysLower.empty() && sysLower != "all" && g.systemId != sysLower) continue;
        if (!queryLower.empty() && toLowerAscii(g.title).find(queryLower) == std::string::npos) continue;
        result.push_back(g);
    }
    return result;
}

std::vector<GameEntry> GameLibrary::recentGames(size_t maxItems) const {
    std::vector<GameEntry> played;
    for (const auto& g : games_) {
        if (g.lastPlayedEpoch > 0) {
            played.push_back(g);
        }
    }
    std::sort(played.begin(), played.end(), [](const GameEntry& a, const GameEntry& b) {
        return a.lastPlayedEpoch > b.lastPlayedEpoch;
    });
    if (played.size() > maxItems) {
        played.resize(maxItems);
    }
    return played;
}

std::vector<GameEntry> GameLibrary::favoriteGames() const {
    std::vector<GameEntry> favs;
    for (const auto& g : games_) {
        if (g.favorite) favs.push_back(g);
    }
    return favs;
}

bool GameLibrary::toggleFavorite(const std::string& gameId) {
    for (auto& g : games_) {
        if (g.id == gameId) {
            g.favorite = !g.favorite;
            return true;
        }
    }
    return false;
}

bool GameLibrary::markPlayed(const std::string& gameId) {
    const auto nowEpoch = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    for (auto& g : games_) {
        if (g.id == gameId) {
            g.playCount += 1;
            g.lastPlayedEpoch = nowEpoch;
            return true;
        }
    }
    return false;
}

bool GameLibrary::exportSaves(const std::string& savesDir, const std::string& destinationDir, size_t& filesCopied) {
    return copyDirectoryTree(savesDir, destinationDir, filesCopied);
}

bool GameLibrary::importSaves(const std::string& sourceDir, const std::string& savesDir, size_t& filesCopied) {
    return copyDirectoryTree(sourceDir, savesDir, filesCopied);
}

std::string GameLibrary::makeGameId(const std::string& filePath) {
    return bios::Sha256::hashString(filePath).substr(0, 16);
}

std::string GameLibrary::cleanTitleFromFilename(const std::string& stem) {
    std::string out;
    out.reserve(stem.size());
    bool skipParen = false;
    bool skipBracket = false;
    for (char c : stem) {
        if (c == '(') {
            skipParen = true;
            continue;
        }
        if (c == ')') {
            skipParen = false;
            continue;
        }
        if (c == '[') {
            skipBracket = true;
            continue;
        }
        if (c == ']') {
            skipBracket = false;
            continue;
        }
        if (!skipParen && !skipBracket) {
            out.push_back(c == '_' ? ' ' : c);
        }
    }
    // Trim trailing/leading spaces
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? stem : out;
}

} // namespace pndx::library
