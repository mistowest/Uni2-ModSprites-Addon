#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {
namespace fs {

bool readFile(const std::string& path, std::vector<uint8_t>& out, std::string* error = nullptr);
bool writeFile(const std::string& path, const uint8_t* data, size_t size, std::string* error = nullptr);
bool writeFile(const std::string& path, const std::vector<uint8_t>& data, std::string* error = nullptr);
bool writeFile(const std::string& path, const std::string& text, std::string* error = nullptr);

bool exists(const std::string& path);
bool isDirectory(const std::string& path);
bool createDirectories(const std::string& path, std::string* error = nullptr);
bool removeFile(const std::string& path, std::string* error = nullptr);
bool removeDirectoryRecursive(const std::string& path, std::string* error = nullptr);
bool copyFile(const std::string& from, const std::string& to, std::string* error = nullptr);
bool copyDirectory(const std::string& from, const std::string& to, std::string* error = nullptr);
uint64_t fileSize(const std::string& path);
std::string absolute(const std::string& path);
std::string currentDirectory();

// Lists regular files directly inside a directory (names only, sorted).
bool listDirectory(const std::string& path, std::vector<std::string>& names, std::string* error = nullptr);
// Lists subdirectory names directly inside a directory (names only, sorted).
bool listSubdirectories(const std::string& path, std::vector<std::string>& names, std::string* error = nullptr);

std::string join(const std::string& left, const std::string& right);
std::string join(const std::string& a, const std::string& b, const std::string& c);
std::string parent(const std::string& path);
std::string fileName(const std::string& path);
std::string stem(const std::string& path);
std::string extension(const std::string& path);
std::string withBackslashes(const std::string& path);
std::string withForwardSlashes(const std::string& path);
std::string trimTrailingSeparators(const std::string& path);

} // namespace fs
} // namespace uni2
