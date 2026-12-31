#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uni2 {

// Header of one image inside a `BMP Cutter3` `.cg` file (battle sprite bank,
// e.g. `data/chr007/chr007.cg`).
struct CgImageInfo
{
	std::string name;
	int32_t typeId = 0;
	int32_t canvasWidth = 0;
	int32_t canvasHeight = 0;
	int32_t bpp = 0;
	int32_t boundsX1 = 0;
	int32_t boundsY1 = 0;
	int32_t boundsX2 = 0;
	int32_t boundsY2 = 0;
	uint32_t alignStart = 0;
	uint32_t alignLength = 0;
	size_t headerOffset = 0;
	size_t pixelOffset = 0;

	// Editor support flags. Only 8bpp typeId 0 images with inline pixel spans
	// are decoded. Other variants are catalogued but never written.
	bool unused = false;
	bool supported = false;
	std::string issue;

	int width() const { return boundsX2 - boundsX1 + 1; }
	int height() const { return boundsY2 - boundsY1 + 1; }
};

// One inline rectangle of pixels inside an image. The `aw * ah` bytes are
// stored contiguously in the file, in alignment order.
struct CgAlignmentInfo
{
	int32_t x = 0;
	int32_t y = 0;
	int32_t width = 0;
	int32_t height = 0;
	int16_t sourceX = 0;
	int16_t sourceY = 0;
	int16_t sourceImage = 0;
	int16_t copyFlag = 0;
	size_t dataOffset = 0;
};

// Decoded bounds-sized 8bpp bitmap of a `.cg` image. Pixel values are palette
// indices; 0 is transparent.
struct CgBitmap
{
	int width = 0;
	int height = 0;
	std::vector<uint8_t> pixels;

	bool empty() const { return width <= 0 || height <= 0; }
};

struct CgFormatStats
{
	uint32_t pages = 0;
	uint32_t tableUnknown = 0;
	uint32_t alignCount = 0;
	uint32_t imageCount = 0;
	uint32_t unusedImages = 0;
	uint32_t unsupportedImages = 0;
	uint64_t pixelBytes = 0;
	uint64_t fileBytes = 0;
	uint32_t overlappingSpans = 0;
	uint32_t outOfBoundsSpans = 0;
	bool inPlaceSafe = false;
};

// Reader and in-place pixel editor for battle `.cg` files.
//
// The parser validates the whole table (image offsets, alignment table and
// every inline pixel span of supported images) before any write is allowed.
// `writeImage` only overwrites bytes that belong to the pixel spans of that
// image; headers, tables, names and all other bytes of the file are never
// modified.
class CgFile
{
public:
	bool parse(std::vector<uint8_t> data, std::string* error = nullptr);

	const CgFormatStats& stats() const { return m_stats; }
	bool inPlaceSafe() const { return m_stats.inPlaceSafe; }
	const std::vector<uint8_t>& bytes() const { return m_data; }
	std::vector<uint8_t> takeBytes() { return std::move(m_data); }

	// First 256-entry palette stored in the embedded palette region at 0x14
	// (byte layout R,G,B,A; alpha is 1 in stock files and must not be used as
	// real transparency). The region holds eight 1024-byte palettes.
	const std::array<uint8_t, 1024>& embeddedPalette() const { return m_embeddedPalette; }

	size_t imageCount() const { return m_images.size(); }
	const CgImageInfo& image(size_t index) const { return m_images[index]; }
	const std::vector<CgAlignmentInfo>& alignments() const { return m_alignments; }
	std::vector<CgAlignmentInfo> imageAlignments(size_t imageIndex) const;

	// Byte ranges [begin, end) that hold pixel data for one image.
	std::vector<std::pair<size_t, size_t>> imageSpans(size_t imageIndex) const;

	// Coverage map (width*height bytes, 1 where an alignment span stores a
	// pixel and 0 otherwise) for one editable image. Empty when the image is
	// missing or unsupported. Shared by writeImage and bundle validation.
	std::vector<uint8_t> imageCoverage(size_t imageIndex) const;

	// Extracts the bounds-sized bitmap of one image.
	bool readImage(size_t index, CgBitmap& out, std::string* error = nullptr) const;

	// Writes a modified bitmap back into the inline pixel spans. The bitmap
	// must have the exact dimensions of the image. Refuses to write when the
	// file has overlapping, out-of-bounds, copyFlag or unsupported spans.
	bool writeImage(size_t index, const CgBitmap& bitmap, std::string* error = nullptr);

private:
	bool computeSpan(size_t imageIndex, size_t alignmentIndex, size_t& dataOffset, uint64_t& advance) const;

	std::vector<uint8_t> m_data;
	std::array<uint8_t, 1024> m_embeddedPalette = {};
	CgFormatStats m_stats;
	std::vector<CgImageInfo> m_images;
	std::vector<CgAlignmentInfo> m_alignments;
	std::vector<std::vector<CgAlignmentInfo>> m_imageAlignments;
	std::vector<std::vector<std::pair<size_t, size_t>>> m_imageSpans;
};

} // namespace uni2
