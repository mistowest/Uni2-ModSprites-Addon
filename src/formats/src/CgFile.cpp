#include "sprite/CgFile.h"

#include "sprite/Common.h"

#include <algorithm>
#include <cstring>

namespace uni2 {

namespace {

constexpr char kMagic[] = "BMP Cutter3";
constexpr size_t kMagicBytes = 11;

// Layout observed in the stock `chr007.cg` and read the same way by
// UNI2-IM (`src/Game/Customize/CgImage.cpp`):
//   0x00  magic "BMP Cutter3" (11 bytes), zero padding to 0x10
//   0x10  uint32 (1)
//   0x14  embedded 256-entry palette region (1024 bytes)
//   0x2014 table: { pages, unknown, alignCount, imageCount, 8 zero dwords }
//   0x2044 image offset table: 3000 uint32 slots
//   then  uint32 alignment table offset
constexpr size_t kHeaderBytes = 0x10;
constexpr size_t kPaletteOffset = 0x14;
constexpr size_t kEmbeddedPaletteRegionBytes = 0x800 * 4;
constexpr size_t kEmbeddedPaletteBytes = 256 * 4;
constexpr size_t kTableOffset = kHeaderBytes + sizeof(uint32_t) + kEmbeddedPaletteRegionBytes;
constexpr size_t kTableHeaderBytes = 48;
constexpr size_t kIndexCount = 3000;
constexpr size_t kImageHeaderBytes = 72;
constexpr size_t kNameBytes = 32;
constexpr size_t kAlignmentBytes = 24;
constexpr size_t kDataStart = kTableOffset + kTableHeaderBytes + kIndexCount * 4 + 4;

constexpr uint32_t kMaxAlignments = 4'000'000;
constexpr int32_t kMaxBoundsExtent = 8192;
constexpr uint32_t kMaxPages = 65'535;

int32_t readI16(const uint8_t* p)
{
	const uint16_t raw = readU16(p);
	int16_t value = 0;
	std::memcpy(&value, &raw, sizeof(value));
	return value;
}

struct SpanRange
{
	size_t begin = 0;
	size_t end = 0;
};

} // namespace

std::vector<CgAlignmentInfo> CgFile::imageAlignments(size_t imageIndex) const
{
	if (imageIndex >= m_imageAlignments.size())
		return {};
	return m_imageAlignments[imageIndex];
}

std::vector<std::pair<size_t, size_t>> CgFile::imageSpans(size_t imageIndex) const
{
	if (imageIndex >= m_imageSpans.size())
		return {};
	return m_imageSpans[imageIndex];
}

bool CgFile::parse(std::vector<uint8_t> data, std::string* error)
{
	*this = CgFile{};
	m_data = std::move(data);

	if (m_data.size() < kDataStart)
	{
		setError(error, "file is too small to be a BMP Cutter3 container (" + std::to_string(m_data.size()) + " bytes)");
		return false;
	}

	if (std::memcmp(m_data.data(), kMagic, kMagicBytes) != 0)
	{
		setError(error, "missing 'BMP Cutter3' signature");
		return false;
	}

	std::memcpy(m_embeddedPalette.data(), m_data.data() + kPaletteOffset, kEmbeddedPaletteBytes);

	const uint8_t* const table = m_data.data() + kTableOffset;
	m_stats.pages = readU32(table + 0);
	m_stats.tableUnknown = readU32(table + 4);
	m_stats.alignCount = readU32(table + 8);
	m_stats.imageCount = readU32(table + 12);
	m_stats.fileBytes = m_data.size();

	if (m_stats.imageCount == 0 || m_stats.imageCount >= kIndexCount)
	{
		setError(error, "invalid image count " + std::to_string(m_stats.imageCount));
		return false;
	}
	if (m_stats.alignCount > kMaxAlignments)
	{
		setError(error, "invalid alignment count " + std::to_string(m_stats.alignCount));
		return false;
	}
	if (m_stats.pages > kMaxPages)
	{
		setError(error, "invalid page count " + std::to_string(m_stats.pages));
		return false;
	}

	const size_t indicesOffset = kTableOffset + kTableHeaderBytes;
	const size_t alignOffsetField = indicesOffset + kIndexCount * 4;
	const uint32_t alignOffset = readU32(m_data.data() + alignOffsetField);

	if (static_cast<uint64_t>(alignOffset) + static_cast<uint64_t>(m_stats.alignCount) * kAlignmentBytes > m_data.size())
	{
		setError(error, "alignment table lies outside the file");
		return false;
	}

	m_alignments.resize(m_stats.alignCount);
	for (uint32_t i = 0; i < m_stats.alignCount; ++i)
	{
		const uint8_t* const p = m_data.data() + alignOffset + static_cast<size_t>(i) * kAlignmentBytes;
		CgAlignmentInfo& a = m_alignments[i];
		a.x = readI32(p);
		a.y = readI32(p + 4);
		a.width = readI32(p + 8);
		a.height = readI32(p + 12);
		a.sourceX = static_cast<int16_t>(readI16(p + 16));
		a.sourceY = static_cast<int16_t>(readI16(p + 18));
		a.sourceImage = static_cast<int16_t>(readI16(p + 20));
		a.copyFlag = static_cast<int16_t>(readI16(p + 22));

		if (a.width < 0 || a.height < 0 || a.width > kMaxBoundsExtent || a.height > kMaxBoundsExtent)
		{
			setError(error, "alignment " + std::to_string(i) + " has invalid dimensions");
			return false;
		}
	}

	m_images.resize(m_stats.imageCount);
	m_imageAlignments.resize(m_stats.imageCount);
	m_imageSpans.resize(m_stats.imageCount);

	bool anyCopyFlag = false;
	bool anyUnsupported = false;
	uint64_t pixelBytes = 0;
	uint32_t outOfBounds = 0;
	std::vector<SpanRange> spans;

	for (uint32_t i = 0; i < m_stats.imageCount; ++i)
	{
		const uint32_t imageOffset = readU32(m_data.data() + indicesOffset + static_cast<size_t>(i) * 4);
		CgImageInfo info;

		if (imageOffset == 0)
		{
			info.unused = true;
			info.supported = false;
			info.issue = "empty table slot (offset 0)";
			++m_stats.unusedImages;
			m_images[i] = std::move(info);
			continue;
		}

		if (static_cast<uint64_t>(imageOffset) + kImageHeaderBytes > m_data.size())
		{
			setError(error, "image " + std::to_string(i) + " has an invalid offset");
			return false;
		}

		const uint8_t* const p = m_data.data() + imageOffset;
		info.headerOffset = imageOffset;
		info.pixelOffset = imageOffset + kImageHeaderBytes;

		size_t nameLength = 0;
		while (nameLength < kNameBytes && p[nameLength] != 0)
			++nameLength;
		info.name.assign(reinterpret_cast<const char*>(p), nameLength);

		const uint8_t* const v = p + kNameBytes;
		info.typeId = readI32(v + 0);
		info.canvasWidth = readI32(v + 4);
		info.canvasHeight = readI32(v + 8);
		info.bpp = readI32(v + 12);
		info.boundsX1 = readI32(v + 16);
		info.boundsY1 = readI32(v + 20);
		info.boundsX2 = readI32(v + 24);
		info.boundsY2 = readI32(v + 28);
		info.alignStart = readU32(v + 32);
		info.alignLength = readU32(v + 36);

		if (info.typeId == -1)
		{
			info.unused = true;
			info.supported = false;
			info.issue = "unused image (typeId -1)";
			++m_stats.unusedImages;
			m_images[i] = std::move(info);
			continue;
		}

		// Only inline 8bpp palette-indexed images (typeId 0) are understood
		// completely. Everything else is catalogued as read-only metadata so
		// that one exotic slot never makes the whole archive unreadable.
		if (info.typeId != 0 || info.bpp != 8)
		{
			info.supported = false;
			info.issue = "unsupported image encoding (typeId " + std::to_string(info.typeId) +
				", bpp " + std::to_string(info.bpp) + ")";
			++m_stats.unsupportedImages;
			anyUnsupported = true;
			m_images[i] = std::move(info);
			continue;
		}

		const int64_t width = static_cast<int64_t>(info.boundsX2) - info.boundsX1 + 1;
		const int64_t height = static_cast<int64_t>(info.boundsY2) - info.boundsY1 + 1;
		if (width <= 0 || height <= 0 || width > kMaxBoundsExtent || height > kMaxBoundsExtent)
		{
			setError(error, "image " + std::to_string(i) + " (" + info.name + ") has invalid bounds");
			return false;
		}
		if (static_cast<uint64_t>(info.alignStart) + info.alignLength > m_stats.alignCount)
		{
			setError(error, "image " + std::to_string(i) + " (" + info.name + ") references alignments outside the table");
			return false;
		}

		info.supported = true;
		uint64_t cursor = 0;
		m_imageAlignments[i].reserve(info.alignLength);

		for (uint32_t k = 0; k < info.alignLength; ++k)
		{
			CgAlignmentInfo a = m_alignments[info.alignStart + k];
			const uint64_t bytes = static_cast<uint64_t>(a.width) * static_cast<uint64_t>(a.height);

			if (info.pixelOffset + cursor + bytes > m_data.size())
			{
				setError(error, "image " + std::to_string(i) + " (" + info.name + ") has pixel data outside the file");
				return false;
			}

			a.dataOffset = info.pixelOffset + static_cast<size_t>(cursor);
			cursor += bytes;

			if (a.copyFlag != 0)
				anyCopyFlag = true;

			if (a.width > 0 && a.height > 0)
			{
				if (a.x < info.boundsX1 || a.y < info.boundsY1 ||
					static_cast<int64_t>(a.x) + a.width - 1 > info.boundsX2 ||
					static_cast<int64_t>(a.y) + a.height - 1 > info.boundsY2)
				{
					++outOfBounds;
				}

				spans.push_back(SpanRange{ a.dataOffset, a.dataOffset + static_cast<size_t>(bytes) });
				m_imageSpans[i].emplace_back(a.dataOffset, a.dataOffset + static_cast<size_t>(bytes));
			}

			m_imageAlignments[i].push_back(a);
		}

		pixelBytes += cursor;
		m_images[i] = std::move(info);
	}

	std::sort(spans.begin(), spans.end(), [](const SpanRange& a, const SpanRange& b) { return a.begin < b.begin; });

	uint32_t overlaps = 0;
	for (size_t i = 1; i < spans.size(); ++i)
	{
		if (spans[i].begin < spans[i - 1].end)
			++overlaps;
	}

	m_stats.pixelBytes = pixelBytes;
	m_stats.overlappingSpans = overlaps;
	m_stats.outOfBoundsSpans = outOfBounds;
	m_stats.inPlaceSafe = overlaps == 0 && outOfBounds == 0 && !anyCopyFlag && !anyUnsupported;

	return true;
}

bool CgFile::readImage(size_t index, CgBitmap& out, std::string* error) const
{
	out = CgBitmap{};

	if (index >= m_images.size())
	{
		setError(error, "image index out of range");
		return false;
	}

	const CgImageInfo& info = m_images[index];
	if (!info.supported)
	{
		setError(error, "image " + std::to_string(index) + " is not editable 8bpp typeId 0 data (" + info.issue + ")");
		return false;
	}

	const int width = info.width();
	const int height = info.height();

	out.width = width;
	out.height = height;
	out.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);

	for (const CgAlignmentInfo& a : m_imageAlignments[index])
	{
		if (a.width <= 0 || a.height <= 0)
			continue;

		const int dx = a.x - info.boundsX1;
		for (int row = 0; row < a.height; ++row)
		{
			const int dy = (a.y - info.boundsY1) + row;
			if (dy < 0 || dy >= height)
				continue;

			const int x0 = std::max(0, -dx);
			const int x1 = std::min(a.width, width - dx);
			if (x1 <= x0)
				continue;

			const uint8_t* const source = m_data.data() + a.dataOffset + static_cast<size_t>(row) * static_cast<size_t>(a.width);
			uint8_t* const target = out.pixels.data() + static_cast<size_t>(dy) * static_cast<size_t>(width) + static_cast<size_t>(dx + x0);
			std::memcpy(target, source + x0, static_cast<size_t>(x1 - x0));
		}
	}

	return true;
}

std::vector<uint8_t> CgFile::imageCoverage(size_t index) const
{
	std::vector<uint8_t> covered;
	if (index >= m_images.size())
		return covered;
	const CgImageInfo& info = m_images[index];
	if (!info.supported)
		return covered;
	const int width = info.width();
	const int height = info.height();
	if (width <= 0 || height <= 0)
		return covered;
	covered.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
	for (const CgAlignmentInfo& a : m_imageAlignments[index])
	{
		if (a.width <= 0 || a.height <= 0)
			continue;
		const int dx = a.x - info.boundsX1;
		for (int row = 0; row < a.height; ++row)
		{
			const int dy = (a.y - info.boundsY1) + row;
			if (dy < 0 || dy >= height)
				continue;
			const int x0 = std::max(0, -dx);
			const int x1 = std::min(a.width, width - dx);
			if (x1 <= x0)
				continue;
			for (int x = x0; x < x1; ++x)
				covered[static_cast<size_t>(dy) * static_cast<size_t>(width) + static_cast<size_t>(dx + x)] = 1;
		}
	}
	return covered;
}

bool CgFile::writeImage(size_t index, const CgBitmap& bitmap, std::string* error)
{
	if (index >= m_images.size())
	{
		setError(error, "image index out of range");
		return false;
	}

	if (!m_stats.inPlaceSafe)
	{
		setError(error, "file layout is not safe for in-place pixel editing (overlapping, out-of-bounds, copy or unsupported spans)");
		return false;
	}

	const CgImageInfo& info = m_images[index];
	if (!info.supported)
	{
		setError(error, "image " + std::to_string(index) + " is not editable (" + info.issue + ")");
		return false;
	}

	const int width = info.width();
	const int height = info.height();

	if (bitmap.width != width || bitmap.height != height ||
		bitmap.pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height))
	{
		setError(error, "bitmap dimensions do not match image " + std::to_string(index));
		return false;
	}

	// Some archives store only sparse alignment blocks inside the bitmap
	// bounds; pixels outside every block are implicitly transparent (index 0)
	// and have no backing bytes, so a non-zero index there cannot be
	// reconstructed. Refuse such edits before touching the file bytes.
	const std::vector<uint8_t> covered = imageCoverage(index);
	if (covered.size() != static_cast<size_t>(width) * static_cast<size_t>(height))
	{
		setError(error, "image " + std::to_string(index) + " has no alignment coverage map");
		return false;
	}
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const size_t pixel = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
			if (!covered[pixel] && bitmap.pixels[pixel] != 0)
			{
				setError(error, "image " + std::to_string(index) + " pixel (" + std::to_string(x) + "," +
					std::to_string(y) + ") is outside the stored alignment spans (implicitly transparent) and must keep index 0");
				return false;
			}
		}
	}

	for (const CgAlignmentInfo& a : m_imageAlignments[index])
	{
		if (a.width <= 0 || a.height <= 0)
			continue;

		const int dx = a.x - info.boundsX1;
		for (int row = 0; row < a.height; ++row)
		{
			const int dy = (a.y - info.boundsY1) + row;
			if (dy < 0 || dy >= height)
				continue;

			const int x0 = std::max(0, -dx);
			const int x1 = std::min(a.width, width - dx);
			if (x1 <= x0)
				continue;

			uint8_t* const target = m_data.data() + a.dataOffset + static_cast<size_t>(row) * static_cast<size_t>(a.width);
			const uint8_t* const source = bitmap.pixels.data() + static_cast<size_t>(dy) * static_cast<size_t>(width) + static_cast<size_t>(dx + x0);
			std::memcpy(target + x0, source, static_cast<size_t>(x1 - x0));
		}
	}

	return true;
}

} // namespace uni2
