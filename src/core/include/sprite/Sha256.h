#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// Returns the lowercase hexadecimal SHA-256 digest of the data.
std::string sha256Hex(const uint8_t* data, size_t size);
std::string sha256Hex(const std::vector<uint8_t>& data);
std::string sha256Hex(const std::string& text);
std::string sha256FileHex(const std::string& path, std::string* error = nullptr);

} // namespace uni2
