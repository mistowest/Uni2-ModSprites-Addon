#include "sprite/Image.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include "lodepng.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace uni2 {

namespace {

std::string lodeError(unsigned code)
{
	return std::string("PNG error ") + std::to_string(code) + ": " + lodepng_error_text(code);
}

} // namespace

bool pngHeaderInfo(const std::vector<uint8_t>& bytes, int& colorType, int& bitDepth,
	int& width, int& height, std::string* error)
{
	colorType = -1;
	bitDepth = 0;
	width = 0;
	height = 0;

	LodePNGState state;
	lodepng_state_init(&state);
	unsigned w = 0;
	unsigned h = 0;
	const unsigned code = lodepng_inspect(&w, &h, &state, bytes.data(), bytes.size());
	if (code != 0)
	{
		setError(error, lodeError(code));
		lodepng_state_cleanup(&state);
		return false;
	}
	width = static_cast<int>(w);
	height = static_cast<int>(h);
	colorType = static_cast<int>(state.info_png.color.colortype);
	bitDepth = static_cast<int>(state.info_png.color.bitdepth);
	lodepng_state_cleanup(&state);
	return true;
}

bool decodePngRgba(const std::vector<uint8_t>& bytes, RgbaImage& out, std::string* error)
{
	out = RgbaImage{};
	unsigned char* raw = nullptr;
	unsigned w = 0;
	unsigned h = 0;
	const unsigned code = lodepng_decode32(&raw, &w, &h, bytes.data(), bytes.size());
	if (code != 0)
	{
		setError(error, lodeError(code));
		return false;
	}

	const size_t expected = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
	if (raw == nullptr || w == 0 || h == 0)
	{
		std::free(raw);
		setError(error, "PNG has no pixels");
		return false;
	}
	out.width = static_cast<int>(w);
	out.height = static_cast<int>(h);
	out.pixels.assign(raw, raw + expected);
	std::free(raw);
	return true;
}

bool loadPngRgba(const std::string& path, RgbaImage& out, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(path, bytes, error))
		return false;
	std::string detail;
	if (!decodePngRgba(bytes, out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

bool decodePngIndexed(const std::vector<uint8_t>& bytes, IndexedImage& out, std::string* error)
{
	out = IndexedImage{};

	LodePNGState inspect;
	lodepng_state_init(&inspect);
	unsigned iw = 0;
	unsigned ih = 0;
	unsigned code = lodepng_inspect(&iw, &ih, &inspect, bytes.data(), bytes.size());
	if (code != 0)
	{
		setError(error, lodeError(code));
		lodepng_state_cleanup(&inspect);
		return false;
	}

	const LodePNGColorMode& pngColor = inspect.info_png.color;
	if (pngColor.colortype != LCT_PALETTE || pngColor.bitdepth != 8)
	{
		setError(error, "PNG must be 8-bit palette-indexed (colour type 3, bit depth 8); this file is colour type " +
			std::to_string(static_cast<int>(pngColor.colortype)) + " at bit depth " + std::to_string(pngColor.bitdepth));
		lodepng_state_cleanup(&inspect);
		return false;
	}

	LodePNGState state;
	lodepng_state_init(&state);
	// Keep the PNG palette indices verbatim: no conversion is requested.
	state.info_raw.colortype = LCT_PALETTE;
	state.info_raw.bitdepth = 8;
	state.decoder.color_convert = 0;

	unsigned char* raw = nullptr;
	unsigned w = 0;
	unsigned h = 0;
	code = lodepng_decode(&raw, &w, &h, &state, bytes.data(), bytes.size());
	if (code != 0)
	{
		setError(error, lodeError(code));
		lodepng_state_cleanup(&state);
		lodepng_state_cleanup(&inspect);
		return false;
	}

	const size_t count = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (raw == nullptr || count == 0)
	{
		std::free(raw);
		setError(error, "PNG has no pixels");
		lodepng_state_cleanup(&state);
		lodepng_state_cleanup(&inspect);
		return false;
	}

	out.width = static_cast<int>(w);
	out.height = static_cast<int>(h);
	out.indices.assign(raw, raw + count);
	std::free(raw);

	// The PNG palette (PLTE chunk) is populated by the full decoder; the
	// header-only inspection above does not read it.
	const LodePNGColorMode& decodedColor = state.info_png.color;
	const size_t entries = std::min<size_t>(decodedColor.palettesize, 256);
	if (decodedColor.palette != nullptr)
	{
		for (size_t i = 0; i < entries; ++i)
			std::memcpy(out.palette.data() + i * 4, decodedColor.palette + i * 4, 4);
	}

	lodepng_state_cleanup(&state);
	lodepng_state_cleanup(&inspect);
	return true;
}

bool loadPngIndexed(const std::string& path, IndexedImage& out, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(path, bytes, error))
		return false;
	std::string detail;
	if (!decodePngIndexed(bytes, out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

bool encodePngRgba(const RgbaImage& image, std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	if (image.width <= 0 || image.height <= 0 ||
		image.pixels.size() != static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4)
	{
		setError(error, "invalid RGBA image dimensions");
		return false;
	}

	// Encode strict 8-bit RGBA (colour type 6). lodepng's convenience encoder
	// auto-converts low-colour RGBA images into palette or greyscale PNGs,
	// which would make previews load back as indexed PNGs; disable that so
	// previews are always truecolour and never confuse the import path.
	LodePNGState state;
	lodepng_state_init(&state);
	state.info_raw.colortype = LCT_RGBA;
	state.info_raw.bitdepth = 8;
	state.info_png.color.colortype = LCT_RGBA;
	state.info_png.color.bitdepth = 8;
	state.encoder.auto_convert = 0;

	unsigned char* raw = nullptr;
	size_t size = 0;
	const unsigned code = lodepng_encode(&raw, &size, image.pixels.data(),
		static_cast<unsigned>(image.width), static_cast<unsigned>(image.height), &state);
	if (code != 0)
	{
		const std::string message = lodeError(code);
		lodepng_state_cleanup(&state);
		setError(error, message);
		return false;
	}
	out.assign(raw, raw + size);
	std::free(raw);
	lodepng_state_cleanup(&state);
	return true;
}

bool savePngRgba(const std::string& path, const RgbaImage& image, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!encodePngRgba(image, bytes, error))
		return false;
	return fs::writeFile(path, bytes, error);
}

bool encodePngIndexed(const IndexedImage& image, std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	if (image.width <= 0 || image.height <= 0 ||
		image.indices.size() != static_cast<size_t>(image.width) * static_cast<size_t>(image.height))
	{
		setError(error, "invalid indexed image dimensions");
		return false;
	}

	LodePNGState state;
	lodepng_state_init(&state);

	// Raw input and output PNG are both 8-bit palette with the very same
	// 256-entry palette, so lodepng copies indices verbatim without any
	// colour conversion or quantisation.
	state.info_raw.colortype = LCT_PALETTE;
	state.info_raw.bitdepth = 8;
	state.info_png.color.colortype = LCT_PALETTE;
	state.info_png.color.bitdepth = 8;
	for (int i = 0; i < 256; ++i)
	{
		const uint8_t* const c = image.palette.data() + i * 4;
		const unsigned addRaw = lodepng_palette_add(&state.info_raw, c[0], c[1], c[2], c[3]);
		const unsigned addPng = lodepng_palette_add(&state.info_png.color, c[0], c[1], c[2], c[3]);
		const unsigned add = addRaw != 0 ? addRaw : addPng;
		if (add != 0)
		{
			setError(error, lodeError(add));
			lodepng_state_cleanup(&state);
			return false;
		}
	}
	state.encoder.auto_convert = 0;

	unsigned char* raw = nullptr;
	size_t size = 0;
	const unsigned code = lodepng_encode(&raw, &size, image.indices.data(),
		static_cast<unsigned>(image.width), static_cast<unsigned>(image.height), &state);
	if (code != 0)
	{
		setError(error, lodeError(code));
		lodepng_state_cleanup(&state);
		return false;
	}
	out.assign(raw, raw + size);
	std::free(raw);
	lodepng_state_cleanup(&state);
	return true;
}

bool savePngIndexed(const std::string& path, const IndexedImage& image, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!encodePngIndexed(image, bytes, error))
		return false;
	return fs::writeFile(path, bytes, error);
}

bool encodePngGray1(int width, int height, const std::vector<uint8_t>& packedRows,
	std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	if (width <= 0 || height <= 0)
	{
		setError(error, "invalid 1-bit PNG dimensions");
		return false;
	}
	const size_t rowBytes = (static_cast<size_t>(width) + 7u) / 8u;
	if (packedRows.size() != rowBytes * static_cast<size_t>(height))
	{
		setError(error, "invalid 1-bit PNG row buffer size");
		return false;
	}

	// lodepng's raw input packs all pixels contiguously (no per-row padding)
	// when bit depth is below 8. Repack only when a row is not byte aligned;
	// width divisible by 8 (the diagnostics mask sheets) uses the fast path.
	std::vector<uint8_t> contiguous;
	const uint8_t* rawInput = packedRows.data();
	if (width % 8 != 0)
	{
		contiguous.assign((static_cast<size_t>(width) * static_cast<size_t>(height) + 7u) / 8u, 0);
		size_t bit = 0;
		for (int y = 0; y < height; ++y)
		{
			const uint8_t* const row = packedRows.data() + static_cast<size_t>(y) * rowBytes;
			for (int x = 0; x < width; ++x)
			{
				if ((row[static_cast<size_t>(x >> 3)] & (0x80u >> (x & 7))) != 0)
					contiguous[bit >> 3] |= static_cast<uint8_t>(0x80u >> (bit & 7));
				++bit;
			}
		}
		rawInput = contiguous.data();
	}

	LodePNGState state;
	lodepng_state_init(&state);
	state.info_raw.colortype = LCT_GREY;
	state.info_raw.bitdepth = 1;
	state.info_png.color.colortype = LCT_GREY;
	state.info_png.color.bitdepth = 1;
	state.encoder.auto_convert = 0;
	state.encoder.filter_palette_zero = 0;
	state.encoder.filter_strategy = LFS_ZERO;
	unsigned char* raw = nullptr;
	size_t size = 0;
	const unsigned code = lodepng_encode(&raw, &size, rawInput,
		static_cast<unsigned>(width), static_cast<unsigned>(height), &state);
	if (code != 0)
	{
		setError(error, lodeError(code));
		lodepng_state_cleanup(&state);
		return false;
	}
	out.assign(raw, raw + size);
	std::free(raw);
	lodepng_state_cleanup(&state);
	return true;
}

bool savePngGray1(const std::string& path, int width, int height, const std::vector<uint8_t>& packedRows,
	std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!encodePngGray1(width, height, packedRows, bytes, error))
		return false;
	return fs::writeFile(path, bytes, error);
}

std::array<uint8_t, 1024> cgPaletteFromEmbedded(const std::array<uint8_t, 1024>& embedded, bool opaque)
{
	std::array<uint8_t, 1024> out = embedded;
	if (opaque)
	{
		for (int i = 0; i < 256; ++i)
			out[i * 4 + 3] = 255;
	}
	return out;
}

RgbaImage indexedToRgba(const IndexedImage& image, const uint8_t* palette, bool opaque)
{
	RgbaImage out;
	out.width = image.width;
	out.height = image.height;
	if (image.empty())
		return out;
	out.pixels.resize(image.indices.size() * 4, 0);

	const uint8_t* const pal = palette != nullptr ? palette : image.palette.data();
	for (size_t i = 0; i < image.indices.size(); ++i)
	{
		const uint8_t index = image.indices[i];
		uint8_t* const dst = out.pixels.data() + i * 4;
		if (index == 0)
		{
			dst[3] = 0;
			continue;
		}
		std::memcpy(dst, pal + static_cast<size_t>(index) * 4, 3);
		dst[3] = opaque ? 255 : pal[static_cast<size_t>(index) * 4 + 3];
		if (dst[3] == 0)
			dst[3] = 255;
	}
	return out;
}

RgbaImage indexedToRgba(const IndexedImage& image, bool opaque)
{
	return indexedToRgba(image, nullptr, opaque);
}

RgbaImage compositeOnChecker(const RgbaImage& image, int cell,
	uint8_t darkR, uint8_t darkG, uint8_t darkB,
	uint8_t lightR, uint8_t lightG, uint8_t lightB)
{
	RgbaImage out;
	out.width = image.width;
	out.height = image.height;
	if (image.empty())
		return out;
	out.pixels.assign(static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4, 255);

	for (int y = 0; y < image.height; ++y)
	{
		for (int x = 0; x < image.width; ++x)
		{
			const bool light = ((x / std::max(1, cell)) + (y / std::max(1, cell))) % 2 != 0;
			const uint8_t br = light ? lightR : darkR;
			const uint8_t bg = light ? lightG : darkG;
			const uint8_t bb = light ? lightB : darkB;
			const uint8_t* const src = image.pixels.data() + (static_cast<size_t>(y) * image.width + x) * 4;
			uint8_t* const dst = out.pixels.data() + (static_cast<size_t>(y) * image.width + x) * 4;
			const unsigned a = src[3];
			dst[0] = static_cast<uint8_t>((src[0] * a + br * (255 - a)) / 255);
			dst[1] = static_cast<uint8_t>((src[1] * a + bg * (255 - a)) / 255);
			dst[2] = static_cast<uint8_t>((src[2] * a + bb * (255 - a)) / 255);
			dst[3] = 255;
		}
	}
	return out;
}

RgbaImage compositeOnColour(const RgbaImage& image, uint8_t r, uint8_t g, uint8_t b)
{
	RgbaImage out;
	out.width = image.width;
	out.height = image.height;
	if (image.empty())
		return out;
	out.pixels.resize(static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4);
	for (size_t i = 0; i < static_cast<size_t>(image.width) * static_cast<size_t>(image.height); ++i)
	{
		const uint8_t* const src = image.pixels.data() + i * 4;
		uint8_t* const dst = out.pixels.data() + i * 4;
		const unsigned a = src[3];
		dst[0] = static_cast<uint8_t>((src[0] * a + r * (255 - a)) / 255);
		dst[1] = static_cast<uint8_t>((src[1] * a + g * (255 - a)) / 255);
		dst[2] = static_cast<uint8_t>((src[2] * a + b * (255 - a)) / 255);
		dst[3] = 255;
	}
	return out;
}

RgbaImage scaleNearest(const RgbaImage& image, int scale)
{
	if (scale < 1)
		scale = 1;
	RgbaImage out;
	out.width = image.width * scale;
	out.height = image.height * scale;
	if (image.empty())
		return out;
	out.pixels.resize(static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);
	for (int y = 0; y < out.height; ++y)
	{
		const int sy = y / scale;
		for (int x = 0; x < out.width; ++x)
		{
			const int sx = x / scale;
			const uint8_t* const src = image.pixels.data() + (static_cast<size_t>(sy) * image.width + sx) * 4;
			uint8_t* const dst = out.pixels.data() + (static_cast<size_t>(y) * out.width + x) * 4;
			std::memcpy(dst, src, 4);
		}
	}
	return out;
}

RgbaImage sideBySide(const RgbaImage& left, const RgbaImage& right, int gap)
{
	RgbaImage out;
	const int height = std::max(left.height, right.height);
	const int width = left.width + right.width + std::max(0, gap);
	out.width = width;
	out.height = height;
	if (width <= 0 || height <= 0)
	{
		out.width = 0;
		out.height = 0;
		return out;
	}
	out.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
	for (int i = 0; i < width * height; ++i)
	{
		out.pixels[i * 4 + 0] = 110;
		out.pixels[i * 4 + 1] = 110;
		out.pixels[i * 4 + 2] = 120;
		out.pixels[i * 4 + 3] = 255;
	}

	auto blit = [&out](const RgbaImage& src, int ox, int oy)
	{
		for (int y = 0; y < src.height; ++y)
		{
			for (int x = 0; x < src.width; ++x)
			{
				const uint8_t* const s = src.pixels.data() + (static_cast<size_t>(y) * src.width + x) * 4;
				uint8_t* const d = out.pixels.data() + (static_cast<size_t>(y + oy) * out.width + (x + ox)) * 4;
				const unsigned a = s[3];
				for (int c = 0; c < 3; ++c)
					d[c] = static_cast<uint8_t>((s[c] * a + d[c] * (255 - a)) / 255);
				d[3] = 255;
			}
		}
	};
	blit(left, 0, 0);
	blit(right, left.width + std::max(0, gap), 0);
	return out;
}

bool rgbaToIndicesExact(const RgbaImage& image, const std::array<uint8_t, 1024>& palette,
	IndexedImage& out, std::string* error)
{
	out = IndexedImage{};
	if (image.width <= 0 || image.height <= 0 ||
		image.pixels.size() != static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4)
	{
		setError(error, "invalid RGBA image");
		return false;
	}

	out.width = image.width;
	out.height = image.height;
	out.indices.resize(static_cast<size_t>(image.width) * static_cast<size_t>(image.height));
	out.palette = palette;

	for (size_t i = 0; i < out.indices.size(); ++i)
	{
		const uint8_t* const p = image.pixels.data() + i * 4;
		if (p[3] == 0)
		{
			out.indices[i] = 0;
			continue;
		}
		if (p[3] != 255)
		{
			setError(error, "semi-transparent pixels are not supported; use an indexed PNG for editing");
			return false;
		}

		int found = -1;
		for (int idx = 1; idx < 256; ++idx)
		{
			const uint8_t* const c = palette.data() + idx * 4;
			if (c[0] == p[0] && c[1] == p[1] && c[2] == p[2])
			{
				if (found != -1)
				{
					setError(error, "colour (" + std::to_string(p[0]) + "," + std::to_string(p[1]) + "," +
						std::to_string(p[2]) + ") matches multiple palette indices (" + std::to_string(found) +
						" and " + std::to_string(idx) + "); use an indexed PNG to disambiguate");
					return false;
				}
				found = idx;
			}
		}
		if (found < 0)
		{
			setError(error, "pixel colour (" + std::to_string(p[0]) + "," + std::to_string(p[1]) + "," +
				std::to_string(p[2]) + ") is not in the 256-entry sprite palette; indexed PNG required");
			return false;
		}
		out.indices[i] = static_cast<uint8_t>(found);
	}
	return true;
}

} // namespace uni2
