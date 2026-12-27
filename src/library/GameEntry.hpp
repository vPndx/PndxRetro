#pragma once

#include <cstdint>
#include <string>

namespace pndx::library {

struct GameEntry {
    std::string id;
    std::string title;
    std::string filePath;
    std::string systemId;
    std::string extension;
    uint64_t sizeBytes = 0;
    bool favorite = false;
    int playCount = 0;
    int64_t lastPlayedEpoch = 0;
    std::string coverPath;
};

} // namespace pndx::library
