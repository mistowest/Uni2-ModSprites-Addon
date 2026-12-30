#include "sprite/Bundle.h"

#include "sprite/Catalog.h"
#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Json.h"
#include "sprite/JsonRead.h"
#include "sprite/PalFile.h"
#include "sprite/Sha256.h"
#include "sprite/Version.h"

#include "lodepng.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <system_error>

namespace uni2 {

namespace {

constexpr size_t kMaxBundleEntries = 10000;
constexpr size_t kMaxBundleEntryBytes = 128ull * 1024ull * 1024ull;
constexpr uint64_t kMaxBundleTotalBytes = 512ull * 1024ull * 1024ull;
constexpr uint64_t kMaxBundleArchiveBytes = 256ull * 1024ull * 1024ull;
constexpr size_t kMaxManifestBytes = 8ull * 1024ull * 1024ull;

struct ArchiveEntry
{
	std::string name;
	std::vector<uint8_t> data;
};

std::string lowerCopy(std::string value)
{
	std::transform(value.begin(), value.end(), value.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return value;
}

bool endsWith(const std::string& value, const std::string& suffix)
{
	return value.size() >= suffix.size() &&
		value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isReservedDeviceName(const std::string& value)
{
	std::string base = value;
	const size_t dot = base.find('.');
	if (dot != std::string::npos)
		base.resize(dot);
	base = lowerCopy(base);
	while (!base.empty() && base.back() == ' ')
		base.pop_back();
	static const char* const kReserved[] = { "con", "prn", "aux", "nul",
		"com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
		"lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
	for (const char* r : kReserved)
		if (base == r)
			return true;
	return false;
}

bool isSafeEntryPath(const std::string& path, std::string* reason = nullptr)
{
	if (path.empty() || path.size() > 240)
	{
		if (reason != nullptr)
			*reason = "empty or too long path";
		return false;
	}
	if (path.front() == '/' || path.front() == '\\' || path.back() == '/' ||
		path.find('\\') != std::string::npos || path.find(':') != std::string::npos)
	{
		if (reason != nullptr)
			*reason = "absolute, backslash or colon path";
		return false;
	}
	size_t start = 0;
	while (start <= path.size())
	{
		const size_t slash = path.find('/', start);
		const std::string segment = slash == std::string::npos ? path.substr(start)
			: path.substr(start, slash - start);
		if (segment.empty() || segment == "." || segment == ".." || segment.front() == '.' ||
			segment.back() == ' ' || segment.back() == '.')
		{
			if (reason != nullptr)
				*reason = "unsafe path segment";
			return false;
		}
		for (unsigned char c : segment)
		{
			const bool allowed = std::isalnum(c) || c == '.' || c == '_' || c == '-';
			if (!allowed)
			{
				if (reason != nullptr)
					*reason = "unsupported character in path";
				return false;
			}
		}
		if (isReservedDeviceName(segment))
		{
			if (reason != nullptr)
				*reason = "reserved device name in path";
			return false;
		}
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	return true;
}

bool isLowerHexSha(const std::string& value)
{
	if (value.size() != 64)
		return false;
	for (char c : value)
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
			return false;
	return true;
}

std::string spriteFileName(int id)
{
	char buffer[32] = {};
	std::snprintf(buffer, sizeof(buffer), "sprites/%04d.png", id);
	return buffer;
}

// ------------------------------------------------------------------- binary
void appendU16Le(std::vector<uint8_t>& out, uint16_t value)
{
	out.push_back(static_cast<uint8_t>(value & 0xffu));
	out.push_back(static_cast<uint8_t>((value >> 8) & 0xffu));
}

void appendU32Le(std::vector<uint8_t>& out, uint32_t value)
{
	out.push_back(static_cast<uint8_t>(value & 0xffu));
	out.push_back(static_cast<uint8_t>((value >> 8) & 0xffu));
	out.push_back(static_cast<uint8_t>((value >> 16) & 0xffu));
	out.push_back(static_cast<uint8_t>((value >> 24) & 0xffu));
}

uint16_t readU16Le(const uint8_t* p)
{
	return static_cast<uint16_t>(static_cast<uint16_t>(p[0]) |
		(static_cast<uint16_t>(p[1]) << 8));
}

uint32_t readU32Le(const uint8_t* p)
{
	return static_cast<uint32_t>(p[0]) |
		(static_cast<uint32_t>(p[1]) << 8) |
		(static_cast<uint32_t>(p[2]) << 16) |
		(static_cast<uint32_t>(p[3]) << 24);
}

// Bounded raw DEFLATE decoder (RFC 1951). lodepng's inflate has no output cap
// and reports no consumed byte count, so archive payloads use this independent
// decoder with an explicit size limit to reject decompression bombs.
class BitReader
{
public:
	BitReader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

	bool bits(unsigned count, uint32_t& value)
	{
		while (m_bitCount < count && m_bytePos < m_size)
		{
			m_bitBuffer |= static_cast<uint64_t>(m_data[m_bytePos++]) << m_bitCount;
			m_bitCount += 8;
		}
		if (m_bitCount < count)
			return false;
		const uint64_t mask = count == 0 ? 0 : ((uint64_t(1) << count) - 1);
		value = static_cast<uint32_t>(m_bitBuffer & mask);
		m_bitBuffer >>= count;
		m_bitCount -= count;
		return true;
	}

	bool alignToByte()
	{
		const uint64_t consumedBits = static_cast<uint64_t>(m_bytePos) * 8u - m_bitCount;
		const unsigned discard = static_cast<unsigned>((8u - (consumedBits & 7u)) & 7u);
		if (discard > m_bitCount)
			return false;
		m_bitBuffer >>= discard;
		m_bitCount -= discard;
		return true;
	}

	bool byte(uint8_t& value)
	{
		if (m_bitCount >= 8)
		{
			value = static_cast<uint8_t>(m_bitBuffer & 0xffu);
			m_bitBuffer >>= 8;
			m_bitCount -= 8;
			return true;
		}
		if (m_bytePos >= m_size)
			return false;
		value = m_data[m_bytePos++];
		return true;
	}

	size_t consumedBytes() const
	{
		const uint64_t consumedBits = static_cast<uint64_t>(m_bytePos) * 8u - m_bitCount;
		return static_cast<size_t>((consumedBits + 7u) / 8u);
	}

private:
	const uint8_t* m_data = nullptr;
	size_t m_size = 0;
	size_t m_bytePos = 0;
	uint64_t m_bitBuffer = 0;
	unsigned m_bitCount = 0;
};

struct HuffmanTable
{
	int count[16] = {};
	int symbol[320] = {};
};

bool buildHuffman(const int* lengths, int count, HuffmanTable& table)
{
	std::memset(table.count, 0, sizeof(table.count));
	std::memset(table.symbol, 0, sizeof(table.symbol));
	for (int i = 0; i < count; ++i)
	{
		if (lengths[i] < 0 || lengths[i] > 15)
			return false;
		++table.count[lengths[i]];
	}
	table.count[0] = 0;
	int left = 1;
	for (int len = 1; len <= 15; ++len)
	{
		left <<= 1;
		left -= table.count[len];
		if (left < 0)
			return false;
	}
	int offsets[16] = {};
	for (int len = 1; len < 15; ++len)
		offsets[len + 1] = offsets[len] + table.count[len];
	for (int sym = 0; sym < count; ++sym)
	{
		if (lengths[sym] != 0)
			table.symbol[offsets[lengths[sym]]++] = sym;
	}
	return true;
}

bool decodeHuffman(BitReader& reader, const HuffmanTable& table, int& symbol)
{
	int code = 0;
	int first = 0;
	int index = 0;
	for (int len = 1; len <= 15; ++len)
	{
		uint32_t bit = 0;
		if (!reader.bits(1, bit))
			return false;
		code |= static_cast<int>(bit);
		const int count = table.count[len];
		if (code - count < first)
		{
			symbol = table.symbol[index + (code - first)];
			return true;
		}
		index += count;
		first += count;
		first <<= 1;
		code <<= 1;
	}
	return false;
}

bool inflateBounded(const uint8_t* input, size_t inputSize, std::vector<uint8_t>& out,
	size_t maxOutput, std::string* error, size_t* consumedBytes = nullptr)
{
	out.clear();
	if (input == nullptr && inputSize != 0)
	{
		setError(error, "invalid deflate input");
		return false;
	}
	auto fail = [&](const std::string& message) {
		setError(error, message);
		return false;
	};
	BitReader reader(input, inputSize);
	bool finalBlock = false;
	while (!finalBlock)
	{
		uint32_t finalBit = 0;
		uint32_t blockType = 0;
		if (!reader.bits(1, finalBit) || !reader.bits(2, blockType))
			return fail("deflate stream is truncated");
		finalBlock = finalBit != 0;
		if (blockType == 0)
		{
			if (!reader.alignToByte())
				return fail("deflate stored block alignment failed");
			uint8_t lenBytes[4] = {};
			for (uint8_t& byte : lenBytes)
				if (!reader.byte(byte))
					return fail("deflate stored block header is truncated");
			const uint16_t length = static_cast<uint16_t>(readU16Le(lenBytes));
			const uint16_t complement = static_cast<uint16_t>(readU16Le(lenBytes + 2));
			if ((length ^ 0xffffu) != complement)
				return fail("deflate stored block length check failed");
			if (out.size() + length > maxOutput)
				return fail("deflate output exceeds the allowed size limit");
			for (uint16_t i = 0; i < length; ++i)
			{
				uint8_t value = 0;
				if (!reader.byte(value))
					return fail("deflate stored block data is truncated");
				out.push_back(value);
			}
			continue;
		}
		if (blockType == 3)
			return fail("deflate stream uses an invalid block type");
		HuffmanTable literalTable;
		HuffmanTable distanceTable;
		if (blockType == 1)
		{
			int literalLengths[288] = {};
			for (int i = 0; i <= 143; ++i)
				literalLengths[i] = 8;
			for (int i = 144; i <= 255; ++i)
				literalLengths[i] = 9;
			for (int i = 256; i <= 279; ++i)
				literalLengths[i] = 7;
			for (int i = 280; i <= 287; ++i)
				literalLengths[i] = 8;
			int distanceLengths[32] = {};
			for (int i = 0; i < 32; ++i)
				distanceLengths[i] = 5;
			if (!buildHuffman(literalLengths, 288, literalTable) ||
				!buildHuffman(distanceLengths, 32, distanceTable))
				return fail("deflate fixed Huffman table is invalid");
		}
		else
		{
			uint32_t hlit = 0;
			uint32_t hdist = 0;
			uint32_t hclen = 0;
			if (!reader.bits(5, hlit) || !reader.bits(5, hdist) || !reader.bits(4, hclen))
				return fail("deflate dynamic header is truncated");
			const int literalCount = static_cast<int>(hlit) + 257;
			const int distanceCount = static_cast<int>(hdist) + 1;
			const int codeCount = static_cast<int>(hclen) + 4;
			if (literalCount > 286 || distanceCount > 30)
				return fail("deflate dynamic header declares too many codes");
			static const int kOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
			int codeLengths[19] = {};
			for (int i = 0; i < codeCount; ++i)
			{
				uint32_t value = 0;
				if (!reader.bits(3, value))
					return fail("deflate code length table is truncated");
				codeLengths[kOrder[i]] = static_cast<int>(value);
			}
			HuffmanTable codeTable;
			if (!buildHuffman(codeLengths, 19, codeTable))
				return fail("deflate code length table is invalid");
			int lengths[320] = {};
			const int total = literalCount + distanceCount;
			int index = 0;
			while (index < total)
			{
				int symbol = 0;
				if (!decodeHuffman(reader, codeTable, symbol))
					return fail("deflate code length is invalid");
				if (symbol < 16)
				{
					lengths[index++] = symbol;
				}
				else if (symbol == 16)
				{
					if (index == 0)
						return fail("deflate code length repeat has no previous value");
					uint32_t extra = 0;
					if (!reader.bits(2, extra))
						return fail("deflate code length repeat is truncated");
					const int repeat = 3 + static_cast<int>(extra);
					if (index + repeat > total)
						return fail("deflate code length repeat overflows the table");
					const int previous = lengths[index - 1];
					for (int i = 0; i < repeat; ++i)
						lengths[index++] = previous;
				}
				else if (symbol == 17 || symbol == 18)
				{
					uint32_t extra = 0;
					const unsigned extraBits = symbol == 17 ? 3 : 7;
					if (!reader.bits(extraBits, extra))
						return fail("deflate zero repeat is truncated");
					const int repeat = (symbol == 17 ? 3 : 11) + static_cast<int>(extra);
					if (index + repeat > total)
						return fail("deflate zero repeat overflows the table");
					for (int i = 0; i < repeat; ++i)
						lengths[index++] = 0;
				}
				else
				{
					return fail("deflate code length symbol is invalid");
				}
			}
			if (lengths[256] == 0)
				return fail("deflate dynamic table has no end-of-block code");
			if (!buildHuffman(lengths, literalCount, literalTable) ||
				!buildHuffman(lengths + literalCount, distanceCount, distanceTable))
				return fail("deflate dynamic Huffman table is invalid");
		}
		static const int kLengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
			35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
		static const int kLengthExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
			3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
		static const int kDistanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
			193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
		static const int kDistanceExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
			7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
		for (;;)
		{
			int symbol = 0;
			if (!decodeHuffman(reader, literalTable, symbol))
				return fail("deflate literal code is invalid");
			if (symbol < 256)
			{
				if (out.size() >= maxOutput)
					return fail("deflate output exceeds the allowed size limit");
				out.push_back(static_cast<uint8_t>(symbol));
				continue;
			}
			if (symbol == 256)
				break;
			if (symbol > 285)
				return fail("deflate length code is invalid");
			const int lengthIndex = symbol - 257;
			int length = kLengthBase[lengthIndex];
			if (kLengthExtra[lengthIndex] > 0)
			{
				uint32_t extra = 0;
				if (!reader.bits(static_cast<unsigned>(kLengthExtra[lengthIndex]), extra))
					return fail("deflate length extra bits are truncated");
				length += static_cast<int>(extra);
			}
			int distanceSymbol = 0;
			if (!decodeHuffman(reader, distanceTable, distanceSymbol))
				return fail("deflate distance code is invalid");
			if (distanceSymbol < 0 || distanceSymbol >= 30)
				return fail("deflate distance symbol is invalid");
			int distance = kDistanceBase[distanceSymbol];
			if (kDistanceExtra[distanceSymbol] > 0)
			{
				uint32_t extra = 0;
				if (!reader.bits(static_cast<unsigned>(kDistanceExtra[distanceSymbol]), extra))
					return fail("deflate distance extra bits are truncated");
				distance += static_cast<int>(extra);
			}
			if (distance <= 0 || static_cast<size_t>(distance) > out.size())
				return fail("deflate distance exceeds the output produced so far");
			if (out.size() + static_cast<size_t>(length) > maxOutput)
				return fail("deflate output exceeds the allowed size limit");
			const size_t start = out.size();
			out.resize(start + static_cast<size_t>(length));
			for (int i = 0; i < length; ++i)
				out[start + static_cast<size_t>(i)] = out[start - static_cast<size_t>(distance) + static_cast<size_t>(i)];
		}
	}
	if (consumedBytes != nullptr)
		*consumedBytes = reader.consumedBytes();
	return true;
}

// --------------------------------------------------------------------- ZIP

bool readZip(const std::vector<uint8_t>& bytes, std::vector<ArchiveEntry>& entries, std::string* error)
{
	const size_t size = bytes.size();
	if (size < 22)
	{
		setError(error, "zip archive is truncated");
		return false;
	}
	const size_t searchStart = size > 65557 ? size - 65557 : 0;
	size_t eocd = std::string::npos;
	for (size_t pos = size - 22; ; --pos)
	{
		if (readU32Le(bytes.data() + pos) == 0x06054b50u)
		{
			const uint16_t commentLen = readU16Le(bytes.data() + pos + 20);
			if (pos + 22 + commentLen == size)
			{
				eocd = pos;
				break;
			}
		}
		if (pos == searchStart)
			break;
	}
	if (eocd == std::string::npos)
	{
		setError(error, "zip archive has no end-of-central-directory record");
		return false;
	}
	const uint16_t diskNumber = readU16Le(bytes.data() + eocd + 4);
	const uint16_t cdDisk = readU16Le(bytes.data() + eocd + 6);
	const uint16_t entriesDisk = readU16Le(bytes.data() + eocd + 8);
	const uint16_t entriesTotal = readU16Le(bytes.data() + eocd + 10);
	const uint32_t cdSize = readU32Le(bytes.data() + eocd + 12);
	const uint32_t cdOffset = readU32Le(bytes.data() + eocd + 16);
	if (diskNumber != 0 || cdDisk != 0 || entriesDisk != entriesTotal)
	{
		setError(error, "multi-disk zip archives are not supported");
		return false;
	}
	if (entriesTotal == 0xffffu || cdSize == 0xffffffffu || cdOffset == 0xffffffffu)
	{
		setError(error, "ZIP64 archives are not supported");
		return false;
	}
	if (entriesTotal > kMaxBundleEntries)
	{
		setError(error, "zip archive has too many entries");
		return false;
	}
	if (static_cast<uint64_t>(cdOffset) + cdSize > eocd)
	{
		setError(error, "zip central directory is out of bounds");
		return false;
	}
	std::set<std::string> seenLower;
	size_t pos = cdOffset;
	const size_t cdEnd = static_cast<size_t>(cdOffset) + cdSize;
	uint64_t totalUncompressed = 0;
	for (unsigned i = 0; i < entriesTotal; ++i)
	{
		if (pos + 46 > cdEnd || readU32Le(bytes.data() + pos) != 0x02014b50u)
		{
			setError(error, "zip central directory entry is malformed");
			return false;
		}
		const uint16_t versionMadeBy = readU16Le(bytes.data() + pos + 4);
		const uint16_t flags = readU16Le(bytes.data() + pos + 8);
		const uint16_t method = readU16Le(bytes.data() + pos + 10);
		const uint32_t crc = readU32Le(bytes.data() + pos + 16);
		const uint32_t compSize = readU32Le(bytes.data() + pos + 20);
		const uint32_t uncompSize = readU32Le(bytes.data() + pos + 24);
		const uint16_t nameLen = readU16Le(bytes.data() + pos + 28);
		const uint16_t extraLen = readU16Le(bytes.data() + pos + 30);
		const uint16_t commentLen = readU16Le(bytes.data() + pos + 32);
		const uint16_t diskStart = readU16Le(bytes.data() + pos + 34);
		const uint32_t externalAttr = readU32Le(bytes.data() + pos + 38);
		const uint32_t localOffset = readU32Le(bytes.data() + pos + 42);
		if (pos + 46 + nameLen + extraLen + commentLen > cdEnd)
		{
			setError(error, "zip central directory entry is truncated");
			return false;
		}
		if ((flags & 0x0001u) != 0 || (flags & 0x0040u) != 0 || (flags & 0x2000u) != 0)
		{
			setError(error, "encrypted zip entries are not supported");
			return false;
		}
		if (method != 0 && method != 8)
		{
			setError(error, "zip entry uses an unsupported compression method (" + std::to_string(method) + ")");
			return false;
		}
		if (compSize == 0xffffffffu || uncompSize == 0xffffffffu || localOffset == 0xffffffffu)
		{
			setError(error, "ZIP64 entries are not supported");
			return false;
		}
		if (diskStart != 0)
		{
			setError(error, "multi-disk zip entries are not supported");
			return false;
		}
		if ((versionMadeBy >> 8) == 3 && (externalAttr >> 16) != 0)
		{
			const uint32_t mode = externalAttr >> 16;
			const uint32_t type = mode & 0xf000u;
			if (type == 0xa000u)
			{
				setError(error, "zip symlink entries are not allowed");
				return false;
			}
			if (type != 0 && type != 0x8000u && type != 0x4000u)
			{
				setError(error, "zip entry is not a regular file");
				return false;
			}
		}
		std::string name(reinterpret_cast<const char*>(bytes.data() + pos + 46), nameLen);
		pos += 46 + nameLen + extraLen + commentLen;
		const bool isDirectory = !name.empty() && name.back() == '/';
		if (isDirectory)
		{
			std::string trimmed = name.substr(0, name.size() - 1);
			std::string reason;
			if (!isSafeEntryPath(trimmed, &reason))
			{
				setError(error, "zip directory entry '" + name + "' rejected: " + reason);
				return false;
			}
			if (compSize != 0 || uncompSize != 0)
			{
				setError(error, "zip directory entry '" + name + "' carries data");
				return false;
			}
			continue;
		}
		std::string reason;
		if (!isSafeEntryPath(name, &reason))
		{
			setError(error, "zip entry '" + name + "' rejected: " + reason);
			return false;
		}
		if (!seenLower.insert(lowerCopy(name)).second)
		{
			setError(error, "zip archive contains duplicate entry '" + name + "'");
			return false;
		}
		if (static_cast<uint64_t>(uncompSize) > kMaxBundleEntryBytes)
		{
			setError(error, "zip entry '" + name + "' declares a size above the allowed limit");
			return false;
		}
		if (totalUncompressed + uncompSize > kMaxBundleTotalBytes)
		{
			setError(error, "zip archive uncompressed size exceeds the allowed limit");
			return false;
		}
		if (static_cast<uint64_t>(localOffset) + 30 > size)
		{
			setError(error, "zip local header is out of bounds");
			return false;
		}
		const uint8_t* local = bytes.data() + localOffset;
		if (readU32Le(local) != 0x04034b50u)
		{
			setError(error, "zip local header signature is invalid");
			return false;
		}
		const uint16_t localFlags = readU16Le(local + 6);
		const uint16_t localMethod = readU16Le(local + 8);
		const uint16_t localNameLen = readU16Le(local + 26);
		const uint16_t localExtraLen = readU16Le(local + 28);
		if ((localFlags & 0x0001u) != 0 || localMethod != method)
		{
			setError(error, "zip local header does not match its central entry");
			return false;
		}
		if (static_cast<uint64_t>(localOffset) + 30 + localNameLen + localExtraLen > size)
		{
			setError(error, "zip local header is truncated");
			return false;
		}
		const std::string localName(reinterpret_cast<const char*>(local + 30), localNameLen);
		if (localName != name)
		{
			setError(error, "zip local entry name does not match the central directory");
			return false;
		}
		const uint64_t dataStart = static_cast<uint64_t>(localOffset) + 30 + localNameLen + localExtraLen;
		if (dataStart + compSize > size)
		{
			setError(error, "zip compressed data is truncated");
			return false;
		}
		std::vector<uint8_t> outBytes;
		if (method == 0)
		{
			if (compSize != uncompSize)
			{
				setError(error, "stored zip entry has inconsistent sizes");
				return false;
			}
			outBytes.assign(bytes.begin() + static_cast<std::ptrdiff_t>(dataStart),
				bytes.begin() + static_cast<std::ptrdiff_t>(dataStart + compSize));
		}
		else
		{
			size_t consumed = 0;
			if (!inflateBounded(bytes.data() + dataStart, compSize, outBytes, kMaxBundleEntryBytes, error,
				&consumed))
			{
				setError(error, "zip entry '" + name + "': " + (error != nullptr ? *error : std::string("inflate failed")));
				return false;
			}
			if (consumed != compSize)
			{
				setError(error, "zip entry '" + name + "' has trailing bytes in its compressed stream");
				return false;
			}
			if (outBytes.size() != uncompSize)
			{
				setError(error, "zip entry '" + name + "' uncompressed size does not match the header");
				return false;
			}
		}
		const uint32_t actualCrc = static_cast<uint32_t>(lodepng_crc32(outBytes.data(), outBytes.size()));
		if (actualCrc != crc)
		{
			setError(error, "zip entry '" + name + "' CRC-32 mismatch");
			return false;
		}
		totalUncompressed += outBytes.size();
		entries.push_back(ArchiveEntry{ name, std::move(outBytes) });
	}
	if (pos != cdEnd)
	{
		setError(error, "zip central directory has trailing bytes");
		return false;
	}
	return true;
}

void addZipEntryBytes(std::vector<uint8_t>& out, std::vector<uint8_t>& central,
	const std::string& name, const std::vector<uint8_t>& data, bool compress, uint32_t& localOffsetOut)
{
	localOffsetOut = static_cast<uint32_t>(out.size());
	if (localOffsetOut != out.size())
		throw std::runtime_error("zip output exceeds 4 GiB");
	const uint32_t crc = static_cast<uint32_t>(lodepng_crc32(data.data(), data.size()));
	uint16_t method = 0;
	std::vector<uint8_t> payload;
	if (compress && !data.empty())
	{
		unsigned char* compressed = nullptr;
		size_t compressedSize = 0;
		const unsigned error = lodepng_deflate(&compressed, &compressedSize, data.data(), data.size(),
			&lodepng_default_compress_settings);
		if (error == 0 && compressed != nullptr && compressedSize < data.size())
		{
			method = 8;
			payload.assign(compressed, compressed + compressedSize);
		}
		if (compressed != nullptr)
			std::free(compressed);
	}
	if (method == 0)
		payload = data;
	const uint16_t flags = 0;
	const uint16_t versionNeeded = 20;
	const uint16_t modTime = 0;
	const uint16_t modDate = 0x0021;
	const uint16_t nameLen = static_cast<uint16_t>(name.size());
	const uint32_t compSize = static_cast<uint32_t>(payload.size());
	const uint32_t uncompSize = static_cast<uint32_t>(data.size());
	appendU32Le(out, 0x04034b50u);
	appendU16Le(out, versionNeeded);
	appendU16Le(out, flags);
	appendU16Le(out, method);
	appendU16Le(out, modTime);
	appendU16Le(out, modDate);
	appendU32Le(out, crc);
	appendU32Le(out, compSize);
	appendU32Le(out, uncompSize);
	appendU16Le(out, nameLen);
	appendU16Le(out, 0);
	out.insert(out.end(), name.begin(), name.end());
	out.insert(out.end(), payload.begin(), payload.end());

	appendU32Le(central, 0x02014b50u);
	appendU16Le(central, static_cast<uint16_t>((3u << 8) | 20u));
	appendU16Le(central, versionNeeded);
	appendU16Le(central, flags);
	appendU16Le(central, method);
	appendU16Le(central, modTime);
	appendU16Le(central, modDate);
	appendU32Le(central, crc);
	appendU32Le(central, compSize);
	appendU32Le(central, uncompSize);
	appendU16Le(central, nameLen);
	appendU16Le(central, 0);
	appendU16Le(central, 0);
	appendU16Le(central, 0);
	appendU16Le(central, 0);
	appendU32Le(central, 0100644u << 16);
	appendU32Le(central, localOffsetOut);
	central.insert(central.end(), name.begin(), name.end());
}

bool writeZip(const std::vector<ArchiveEntry>& entries, std::vector<uint8_t>& out, std::string* error)
{
	if (entries.size() > 0xfffeu)
	{
		setError(error, "too many entries for a non-ZIP64 archive");
		return false;
	}
	try
	{
		std::vector<uint8_t> central;
		for (const ArchiveEntry& entry : entries)
		{
			uint32_t offset = 0;
			addZipEntryBytes(out, central, entry.name, entry.data, true, offset);
		}
		const uint32_t cdOffset = static_cast<uint32_t>(out.size());
		out.insert(out.end(), central.begin(), central.end());
		const uint32_t cdSize = static_cast<uint32_t>(central.size());
		appendU32Le(out, 0x06054b50u);
		appendU16Le(out, 0);
		appendU16Le(out, 0);
		appendU16Le(out, static_cast<uint16_t>(entries.size()));
		appendU16Le(out, static_cast<uint16_t>(entries.size()));
		appendU32Le(out, cdSize);
		appendU32Le(out, cdOffset);
		appendU16Le(out, 0);
	}
	catch (const std::exception& exc)
	{
		setError(error, std::string("cannot build zip archive: ") + exc.what());
		return false;
	}
	return true;
}

// --------------------------------------------------------------------- TAR
bool writeTarHeader(std::vector<uint8_t>& out, const std::string& name, uint64_t size, char typeflag,
	std::string* error)
{
	if (name.size() > 100)
	{
		setError(error, "tar entry name is too long: " + name);
		return false;
	}
	std::vector<uint8_t> header(512, 0);
	std::memcpy(header.data(), name.data(), name.size());
	auto putOctal = [&](size_t offset, size_t width, uint64_t value) {
		char buffer[32] = {};
		std::snprintf(buffer, sizeof(buffer), "%0*llo", static_cast<int>(width - 1),
			static_cast<unsigned long long>(value));
		std::memcpy(header.data() + offset, buffer, width - 1);
		header[offset + width - 1] = 0;
	};
	putOctal(100, 8, 0644);
	putOctal(108, 8, 0);
	putOctal(116, 8, 0);
	putOctal(124, 12, size);
	putOctal(136, 12, 0);
	header[156] = static_cast<uint8_t>(typeflag);
	std::memcpy(header.data() + 257, "ustar", 5);
	header[262] = 0;
	header[263] = '0';
	header[264] = '0';
	for (size_t i = 148; i < 156; ++i)
		header[i] = ' ';
	unsigned sum = 0;
	for (uint8_t byte : header)
		sum += byte;
	char checksum[16] = {};
	std::snprintf(checksum, sizeof(checksum), "%06o", sum);
	std::memcpy(header.data() + 148, checksum, 6);
	header[154] = 0;
	header[155] = ' ';
	out.insert(out.end(), header.begin(), header.end());
	return true;
}

bool writeTar(const std::vector<ArchiveEntry>& entries, std::vector<uint8_t>& out, std::string* error)
{
	for (const ArchiveEntry& entry : entries)
	{
		if (!writeTarHeader(out, entry.name, entry.data.size(), '0', error))
			return false;
		out.insert(out.end(), entry.data.begin(), entry.data.end());
		const size_t padding = (512 - (entry.data.size() % 512)) % 512;
		out.insert(out.end(), padding, 0);
	}
	out.insert(out.end(), 1024, 0);
	return true;
}

bool parseOctal(const uint8_t* field, size_t size, uint64_t& value)
{
	size_t start = 0;
	while (start < size && (field[start] == ' ' || field[start] == '\0'))
		++start;
	if (start == size)
	{
		value = 0;
		return true;
	}
	uint64_t result = 0;
	bool any = false;
	for (size_t i = start; i < size; ++i)
	{
		const uint8_t c = field[i];
		if (c == '\0' || c == ' ')
			break;
		if (c < '0' || c > '7')
			return false;
		if (result > (UINT64_MAX >> 3))
			return false;
		result = (result << 3) | static_cast<uint64_t>(c - '0');
		any = true;
	}
	value = result;
	return any || start == size;
}

bool readTar(const std::vector<uint8_t>& bytes, std::vector<ArchiveEntry>& entries, std::string* error)
{
	size_t pos = 0;
	std::set<std::string> seenLower;
	uint64_t total = 0;
	while (pos + 512 <= bytes.size())
	{
		const uint8_t* header = bytes.data() + pos;
		bool allZero = true;
		for (size_t i = 0; i < 512; ++i)
		{
			if (header[i] != 0)
			{
				allZero = false;
				break;
			}
		}
		if (allZero)
			break;
		uint64_t storedChecksum = 0;
		if (!parseOctal(header + 148, 8, storedChecksum))
		{
			setError(error, "tar header checksum field is invalid");
			return false;
		}
		unsigned computed = 0;
		for (size_t i = 0; i < 512; ++i)
			computed += (i >= 148 && i < 156) ? static_cast<unsigned>(' ') : header[i];
		if (computed != storedChecksum)
		{
			setError(error, "tar header checksum mismatch");
			return false;
		}
		std::string name;
		for (size_t i = 0; i < 100 && header[i] != 0; ++i)
			name.push_back(static_cast<char>(header[i]));
		const bool ustar = std::memcmp(header + 257, "ustar", 5) == 0;
		if (ustar)
		{
			std::string prefix;
			for (size_t i = 0; i < 155 && header[345 + i] != 0; ++i)
				prefix.push_back(static_cast<char>(header[345 + i]));
			if (!prefix.empty())
				name = prefix + "/" + name;
		}
		uint64_t size = 0;
		if (!parseOctal(header + 124, 12, size))
		{
			setError(error, "tar entry '" + name + "' size field is invalid");
			return false;
		}
		const char typeflag = static_cast<char>(header[156]);
		if (typeflag == '5')
		{
			std::string reason;
			if (!isSafeEntryPath(name, &reason))
			{
				setError(error, "tar directory entry '" + name + "' rejected: " + reason);
				return false;
			}
			pos += 512;
			continue;
		}
		if (typeflag != '0' && typeflag != '\0')
		{
			setError(error, "tar entry '" + name + "' has unsupported type '" + std::string(1, typeflag) + "'");
			return false;
		}
		std::string reason;
		if (!isSafeEntryPath(name, &reason))
		{
			setError(error, "tar entry '" + name + "' rejected: " + reason);
			return false;
		}
		if (!seenLower.insert(lowerCopy(name)).second)
		{
			setError(error, "tar archive contains duplicate entry '" + name + "'");
			return false;
		}
		if (size > kMaxBundleEntryBytes)
		{
			setError(error, "tar entry '" + name + "' is too large");
			return false;
		}
		if (total + size > kMaxBundleTotalBytes)
		{
			setError(error, "tar archive uncompressed size exceeds the allowed limit");
			return false;
		}
		if (entries.size() >= kMaxBundleEntries)
		{
			setError(error, "tar archive has too many entries");
			return false;
		}
		const size_t dataStart = pos + 512;
		if (size > bytes.size() - dataStart)
		{
			setError(error, "tar entry '" + name + "' data is truncated");
			return false;
		}
		std::vector<uint8_t> data(bytes.begin() + static_cast<std::ptrdiff_t>(dataStart),
			bytes.begin() + static_cast<std::ptrdiff_t>(dataStart + static_cast<size_t>(size)));
		total += size;
		entries.push_back(ArchiveEntry{ name, std::move(data) });
		const size_t padded = (static_cast<size_t>(size) + 511u) & ~static_cast<size_t>(511u);
		if (padded > bytes.size() - dataStart)
		{
			setError(error, "tar entry '" + name + "' padding is truncated");
			return false;
		}
		pos = dataStart + padded;
	}
	if (entries.empty())
	{
		setError(error, "tar archive contains no files");
		return false;
	}
	return true;
}

// ----------------------------------------------------------------- GZIP/TAR.GZ
bool writeGzip(const std::vector<uint8_t>& input, std::vector<uint8_t>& out, std::string* error)
{
	unsigned char* compressed = nullptr;
	size_t compressedSize = 0;
	const unsigned result = lodepng_deflate(&compressed, &compressedSize, input.data(), input.size(),
		&lodepng_default_compress_settings);
	if (result != 0 || compressed == nullptr)
	{
		if (compressed != nullptr)
			std::free(compressed);
		setError(error, "cannot deflate gzip payload");
		return false;
	}
	out.clear();
	out.reserve(10 + compressedSize + 8);
	out.push_back(0x1f);
	out.push_back(0x8b);
	out.push_back(0x08);
	out.push_back(0x00);
	appendU32(out, 0); // mtime deterministic
	out.push_back(0x00);
	out.push_back(0xff); // unknown OS
	out.insert(out.end(), compressed, compressed + compressedSize);
	std::free(compressed);
	appendU32(out, static_cast<uint32_t>(lodepng_crc32(input.data(), input.size())));
	appendU32(out, static_cast<uint32_t>(input.size() & 0xffffffffu));
	return true;
}

bool readGzip(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	if (bytes.size() < 18)
	{
		setError(error, "gzip stream is truncated");
		return false;
	}
	if (bytes[0] != 0x1f || bytes[1] != 0x8b || bytes[2] != 0x08)
	{
		setError(error, "invalid gzip header");
		return false;
	}
	const uint8_t flags = bytes[3];
	if ((flags & 0xe0u) != 0)
	{
		setError(error, "gzip header uses reserved flags");
		return false;
	}
	const size_t trailerPos = bytes.size() - 8;
	size_t pos = 10;
	if (pos > trailerPos)
	{
		setError(error, "gzip header is truncated");
		return false;
	}
	if ((flags & 0x04u) != 0)
	{
		if (trailerPos - pos < 2)
		{
			setError(error, "gzip FEXTRA header is truncated");
			return false;
		}
		const uint16_t extraLen = readU16Le(bytes.data() + pos);
		pos += 2;
		if (trailerPos - pos < extraLen)
		{
			setError(error, "gzip FEXTRA field is truncated");
			return false;
		}
		pos += extraLen;
	}
	auto skipZeroTerminated = [&]() -> bool {
		while (pos < trailerPos)
		{
			const uint8_t c = bytes[pos++];
			if (c == 0)
				return true;
		}
		return false;
	};
	if ((flags & 0x08u) != 0 && !skipZeroTerminated())
	{
		setError(error, "gzip FNAME field is unterminated");
		return false;
	}
	if ((flags & 0x10u) != 0 && !skipZeroTerminated())
	{
		setError(error, "gzip FCOMMENT field is unterminated");
		return false;
	}
	if ((flags & 0x02u) != 0)
	{
		if (trailerPos - pos < 2)
		{
			setError(error, "gzip FHEADCRC field is truncated");
			return false;
		}
		pos += 2;
	}
	if (pos >= trailerPos)
	{
		setError(error, "gzip stream has no compressed payload");
		return false;
	}
	size_t consumed = 0;
	if (!inflateBounded(bytes.data() + pos, trailerPos - pos, out, kMaxBundleTotalBytes, error, &consumed))
	{
		setError(error, "gzip payload: " + (error != nullptr ? *error : std::string("inflate failed")));
		return false;
	}
	if (pos + consumed != trailerPos)
	{
		setError(error, "gzip stream has trailing data or multiple members are not supported");
		return false;
	}
	const uint32_t crc = readU32Le(bytes.data() + trailerPos);
	const uint32_t isize = readU32Le(bytes.data() + trailerPos + 4);
	if (static_cast<uint32_t>(lodepng_crc32(out.data(), out.size())) != crc ||
		static_cast<uint32_t>(out.size() & 0xffffffffu) != isize)
	{
		setError(error, "gzip CRC-32 or size mismatch");
		return false;
	}
	return true;
}

// ----------------------------------------------------------- directory input
bool readDirectoryEntries(const std::string& path, std::vector<ArchiveEntry>& entries, std::string* error)
{
	std::error_code ec;
	const std::filesystem::path root(path);
	const std::filesystem::file_status rootStatus = std::filesystem::symlink_status(root, ec);
	if (ec || !std::filesystem::is_directory(rootStatus))
	{
		setError(error, "bundle directory is not accessible: " + path);
		return false;
	}
	if (std::filesystem::is_symlink(rootStatus))
	{
		setError(error, "bundle directory must not be a symlink");
		return false;
	}
	std::set<std::string> seenLower;
	uint64_t total = 0;
	std::vector<std::string> files;
	std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::none, ec);
	if (ec)
	{
		setError(error, "cannot walk bundle directory: " + ec.message());
		return false;
	}
	for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(ec))
	{
		if (ec)
		{
			setError(error, "cannot walk bundle directory: " + ec.message());
			return false;
		}
		const std::filesystem::file_status status = it->symlink_status(ec);
		if (ec)
		{
			setError(error, "cannot inspect bundle entry: " + ec.message());
			return false;
		}
		if (std::filesystem::is_symlink(status))
		{
			setError(error, "bundle directory contains a symlink: " + it->path().string());
			return false;
		}
		if (std::filesystem::is_directory(status))
			continue;
		if (!std::filesystem::is_regular_file(status))
		{
			setError(error, "bundle directory contains a non-regular file: " + it->path().string());
			return false;
		}
		const std::filesystem::path relative = std::filesystem::relative(it->path(), root, ec);
		if (ec)
		{
			setError(error, "cannot resolve bundle entry path");
			return false;
		}
		const std::string name = relative.generic_string();
		std::string reason;
		if (!isSafeEntryPath(name, &reason))
		{
			setError(error, "bundle entry '" + name + "' rejected: " + reason);
			return false;
		}
		if (!seenLower.insert(lowerCopy(name)).second)
		{
			setError(error, "bundle directory contains duplicate entry '" + name + "'");
			return false;
		}
		if (entries.size() >= kMaxBundleEntries)
		{
			setError(error, "bundle has too many entries");
			return false;
		}
		const uint64_t size = it->file_size(ec);
		if (ec || size > kMaxBundleEntryBytes)
		{
			setError(error, "bundle entry '" + name + "' is too large");
			return false;
		}
		if (total + size > kMaxBundleTotalBytes)
		{
			setError(error, "bundle uncompressed size exceeds the allowed limit");
			return false;
		}
		std::vector<uint8_t> data;
		if (!fs::readFile(it->path().string(), data, error))
			return false;
		if (data.size() != size)
		{
			setError(error, "bundle entry '" + name + "' changed while reading");
			return false;
		}
		total += data.size();
		entries.push_back(ArchiveEntry{ name, std::move(data) });
	}
	std::sort(entries.begin(), entries.end(),
		[](const ArchiveEntry& a, const ArchiveEntry& b) { return a.name < b.name; });
	return true;
}

// ------------------------------------------------------------ writing output
bool writeDirectoryBundle(const std::string& outputPath, const std::vector<ArchiveEntry>& entries,
	bool overwrite, std::string* error)
{
	const std::string target = fs::absolute(outputPath);
	std::error_code ec;
	const std::filesystem::path targetPath(target);
	if (fs::exists(target))
	{
		if (!fs::isDirectory(target))
		{
			if (!overwrite)
			{
				setError(error, "output path already exists (pass --force or overwrite=true): " + outputPath);
				return false;
			}
			if (!fs::removeFile(target, error))
				return false;
		}
		else
		{
			std::vector<std::string> files;
			std::vector<std::string> dirs;
			std::string detail;
			if (!fs::listDirectory(target, files, &detail) || !fs::listSubdirectories(target, dirs, &detail))
			{
				setError(error, "cannot inspect output directory: " + detail);
				return false;
			}
			if (!files.empty() || !dirs.empty())
			{
				if (!overwrite)
				{
					setError(error, "output directory already exists and is not empty (pass --force or overwrite=true): " +
						outputPath);
					return false;
				}
				if (!fs::exists(fs::join(target, "manifest.json")))
				{
					setError(error, "refusing to overwrite a non-empty directory that is not a sprite bundle: " + outputPath);
					return false;
				}
				if (!fs::removeDirectoryRecursive(target, error))
					return false;
			}
		}
	}
	if (!fs::createDirectories(target, error))
		return false;
	for (const ArchiveEntry& entry : entries)
	{
		const std::string destination = fs::join(target, entry.name);
		if (!fs::writeFile(destination, entry.data, error))
			return false;
	}
	return true;
}

// ------------------------------------------------------------- manifest I/O
bool getJsonString(const JsonValue& object, const std::string& key, bool required, std::string& out,
	const std::string& context, std::string* error)
{
	const JsonValue* const value = object.find(key);
	if (value == nullptr || value->isNull())
	{
		if (required)
		{
			setError(error, context + "." + key + " is required");
			return false;
		}
		out.clear();
		return true;
	}
	if (!value->isString())
	{
		setError(error, context + "." + key + " must be a string");
		return false;
	}
	out = value->string;
	return true;
}

bool getJsonBool(const JsonValue& object, const std::string& key, bool required, bool& out,
	const std::string& context, std::string* error)
{
	const JsonValue* const value = object.find(key);
	if (value == nullptr || value->isNull())
	{
		if (required)
		{
			setError(error, context + "." + key + " is required");
			return false;
		}
		out = false;
		return true;
	}
	if (!value->isBool())
	{
		setError(error, context + "." + key + " must be a boolean");
		return false;
	}
	out = value->boolean;
	return true;
}

bool getJsonUInt(const JsonValue& object, const std::string& key, bool required, uint64_t& out,
	const std::string& context, std::string* error)
{
	const JsonValue* const value = object.find(key);
	if (value == nullptr || value->isNull())
	{
		if (required)
		{
			setError(error, context + "." + key + " is required");
			return false;
		}
		out = 0;
		return true;
	}
	if (!value->isNumber() || value->number < 0 || value->number > 9007199254740992.0 ||
		static_cast<double>(static_cast<uint64_t>(value->number)) != value->number)
	{
		setError(error, context + "." + key + " must be a non-negative integer");
		return false;
	}
	out = static_cast<uint64_t>(value->number);
	return true;
}

bool getJsonInt(const JsonValue& object, const std::string& key, bool required, int& out,
	const std::string& context, std::string* error)
{
	const JsonValue* const value = object.find(key);
	if (value == nullptr || value->isNull())
	{
		if (required)
		{
			setError(error, context + "." + key + " is required");
			return false;
		}
		out = 0;
		return true;
	}
	if (!value->isNumber() || value->number < -2147483648.0 || value->number > 2147483647.0 ||
		static_cast<double>(static_cast<int>(value->number)) != value->number)
	{
		setError(error, context + "." + key + " must be an integer");
		return false;
	}
	out = static_cast<int>(value->number);
	return true;
}

bool parseManifest(const std::vector<uint8_t>& bytes, BundleManifest& manifest, std::string* error)
{
	manifest = BundleManifest{};
	if (bytes.size() > kMaxManifestBytes)
	{
		setError(error, "bundle manifest is too large");
		return false;
	}
	const std::string text(bytes.begin(), bytes.end());
	JsonValue root;
	std::string detail;
	if (!JsonValue::parse(text, root, &detail))
	{
		setError(error, "bundle manifest.json is invalid JSON: " + detail);
		return false;
	}
	if (!root.isObject())
	{
		setError(error, "bundle manifest.json must be an object");
		return false;
	}
	int format = 0;
	if (!getJsonInt(root, "format", true, format, "manifest", error))
		return false;
	if (format != 1)
	{
		setError(error, "unsupported bundle manifest format " + std::to_string(format));
		return false;
	}
	manifest.format = format;
	if (!getJsonString(root, "kind", true, manifest.kind, "manifest", error))
		return false;
	if (manifest.kind != "uni2-sprite-bundle")
	{
		setError(error, "manifest.kind must be 'uni2-sprite-bundle'");
		return false;
	}
	if (!getJsonString(root, "generator", false, manifest.generator, "manifest", error))
		return false;
	const JsonValue* const character = root.find("character");
	if (character == nullptr || !character->isObject())
	{
		setError(error, "manifest.character must be an object");
		return false;
	}
	if (!getJsonString(*character, "id", true, manifest.characterId, "manifest.character", error) ||
		!getJsonString(*character, "name", false, manifest.characterName, "manifest.character", error) ||
		!getJsonString(*character, "folder", false, manifest.characterFolder, "manifest.character", error))
		return false;
	int number = -1;
	std::string display;
	if (!describeCharacterId(manifest.characterId, number, display, error))
	{
		setError(error, "manifest.character.id: " + (error != nullptr ? *error : std::string("invalid character id")));
		return false;
	}
	if (characterIdForNumber(number) != manifest.characterId)
	{
		setError(error, "manifest.character.id must be canonical lowercase chrNNN");
		return false;
	}
	const JsonValue* const project = root.find("project");
	if (project != nullptr && project->isString())
		manifest.projectName = project->string;
	const JsonValue* const source = root.find("source");
	if (source != nullptr && source->isObject())
		if (!getJsonString(*source, "cgSha256", false, manifest.sourceCgSha256, "manifest.source", error))
			return false;

	manifest.customPalette = false;
	manifest.paletteName.clear();
	manifest.paletteFile.clear();
	const JsonValue* const palette = root.find("palette");
	if (palette != nullptr && palette->isObject())
	{
		if (!getJsonBool(*palette, "custom", false, manifest.customPalette, "manifest.palette", error) ||
			!getJsonString(*palette, "name", false, manifest.paletteName, "manifest.palette", error) ||
			!getJsonString(*palette, "file", false, manifest.paletteFile, "manifest.palette", error))
			return false;
		if (!manifest.paletteFile.empty() && manifest.paletteFile != "palette/palette.pal")
		{
			setError(error, "manifest.palette.file must be 'palette/palette.pal' when present");
			return false;
		}
	}
	const JsonValue* const sprites = root.find("sprites");
	if (sprites == nullptr || !sprites->isArray())
	{
		setError(error, "manifest.sprites must be an array");
		return false;
	}
	if (sprites->array.size() > kMaxBundleEntries)
	{
		setError(error, "manifest.sprites has too many entries");
		return false;
	}
	std::set<int> seenIds;
	std::set<std::string> seenFiles;
	for (const JsonValue& item : sprites->array)
	{
		if (!item.isObject())
		{
			setError(error, "manifest.sprites entries must be objects");
			return false;
		}
		BundleManifestEntry entry;
		if (!getJsonInt(item, "id", true, entry.id, "manifest.sprites[]", error) ||
			!getJsonString(item, "name", false, entry.name, "manifest.sprites[]", error) ||
			!getJsonInt(item, "width", true, entry.width, "manifest.sprites[]", error) ||
			!getJsonInt(item, "height", true, entry.height, "manifest.sprites[]", error) ||
			!getJsonBool(item, "modified", false, entry.modified, "manifest.sprites[]", error) ||
			!getJsonString(item, "file", true, entry.file, "manifest.sprites[]", error) ||
			!getJsonUInt(item, "size", true, entry.size, "manifest.sprites[]", error) ||
			!getJsonString(item, "sha256", true, entry.sha256, "manifest.sprites[]", error))
			return false;
		if (entry.id < 0 || entry.width <= 0 || entry.height <= 0)
		{
			setError(error, "manifest sprite entry has invalid id or dimensions");
			return false;
		}
		if (entry.file != spriteFileName(entry.id))
		{
			setError(error, "manifest sprite file '" + entry.file + "' does not match sprite id " +
				std::to_string(entry.id));
			return false;
		}
		if (!isSafeEntryPath(entry.file))
		{
			setError(error, "manifest sprite file path is unsafe");
			return false;
		}
		if (!isLowerHexSha(entry.sha256))
		{
			setError(error, "manifest sprite sha256 is not a lowercase 64-character digest");
			return false;
		}
		if (!seenIds.insert(entry.id).second)
		{
			setError(error, "manifest lists sprite id " + std::to_string(entry.id) + " more than once");
			return false;
		}
		if (!seenFiles.insert(lowerCopy(entry.file)).second)
		{
			setError(error, "manifest lists a sprite file more than once");
			return false;
		}
		manifest.sprites.push_back(std::move(entry));
	}
	return true;
}

std::vector<uint8_t> buildManifest(const BundleManifest& manifest)
{
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.field("kind", "uni2-sprite-bundle");
	w.field("generator", std::string(kGenerator));
	w.key("character");
	w.beginObject();
	w.field("id", manifest.characterId);
	w.field("name", manifest.characterName);
	w.field("folder", manifest.characterFolder);
	w.endObject();
	w.field("project", manifest.projectName);
	w.key("source");
	w.beginObject();
	w.field("cgSha256", manifest.sourceCgSha256);
	w.endObject();
	w.key("palette");
	w.beginObject();
	w.field("custom", manifest.customPalette);
	w.field("name", manifest.paletteName);
	w.field("file", manifest.paletteFile);
	w.endObject();
	w.key("sprites");
	w.beginArray();
	for (const BundleManifestEntry& entry : manifest.sprites)
	{
		w.beginObject();
		w.field("id", entry.id);
		w.field("name", entry.name);
		w.field("width", entry.width);
		w.field("height", entry.height);
		w.field("modified", entry.modified);
		w.field("file", entry.file);
		w.field("size", entry.size);
		w.field("sha256", entry.sha256);
		w.endObject();
	}
	w.endArray();
	w.key("safety");
	w.beginObject();
	w.field("gameplayDataModified", false);
	w.field("ha6Modified", false);
	w.field("patModified", false);
	w.field("containsGameArchives", false);
	w.endObject();
	w.endObject();
	const std::string text = w.str() + "\n";
	return std::vector<uint8_t>(text.begin(), text.end());
}

struct LoadedBundle
{
	std::string format;
	std::vector<ArchiveEntry> entries;
	std::map<std::string, size_t> index;
	BundleManifest manifest;
	bool palettePresent = false;
	uint64_t totalBytes = 0;
};

bool findEntry(const LoadedBundle& bundle, const std::string& name, const ArchiveEntry*& out)
{
	const auto it = bundle.index.find(lowerCopy(name));
	if (it == bundle.index.end())
		return false;
	out = &bundle.entries[it->second];
	return true;
}

bool readArchiveFile(const std::string& path, std::vector<uint8_t>& bytes, std::string* error)
{
	const uint64_t size = fs::fileSize(path);
	if (size > kMaxBundleArchiveBytes)
	{
		setError(error, "bundle archive is too large (limit " + std::to_string(kMaxBundleArchiveBytes) + " bytes)");
		return false;
	}
	return fs::readFile(path, bytes, error);
}

bool readBundleEntries(const std::string& path, const std::string& format, std::vector<ArchiveEntry>& entries,
	std::string* error)
{
	if (format == "directory")
		return readDirectoryEntries(path, entries, error);
	std::vector<uint8_t> bytes;
	if (!readArchiveFile(path, bytes, error))
		return false;
	std::vector<ArchiveEntry> parsed;
	bool ok = false;
	if (format == "zip")
		ok = readZip(bytes, parsed, error);
	else if (format == "tar")
		ok = readTar(bytes, parsed, error);
	else if (format == "tar.gz")
	{
		std::vector<uint8_t> tarBytes;
		if (!readGzip(bytes, tarBytes, error))
			return false;
		ok = readTar(tarBytes, parsed, error);
	}
	else
	{
		setError(error, "unsupported bundle format '" + format + "'");
		return false;
	}
	if (!ok)
		return false;
	entries = std::move(parsed);
	return true;
}

bool loadBundle(const std::string& path, const std::string& requestedFormat, LoadedBundle& bundle,
	bool requireIndexed, std::string* error)
{
	if (!fs::exists(path))
	{
		setError(error, "bundle does not exist: " + path);
		return false;
	}
	std::string format;
	if (!resolveBundleFormat(requestedFormat, path, format, error))
		return false;
	bundle = LoadedBundle{};
	bundle.format = format;
	if (!readBundleEntries(path, format, bundle.entries, error))
		return false;
	std::set<std::string> seenLower;
	uint64_t total = 0;
	for (size_t i = 0; i < bundle.entries.size(); ++i)
	{
		const ArchiveEntry& entry = bundle.entries[i];
		if (!seenLower.insert(lowerCopy(entry.name)).second)
		{
			setError(error, "bundle contains duplicate entry '" + entry.name + "'");
			return false;
		}
		bundle.index[lowerCopy(entry.name)] = i;
		total += entry.data.size();
	}
	bundle.totalBytes = total;
	const ArchiveEntry* const manifestEntry = [&]() -> const ArchiveEntry* {
		const ArchiveEntry* found = nullptr;
		findEntry(bundle, "manifest.json", found);
		return found;
	}();
	if (manifestEntry == nullptr)
	{
		setError(error, "bundle is missing manifest.json");
		return false;
	}
	if (!parseManifest(manifestEntry->data, bundle.manifest, error))
		return false;

	std::set<std::string> allowed;
	allowed.insert("manifest.json");
	for (const BundleManifestEntry& sprite : bundle.manifest.sprites)
	{
		allowed.insert(lowerCopy(sprite.file));
		const ArchiveEntry* const entry = [&]() -> const ArchiveEntry* {
			const ArchiveEntry* found = nullptr;
			findEntry(bundle, sprite.file, found);
			return found;
		}();
		if (entry == nullptr)
		{
			setError(error, "bundle manifest lists missing file '" + sprite.file + "'");
			return false;
		}
		int colorType = 0;
		int bitDepth = 0;
		int width = 0;
		int height = 0;
		std::string detail;
		if (!pngHeaderInfo(entry->data, colorType, bitDepth, width, height, &detail))
		{
			setError(error, "bundle entry '" + sprite.file + "' is not a valid PNG: " + detail);
			return false;
		}
		if (width != sprite.width || height != sprite.height)
		{
			setError(error, "bundle entry '" + sprite.file + "' dimensions " + std::to_string(width) + "x" +
				std::to_string(height) + " do not match manifest (" + std::to_string(sprite.width) + "x" +
				std::to_string(sprite.height) + ")");
			return false;
		}
		if (requireIndexed)
		{
			if (colorType != 3 || bitDepth != 8)
			{
				setError(error, "bundle entry '" + sprite.file + "' must be an 8-bit palette-indexed PNG");
				return false;
			}
		}
	}
	if (!bundle.manifest.paletteFile.empty())
		allowed.insert(lowerCopy(bundle.manifest.paletteFile));
	const ArchiveEntry* paletteEntry = nullptr;
	const bool hasPaletteEntry = findEntry(bundle, "palette/palette.pal", paletteEntry);
	if (bundle.manifest.customPalette && bundle.manifest.paletteFile.empty())
	{
		setError(error, "bundle manifest declares a custom palette but does not list palette.file");
		return false;
	}
	if (!bundle.manifest.paletteFile.empty())
	{
		if (paletteEntry == nullptr)
		{
			setError(error, "bundle manifest lists missing palette file '" + bundle.manifest.paletteFile + "'");
			return false;
		}
		PaletteRow row;
		PaletteInfo info;
		std::string paletteError;
		if (!pal::parseFile(paletteEntry->data, row, &info, &paletteError))
		{
			setError(error, "bundle palette file is invalid: " + paletteError);
			return false;
		}
		bundle.palettePresent = true;
	}
	else if (hasPaletteEntry)
	{
		setError(error, "bundle contains palette/palette.pal but manifest does not declare it");
		return false;
	}
	for (const ArchiveEntry& entry : bundle.entries)
	{
		if (allowed.count(lowerCopy(entry.name)) == 0)
		{
			setError(error, "bundle contains unexpected entry '" + entry.name + "'");
			return false;
		}
	}
	return true;
}

struct RgbaColourStat
{
	uint64_t pixels = 0;
	int firstX = 0;
	int firstY = 0;
	std::vector<int> indices; // ambiguous palette matches only
};

struct RgbaDiagnostic
{
	std::vector<uint8_t> indices;
	bool decoded = false;
	uint64_t semiTransparentPixels = 0;
	uint64_t unmatchedPixels = 0;
	uint64_t ambiguousPixels = 0;
	std::map<uint32_t, RgbaColourStat> unmatched;
	std::map<uint32_t, RgbaColourStat> ambiguous;
	std::vector<std::pair<int, int>> semiSamples;

	bool exact() const
	{
		return semiTransparentPixels == 0 && unmatchedPixels == 0 && ambiguousPixels == 0;
	}
};

std::string rgbaColourSamples(const std::map<uint32_t, RgbaColourStat>& colours, bool withIndices)
{
	std::string text;
	size_t shown = 0;
	for (const auto& item : colours)
	{
		if (shown == 8)
		{
			text += ", ...";
			break;
		}
		if (shown != 0)
			text += ", ";
		const uint32_t key = item.first;
		text += "(" + std::to_string((key >> 16) & 0xffu) + "," +
			std::to_string((key >> 8) & 0xffu) + "," + std::to_string(key & 0xffu) + ")";
		if (withIndices)
		{
			text += "->[";
			for (size_t i = 0; i < item.second.indices.size(); ++i)
			{
				if (i != 0)
					text += ",";
				text += std::to_string(item.second.indices[i]);
			}
			text += "]";
		}
		text += " x" + std::to_string(item.second.pixels) + " first at (" +
			std::to_string(item.second.firstX) + "," + std::to_string(item.second.firstY) + ")";
		++shown;
	}
	return text;
}

// Replicates the acceptance rules of rgbaToIndicesExact (alpha 0 -> index 0,
// alpha 255 -> unique RGB match among indices 1..255) while collecting every
// failure category instead of stopping at the first bad pixel.
RgbaDiagnostic diagnoseRgba(const RgbaImage& image, const std::array<uint8_t, 1024>& palette)
{
	RgbaDiagnostic out;
	out.decoded = true;
	out.indices.assign(static_cast<size_t>(image.width) * static_cast<size_t>(image.height), 0);
	std::map<uint32_t, std::vector<int>> paletteIndex;
	for (int idx = 1; idx < 256; ++idx)
	{
		const uint8_t* const c = palette.data() + static_cast<size_t>(idx) * 4;
		const uint32_t key = (static_cast<uint32_t>(c[0]) << 16) |
			(static_cast<uint32_t>(c[1]) << 8) | static_cast<uint32_t>(c[2]);
		paletteIndex[key].push_back(idx);
	}
	for (int y = 0; y < image.height; ++y)
	{
		for (int x = 0; x < image.width; ++x)
		{
			const size_t pixel = static_cast<size_t>(y) * static_cast<size_t>(image.width) + static_cast<size_t>(x);
			const uint8_t* const p = image.pixels.data() + pixel * 4;
			if (p[3] == 0)
			{
				out.indices[pixel] = 0;
				continue;
			}
			if (p[3] != 255)
			{
				++out.semiTransparentPixels;
				if (out.semiSamples.size() < 8)
					out.semiSamples.emplace_back(x, y);
				continue;
			}
			const uint32_t key = (static_cast<uint32_t>(p[0]) << 16) |
				(static_cast<uint32_t>(p[1]) << 8) | static_cast<uint32_t>(p[2]);
			const auto it = paletteIndex.find(key);
			if (it == paletteIndex.end())
			{
				++out.unmatchedPixels;
				RgbaColourStat& stat = out.unmatched[key];
				if (stat.pixels == 0)
				{
					stat.firstX = x;
					stat.firstY = y;
				}
				++stat.pixels;
				continue;
			}
			if (it->second.size() > 1)
			{
				++out.ambiguousPixels;
				RgbaColourStat& stat = out.ambiguous[key];
				if (stat.pixels == 0)
				{
					stat.firstX = x;
					stat.firstY = y;
					stat.indices = it->second;
				}
				++stat.pixels;
				continue;
			}
			out.indices[pixel] = static_cast<uint8_t>(it->second.front());
		}
	}
	return out;
}

std::array<uint8_t, 1024> pngPaletteFromRow(const PaletteRow& row)
{
	std::array<uint8_t, 1024> out = row.bytes;
	out[0] = 0;
	out[1] = 0;
	out[2] = 0;
	out[3] = 0;
	for (int i = 1; i < 256; ++i)
		out[static_cast<size_t>(i) * 4 + 3] = 255;
	return out;
}

struct PaletteMismatch
{
	int index = -1;
	uint8_t png[3] = {};
	uint8_t palette[3] = {};
};

bool findPaletteMismatch(const IndexedImage& image, const PaletteRow& row, PaletteMismatch& out)
{
	std::array<bool, 256> used = {};
	for (const uint8_t index : image.indices)
		used[index] = true;
	for (int i = 1; i < 256; ++i)
	{
		if (!used[static_cast<size_t>(i)])
			continue;
		const size_t at = static_cast<size_t>(i) * 4;
		if (image.palette[at] == row.bytes[at] && image.palette[at + 1] == row.bytes[at + 1] &&
			image.palette[at + 2] == row.bytes[at + 2])
			continue;
		out.index = i;
		out.png[0] = image.palette[at];
		out.png[1] = image.palette[at + 1];
		out.png[2] = image.palette[at + 2];
		out.palette[0] = row.bytes[at];
		out.palette[1] = row.bytes[at + 1];
		out.palette[2] = row.bytes[at + 2];
		return true;
	}
	return false;
}

std::string describePaletteMismatch(int spriteId, const PaletteMismatch& mismatch,
	const std::string& paletteLabel, const std::string& hint)
{
	return "bundle sprite " + std::to_string(spriteId) + " indexed PNG uses colour (" +
		std::to_string(mismatch.png[0]) + "," + std::to_string(mismatch.png[1]) + "," +
		std::to_string(mismatch.png[2]) + ") at palette index " + std::to_string(mismatch.index) +
		" but " + paletteLabel + " maps it to (" + std::to_string(mismatch.palette[0]) + "," +
		std::to_string(mismatch.palette[1]) + "," + std::to_string(mismatch.palette[2]) + "); " + hint;
}

} // namespace

bool writeZipArchive(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& entries,
	std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	std::vector<ArchiveEntry> converted;
	converted.reserve(entries.size());
	for (const auto& item : entries)
	{
		if (item.first.empty())
		{
			setError(error, "zip entry name is empty");
			return false;
		}
		ArchiveEntry entry;
		entry.name = item.first;
		entry.data = item.second;
		converted.push_back(std::move(entry));
	}
	return writeZip(converted, out, error);
}

bool resolveBundleFormat(const std::string& requested, const std::string& path, std::string& format,
	std::string* error)
{
	if (!requested.empty())
	{
		const std::string lowered = lowerCopy(requested);
		if (lowered == "dir" || lowered == "directory" || lowered == "folder")
			format = "directory";
		else if (lowered == "zip")
			format = "zip";
		else if (lowered == "tar")
			format = "tar";
		else if (lowered == "tar.gz" || lowered == "tgz" || lowered == "gzip")
			format = "tar.gz";
		else
		{
			setError(error, "unknown bundle format '" + requested +
				"' (expected directory, zip, tar, tar.gz or tgz)");
			return false;
		}
		return true;
	}
	if (fs::isDirectory(path) || (!path.empty() && path.back() == '/'))
	{
		format = "directory";
		return true;
	}
	const std::string lowered = lowerCopy(path);
	if (endsWith(lowered, ".tar.gz") || endsWith(lowered, ".tgz"))
		format = "tar.gz";
	else if (endsWith(lowered, ".zip"))
		format = "zip";
	else if (endsWith(lowered, ".tar"))
		format = "tar";
	else
	{
		setError(error, "cannot infer bundle format from '" + path +
			"'; pass format explicitly (directory, zip, tar, tar.gz or tgz)");
		return false;
	}
	return true;
}

bool exportBundle(const Project& project, const BundleExportOptions& options, BundleExportResult& result,
	std::string* error)
{
	result = BundleExportResult{};
	if (options.outputPath.empty())
	{
		setError(error, "bundle output path is required");
		return false;
	}
	std::string format;
	if (!resolveBundleFormat(options.format, options.outputPath, format, error))
		return false;

	std::vector<int> ids;
	if (!options.ids.empty())
	{
		std::set<int> requested;
		for (int id : options.ids)
		{
			if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
			{
				setError(error, "sprite id " + std::to_string(id) + " is out of range");
				return false;
			}
			if (!project.catalog.sprites[static_cast<size_t>(id)].editable)
			{
				setError(error, "sprite " + std::to_string(id) + " is not editable and cannot be exported");
				return false;
			}
			if (requested.insert(id).second)
				ids.push_back(id);
		}
		std::sort(ids.begin(), ids.end());
	}
	else
	{
		for (const SpriteEntry& sprite : project.catalog.sprites)
			if (sprite.editable)
				ids.push_back(sprite.id);
	}
	if (options.onlyModified)
	{
		std::vector<int> filtered;
		for (int id : ids)
			if (isModified(project, id))
				filtered.push_back(id);
		ids = std::move(filtered);
	}
	if (ids.empty())
	{
		setError(error, options.onlyModified ? "no modified sprites match the export selection"
			: "no editable sprites match the export selection");
		return false;
	}

	BundleManifest manifest;
	manifest.format = 1;
	manifest.kind = "uni2-sprite-bundle";
	manifest.generator = kGenerator;
	manifest.characterId = project.characterId;
	manifest.characterName = project.characterName;
	manifest.characterFolder = project.characterFolder;
	manifest.projectName = project.name;
	manifest.sourceCgSha256 = project.cg.sha256;

	std::vector<ArchiveEntry> entries;
	std::vector<ArchiveEntry> spriteEntries;
	size_t modifiedCount = 0;
	for (int id : ids)
	{
		const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
		IndexedImage image;
		bool modified = false;
		std::string detail;
		if (!loadWorkingSprite(project, id, image, modified, &detail))
		{
			setError(error, "sprite " + std::to_string(id) + ": " + detail);
			return false;
		}
		std::vector<uint8_t> pngBytes;
		if (!encodePngIndexed(image, pngBytes, &detail))
		{
			setError(error, "sprite " + std::to_string(id) + " PNG encode failed: " + detail);
			return false;
		}
		BundleManifestEntry entry;
		entry.id = id;
		entry.name = sprite.name;
		entry.width = sprite.width;
		entry.height = sprite.height;
		entry.modified = modified;
		entry.file = spriteFileName(id);
		entry.size = pngBytes.size();
		entry.sha256 = sha256Hex(pngBytes);
		manifest.sprites.push_back(entry);
		if (modified)
			++modifiedCount;
		spriteEntries.push_back(ArchiveEntry{ entry.file, std::move(pngBytes) });
		result.spriteIds.push_back(id);
	}
	if (options.includePalette && project.hasCustomPalette && !project.customPaletteBytes.empty())
	{
		manifest.customPalette = true;
		manifest.paletteName = project.customPaletteInfo.name;
		manifest.paletteFile = "palette/palette.pal";
		result.paletteIncluded = true;
	}

	const std::vector<uint8_t> manifestBytes = buildManifest(manifest);
	result.manifestSha256 = sha256Hex(manifestBytes);
	entries.push_back(ArchiveEntry{ "manifest.json", manifestBytes });
	if (result.paletteIncluded)
		entries.push_back(ArchiveEntry{ "palette/palette.pal", project.customPaletteBytes });
	for (ArchiveEntry& entry : spriteEntries)
		entries.push_back(std::move(entry));

	std::vector<uint8_t> archiveBytes;
	if (format != "directory")
	{
		if (format == "zip")
		{
			if (!writeZip(entries, archiveBytes, error))
				return false;
		}
		else
		{
			std::vector<uint8_t> tarBytes;
			if (!writeTar(entries, tarBytes, error))
				return false;
			if (format == "tar")
				archiveBytes = std::move(tarBytes);
			else if (!writeGzip(tarBytes, archiveBytes, error))
				return false;
		}
		if (fs::exists(options.outputPath))
		{
			if (fs::isDirectory(options.outputPath))
			{
				setError(error, "bundle output path is a directory: " + options.outputPath);
				return false;
			}
			if (!options.overwrite)
			{
				setError(error, "bundle output already exists (pass --force or overwrite=true): " + options.outputPath);
				return false;
			}
		}
		if (!fs::writeFile(options.outputPath, archiveBytes, error))
			return false;
		result.archiveBytes = archiveBytes.size();
	}
	else
	{
		if (!writeDirectoryBundle(options.outputPath, entries, options.overwrite, error))
			return false;
		result.archiveBytes = 0;
	}

	result.path = fs::absolute(options.outputPath);
	result.format = format;
	result.spriteCount = manifest.sprites.size();
	result.modifiedCount = modifiedCount;
	result.pngEntries = manifest.sprites.size();
	return true;
}

bool inspectBundle(const std::string& bundlePath, const std::string& format, BundleInspectResult& result,
	std::string* error)
{
	result = BundleInspectResult{};
	LoadedBundle bundle;
	if (!loadBundle(bundlePath, format, bundle, false, error))
		return false;
	result.path = fs::absolute(bundlePath);
	result.format = bundle.format;
	result.manifest = bundle.manifest;
	result.fileCount = bundle.entries.size();
	result.totalBytes = bundle.totalBytes;
	result.paletteIncluded = bundle.palettePresent;
	result.pngCount = bundle.manifest.sprites.size();

	const ArchiveEntry* manifestEntry = nullptr;
	findEntry(bundle, "manifest.json", manifestEntry);
	BundleEntrySummary manifestSummary;
	manifestSummary.path = "manifest.json";
	manifestSummary.kind = "manifest";
	manifestSummary.size = manifestEntry != nullptr ? manifestEntry->data.size() : 0;
	manifestSummary.sha256 = manifestEntry != nullptr ? sha256Hex(manifestEntry->data) : std::string();
	result.entries.push_back(manifestSummary);

	if (bundle.palettePresent)
	{
		const ArchiveEntry* paletteEntry = nullptr;
		findEntry(bundle, "palette/palette.pal", paletteEntry);
		BundleEntrySummary summary;
		summary.path = "palette/palette.pal";
		summary.kind = "palette";
		summary.size = paletteEntry != nullptr ? paletteEntry->data.size() : 0;
		summary.sha256 = paletteEntry != nullptr ? sha256Hex(paletteEntry->data) : std::string();
		result.entries.push_back(summary);
	}

	for (const BundleManifestEntry& sprite : bundle.manifest.sprites)
	{
		const ArchiveEntry* entry = nullptr;
		findEntry(bundle, sprite.file, entry);
		if (entry == nullptr)
		{
			setError(error, "bundle entry '" + sprite.file + "' disappeared");
			return false;
		}
		BundleEntrySummary summary;
		summary.path = sprite.file;
		summary.kind = "sprite";
		summary.size = entry->data.size();
		summary.sha256 = sha256Hex(entry->data);
		summary.id = sprite.id;
		summary.width = sprite.width;
		summary.height = sprite.height;
		summary.manifestHashMatches = summary.sha256 == sprite.sha256;
		int colorType = 0;
		int bitDepth = 0;
		int width = 0;
		int height = 0;
		std::string detail;
		if (!pngHeaderInfo(entry->data, colorType, bitDepth, width, height, &detail))
		{
			setError(error, "bundle entry '" + sprite.file + "' is not a valid PNG: " + detail);
			return false;
		}
		IndexedImage indexed;
		std::string indexedError;
		if (decodePngIndexed(entry->data, indexed, &indexedError))
		{
			if (indexed.width != sprite.width || indexed.height != sprite.height)
			{
				setError(error, "bundle entry '" + sprite.file + "' dimensions do not match manifest");
				return false;
			}
		}
		else
		{
			RgbaImage rgba;
			std::string rgbaError;
			if (!decodePngRgba(entry->data, rgba, &rgbaError))
			{
				setError(error, "bundle entry '" + sprite.file + "' cannot be decoded: " + indexedError);
				return false;
			}
			if (rgba.width != sprite.width || rgba.height != sprite.height)
			{
				setError(error, "bundle entry '" + sprite.file + "' dimensions do not match manifest");
				return false;
			}
			result.warnings.push_back(sprite.file + " is not an 8-bit palette-indexed PNG; " +
				"bundle_import requires accept_rgba=true to map it exactly");
		}
		if (!summary.manifestHashMatches)
		{
			result.modifiedSinceExport = true;
			result.warnings.push_back(sprite.file + " differs from the manifest sha256 (modified after export)");
		}
		result.entries.push_back(summary);
	}
	return true;
}

bool importBundle(Project& project, const BundleImportOptions& options, BundleImportResult& result,
	std::string* error)
{
	result = BundleImportResult{};
	result.bundlePath = options.bundlePath;
	result.dryRun = options.dryRun;
	LoadedBundle bundle;
	if (!loadBundle(options.bundlePath, options.format, bundle, false, error))
		return false;
	result.format = bundle.format;
	result.characterId = bundle.manifest.characterId;
	result.palettePresent = bundle.palettePresent;
	result.entries = bundle.manifest.sprites.size();
	if (bundle.manifest.characterId != project.characterId)
	{
		setError(error, "bundle is for " + bundle.manifest.characterId + " but the project is " +
			project.characterId + "; refusing to import mismatched character");
		return false;
	}
	if (bundle.manifest.sprites.empty())
	{
		setError(error, "bundle contains no sprites");
		return false;
	}

	PaletteRow declaredPalette;
	PaletteInfo declaredInfo;
	if (bundle.palettePresent)
	{
		const ArchiveEntry* paletteEntry = nullptr;
		if (!findEntry(bundle, "palette/palette.pal", paletteEntry) || paletteEntry == nullptr)
		{
			setError(error, "bundle is missing palette/palette.pal");
			return false;
		}
		std::string paletteError;
		if (!pal::parseFile(paletteEntry->data, declaredPalette, &declaredInfo, &paletteError))
		{
			setError(error, "bundle palette file is invalid: " + paletteError);
			return false;
		}
		if (declaredInfo.name.empty())
			declaredInfo.name = bundle.manifest.paletteName.empty() ? "Custom" : bundle.manifest.paletteName;
	}

	PngPaletteCapture capture;
	beginPngPaletteCapture(project, capture);

	struct DecodedInput
	{
		int id = -1;
		bool indexed = false;
		IndexedImage image;
		RgbaImage rgba;
	};
	std::vector<DecodedInput> inputs;
	inputs.reserve(bundle.manifest.sprites.size());
	for (const BundleManifestEntry& manifestSprite : bundle.manifest.sprites)
	{
		const int id = manifestSprite.id;
		if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
		{
			setError(error, "bundle sprite id " + std::to_string(id) + " is out of range for this project");
			return false;
		}
		const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
		if (!sprite.editable)
		{
			setError(error, "bundle sprite " + std::to_string(id) + " is not editable: " + sprite.issue);
			return false;
		}
		if (manifestSprite.width != sprite.width || manifestSprite.height != sprite.height)
		{
			setError(error, "bundle sprite " + std::to_string(id) + " dimensions " +
				std::to_string(manifestSprite.width) + "x" + std::to_string(manifestSprite.height) +
				" do not match the project (" + std::to_string(sprite.width) + "x" +
				std::to_string(sprite.height) + ")");
			return false;
		}
		const ArchiveEntry* entry = nullptr;
		findEntry(bundle, manifestSprite.file, entry);
		if (entry == nullptr)
		{
			setError(error, "bundle entry '" + manifestSprite.file + "' is missing");
			return false;
		}

		DecodedInput input;
		input.id = id;
		IndexedImage decoded;
		std::string indexedError;
		if (decodePngIndexed(entry->data, decoded, &indexedError))
		{
			if (bundle.palettePresent)
			{
				PaletteMismatch mismatch;
				if (findPaletteMismatch(decoded, declaredPalette, mismatch))
				{
					setError(error, describePaletteMismatch(id, mismatch, "declared palette/palette.pal",
						"export the sprites with the declared palette or remove the palette declaration"));
					return false;
				}
			}
			else
			{
				std::string captureError;
				if (!addIndexedImageToPaletteCapture(capture, decoded, &captureError))
				{
					setError(error, "bundle sprite " + std::to_string(id) + ": " + captureError);
					return false;
				}
			}
			input.indexed = true;
			input.image = std::move(decoded);
		}
		else
		{
			if (!options.acceptRgba)
			{
				setError(error, "bundle sprite " + std::to_string(id) +
					" requires an 8-bit palette-indexed PNG: " + indexedError);
				return false;
			}
			RgbaImage rgba;
			std::string rgbaError;
			if (!decodePngRgba(entry->data, rgba, &rgbaError))
			{
				setError(error, "bundle sprite " + std::to_string(id) + " cannot be decoded as indexed (" +
					indexedError + ") or RGBA (" + rgbaError + ")");
				return false;
			}
			input.rgba = std::move(rgba);
		}
		inputs.push_back(std::move(input));
	}

	PaletteRow targetPalette;
	if (bundle.palettePresent)
		targetPalette = declaredPalette;
	else if (capture.needsCustom)
		targetPalette = capture.row;
	else
		targetPalette.bytes = activePalette(project);
	const std::array<uint8_t, 1024> targetPngPalette = pngPaletteFromRow(targetPalette);

	bool paletteChangeNeeded = false;
	if (bundle.palettePresent)
		paletteChangeNeeded = !project.hasCustomPalette || project.customPalette.bytes != declaredPalette.bytes;
	else
		paletteChangeNeeded = capture.needsCustom && !project.hasCustomPalette;
	result.paletteApplied = paletteChangeNeeded;

	struct Planned
	{
		int id = -1;
		IndexedImage image;
		enum class Action { Edited, Reverted, Unchanged } action = Action::Unchanged;
		uint64_t changedPixels = 0;
	};
	std::vector<Planned> plans;
	plans.reserve(inputs.size());
	for (DecodedInput& input : inputs)
	{
		const int id = input.id;
		const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
		IndexedImage decoded;
		if (input.indexed)
		{
			decoded = std::move(input.image);
		}
		else
		{
			std::string rgbaError;
			if (!rgbaToIndicesExact(input.rgba, targetPngPalette, decoded, &rgbaError))
			{
				setError(error, "bundle sprite " + std::to_string(id) +
					" RGBA PNG cannot be mapped losslessly to palette indices: " + rgbaError);
				return false;
			}
		}
		if (decoded.width != sprite.width || decoded.height != sprite.height)
		{
			setError(error, "bundle sprite " + std::to_string(id) + " dimensions do not match the project");
			return false;
		}
		const int64_t expectedSize = static_cast<int64_t>(sprite.width) * static_cast<int64_t>(sprite.height);
		if (static_cast<int64_t>(decoded.indices.size()) != expectedSize)
		{
			setError(error, "bundle sprite " + std::to_string(id) + " has an invalid pixel count");
			return false;
		}

		// Probe representability on a copy of the .cg parser before touching edits.
		{
			CgFile probe = project.cgFile;
			CgBitmap candidate;
			candidate.width = decoded.width;
			candidate.height = decoded.height;
			candidate.pixels = decoded.indices;
			std::string probeError;
			if (!probe.writeImage(static_cast<size_t>(id), candidate, &probeError))
			{
				setError(error, "bundle sprite " + std::to_string(id) + " cannot be represented: " + probeError);
				return false;
			}
		}

		CgBitmap original;
		std::string originalError;
		if (!project.cgFile.readImage(static_cast<size_t>(id), original, &originalError))
		{
			setError(error, "bundle sprite " + std::to_string(id) + ": " + originalError);
			return false;
		}
		uint64_t diffOriginal = 0;
		if (original.pixels.size() != decoded.indices.size())
		{
			setError(error, "bundle sprite " + std::to_string(id) + " pixel count mismatch");
			return false;
		}
		for (size_t i = 0; i < decoded.indices.size(); ++i)
			if (decoded.indices[i] != original.pixels[i])
				++diffOriginal;

		Planned plan;
		plan.id = id;
		plan.image = std::move(decoded);
		plan.changedPixels = diffOriginal;
		const bool currentlyModified = isModified(project, id);
		bool equalsCurrent = false;
		if (!currentlyModified)
		{
			equalsCurrent = diffOriginal == 0;
		}
		else
		{
			IndexedImage current;
			bool modified = false;
			std::string currentError;
			if (!loadWorkingSprite(project, id, current, modified, &currentError))
			{
				setError(error, "bundle sprite " + std::to_string(id) + ": " + currentError);
				return false;
			}
			equalsCurrent = modified && current.indices == plan.image.indices &&
				current.width == plan.image.width && current.height == plan.image.height;
		}
		if (equalsCurrent)
		{
			plan.action = Planned::Action::Unchanged;
			result.unchangedIds.push_back(id);
		}
		else if (diffOriginal == 0)
		{
			plan.action = Planned::Action::Reverted;
			result.revertedIds.push_back(id);
		}
		else
		{
			plan.action = Planned::Action::Edited;
			result.editedIds.push_back(id);
			result.changedPixels += diffOriginal;
		}
		if (currentlyModified && !equalsCurrent && !options.overwriteExistingEdits)
		{
			setError(error, "bundle import would overwrite existing edit for sprite " + std::to_string(id) +
				"; pass --force (CLI) or allow_overwrite+confirm_overwrite (MCP)");
			return false;
		}
		plans.push_back(std::move(plan));
	}
	result.edited = result.editedIds.size();
	result.reverted = result.revertedIds.size();
	result.unchanged = result.unchangedIds.size();
	if (options.dryRun)
		return true;

	struct Backup
	{
		int id = -1;
		std::string path;
		bool existed = false;
		std::vector<uint8_t> bytes;
	};
	std::vector<Backup> backups;
	bool touched = false;
	std::string detail;
	if (!fs::createDirectories(fs::join(project.root, "edits/sprites"), &detail))
	{
		setError(error, detail);
		return false;
	}
	for (const Planned& plan : plans)
	{
		if (plan.action == Planned::Action::Unchanged)
			continue;
		Backup backup;
		backup.id = plan.id;
		backup.path = editedSpritePath(project, plan.id);
		backup.existed = fs::exists(backup.path);
		if (backup.existed && !fs::readFile(backup.path, backup.bytes, &detail))
		{
			setError(error, "cannot back up existing edit for sprite " + std::to_string(plan.id) + ": " + detail);
			return false;
		}
		backups.push_back(std::move(backup));
	}
	auto rollback = [&]() {
		for (const Backup& backup : backups)
		{
			if (backup.existed)
			{
				std::string ignored;
				fs::writeFile(backup.path, backup.bytes, &ignored);
			}
			else
			{
				std::string ignored;
				if (fs::exists(backup.path))
					fs::removeFile(backup.path, &ignored);
			}
		}
	};
	for (const Planned& plan : plans)
	{
		if (plan.action == Planned::Action::Unchanged)
			continue;
		const std::string editPath = editedSpritePath(project, plan.id);
		if (plan.action == Planned::Action::Reverted)
		{
			if (fs::exists(editPath))
			{
				if (!fs::removeFile(editPath, &detail))
				{
					rollback();
					setError(error, "cannot remove edit for sprite " + std::to_string(plan.id) + ": " + detail);
					return false;
				}
			}
			touched = true;
			continue;
		}
		IndexedImage normalized = plan.image;
		normalized.palette = targetPngPalette;
		std::vector<uint8_t> pngBytes;
		if (!encodePngIndexed(normalized, pngBytes, &detail))
		{
			rollback();
			setError(error, "cannot encode sprite " + std::to_string(plan.id) + ": " + detail);
			return false;
		}
		if (!fs::writeFile(editPath, pngBytes, &detail))
		{
			rollback();
			setError(error, "cannot write edit for sprite " + std::to_string(plan.id) + ": " + detail);
			return false;
		}
		touched = true;
	}
	if (touched && !writeEditsIndex(project, &detail))
	{
		rollback();
		std::string ignored;
		writeEditsIndex(project, &ignored);
		setError(error, "cannot update edits index: " + detail);
		return false;
	}
	if (paletteChangeNeeded)
	{
		std::string paletteError;
		const bool applied = bundle.palettePresent
			? setProjectPaletteRow(project, declaredPalette, declaredInfo, &paletteError)
			: applyPngPaletteCapture(project, capture, &paletteError);
		if (!applied)
		{
			if (touched)
			{
				rollback();
				std::string ignored;
				writeEditsIndex(project, &ignored);
			}
			setError(error, "cannot apply bundle palette: " + paletteError);
			return false;
		}
	}
	return true;
}

bool validateBundle(const Project& project, const std::string& bundlePath, const std::string& format,
	bool acceptRgba, BundleValidationResult& result, std::string* error)
{
	result = BundleValidationResult{};
	result.acceptRgba = acceptRgba;
	result.projectCharacterId = project.characterId;
	result.path = bundlePath.empty() ? bundlePath : fs::absolute(bundlePath);

	if (!fs::exists(bundlePath))
	{
		setError(error, "bundle does not exist: " + bundlePath);
		return false;
	}
	std::string resolvedFormat;
	if (!resolveBundleFormat(format, bundlePath, resolvedFormat, error))
		return false;
	result.format = resolvedFormat;

	auto addBundleIssue = [&](const std::string& code, const std::string& severity,
		const std::string& scope, const std::string& file, const std::string& message) {
		BundleIssue issue;
		issue.code = code;
		issue.severity = severity;
		issue.scope = scope;
		issue.file = file;
		issue.message = message;
		result.issues.push_back(std::move(issue));
	};
	auto addSpriteIssue = [&](BundleSpriteValidation& sprite, const std::string& code,
		const std::string& severity, const std::string& message) {
		BundleIssue issue;
		issue.code = code;
		issue.severity = severity;
		issue.scope = "sprite";
		issue.spriteId = sprite.id;
		issue.file = sprite.file;
		issue.message = message;
		sprite.issues.push_back(std::move(issue));
	};
	auto finish = [&]() {
		size_t errors = 0;
		size_t warnings = 0;
		auto tally = [&](const std::vector<BundleIssue>& issues) {
			for (const BundleIssue& issue : issues)
			{
				if (issue.severity == "warning")
					++warnings;
				else
					++errors;
			}
		};
		tally(result.issues);
		result.validSpriteCount = 0;
		result.invalidSpriteCount = 0;
		for (BundleSpriteValidation& sprite : result.sprites)
		{
			tally(sprite.issues);
			bool spriteValid = true;
			for (const BundleIssue& issue : sprite.issues)
				if (issue.severity != "warning")
					spriteValid = false;
			sprite.valid = spriteValid;
			if (spriteValid)
				++result.validSpriteCount;
			else
				++result.invalidSpriteCount;
		}
		result.spriteCount = result.sprites.size();
		result.errorCount = errors;
		result.warningCount = warnings;
		result.valid = errors == 0;
	};

	std::vector<ArchiveEntry> entries;
	std::string detail;
	if (!readBundleEntries(bundlePath, resolvedFormat, entries, &detail))
	{
		addBundleIssue("archive_invalid", "error", "bundle", "", "bundle archive cannot be read safely: " + detail);
		finish();
		return true;
	}

	std::map<std::string, size_t> index;
	for (size_t i = 0; i < entries.size(); ++i)
	{
		const std::string key = lowerCopy(entries[i].name);
		if (!index.emplace(key, i).second)
			addBundleIssue("duplicate_entry", "error", "bundle", entries[i].name,
				"bundle contains duplicate entry '" + entries[i].name + "'");
	}

	const auto manifestIt = index.find("manifest.json");
	if (manifestIt == index.end())
	{
		addBundleIssue("manifest_missing", "error", "bundle", "manifest.json",
			"bundle is missing manifest.json (required at the archive root)");
		finish();
		return true;
	}

	BundleManifest manifest;
	std::string manifestError;
	if (!parseManifest(entries[manifestIt->second].data, manifest, &manifestError))
	{
		addBundleIssue("manifest_invalid", "error", "manifest", "manifest.json",
			manifestError.empty() ? std::string("manifest.json is invalid") : manifestError);
		finish();
		return true;
	}
	result.characterId = manifest.characterId;

	if (manifest.characterId != project.characterId)
		addBundleIssue("character_mismatch", "error", "bundle", "manifest.json",
			"bundle is for " + manifest.characterId + " but the project is " + project.characterId +
			"; bundle import would refuse it");
	if (manifest.sprites.empty())
		addBundleIssue("no_sprites", "error", "bundle", "manifest.json",
			"bundle contains no sprites");

	std::set<std::string> allowed;
	allowed.insert("manifest.json");

	const auto paletteIt = index.find("palette/palette.pal");
	const ArchiveEntry* paletteEntry = paletteIt == index.end() ? nullptr : &entries[paletteIt->second];
	bool haveDeclaredPalette = false;
	bool paletteDeclarationBroken = false;
	PaletteRow declaredPalette;
	if (!manifest.paletteFile.empty())
		allowed.insert(lowerCopy(manifest.paletteFile));
	if (manifest.customPalette && manifest.paletteFile.empty())
	{
		paletteDeclarationBroken = true;
		addBundleIssue("palette_declaration", "error", "palette", "manifest.json",
			"manifest declares a custom palette but does not list palette.file");
	}
	if (!manifest.paletteFile.empty())
	{
		if (paletteEntry == nullptr)
		{
			paletteDeclarationBroken = true;
			addBundleIssue("palette_missing", "error", "palette", manifest.paletteFile,
				"manifest lists missing palette file '" + manifest.paletteFile + "'");
		}
		else
		{
			PaletteInfo info;
			std::string paletteError;
			if (!pal::parseFile(paletteEntry->data, declaredPalette, &info, &paletteError))
			{
				paletteDeclarationBroken = true;
				addBundleIssue("palette_invalid", "error", "palette", manifest.paletteFile,
					"bundle palette file is invalid: " + paletteError);
			}
			else
				haveDeclaredPalette = true;
		}
	}
	else if (paletteEntry != nullptr)
	{
		allowed.insert("palette/palette.pal");
		paletteDeclarationBroken = true;
		addBundleIssue("palette_unexpected", "error", "palette", "palette/palette.pal",
			"bundle contains palette/palette.pal but manifest does not declare it");
	}

	// Analyse indexed sprite palettes before validating RGBA sprites so RGBA
	// colours are mapped against the same palette importBundle will use:
	// the declared bundle palette, or the palette captured from indexed PNGs.
	struct PalettePreIssue
	{
		bool present = false;
		std::string code;
		std::string message;
	};
	std::vector<PalettePreIssue> palettePreIssues(manifest.sprites.size());
	PaletteRow validationPalette;
	validationPalette.bytes = activePalette(project);
	for (int i = 0; i < 256; ++i)
		validationPalette.bytes[static_cast<size_t>(i) * 4 + 3] = 255;
	PngPaletteCapture capture;
	beginPngPaletteCapture(project, capture);
	if (haveDeclaredPalette && !paletteDeclarationBroken)
	{
		validationPalette = declaredPalette;
		for (size_t i = 0; i < manifest.sprites.size(); ++i)
		{
			const BundleManifestEntry& manifestSprite = manifest.sprites[i];
			const auto entryIt = index.find(lowerCopy(manifestSprite.file));
			if (entryIt == index.end())
				continue;
			const ArchiveEntry& entry = entries[entryIt->second];
			int colorType = -1;
			int bitDepth = 0;
			int width = 0;
			int height = 0;
			if (!pngHeaderInfo(entry.data, colorType, bitDepth, width, height, &detail))
				continue;
			if (colorType != 3 || bitDepth != 8)
				continue;
			IndexedImage decoded;
			if (!decodePngIndexed(entry.data, decoded, &detail))
				continue;
			PaletteMismatch mismatch;
			if (findPaletteMismatch(decoded, declaredPalette, mismatch))
			{
				palettePreIssues[i].present = true;
				palettePreIssues[i].code = "palette_mismatch";
				palettePreIssues[i].message = describePaletteMismatch(manifestSprite.id, mismatch,
					"declared palette/palette.pal",
					"export the sprites with the declared palette or remove the palette declaration");
			}
		}
	}
	else if (!paletteDeclarationBroken)
	{
		for (size_t i = 0; i < manifest.sprites.size(); ++i)
		{
			const BundleManifestEntry& manifestSprite = manifest.sprites[i];
			const auto entryIt = index.find(lowerCopy(manifestSprite.file));
			if (entryIt == index.end())
				continue;
			const ArchiveEntry& entry = entries[entryIt->second];
			int colorType = -1;
			int bitDepth = 0;
			int width = 0;
			int height = 0;
			if (!pngHeaderInfo(entry.data, colorType, bitDepth, width, height, &detail))
				continue;
			if (colorType != 3 || bitDepth != 8)
				continue;
			IndexedImage decoded;
			if (!decodePngIndexed(entry.data, decoded, &detail))
				continue;
			std::string captureError;
			if (!addIndexedImageToPaletteCapture(capture, decoded, &captureError))
			{
				palettePreIssues[i].present = true;
				palettePreIssues[i].code = project.hasCustomPalette ? "palette_mismatch" : "palette_inconsistent";
				palettePreIssues[i].message = "bundle sprite " + std::to_string(manifestSprite.id) + ": " +
					captureError;
			}
		}
		if (!project.hasCustomPalette)
			validationPalette = capture.row;
	}
	const std::array<uint8_t, 1024> pngPalette = pngPaletteFromRow(validationPalette);
	for (size_t manifestIndex = 0; manifestIndex < manifest.sprites.size(); ++manifestIndex)
	{
		const BundleManifestEntry& manifestSprite = manifest.sprites[manifestIndex];
		BundleSpriteValidation sprite;
		sprite.id = manifestSprite.id;
		sprite.name = manifestSprite.name;
		sprite.file = manifestSprite.file;
		sprite.manifestWidth = manifestSprite.width;
		sprite.manifestHeight = manifestSprite.height;
		allowed.insert(lowerCopy(manifestSprite.file));

		const SpriteEntry* projectSprite = nullptr;
		if (manifestSprite.id < 0 ||
			static_cast<size_t>(manifestSprite.id) >= project.catalog.sprites.size())
		{
			addSpriteIssue(sprite, "sprite_id_out_of_range", "error",
				"manifest sprite id " + std::to_string(manifestSprite.id) +
				" is out of range for project " + project.characterId + " (" +
				std::to_string(project.catalog.sprites.size()) + " images)");
		}
		else
		{
			projectSprite = &project.catalog.sprites[static_cast<size_t>(manifestSprite.id)];
			sprite.projectSpriteFound = true;
			sprite.projectWidth = projectSprite->width;
			sprite.projectHeight = projectSprite->height;
			if (!projectSprite->editable)
				addSpriteIssue(sprite, "sprite_not_editable", "error",
					"project sprite " + std::to_string(manifestSprite.id) + " is not editable: " +
					projectSprite->issue);
			if (manifestSprite.width != projectSprite->width ||
				manifestSprite.height != projectSprite->height)
			{
				addSpriteIssue(sprite, "dimensions_project_mismatch", "error",
					"manifest dimensions " + std::to_string(manifestSprite.width) + "x" +
					std::to_string(manifestSprite.height) + " do not match project sprite " +
					std::to_string(manifestSprite.id) + " (" + std::to_string(projectSprite->width) + "x" +
					std::to_string(projectSprite->height) + ")");
			}
		}

		const auto entryIt = index.find(lowerCopy(manifestSprite.file));
		const ArchiveEntry* entry = entryIt == index.end() ? nullptr : &entries[entryIt->second];
		if (entry == nullptr)
		{
			addSpriteIssue(sprite, "missing_file", "error",
				"bundle manifest lists missing file '" + manifestSprite.file + "'");
			result.sprites.push_back(std::move(sprite));
			continue;
		}
		sprite.present = true;
		if (palettePreIssues[manifestIndex].present)
			addSpriteIssue(sprite, palettePreIssues[manifestIndex].code, "error",
				palettePreIssues[manifestIndex].message);

		sprite.sizeMatches = entry->data.size() == manifestSprite.size;
		if (!sprite.sizeMatches)
			addSpriteIssue(sprite, "manifest_size_mismatch", "warning",
				"file size " + std::to_string(entry->data.size()) + " does not match manifest size " +
				std::to_string(manifestSprite.size) + " (import ignores manifest size)");
		const std::string actualSha = sha256Hex(entry->data);
		sprite.hashMatches = actualSha == manifestSprite.sha256;
		if (!sprite.hashMatches)
			addSpriteIssue(sprite, "manifest_hash_mismatch", "warning",
				"file sha256 " + actualSha + " differs from manifest sha256 " + manifestSprite.sha256 +
				" (modified after export; import still accepts the PNG)");

		int colorType = -1;
		int bitDepth = 0;
		int width = 0;
		int height = 0;
		if (!pngHeaderInfo(entry->data, colorType, bitDepth, width, height, &detail))
		{
			addSpriteIssue(sprite, "png_invalid", "error", "entry is not a valid PNG: " + detail);
			result.sprites.push_back(std::move(sprite));
			continue;
		}
		sprite.actualWidth = width;
		sprite.actualHeight = height;
		sprite.colorType = colorType;
		sprite.bitDepth = bitDepth;
		sprite.indexed = colorType == 3 && bitDepth == 8;
		if (width != manifestSprite.width || height != manifestSprite.height)
		{
			addSpriteIssue(sprite, "dimensions_manifest_mismatch", "error",
				"PNG dimensions " + std::to_string(width) + "x" + std::to_string(height) +
				" do not match manifest (" + std::to_string(manifestSprite.width) + "x" +
				std::to_string(manifestSprite.height) + ")");
		}

		std::vector<uint8_t> pixelIndices;
		int decodedWidth = 0;
		int decodedHeight = 0;
		bool havePixels = false;
		if (sprite.indexed)
		{
			IndexedImage decoded;
			std::string decodeError;
			if (!decodePngIndexed(entry->data, decoded, &decodeError))
			{
				addSpriteIssue(sprite, "png_decode_failed", "error",
					"cannot decode 8-bit palette-indexed PNG: " + decodeError);
			}
			else if (decoded.width != width || decoded.height != height ||
				decoded.indices.size() != static_cast<size_t>(width) * static_cast<size_t>(height))
			{
				addSpriteIssue(sprite, "png_decode_failed", "error",
					"decoded PNG dimensions or pixel count do not match its header");
			}
			else
			{
				decodedWidth = decoded.width;
				decodedHeight = decoded.height;
				pixelIndices = std::move(decoded.indices);
				havePixels = true;
			}
		}
		else
		{
			RgbaImage rgba;
			std::string rgbaError;
			const bool rgbaDecoded = decodePngRgba(entry->data, rgba, &rgbaError);
			if (!rgbaDecoded)
			{
				addSpriteIssue(sprite, "png_decode_failed", "error",
					"cannot decode PNG pixels: " + rgbaError);
			}
			RgbaDiagnostic diagnostic;
			if (rgbaDecoded)
			{
				diagnostic = diagnoseRgba(rgba, pngPalette);
				sprite.semiTransparentPixels = diagnostic.semiTransparentPixels;
				sprite.unmatchedColors = diagnostic.unmatched.size();
				sprite.unmatchedPixels = diagnostic.unmatchedPixels;
				sprite.ambiguousColors = diagnostic.ambiguous.size();
				sprite.ambiguousPixels = diagnostic.ambiguousPixels;
				if (diagnostic.semiTransparentPixels > 0)
				{
					std::string message = std::to_string(diagnostic.semiTransparentPixels) +
						" semi-transparent pixel(s) (alpha 1..254) are not supported; use alpha 0 or 255 (first at ";
					for (size_t i = 0; i < diagnostic.semiSamples.size(); ++i)
					{
						if (i != 0)
							message += ", ";
						message += "(" + std::to_string(diagnostic.semiSamples[i].first) + "," +
							std::to_string(diagnostic.semiSamples[i].second) + ")";
					}
					if (diagnostic.semiTransparentPixels > diagnostic.semiSamples.size())
						message += ", ...";
					message += ")";
					addSpriteIssue(sprite, "rgba_semi_transparent", "error", message);
				}
				if (diagnostic.unmatchedPixels > 0)
				{
					addSpriteIssue(sprite, "rgba_unmatched_colours", "error",
						std::to_string(diagnostic.unmatchedPixels) + " pixel(s) across " +
						std::to_string(diagnostic.unmatched.size()) +
						" colour(s) are not in the 256-entry sprite palette: " +
						rgbaColourSamples(diagnostic.unmatched, false) +
						"; map them to the active palette or use an indexed PNG");
				}
				if (diagnostic.ambiguousPixels > 0)
				{
					addSpriteIssue(sprite, "rgba_ambiguous_colours", "error",
						std::to_string(diagnostic.ambiguousPixels) + " pixel(s) across " +
						std::to_string(diagnostic.ambiguous.size()) +
						" colour(s) match multiple palette indices: " +
						rgbaColourSamples(diagnostic.ambiguous, true) +
						"; use an indexed PNG to disambiguate");
				}
			}
			if (!acceptRgba)
			{
				std::string message = "PNG is colour type " + std::to_string(colorType) + " at bit depth " +
					std::to_string(bitDepth) +
					"; bundle import requires an 8-bit palette-indexed PNG (colour type 3, bit depth 8)";
				if (rgbaDecoded && diagnostic.exact())
					message += "; colours map exactly to the active palette, so --accept-rgba / accept_rgba=true would allow this PNG";
				addSpriteIssue(sprite, "not_indexed", "error", message);
			}
			if (rgbaDecoded && diagnostic.exact())
			{
				IndexedImage mapped;
				std::string mapError;
				if (rgbaToIndicesExact(rgba, pngPalette, mapped, &mapError))
				{
					decodedWidth = mapped.width;
					decodedHeight = mapped.height;
					pixelIndices = std::move(mapped.indices);
					havePixels = true;
					sprite.mappedFromRgba = acceptRgba;
				}
				else
				{
					addSpriteIssue(sprite, "png_decode_failed", "error",
						"RGBA mapping failed after diagnostics: " + mapError);
				}
			}
		}

		if (havePixels)
		{
			sprite.pixelCount = pixelIndices.size();
			if (decodedWidth != width || decodedHeight != height ||
				pixelIndices.size() != static_cast<size_t>(width) * static_cast<size_t>(height))
			{
				addSpriteIssue(sprite, "png_decode_failed", "error",
					"decoded pixel grid does not match the PNG header dimensions");
			}
			else if (projectSprite != nullptr && projectSprite->editable &&
				width == projectSprite->width && height == projectSprite->height)
			{
				const size_t expected = static_cast<size_t>(projectSprite->width) *
					static_cast<size_t>(projectSprite->height);
				const std::vector<uint8_t> coverage =
					project.cgFile.imageCoverage(static_cast<size_t>(sprite.id));
				if (coverage.size() != expected)
				{
					addSpriteIssue(sprite, "write_probe_failed", "error",
						"project .cg does not expose editable alignment coverage for sprite " +
						std::to_string(sprite.id));
				}
				else
				{
					std::string samples;
					size_t sampleCount = 0;
					for (int y = 0; y < projectSprite->height; ++y)
					{
						for (int x = 0; x < projectSprite->width; ++x)
						{
							const size_t pixel = static_cast<size_t>(y) *
								static_cast<size_t>(projectSprite->width) + static_cast<size_t>(x);
							if (coverage[pixel] == 0 && pixelIndices[pixel] != 0)
							{
								++sprite.outsideSpanNonZero;
								if (sampleCount < 8)
								{
									if (sampleCount != 0)
										samples += ", ";
									samples += "(" + std::to_string(x) + "," + std::to_string(y) + ")";
									++sampleCount;
								}
							}
						}
					}
					if (sprite.outsideSpanNonZero > 0)
					{
						if (sprite.outsideSpanNonZero > sampleCount)
							samples += ", ...";
						addSpriteIssue(sprite, "outside_alignment_span", "error",
							std::to_string(sprite.outsideSpanNonZero) +
							" non-zero pixel(s) are outside the stored alignment spans (implicitly transparent) "
							"and must keep index 0; first: " + samples);
					}
					CgFile probe = project.cgFile;
					CgBitmap candidate;
					candidate.width = width;
					candidate.height = height;
					candidate.pixels = pixelIndices;
					std::string probeError;
					const bool representable = probe.writeImage(static_cast<size_t>(sprite.id), candidate, &probeError);
					sprite.representable = representable;
					if (!representable && sprite.outsideSpanNonZero == 0)
						addSpriteIssue(sprite, "write_probe_failed", "error",
							"cannot be written into project .cg: " + probeError);

					CgBitmap original;
					std::string originalError;
					if (!project.cgFile.readImage(static_cast<size_t>(sprite.id), original, &originalError))
					{
						addSpriteIssue(sprite, "original_read_failed", "error",
							"cannot read original sprite pixels from project .cg: " + originalError);
					}
					else if (original.pixels.size() != pixelIndices.size())
					{
						addSpriteIssue(sprite, "original_read_failed", "error",
							"original sprite pixel count does not match the PNG");
					}
					else
					{
						for (size_t i = 0; i < pixelIndices.size(); ++i)
							if (pixelIndices[i] != original.pixels[i])
								++sprite.changedPixels;
					}
				}
			}
		}
		result.sprites.push_back(std::move(sprite));
	}

	for (const ArchiveEntry& entry : entries)
	{
		if (allowed.count(lowerCopy(entry.name)) == 0)
		{
			addBundleIssue("unexpected_entry", "error", "bundle", entry.name,
				"bundle contains unexpected entry '" + entry.name +
				"' (only manifest.json, declared sprites/NNNN.png and declared palette/palette.pal are allowed)");
		}
	}

	finish();
	return true;
}

} // namespace uni2
