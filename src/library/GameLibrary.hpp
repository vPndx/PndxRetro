#pragma once

#include "library/GameEntry.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace pndx::library {

/**
 * @brief Scans ROM directories, classifies games by system, manages favorites, history, and save backup/restore.
 */
class GameLibrary {
public:
    explicit GameLibrary(std::string libraryFilePath = "");

    void setLibraryFilePath(const std::string& path);
    bool load();
    bool save() const;

    size_t scanDirectories(const std::vector<std::string>& directories);

    const std::vector<GameEntry>& games() const { return games_; }
    std::vector<GameEntry> filter(const std::string& searchQuery,
                                  const std::string& systemIdFilter,
                                  bool favoritesOnly) const;
    std::vector<GameEntry> recentGames(size_t maxItems = 6) const;
    std::vector<GameEntry> favoriteGames() const;

    bool toggleFavorite(const std::string& gameId);
    bool markPlayed(const std::string& gameId);

    // Non-destructive save directory export / import
    static bool exportSaves(const std::string& savesDir, const std::string& destinationDir, size_t& filesCopied);
    static bool importSaves(const std::string& sourceDir, const std::string& savesDir, size_t& filesCopied);

private:
    static std::string makeGameId(const std::string& filePath);
    static std::string cleanTitleFromFilename(const std::string& stem);

    std::string libraryFilePath_;
    std::vector<GameEntry> games_;
};

} // namespace pndx::library
