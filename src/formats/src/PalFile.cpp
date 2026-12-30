#include "sprite/PalFile.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include <algorithm>
#include <cstring>

namespace uni2 {
namespace pal {

namespace {

constexpr uint32_t kPalHeader[4] = { 0x0000ffffu, 1u, 0u, 1u };
constexpr size_t kLegacyHeaderBytes = 4 + 4 + 32 + 32 + 64;
constexpr size_t kInfoBytes = 32 + 32 + 64;
constexpr size_t kTrailerBytes = 8 + kInfoBytes;
constexpr char kTrailerMagic[8] = { 'U', 'N', 'I', '2', 'I', 'M', 'P', 'L' };
constexpr char kEffectMagic[4] = { 'U', 'I', '2', 'E' };
constexpr char kLegacyMagic[4] = { 'U', 'I', 'P', 'L' };

std::string fixedString(const uint8_t* data, size_t size)
{
	size_t length = 0;
	while (length < size && data[length] != 0)
		++length;
	return std::string(reinterpret_cast<const char*>(data), length);
}

void readInfo(const uint8_t* data, PaletteInfo& info)
{
	info.name = fixedString(data, 32);
	info.creator = fixedString(data + 32, 32);
	info.description = fixedString(data + 64, 64);
}

void writeInfo(uint8_t* out, const PaletteInfo& info)
{
	std::memset(out, 0, kInfoBytes);
	std::memcpy(out, info.name.data(), std::min(info.name.size(), size_t{ 31 }));
	std::memcpy(out + 32, info.creator.data(), std::min(info.creator.size(), size_t{ 31 }));
	std::memcpy(out + 64, info.description.data(), std::min(info.description.size(), size_t{ 63 }));
}

size_t paletteStart(const std::vector<uint8_t>& data)
{
	if (data.size() < 4)
		return 0;

	uint32_t count = readU32(data.data());
	if (count > 0 && static_cast<size_t>(count) * kRowBytes + 4 <= data.size())
		return 4;

	if (data.size() < kHeaderBytes)
		return 0;

	count = readU32(data.data() + 12);
	if (count > 0 && static_cast<size_t>(count) * kRowBytes + kHeaderBytes <= data.size())
		return kHeaderBytes;

	return 0;
}

bool parseLegacy(const std::vector<uint8_t>& data, PaletteRow& out, PaletteInfo* info)
{
	if (data.size() < kLegacyHeaderBytes + kRowBytes || std::memcmp(data.data(), kLegacyMagic, 4) != 0)
		return false;

	if (info != nullptr)
		readInfo(data.data() + 8, *info);

	std::memcpy(out.bytes.data(), data.data() + kLegacyHeaderBytes, kRowBytes);
	return true;
}

// Applies an optional legacy (1024-byte) or compact (`UI2E`) effect-colour
// block that follows the main palette row. Effect colours are auxiliary
// palette entries used by UNI2-IM for hit effects and are only reported, not
// merged into the main row.
size_t skipEffectBlock(const std::vector<uint8_t>& data, size_t from, uint32_t rowCount,
	PaletteRow* effectOut, bool& hasEffect)
{
	const size_t afterRow = from;
	if (afterRow >= data.size())
		return afterRow;

	if (rowCount >= 2)
	{
		if (data.size() - afterRow >= kRowBytes)
		{
			if (effectOut != nullptr)
			{
				std::memcpy(effectOut->bytes.data(), data.data() + afterRow, kRowBytes);
				hasEffect = true;
			}
			return afterRow + kRowBytes;
		}
		return afterRow;
	}

	if (data.size() - afterRow < 6 || std::memcmp(data.data() + afterRow, kEffectMagic, 4) != 0)
		return afterRow;

	const uint16_t count = readU16(data.data() + afterRow + 4);
	const size_t recordsBytes = static_cast<size_t>(count) * 4;
	if (afterRow + 6 + recordsBytes > data.size())
		return afterRow;

	if (effectOut != nullptr && count > 0)
	{
		effectOut->bytes = {};
		for (uint16_t i = 0; i < count; ++i)
		{
			const uint8_t* record = data.data() + afterRow + 6 + i * 4;
			const size_t index = static_cast<size_t>(record[0]) * 4;
			effectOut->bytes[index] = record[1];
			effectOut->bytes[index + 1] = record[2];
			effectOut->bytes[index + 2] = record[3];
			effectOut->bytes[index + 3] = 255;
			hasEffect = true;
		}
	}

	return afterRow + 6 + recordsBytes;
}

} // namespace

bool loadStock(const std::vector<uint8_t>& data, PaletteSet& out, std::string* error)
{
	out.rows.clear();

	if (data.size() < kHeaderBytes)
	{
		setError(error, "palette set is smaller than its 16-byte header");
		return false;
	}

	const uint32_t count = readU32(data.data() + 12);
	if (count == 0 || count > kMaxStockRows)
	{
		setError(error, "palette set has an invalid row count (" + std::to_string(count) + ")");
		return false;
	}

	const size_t needed = kHeaderBytes + static_cast<size_t>(count) * kRowBytes;
	if (data.size() < needed)
	{
		setError(error, "palette set is truncated: expected at least " + std::to_string(needed) +
			" bytes, found " + std::to_string(data.size()));
		return false;
	}

	out.rows.resize(count);
	for (uint32_t i = 0; i < count; ++i)
		std::memcpy(out.rows[i].bytes.data(), data.data() + kHeaderBytes + static_cast<size_t>(i) * kRowBytes,
			kRowBytes);

	return true;
}

bool loadStockFile(const std::string& path, PaletteSet& out, std::string* error)
{
	std::vector<uint8_t> data;
	if (!fs::readFile(path, data))
	{
		setError(error, "cannot read stock palette file '" + path + "'");
		return false;
	}

	std::string detail;
	if (!loadStock(data, out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

bool parseFile(const std::vector<uint8_t>& data, PaletteRow& out, PaletteInfo* info, std::string* error)
{
	if (info != nullptr)
		*info = {};

	if (data.size() == kRowBytes)
	{
		std::memcpy(out.bytes.data(), data.data(), kRowBytes);
		return true;
	}

	if (data.size() == kLegacyHeaderBytes + kRowBytes)
		return parseLegacy(data, out, info);

	if (data.size() <= kHeaderBytes)
	{
		setError(error, "palette file is too small (" + std::to_string(data.size()) + " bytes)");
		return false;
	}

	const size_t start = paletteStart(data);
	if (start == 0)
	{
		setError(error, "palette file is neither a raw row, a legacy UIPL container nor a counted palette");
		return false;
	}

	std::memcpy(out.bytes.data(), data.data() + start, kRowBytes);

	const uint32_t rowCount = readU32(data.data() + (start == 4 ? 0 : 12));
	size_t afterRow = start + kRowBytes;
	bool hasEffect = false;
	afterRow = skipEffectBlock(data, afterRow, rowCount, nullptr, hasEffect);

	if (info != nullptr && data.size() >= afterRow + kTrailerBytes &&
		std::memcmp(data.data() + afterRow, kTrailerMagic, 8) == 0)
	{
		readInfo(data.data() + afterRow + 8, *info);
	}

	return true;
}

bool loadFile(const std::string& path, PaletteRow& out, PaletteInfo* info, std::string* error)
{
	std::vector<uint8_t> data;
	if (!fs::readFile(path, data))
	{
		setError(error, "cannot read palette file '" + path + "'");
		return false;
	}

	std::string detail;
	if (!parseFile(data, out, info, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}

	if (info != nullptr && info->name.empty())
		info->name = fs::stem(path);

	return true;
}

std::vector<uint8_t> serializeFile(const PaletteRow& row, const PaletteInfo& info)
{
	std::vector<uint8_t> out;
	out.reserve(kHeaderBytes + kRowBytes + kTrailerBytes);

	for (uint32_t word : kPalHeader)
		appendU32(out, word);
	out.insert(out.end(), row.bytes.begin(), row.bytes.end());

	std::vector<uint8_t> trailer(kTrailerBytes, 0);
	std::memcpy(trailer.data(), kTrailerMagic, 8);
	writeInfo(trailer.data() + 8, info);
	out.insert(out.end(), trailer.begin(), trailer.end());
	return out;
}

} // namespace pal
} // namespace uni2
