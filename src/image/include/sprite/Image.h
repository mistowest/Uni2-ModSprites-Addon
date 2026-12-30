#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

enum class BackgroundStyle
{
	Checker = 0,
	Transparent = 1,
	Dark = 2,
	Light = 3
};

struct RgbaImage
{
	int width = 0;
	int height = 0;
	std::vector<uint8_t> pixels; // RGBA, row-major, 4 bytes per pixel

	bool empty() const { return width <= 0 || height <= 0 || pixels.empty(); }
};

// Palette-indexed image used as the editable working format. `palette` holds
// 256 RGBA entries; indices are kept verbatim and are never quantised.
struct IndexedImage
{
	int width = 0;
	int height = 0;
	std::vector<uint8_t> indices;
	std::array<uint8_t, 1024> palette = {};

	bool empty() const { return width <= 0 || height <= 0 || indices.empty(); }
};

// Decodes any PNG supported by lodepng into 8-bit RGBA.
bool decodePngRgba(const std::vector<uint8_t>& bytes, RgbaImage& out, std::string* error = nullptr);
bool loadPngRgba(const std::string& path, RgbaImage& out, std::string* error = nullptr);

// Decodes an 8-bit palette PNG (colour type 3, bit depth 8) exactly, keeping
// every palette index. Other PNG colour types are rejected.
bool decodePngIndexed(const std::vector<uint8_t>& bytes, IndexedImage& out, std::string* error = nullptr);
bool loadPngIndexed(const std::string& path, IndexedImage& out, std::string* error = nullptr);

bool encodePngRgba(const RgbaImage& image, std::vector<uint8_t>& out, std::string* error = nullptr);
bool savePngRgba(const std::string& path, const RgbaImage& image, std::string* error = nullptr);
bool encodePngIndexed(const IndexedImage& image, std::vector<uint8_t>& out, std::string* error = nullptr);
bool savePngIndexed(const std::string& path, const IndexedImage& image, std::string* error = nullptr);
// Encodes a 1-bit greyscale PNG (bit depth 1, colour type 0). `packedRows`
// holds `height` rows of `(width + 7) / 8` bytes, MSB first, 1 = white.
bool encodePngGray1(int width, int height, const std::vector<uint8_t>& packedRows,
	std::vector<uint8_t>& out, std::string* error = nullptr);
bool savePngGray1(const std::string& path, int width, int height, const std::vector<uint8_t>& packedRows,
	std::string* error = nullptr);

// Describes a PNG's IHDR colour type and bit depth without decoding pixels.
bool pngHeaderInfo(const std::vector<uint8_t>& bytes, int& colorType, int& bitDepth,
	int& width, int& height, std::string* error = nullptr);

// Converts indexed pixels to RGBA using `palette` (256 RGBA entries). Index 0
// is always treated as transparent. With `opaque`, non-zero indices get
// alpha 255 regardless of palette alpha (used for the embedded `.cg` table,
// whose alpha byte is 1 in stock files).
RgbaImage indexedToRgba(const IndexedImage& image, const uint8_t* palette, bool opaque);
RgbaImage indexedToRgba(const IndexedImage& image, bool opaque = false);

// Decodes an 8-bit `.cg` embedded palette into RGBA, forcing opaque alpha.
std::array<uint8_t, 1024> cgPaletteFromEmbedded(const std::array<uint8_t, 1024>& embedded, bool opaque);

// Returns true when `indices` already makes index 0 transparent.
// Rendering helpers.
RgbaImage compositeOnChecker(const RgbaImage& image, int cell = 8,
	uint8_t darkR = 46, uint8_t darkG = 46, uint8_t darkB = 52,
	uint8_t lightR = 66, uint8_t lightG = 66, uint8_t lightB = 74);
RgbaImage compositeOnColour(const RgbaImage& image, uint8_t r, uint8_t g, uint8_t b);
RgbaImage scaleNearest(const RgbaImage& image, int scale);
// Places two equally sized images side by side with a 6px separator. Left is
// expected to be the original, right the edited version.
RgbaImage sideBySide(const RgbaImage& left, const RgbaImage& right, int gap = 6);

// Maps opaque RGBA pixels back to palette indices only when the mapping is
// unambiguous (a colour must occur exactly once in the palette). Transparent
// pixels become index 0. Used for optional lossless import of RGBA exports;
// fails when any pixel needs quantisation or resolves ambiguously.
bool rgbaToIndicesExact(const RgbaImage& image, const std::array<uint8_t, 1024>& palette,
	IndexedImage& out, std::string* error = nullptr);

} // namespace uni2
