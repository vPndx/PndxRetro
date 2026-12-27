#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pndx::bios {

/**
 * @brief Standalone C++20 SHA-256 implementation (FIPS 180-4) with zero external dependencies.
 */
class Sha256 {
public:
    static std::string hashBytes(const uint8_t* data, size_t size);
    static std::string hashString(const std::string& input);
    static std::optional<std::string> hashFile(const std::string& filePath);
};

} // namespace pndx::bios
