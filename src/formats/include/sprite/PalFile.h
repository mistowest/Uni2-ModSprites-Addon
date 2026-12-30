#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// 256 BGRA-independent RGBA entries (bytes are R, G, B, A in the files we
// inspected; alpha is always 255 in the stock palette).
struct PaletteRow
{
	std::array<uint8_t, 1024> bytes = {};

	uint8_t channel(int index, int component) const
	{
		return bytes[static_cast<size_t>(index) * 4 + static_cast<size_t>(component)];
	}
	uint8_t red(int index) const { return channel(index, 0); }
	uint8_t green(int index) const { return channel(index, 1); }
	uint8_t blue(int index) const { return channel(index, 2); }
	uint8_t alpha(int index) const { return channel(index, 3); }
};

struct PaletteInfo
{
	std::string name;
	std::string creator;
	std::string description;
};

// Stock character palette (`data/chrNNN/chrNNN.pal`): 16-byte header, count at
// offset 12, then `count` rows of 1024 bytes.
struct PaletteSet
{
	std::vector<PaletteRow> rows;

	size_t count() const { return rows.size(); }
};

namespace pal {

constexpr size_t kRowBytes = 1024;
constexpr size_t kHeaderBytes = 16;
constexpr uint32_t kMaxStockRows = 4096;

bool loadStock(const std::vector<uint8_t>& data, PaletteSet& out, std::string* error = nullptr);
bool loadStockFile(const std::string& path, PaletteSet& out, std::string* error = nullptr);

// UNI2-IM custom palette file (`.pal` in Palettes/<character>/): raw 1024-byte
// row, legacy `UIPL` container, or counted container with optional `UI2E`
// effect block and `UNI2IMPL` trailer.
bool parseFile(const std::vector<uint8_t>& data, PaletteRow& out, PaletteInfo* info = nullptr,
	std::string* error = nullptr);
bool loadFile(const std::string& path, PaletteRow& out, PaletteInfo* info = nullptr,
	std::string* error = nullptr);

// Writes a single-palette UNI2-IM file (no effect colours).
std::vector<uint8_t> serializeFile(const PaletteRow& row, const PaletteInfo& info);

} // namespace pal
} // namespace uni2
