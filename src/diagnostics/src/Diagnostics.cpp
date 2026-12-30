#include "sprite/Diagnostics.h"

#include "BitmapFont6x12.h"

#include "sprite/Bundle.h"
#include "sprite/CgFile.h"
#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Json.h"
#include "sprite/JsonRead.h"
#include "sprite/PalFile.h"
#include "sprite/Sha256.h"
#include "sprite/VariantPackage.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace uni2 {

namespace {

constexpr int kMaskSheetWidth = 4096;
constexpr int kOverviewWidth = 2048;
constexpr int kChartWidth = 1712;
constexpr int kChartHeight = 1494;
constexpr size_t kMaskBatch = 16;

std::string lowerCopy(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return text;
}

std::string trimCopy(const std::string& text)
{
	size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
		++begin;
	size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
		--end;
	return text.substr(begin, end - begin);
}

std::string spriteDigits(int id)
{
	char buffer[32] = {};
	std::snprintf(buffer, sizeof(buffer), "%04d", id);
	return buffer;
}

std::string spriteFileRel(int id)
{
	return "sprites/" + spriteDigits(id) + ".png";
}

std::string formatComma(uint64_t value)
{
	std::string digits = std::to_string(value);
	std::string out;
	for (size_t i = 0; i < digits.size(); ++i)
	{
		if (i != 0 && (digits.size() - i) % 3 == 0)
			out.push_back(',');
		out.push_back(digits[i]);
	}
	return out;
}

bool isPathInside(const std::string& path, const std::string& root)
{
	if (path == root)
		return true;
	if (path.size() <= root.size() || path.compare(0, root.size(), root) != 0)
		return false;
	const char next = path[root.size()];
	return next == '/' || next == '\\';
}

bool normalizeLanguage(const std::string& requested, std::string& out)
{
	std::string value = lowerCopy(trimCopy(requested));
	if (value.empty())
		value = "en";
	for (char& ch : value)
		if (ch == '_')
			ch = '-';
	if (value == "en" || value.compare(0, 3, "en-") == 0)
	{
		out = "en";
		return true;
	}
	if (value == "pt" || value == "pt-br" || value.compare(0, 3, "pt-") == 0)
	{
		out = "pt-BR";
		return true;
	}
	if (value == "es" || value.compare(0, 3, "es-") == 0)
	{
		out = "es";
		return true;
	}
	return false;
}

std::string normalizePaletteMode(const std::string& requested, bool& ok)
{
	std::string value = lowerCopy(trimCopy(requested));
	if (value.empty())
		value = "original";
	ok = value == "original" || value == "active" || value == "embedded" || value == "custom";
	return value;
}

PaletteRow rowFromArray(const std::array<uint8_t, 1024>& bytes)
{
	PaletteRow row;
	row.bytes = bytes;
	return row;
}

int paletteRowCountFromBytes(const std::vector<uint8_t>& bytes)
{
	if (bytes.size() >= 16)
	{
		const uint32_t count = readU32(bytes.data() + 12);
		if (count > 0 && bytes.size() >= 16 + static_cast<size_t>(count) * 1024)
			return static_cast<int>(count);
	}
	if (bytes.size() >= 4)
	{
		const uint32_t count = readU32(bytes.data());
		if (count > 0 && bytes.size() >= 4 + static_cast<size_t>(count) * 1024)
			return static_cast<int>(count);
	}
	return 1;
}

std::array<uint8_t, 1024> embeddedOpaquePalette(const CgFile& cg)
{
	return cgPaletteFromEmbedded(cg.embeddedPalette(), true);
}

void applyPaletteRow(DiagnosticsSource& source, const PaletteRow& row, const std::string& fileDisplay,
	const std::string& sha256, int rows, const std::string& description)
{
	source.palette = row.bytes;
	source.paletteFile = fileDisplay;
	source.paletteSha256 = sha256;
	source.paletteRows = rows > 0 ? rows : 1;
	source.paletteUsedRow = 0;
	source.paletteDescription = description;
}

void applyEmbeddedPalette(DiagnosticsSource& source, const std::string& fileDisplay, const std::string& description)
{
	PaletteRow row = rowFromArray(source.embeddedPalette);
	applyPaletteRow(source, row, fileDisplay, sha256Hex(row.bytes.data(), row.bytes.size()), 1, description);
}

bool loadPaletteFile(const std::string& path, PaletteRow& row, std::string& sha256, int& rows, std::string* error)
{
	std::vector<uint8_t> bytes;
	std::string detail;
	if (!fs::readFile(path, bytes, &detail))
	{
		setError(error, "palette file: " + detail);
		return false;
	}
	if (!pal::parseFile(bytes, row, nullptr, &detail))
	{
		setError(error, "palette file '" + path + "': " + detail);
		return false;
	}
	sha256 = sha256Hex(bytes);
	rows = paletteRowCountFromBytes(bytes);
	return true;
}

void applyPaletteFile(DiagnosticsSource& source, const std::string& path, const PaletteRow& row,
	const std::string& sha256, int rows, const std::string& descriptionPrefix)
{
	const std::string display = fs::fileName(path);
	applyPaletteRow(source, row, display, sha256, rows,
		descriptionPrefix + " " + display + ", row 0");
}

std::string sanitizeLabel(const std::string& raw)
{
	std::string out;
	for (unsigned char ch : raw)
	{
		if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
			ch == '.' || ch == '_' || ch == '-')
			out.push_back(static_cast<char>(ch));
		else if (std::isspace(ch) != 0)
			out.push_back('_');
		else
			out.push_back('_');
	}
	if (out.size() > 80)
		out.resize(80);
	return out;
}

// --------------------------------------------------------------------- pinned
// Palette math: deterministic diagnostic colours matching the reference
// Python exporter (colorsys.hsv_to_rgb + round()).
double roundHalfEven(double value)
{
	return std::nearbyint(value);
}

void hsvToRgb(double h, double s, double v, double& r, double& g, double& b)
{
	if (s == 0.0)
	{
		r = g = b = v;
		return;
	}
	int i = static_cast<int>(h * 6.0);
	const double f = (h * 6.0) - i;
	const double p = v * (1.0 - s);
	const double q = v * (1.0 - s * f);
	const double t = v * (1.0 - s * (1.0 - f));
	i %= 6;
	switch (i)
	{
	case 0: r = v; g = t; b = p; break;
	case 1: r = q; g = v; b = p; break;
	case 2: r = p; g = v; b = t; break;
	case 3: r = p; g = q; b = v; break;
	case 4: r = t; g = p; b = v; break;
	default: r = v; g = p; b = q; break;
	}
}

std::array<uint8_t, 1024> makeDiagnosticPalette(const std::vector<int>& usedIndices)
{
	std::array<uint8_t, 1024> palette = {};
	for (int idx = 0; idx < 256; ++idx)
	{
		palette[static_cast<size_t>(idx) * 4 + 0] = 0;
		palette[static_cast<size_t>(idx) * 4 + 1] = 0;
		palette[static_cast<size_t>(idx) * 4 + 2] = 0;
		palette[static_cast<size_t>(idx) * 4 + 3] = 255;
	}
	for (size_t rank = 0; rank < usedIndices.size(); ++rank)
	{
		const int idx = usedIndices[rank];
		const double hue = std::fmod(static_cast<double>(rank) * 0.618033988749895 + 0.07, 1.0);
		static const double kSat[3] = { 0.96, 0.78, 0.88 };
		static const double kVal[4] = { 0.98, 0.80, 0.90, 0.74 };
		double r = 0.0, g = 0.0, b = 0.0;
		hsvToRgb(hue, kSat[rank % 3], kVal[rank % 4], r, g, b);
		uint8_t* const dst = palette.data() + static_cast<size_t>(idx) * 4;
		dst[0] = static_cast<uint8_t>(roundHalfEven(r * 255.0));
		dst[1] = static_cast<uint8_t>(roundHalfEven(g * 255.0));
		dst[2] = static_cast<uint8_t>(roundHalfEven(b * 255.0));
		dst[3] = 255;
	}
	for (int idx = 1; idx < 256; ++idx)
	{
		if (std::binary_search(usedIndices.begin(), usedIndices.end(), idx))
			continue;
		const int shade = 28 + ((idx * 13) % 9);
		uint8_t* const dst = palette.data() + static_cast<size_t>(idx) * 4;
		dst[0] = static_cast<uint8_t>(shade);
		dst[1] = static_cast<uint8_t>(shade + 2);
		dst[2] = static_cast<uint8_t>(shade + 8);
		dst[3] = 255;
	}
	return palette;
}

std::string compactCount(uint64_t value)
{
	char buffer[64] = {};
	if (value >= 1000000ull)
	{
		std::snprintf(buffer, sizeof(buffer), "%.2fM", static_cast<double>(value) / 1000000.0);
		return buffer;
	}
	if (value >= 10000ull)
	{
		std::snprintf(buffer, sizeof(buffer), "%.1fk", static_cast<double>(value) / 1000.0);
		return buffer;
	}
	return formatComma(value);
}

double luminanceOf(const uint8_t* rgb)
{
	return 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2];
}

// ------------------------------------------------------------------ drawing
void setPixel(RgbaImage& image, int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x < 0 || y < 0 || x >= image.width || y >= image.height)
		return;
	uint8_t* const dst = image.pixels.data() + (static_cast<size_t>(y) * image.width + x) * 4;
	dst[0] = r;
	dst[1] = g;
	dst[2] = b;
	dst[3] = 255;
}

void fillImage(RgbaImage& image, uint8_t r, uint8_t g, uint8_t b)
{
	for (size_t i = 0; i < image.pixels.size(); i += 4)
	{
		image.pixels[i + 0] = r;
		image.pixels[i + 1] = g;
		image.pixels[i + 2] = b;
		image.pixels[i + 3] = 255;
	}
}

bool insideRoundedRect(int px, int py, int x0, int y0, int x1, int y1, int radius)
{
	if (px < x0 || py < y0 || px >= x1 || py >= y1)
		return false;
	if (radius <= 0)
		return true;
	const double cx = px + 0.5;
	const double cy = py + 0.5;
	double dx = 0.0;
	double dy = 0.0;
	if (cx < x0 + radius)
		dx = (x0 + radius) - cx;
	else if (cx > x1 - radius)
		dx = cx - (x1 - radius);
	if (cy < y0 + radius)
		dy = (y0 + radius) - cy;
	else if (cy > y1 - radius)
		dy = cy - (y1 - radius);
	return dx * dx + dy * dy <= static_cast<double>(radius) * radius;
}

void drawRoundedRect(RgbaImage& image, int x0, int y0, int x1, int y1, int radius, int thickness,
	const uint8_t* fill, const uint8_t* outline)
{
	for (int y = y0; y < y1; ++y)
	{
		for (int x = x0; x < x1; ++x)
		{
			if (!insideRoundedRect(x, y, x0, y0, x1, y1, radius))
				continue;
			const bool inner = thickness > 0 && insideRoundedRect(x, y, x0 + thickness, y0 + thickness,
				x1 - thickness, y1 - thickness, std::max(0, radius - thickness));
			const uint8_t* color = inner ? fill : outline;
			setPixel(image, x, y, color[0], color[1], color[2]);
		}
	}
}

std::string asciiFriendly(const std::string& text)
{
	std::string out;
	out.reserve(text.size());
	for (unsigned char ch : text)
	{
		if (ch >= 32 && ch <= 126)
			out.push_back(static_cast<char>(ch));
		else
			out.push_back('?');
	}
	return out;
}

std::string fitText(const std::string& text, int maxChars)
{
	if (maxChars <= 0)
		return std::string();
	std::string ascii = asciiFriendly(text);
	if (static_cast<int>(ascii.size()) <= maxChars)
		return ascii;
	if (maxChars <= 3)
		return ascii.substr(0, static_cast<size_t>(maxChars));
	return ascii.substr(0, static_cast<size_t>(maxChars - 3)) + "...";
}

void drawText(RgbaImage& image, int x, int y, const std::string& raw, int scale, uint8_t r, uint8_t g, uint8_t b)
{
	const std::string text = asciiFriendly(raw);
	int penX = x;
	for (unsigned char ch : text)
	{
		if (ch < 32 || ch > 126)
			ch = '?';
		const uint8_t* const glyph = diagnostics_detail::kFont6x12[static_cast<size_t>(ch - 32)];
		for (int gy = 0; gy < 12; ++gy)
		{
			const uint8_t bits = glyph[gy];
			for (int gx = 0; gx < 6; ++gx)
			{
				if ((bits & (1u << (5 - gx))) == 0)
					continue;
				for (int sy = 0; sy < scale; ++sy)
					for (int sx = 0; sx < scale; ++sx)
						setPixel(image, penX + gx * scale + sx, y + gy * scale + sy, r, g, b);
			}
		}
		penX += 6 * scale;
	}
}

RgbaImage buildChart(const std::string& characterName, const std::string& characterId,
	const DiagnosticsSource& source, const std::array<uint8_t, 1024>& diag,
	const std::array<uint64_t, 256>& counts, const std::array<uint64_t, 256>& occurrences,
	const std::vector<int>& usedIndices, uint64_t opaquePixels, size_t spriteCount)
{
	RgbaImage img;
	img.width = kChartWidth;
	img.height = kChartHeight;
	img.pixels.assign(static_cast<size_t>(img.width) * img.height * 4, 0);
	fillImage(img, 15, 17, 23);

	std::array<bool, 256> used = {};
	for (int idx : usedIndices)
		used[static_cast<size_t>(idx)] = true;

	const int margin = 24;
	const int headerH = 104;
	const int footerH = 46;
	const int cellW = 104;
	const int cellH = 84;

	const std::string title = characterName + " (" + characterId + ") - Used Palette Indices";
	drawText(img, margin, 20, fitText(title, (img.width - margin * 2) / 18), 3, 248, 249, 252);

	const char* palettePrefix = "Original palette";
	// The caller records the effective palette description; keep the label
	// neutral when no stock palette mode was selected.
	if (source.paletteDescription.find("custom") != std::string::npos)
		palettePrefix = "Custom palette";
	else if (source.paletteDescription.find("embedded") != std::string::npos)
		palettePrefix = "Embedded palette";
	else if (source.paletteDescription.find("active") != std::string::npos)
		palettePrefix = "Active palette";

	std::string subtitle = std::string(palettePrefix) + ": " + source.paletteFile + ", row 0  |  " +
		std::to_string(usedIndices.size()) + " used non-zero indices  |  " +
		formatComma(opaquePixels) + " opaque pixels  |  " + std::to_string(spriteCount) + " sprites";
	drawText(img, margin, 62, fitText(subtitle, (img.width - margin * 2) / 12), 2, 176, 184, 200);

	for (int idx = 0; idx < 256; ++idx)
	{
		const int col = idx % 16;
		const int row = idx / 16;
		const int x0 = margin + col * cellW;
		const int y0 = headerH + row * cellH;
		const uint8_t* const rgb = diag.data() + static_cast<size_t>(idx) * 4;
		const bool isUsed = used[static_cast<size_t>(idx)];
		const uint8_t outline[3] = { static_cast<uint8_t>(isUsed ? 245 : 56),
			static_cast<uint8_t>(isUsed ? 246 : 62), static_cast<uint8_t>(isUsed ? 250 : 78) };
		drawRoundedRect(img, x0 + 2, y0 + 2, x0 + 102, y0 + 82, 5, isUsed ? 2 : 1, rgb, outline);

		const uint8_t* fg = isUsed
			? (luminanceOf(rgb) > 150.0 ? reinterpret_cast<const uint8_t*>("\x0a\x0a\x0c")
				: reinterpret_cast<const uint8_t*>("\xfa\xfa\xfa"))
			: reinterpret_cast<const uint8_t*>("\x70\x78\x8a");
		char label[16] = {};
		std::snprintf(label, sizeof(label), "%03d", idx);
		drawText(img, x0 + 10, y0 + 9, label, 1, fg[0], fg[1], fg[2]);

		char hex[16] = {};
		if (isUsed)
		{
			drawText(img, x0 + 10, y0 + 32, compactCount(counts[static_cast<size_t>(idx)]) + " px", 1,
				fg[0], fg[1], fg[2]);
			drawText(img, x0 + 10, y0 + 48,
				std::to_string(occurrences[static_cast<size_t>(idx)]) + " sprites", 1, fg[0], fg[1], fg[2]);
			std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
			drawText(img, x0 + 10, y0 + 64, hex, 1, fg[0], fg[1], fg[2]);
		}
		else
		{
			const uint8_t unusedText[3] = { 92, 99, 116 };
			const uint8_t unusedHex[3] = { 82, 89, 106 };
			drawText(img, x0 + 10, y0 + 36, "unused", 1, unusedText[0], unusedText[1], unusedText[2]);
			std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
			drawText(img, x0 + 10, y0 + 52, hex, 1, unusedHex[0], unusedHex[1], unusedHex[2]);
		}
	}

	const std::string footer =
		"Colored cell with white outline = index used by at least one sprite.  Dark cell = unused index.  "
		"Index 000 is transparency / padding (not counted as visible).  Fill colors = artificial diagnostic palette.";
	drawText(img, margin, img.height - footerH + 14, fitText(footer, (img.width - margin * 2) / 6), 1,
		140, 148, 166);
	return img;
}

struct Item
{
	const DiagnosticsSprite* sprite = nullptr;
	int id = 0;
	int bx = 0;
	int by = 0;
	int bw = 1;
	int bh = 1;
	std::array<uint64_t, 4> used = {};
	int x = 0;
	int y = 0;
	int ovx = 0;
	int ovy = 0;
	int ovw = 1;
	int ovh = 1;
};

bool hasIndex(const std::array<uint64_t, 4>& bits, int idx)
{
	return (bits[static_cast<size_t>(idx >> 6)] & (1ull << (idx & 63))) != 0;
}

bool intersectsBatch(const std::array<uint64_t, 4>& bits, const std::vector<int>& batch)
{
	for (int idx : batch)
		if (hasIndex(bits, idx))
			return true;
	return false;
}

std::string buildReadme(const std::string& language, const DiagnosticsSource& source,
	const DiagnosticsResult& result, const std::string& spritesDesc)
{
	const std::string title = source.characterName + " (" + source.characterId + ") - " +
		(language == "pt-BR" ? "Diagnóstico de Índices de Paleta"
			: language == "es" ? "Diagnóstico de Índices de Paleta"
				: "Palette Index Diagnostics");
	const std::string line = "========================================================";
	const std::string spriteCount = std::to_string(result.spriteCount);
	const std::string maskCount = std::to_string(result.maskCount);
	const std::string maskHeight = std::to_string(result.maskSheetHeight);

	if (language == "pt-BR")
	{
		std::string out;
		out += title + "\n" + line + "\n\n";
		out += "Fonte:\n";
		out += "- Paleta: " + source.paletteDescription + " (" + std::to_string(source.paletteRows) +
			" linha(s) na fonte; linha 0 usada).\n";
		out += "- Sprites: " + spritesDesc + ".\n";
		out += "- Pixels contados: todos os " + formatComma(result.totalPixels) + " pixels de " + spriteCount +
			" sprites; índice 0 é transparente/padding\n  (" + formatComma(result.transparentPixels) +
			" pixels). Pixels visíveis (índices != 0): " + formatComma(result.opaquePixels) + " em " +
			std::to_string(result.usedIndexList.size()) + " índices.\n\n";
		out += "Arquivos:\n";
		out += "1. " + result.diagnosticPalette + "\n";
		out += "   Paleta .pal válida no formato do UNI2-IM (cabeçalho contado de 16 bytes + 1 linha de 1024 bytes + trailer\n";
		out += "   UNI2IMPL, 1176 bytes). Cada índice recebeu uma cor artificial: índices usados = cores vivas distintas;\n";
		out += "   índices não usados = cinza-escuro; índice 0 = preto. Pode ser usada para recolorir/inspecionar sprites.\n\n";
		out += "2. " + result.chart + "\n";
		out += "   Mapa visual 16x16 dos 256 índices. Células coloridas com contorno branco = índices usados (com quantidade\n";
		out += "   de pixels, sprites em que aparece e cor hexadecimal artificial). Células escuras = índices não usados.\n\n";
		out += "2b. " + result.overview + "\n";
		out += "   Visão geral de todos os " + spriteCount + " sprites (recortados para a área não transparente, 50% de escala,\n";
		out += "   vizinho mais próximo) usando as cores artificiais da paleta de diagnóstico. Apenas ilustrativo; as\n";
		out += "   máscaras usam 1:1.\n\n";
		out += "3. masks/index_NNN.png (" + maskCount + " arquivos; NNN = índices usados 001..254)\n";
		out += "   Máscaras individuais por índice usado (índices não usados não têm máscara; índice 0 é transparência).\n";
		out += "   Cada máscara é um PNG 1-bit " + std::to_string(result.maskSheetWidth) + "x" + maskHeight +
			" (preto = não pertence ao índice; branco = pertence),\n";
		out += "   com todos os sprites recortados para a caixa não transparente e organizados no mesmo layout.\n";
		out += "   O layout exato de cada sprite (id, arquivo, x, y, largura, altura, crop original) está em layout.json.\n\n";
		out += "4. " + result.indexCountsCsv + "\n";
		out += "   Linhas para os 256 índices. Colunas: index, used, original_r, original_g, original_b, original_a,\n";
		out += "   original_hex, pixels, sprites_with_index, diagnostic_r, diagnostic_g, diagnostic_b, diagnostic_hex.\n";
		out += "   - original_* = cor da linha 0 da paleta de origem selecionada.\n";
		out += "   - pixels = quantidade total de pixels com aquele índice nos " + spriteCount +
			" sprites (índice 0 inclui padding transparente).\n";
		out += "   - sprites_with_index = número de sprites em que o índice aparece (para o índice 0, todos os " +
			spriteCount + ").\n\n";
		out += "Observações:\n";
		out += "- As máscaras e contagens refletem os sprites indexados; nenhum arquivo .cg, .pat, .ha6 ou de gameplay é alterado.\n";
		out += "- Cores originais no CSV vêm da linha 0 da paleta selecionada; outras linhas de uma .pal stock são variações de cor do jogo.\n";
		return out;
	}

	if (language == "es")
	{
		std::string out;
		out += title + "\n" + line + "\n\n";
		out += "Fuente:\n";
		out += "- Paleta: " + source.paletteDescription + " (" + std::to_string(source.paletteRows) +
			" fila(s) en la fuente; fila 0 usada).\n";
		out += "- Sprites: " + spritesDesc + ".\n";
		out += "- Píxeles contados: todos los " + formatComma(result.totalPixels) + " píxeles de " + spriteCount +
			" sprites; el índice 0 es transparente/relleno\n  (" + formatComma(result.transparentPixels) +
			" píxeles). Píxeles visibles (índices != 0): " + formatComma(result.opaquePixels) + " en " +
			std::to_string(result.usedIndexList.size()) + " índices.\n\n";
		out += "Archivos:\n";
		out += "1. " + result.diagnosticPalette + "\n";
		out += "   Paleta .pal válida en el formato de UNI2-IM (cabecera contada de 16 bytes + 1 fila de 1024 bytes + trailer\n";
		out += "   UNI2IMPL, 1176 bytes). Cada índice recibió un color artificial: índices usados = colores vivos distintos;\n";
		out += "   índices no usados = gris oscuro; índice 0 = negro. Sirve para recolorear/inspeccionar sprites.\n\n";
		out += "2. " + result.chart + "\n";
		out += "   Mapa visual 16x16 de los 256 índices. Células coloreadas con borde blanco = índices usados (con cantidad\n";
		out += "   de píxeles, sprites en que aparece y color hexadecimal artificial). Células oscuras = índices no usados.\n\n";
		out += "2b. " + result.overview + "\n";
		out += "   Vista general de los " + spriteCount + " sprites (recortados al área no transparente, 50% de escala,\n";
		out += "   vecino más cercano) con los colores artificiales de la paleta de diagnóstico. Solo ilustrativo; las\n";
		out += "   máscaras usan 1:1.\n\n";
		out += "3. masks/index_NNN.png (" + maskCount + " archivos; NNN = índices usados 001..254)\n";
		out += "   Máscaras individuales por índice usado (los índices no usados no tienen máscara; el índice 0 es transparencia).\n";
		out += "   Cada máscara es un PNG 1-bit " + std::to_string(result.maskSheetWidth) + "x" + maskHeight +
			" (negro = no pertenece al índice; blanco = pertenece),\n";
		out += "   con todos los sprites recortados a la caja no transparente y organizados en el mismo diseño.\n";
		out += "   El diseño exacto de cada sprite (id, archivo, x, y, ancho, alto, crop original) está en layout.json.\n\n";
		out += "4. " + result.indexCountsCsv + "\n";
		out += "   Filas para los 256 índices. Columnas: index, used, original_r, original_g, original_b, original_a,\n";
		out += "   original_hex, pixels, sprites_with_index, diagnostic_r, diagnostic_g, diagnostic_b, diagnostic_hex.\n";
		out += "   - original_* = color de la fila 0 de la paleta de origen seleccionada.\n";
		out += "   - pixels = cantidad total de píxeles con ese índice en los " + spriteCount +
			" sprites (el índice 0 incluye relleno transparente).\n";
		out += "   - sprites_with_index = número de sprites en que aparece el índice (para el índice 0, todos los " +
			spriteCount + ").\n\n";
		out += "Observaciones:\n";
		out += "- Las máscaras y conteos reflejan los sprites indexados; no se modifica ningún .cg, .pat, .ha6 ni archivo de juego.\n";
		out += "- Los colores originales del CSV provienen de la fila 0 de la paleta seleccionada; otras filas de una .pal stock son variaciones de color del juego.\n";
		return out;
	}

	std::string out;
	out += title + "\n" + line + "\n\n";
	out += "Source:\n";
	out += "- Palette: " + source.paletteDescription + " (" + std::to_string(source.paletteRows) +
		" row(s) in source; row 0 used).\n";
	out += "- Sprites: " + spritesDesc + ".\n";
	out += "- Pixels counted: all " + formatComma(result.totalPixels) + " pixels of " + spriteCount +
		" sprites; index 0 is transparent/padding\n  (" + formatComma(result.transparentPixels) +
		" pixels). Visible pixels (indices != 0): " + formatComma(result.opaquePixels) + " across " +
		std::to_string(result.usedIndexList.size()) + " indices.\n\n";
	out += "Files:\n";
	out += "1. " + result.diagnosticPalette + "\n";
	out += "   Valid UNI2-IM counted .pal (16-byte header + one 1024-byte row + UNI2IMPL trailer, 1176 bytes).\n";
	out += "   Each index got an artificial diagnostic colour: used indices = vivid distinct colours;\n";
	out += "   unused indices = dark slate; index 0 = black. Useful to recolour/inspect sprites by index.\n\n";
	out += "2. " + result.chart + "\n";
	out += "   Visual 16x16 map of all 256 indices. Coloured cells with a white outline = used indices (with\n";
	out += "   pixel count, sprite occurrence count and artificial hex colour). Dark cells = unused indices.\n\n";
	out += "2b. " + result.overview + "\n";
	out += "   Overview of all " + spriteCount + " sprites (cropped to the non-transparent area, 50% scale, nearest\n";
	out += "   neighbour) using the artificial diagnostic palette colours. Illustrative only; masks use 1:1.\n\n";
	out += "3. masks/index_NNN.png (" + maskCount + " files; NNN = used indices 001..254)\n";
	out += "   Individual masks per used index (unused indices have no mask; index 0 is transparency).\n";
	out += "   Each mask is a 1-bit PNG " + std::to_string(result.maskSheetWidth) + "x" + maskHeight +
		" (black = not this index; white = pixel uses it),\n";
	out += "   with every sprite cropped to its non-transparent bounding box and arranged in the same layout.\n";
	out += "   The exact layout of every sprite (id, file, x, y, width, height, original crop) is in layout.json.\n\n";
	out += "4. " + result.indexCountsCsv + "\n";
	out += "   One row per index (256 rows). Columns: index, used, original_r, original_g, original_b,\n";
	out += "   original_a, original_hex, pixels, sprites_with_index, diagnostic_r, diagnostic_g,\n";
	out += "   diagnostic_b, diagnostic_hex.\n";
	out += "   - original_* = colour of row 0 of the selected source palette.\n";
	out += "   - pixels = total pixels with that index across all " + spriteCount +
		" sprites (index 0 includes transparent padding).\n";
	out += "   - sprites_with_index = number of sprites containing that index (for index 0, all " + spriteCount + ").\n\n";
	out += "Observations:\n";
	out += "- Masks and counts reflect the indexed sprites; no .cg, .pat, .ha6 or gameplay file is modified.\n";
	out += "- Original colours in the CSV come from row 0 of the selected palette; other rows that may exist in\n";
	out += "  a stock .pal are game colour variations.\n";
	return out;
}

struct ArtifactWriter
{
	std::string root;
	std::vector<DiagnosticsFileInfo> files;
	uint64_t totalBytes = 0;

	bool write(const std::string& rel, const std::vector<uint8_t>& bytes, std::string* error)
	{
		const std::string full = fs::join(root, rel);
		if (!fs::writeFile(full, bytes, error))
			return false;
		DiagnosticsFileInfo info;
		info.path = rel;
		info.bytes = static_cast<uint64_t>(bytes.size());
		info.sha256 = sha256Hex(bytes);
		files.push_back(std::move(info));
		totalBytes += bytes.size();
		return true;
	}

	bool writeText(const std::string& rel, const std::string& text, std::string* error)
	{
		std::vector<uint8_t> bytes(text.begin(), text.end());
		return write(rel, bytes, error);
	}
};

std::string csvHex(const uint8_t* rgba, int channels)
{
	char buffer[16] = {};
	if (channels == 4)
		std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X%02X", rgba[0], rgba[1], rgba[2], rgba[3]);
	else
		std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", rgba[0], rgba[1], rgba[2]);
	return buffer;
}

std::string buildCsv(const DiagnosticsSource& source, const std::array<uint8_t, 1024>& diag,
	const std::array<uint64_t, 256>& counts, const std::array<uint64_t, 256>& occurrences,
	const std::vector<int>& usedIndices, size_t spriteCount)
{
	std::array<bool, 256> used = {};
	for (int idx : usedIndices)
		used[static_cast<size_t>(idx)] = true;
	std::string out =
		"index,used,original_r,original_g,original_b,original_a,original_hex,pixels,sprites_with_index,"
		"diagnostic_r,diagnostic_g,diagnostic_b,diagnostic_hex\r\n";
	for (int idx = 0; idx < 256; ++idx)
	{
		const uint8_t* const orig = source.palette.data() + static_cast<size_t>(idx) * 4;
		const uint8_t* const dr = diag.data() + static_cast<size_t>(idx) * 4;
		const uint64_t occ = idx == 0 ? static_cast<uint64_t>(spriteCount) : occurrences[static_cast<size_t>(idx)];
		out += std::to_string(idx) + ",";
		out += used[static_cast<size_t>(idx)] ? "1," : "0,";
		out += std::to_string(orig[0]) + "," + std::to_string(orig[1]) + "," + std::to_string(orig[2]) + "," +
			std::to_string(orig[3]) + "," + csvHex(orig, 4) + ",";
		out += std::to_string(counts[static_cast<size_t>(idx)]) + "," + std::to_string(occ) + ",";
		out += std::to_string(dr[0]) + "," + std::to_string(dr[1]) + "," + std::to_string(dr[2]) + "," +
			csvHex(dr, 3) + "\r\n";
	}
	return out;
}

std::string buildLayoutJson(const DiagnosticsSource& source, const DiagnosticsResult& result,
	const std::vector<Item>& items, const std::vector<size_t>& layoutOrder, const std::string& spritesDesc)
{
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.key("character");
	w.beginObject();
	w.field("id", source.characterId);
	w.field("name", source.characterName);
	w.endObject();
	w.key("source");
	w.beginObject();
	w.field("palette", source.paletteDescription);
	w.field("sprites", spritesDesc);
	w.endObject();
	w.field("diagnosticPalette", result.diagnosticPalette);
	w.key("maskSheet");
	w.beginObject();
	w.field("width", result.maskSheetWidth);
	w.field("height", result.maskSheetHeight);
	w.field("background", "black (0)");
	w.field("foreground", "white (255) where the pixel uses the mask index");
	w.field("spritesCroppedTo", "non-zero (non-transparent) pixel bounding box");
	w.field("note", "All mask sheets share this sprite layout; see sprite x/y/width/height.");
	w.endObject();
	w.key("sprites");
	w.beginArray();
	for (size_t index : layoutOrder)
	{
		const Item& item = items[index];
		w.beginObject();
		w.field("id", item.id);
		w.field("file", item.sprite->file);
		w.field("x", item.x);
		w.field("y", item.y);
		w.field("width", item.bw);
		w.field("height", item.bh);
		w.key("sourceCrop");
		w.beginObject();
		w.field("x", item.bx);
		w.field("y", item.by);
		w.field("width", item.bw);
		w.field("height", item.bh);
		w.endObject();
		w.endObject();
	}
	w.endArray();
	w.endObject();
	return w.str();
}

std::string buildManifestJson(const DiagnosticsSource& source, const DiagnosticsResult& result,
	const std::vector<DiagnosticsFileInfo>& files)
{
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.key("character");
	w.beginObject();
	w.field("id", source.characterId);
	w.field("name", source.characterName);
	w.endObject();
	w.key("sourcePalette");
	w.beginObject();
	w.field("file", result.paletteFile);
	w.field("sha256", result.paletteSha256);
	w.field("rows", result.paletteRows);
	w.field("usedRow", result.paletteUsedRow);
	w.endObject();
	w.field("sprites", static_cast<uint64_t>(result.spriteCount));
	w.field("usedIndices", static_cast<uint64_t>(result.usedIndexList.size()));
	w.key("usedIndexList");
	w.beginArray();
	for (int idx : result.usedIndexList)
		w.value(idx);
	w.endArray();
	w.field("totalPixels", result.totalPixels);
	w.field("opaquePixels", result.opaquePixels);
	w.field("transparentIndexZeroPixels", result.transparentPixels);
	w.key("files");
	w.beginArray();
	for (const DiagnosticsFileInfo& info : files)
	{
		w.beginObject();
		w.field("path", info.path);
		w.field("bytes", info.bytes);
		w.field("sha256", info.sha256);
		w.endObject();
	}
	w.endArray();
	w.endObject();
	return w.str();
}

std::string spritesDescription(const DiagnosticsSource& source, const std::string& spriteSource, size_t spriteCount)
{
	if (source.sourceKind == "package")
		return std::to_string(spriteCount) + " indexed sprites from variation package \"" + source.sourceName +
			"\" (validated .cg asset)";
	const std::string kind = spriteSource == "original" ? "original .cg" : "working edits";
	return std::to_string(spriteCount) + " indexed sprites from project \"" + source.sourceName + "\" (" + kind + ")";
}

} // namespace

std::string defaultDiagnosticsLabel(const std::string& characterName)
{
	std::string label = sanitizeLabel(characterName);
	if (label.empty() || label == "." || label == "..")
		label = "Diagnostics";
	return label;
}

bool loadProjectDiagnosticsSource(const Project& project, DiagnosticsSource& out, std::string* error,
	const std::string& spriteSource)
{
	out = DiagnosticsSource{};
	const std::string request = trimCopy(spriteSource.empty() ? std::string("working") : spriteSource);
	if (request != "working" && request != "original")
	{
		setError(error, "sprite source must be 'working' or 'original'");
		return false;
	}

	out.sourceKind = "project";
	out.sourceName = project.name;
	out.sourceRoot = project.root;
	out.characterId = project.characterId;
	out.characterName = project.characterName;
	out.characterFolder = project.characterFolder;
	out.cgSha256 = project.cg.sha256;
	out.embeddedPalette = embeddedOpaquePalette(project.cgFile);

	std::string detail;
	if (!project.pal.file.empty())
	{
		const std::string palPath = fs::join(project.root, project.pal.file);
		std::vector<uint8_t> palBytes;
		if (!fs::readFile(palPath, palBytes, &detail))
		{
			setError(error, "original palette: " + detail);
			return false;
		}
		PaletteRow row;
		if (!pal::parseFile(palBytes, row, nullptr, &detail))
		{
			setError(error, "original palette: " + detail);
			return false;
		}
		const std::string display = fs::fileName(project.pal.file);
		const int rows = project.catalog.stockPaletteRows > 0 ? project.catalog.stockPaletteRows : 1;
		applyPaletteRow(out, row, display, sha256Hex(palBytes), rows,
			display + ", row 0 (default/original)");
	}
	else
	{
		applyEmbeddedPalette(out, project.characterId + ".cg (embedded)",
			"embedded palette from " + project.characterId + ".cg (offset 0x14), alpha forced to 255");
	}

	for (const SpriteEntry& sprite : project.catalog.sprites)
	{
		if (!sprite.editable)
			continue;
		IndexedImage image;
		bool modified = false;
		const bool loaded = request == "original"
			? loadOriginalSprite(project, sprite.id, image, &detail)
			: loadWorkingSprite(project, sprite.id, image, modified, &detail);
		if (!loaded)
		{
			setError(error, "sprite " + std::to_string(sprite.id) + ": " + detail);
			return false;
		}
		if (image.width <= 0 || image.height <= 0 ||
			image.indices.size() != static_cast<size_t>(image.width) * static_cast<size_t>(image.height))
		{
			setError(error, "sprite " + std::to_string(sprite.id) + " has invalid dimensions");
			return false;
		}
		DiagnosticsSprite entry;
		entry.id = sprite.id;
		entry.file = spriteFileRel(sprite.id);
		entry.width = image.width;
		entry.height = image.height;
		entry.indices = std::move(image.indices);
		out.sprites.push_back(std::move(entry));
	}
	if (out.sprites.empty())
	{
		setError(error, "project has no editable sprites for diagnostics");
		return false;
	}
	return true;
}

bool loadPackageDiagnosticsSource(const std::string& packageDir, DiagnosticsSource& out, std::string* error,
	const std::string& spriteSource)
{
	out = DiagnosticsSource{};
	const std::string request = trimCopy(spriteSource.empty() ? std::string("working") : spriteSource);
	if (request != "working" && request != "original")
	{
		setError(error, "sprite source must be 'working' or 'original'");
		return false;
	}

	std::string detail;
	VariantValidation validation;
	if (!validateVariantPackage(packageDir, validation, &detail))
	{
		setError(error, "package validation failed: " + detail);
		return false;
	}

	JsonValue manifest;
	if (!JsonValue::parseFile(fs::join(packageDir, "manifest.json"), manifest, &detail))
	{
		setError(error, "manifest.json: " + detail);
		return false;
	}
	const JsonValue* const assets = manifest.find("assets");
	if (assets == nullptr || !assets->isArray() || assets->array.empty() || !assets->array[0].isObject())
	{
		setError(error, "manifest.assets[0] is missing");
		return false;
	}
	const std::string assetRel = assets->array[0].stringOr("path");
	if (assetRel.empty())
	{
		setError(error, "manifest.assets[0].path is missing");
		return false;
	}

	std::vector<uint8_t> cgBytes;
	if (!fs::readFile(fs::join(packageDir, assetRel), cgBytes, &detail))
	{
		setError(error, "package cg: " + detail);
		return false;
	}
	CgFile cg;
	if (!cg.parse(std::move(cgBytes), &detail))
	{
		setError(error, "package cg: " + detail);
		return false;
	}

	out.sourceKind = "package";
	out.sourceName = validation.variantName;
	out.sourceRoot = validation.packageDir;
	out.characterId = validation.characterId;
	out.characterName = validation.characterName;
	out.characterFolder = validation.characterFolder;
	out.cgSha256 = validation.cgSha256;
	out.embeddedPalette = embeddedOpaquePalette(cg);

	if (validation.hasPalette)
	{
		std::vector<uint8_t> palBytes;
		if (!fs::readFile(fs::join(packageDir, "palette.pal"), palBytes, &detail))
		{
			setError(error, "package palette.pal: " + detail);
			return false;
		}
		PaletteRow row;
		if (!pal::parseFile(palBytes, row, nullptr, &detail))
		{
			setError(error, "package palette.pal: " + detail);
			return false;
		}
		const std::string sha = validation.paletteSha256.empty() ? sha256Hex(palBytes) : validation.paletteSha256;
		applyPaletteRow(out, row, "palette.pal", sha, 1, "package palette.pal, row 0");
	}
	else
	{
		applyEmbeddedPalette(out, out.characterId + ".cg (embedded)",
			"embedded palette from package " + assetRel + " (offset 0x14), alpha forced to 255");
	}

	for (size_t i = 0; i < cg.imageCount(); ++i)
	{
		if (!cg.image(i).supported)
			continue;
		CgBitmap bitmap;
		if (!cg.readImage(i, bitmap, &detail))
		{
			setError(error, "package cg image " + std::to_string(i) + ": " + detail);
			return false;
		}
		if (bitmap.width <= 0 || bitmap.height <= 0 ||
			bitmap.pixels.size() != static_cast<size_t>(bitmap.width) * static_cast<size_t>(bitmap.height))
		{
			setError(error, "package cg image " + std::to_string(i) + " has invalid dimensions");
			return false;
		}
		DiagnosticsSprite entry;
		entry.id = static_cast<int>(i);
		entry.file = spriteFileRel(entry.id);
		entry.width = bitmap.width;
		entry.height = bitmap.height;
		entry.indices = std::move(bitmap.pixels);
		out.sprites.push_back(std::move(entry));
	}
	if (out.sprites.empty())
	{
		setError(error, "package has no supported sprites for diagnostics");
		return false;
	}
	return true;
}

bool exportDiagnostics(const DiagnosticsSource& source, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error)
{
	result = DiagnosticsResult{};

	std::string language;
	if (!normalizeLanguage(options.language, language))
	{
		setError(error, "unsupported language '" + options.language + "' (expected en, pt-BR or es)");
		return false;
	}
	bool modeOk = false;
	const std::string paletteMode = normalizePaletteMode(options.paletteMode, modeOk);
	if (!modeOk)
	{
		setError(error, "unsupported palette mode '" + options.paletteMode +
			"' (expected original, active, embedded or custom)");
		return false;
	}
	const std::string spriteSource = trimCopy(options.spriteSource.empty() ? std::string("working") : options.spriteSource);
	if (spriteSource != "working" && spriteSource != "original")
	{
		setError(error, "sprite source must be 'working' or 'original'");
		return false;
	}
	if (source.characterId.empty())
	{
		setError(error, "diagnostics source has no character id");
		return false;
	}
	if (source.sprites.empty())
	{
		setError(error, "diagnostics source has no sprites");
		return false;
	}
	for (const DiagnosticsSprite& sprite : source.sprites)
	{
		if (sprite.width <= 0 || sprite.height <= 0 ||
			sprite.indices.size() != static_cast<size_t>(sprite.width) * static_cast<size_t>(sprite.height))
		{
			setError(error, "diagnostics sprite " + std::to_string(sprite.id) + " has invalid dimensions");
			return false;
		}
	}
	const std::string rawOut = trimCopy(options.outputDir);
	if (rawOut.empty())
	{
		setError(error, "output directory is required");
		return false;
	}
	const std::string outDir = fs::trimTrailingSeparators(fs::absolute(rawOut));
	if (outDir.empty() || fs::parent(outDir) == outDir)
	{
		setError(error, "output directory cannot be the filesystem root");
		return false;
	}

	const std::string characterName = source.characterName.empty() ? source.characterId : source.characterName;
	std::string label;
	if (options.label.empty())
		label = defaultDiagnosticsLabel(characterName);
	else
		label = sanitizeLabel(options.label);
	if (label.empty() || label == "." || label == "..")
	{
		setError(error, "artifact label is empty or invalid");
		return false;
	}

	const std::string sourceRoot = source.sourceRoot.empty() ? std::string() : fs::trimTrailingSeparators(fs::absolute(source.sourceRoot));
	if (!sourceRoot.empty() && isPathInside(outDir, sourceRoot))
	{
		setError(error, "output directory must not be inside the source project/package folder");
		return false;
	}

	std::string zipPath;
	if (options.createZip)
	{
		const std::string rawZip = trimCopy(options.zipPath);
		zipPath = rawZip.empty() ? outDir + ".zip" : fs::trimTrailingSeparators(fs::absolute(rawZip));
		if (zipPath.empty() || fs::parent(zipPath) == zipPath)
		{
			setError(error, "zip path is invalid");
			return false;
		}
		if (isPathInside(zipPath, outDir))
		{
			setError(error, "zip path must be outside the output directory");
			return false;
		}
		if (!sourceRoot.empty() && isPathInside(zipPath, sourceRoot))
		{
			setError(error, "zip path must not be inside the source project/package folder");
			return false;
		}
		if (fs::exists(zipPath))
		{
			if (!options.overwrite)
			{
				setError(error, "zip archive already exists (use overwrite/--force): " + zipPath);
				return false;
			}
			if (fs::isDirectory(zipPath))
			{
				setError(error, "zip path exists and is a directory: " + zipPath);
				return false;
			}
		}
	}

	std::string detail;
	if (fs::exists(outDir))
	{
		if (!fs::isDirectory(outDir))
		{
			setError(error, "output path exists and is not a directory: " + outDir);
			return false;
		}
		std::vector<std::string> files;
		std::vector<std::string> dirs;
		if (!fs::listDirectory(outDir, files, &detail) || !fs::listSubdirectories(outDir, dirs, &detail))
		{
			setError(error, "cannot inspect output directory: " + detail);
			return false;
		}
		if ((!files.empty() || !dirs.empty()) && !options.overwrite)
		{
			setError(error, "output directory is not empty (use overwrite/--force): " + outDir);
			return false;
		}
		if (!files.empty() || !dirs.empty())
		{
			if (!fs::removeDirectoryRecursive(outDir, &detail))
			{
				setError(error, "cannot replace output directory: " + detail);
				return false;
			}
		}
	}
	if (!fs::createDirectories(outDir, &detail) || !fs::createDirectories(fs::join(outDir, "masks"), &detail))
	{
		setError(error, "cannot create output directory: " + detail);
		return false;
	}
	if (options.createZip)
	{
		const std::string zipParent = fs::parent(zipPath);
		if (!zipParent.empty() && !fs::createDirectories(zipParent, &detail))
		{
			setError(error, "cannot create zip parent directory: " + detail);
			return false;
		}
	}

	// ------------------------------------------------------------- statistics
	std::array<uint64_t, 256> counts = {};
	std::array<uint64_t, 256> occurrences = {};
	std::vector<Item> items;
	items.reserve(source.sprites.size());
	uint64_t totalPixels = 0;

	for (const DiagnosticsSprite& sprite : source.sprites)
	{
		std::array<bool, 256> present = {};
		int minX = sprite.width;
		int minY = sprite.height;
		int maxX = -1;
		int maxY = -1;
		for (int y = 0; y < sprite.height; ++y)
		{
			const uint8_t* const row = sprite.indices.data() + static_cast<size_t>(y) * sprite.width;
			for (int x = 0; x < sprite.width; ++x)
			{
				const uint8_t index = row[x];
				counts[index] += 1;
				present[index] = true;
				if (index != 0)
				{
					if (x < minX) minX = x;
					if (x > maxX) maxX = x;
					if (y < minY) minY = y;
					if (y > maxY) maxY = y;
				}
			}
		}
		totalPixels += static_cast<uint64_t>(sprite.width) * static_cast<uint64_t>(sprite.height);
		for (int idx = 1; idx < 256; ++idx)
			if (present[static_cast<size_t>(idx)])
				occurrences[static_cast<size_t>(idx)] += 1;

		Item item;
		item.sprite = &sprite;
		item.id = sprite.id;
		if (maxX >= 0)
		{
			item.bx = minX;
			item.by = minY;
			item.bw = maxX - minX + 1;
			item.bh = maxY - minY + 1;
		}
		else
		{
			item.bx = 0;
			item.by = 0;
			item.bw = 1;
			item.bh = 1;
		}
		for (int idx = 1; idx < 256; ++idx)
			if (present[static_cast<size_t>(idx)])
				item.used[static_cast<size_t>(idx >> 6)] |= (1ull << (idx & 63));
		if (item.bw > kMaskSheetWidth)
		{
			setError(error, "sprite " + std::to_string(item.id) +
				" non-transparent width exceeds the 4096px mask sheet width");
			return false;
		}
		items.push_back(item);
	}
	occurrences[0] = static_cast<uint64_t>(items.size());

	std::vector<int> usedIndices;
	uint64_t opaquePixels = 0;
	for (int idx = 1; idx < 256; ++idx)
	{
		if (counts[static_cast<size_t>(idx)] > 0)
		{
			usedIndices.push_back(idx);
			opaquePixels += counts[static_cast<size_t>(idx)];
		}
	}
	const uint64_t transparentPixels = counts[0];
	const std::array<uint8_t, 1024> diag = makeDiagnosticPalette(usedIndices);

	// --------------------------------------------------------------- packing
	std::vector<size_t> layoutOrder(items.size());
	for (size_t i = 0; i < items.size(); ++i)
		layoutOrder[i] = i;
	std::sort(layoutOrder.begin(), layoutOrder.end(), [&](size_t a, size_t b) {
		if (items[a].bh != items[b].bh)
			return items[a].bh > items[b].bh;
		return items[a].id < items[b].id;
	});
	{
		int x = 0;
		int y = 0;
		int rowHeight = 0;
		for (size_t index : layoutOrder)
		{
			Item& item = items[index];
			if (x + item.bw > kMaskSheetWidth)
			{
				x = 0;
				y += rowHeight;
				rowHeight = 0;
			}
			item.x = x;
			item.y = y;
			x += item.bw;
			if (item.bh > rowHeight)
				rowHeight = item.bh;
		}
		result.maskSheetWidth = kMaskSheetWidth;
		result.maskSheetHeight = y + rowHeight;
	}

	std::vector<size_t> overviewOrder(items.size());
	for (size_t i = 0; i < items.size(); ++i)
	{
		items[i].ovw = std::max(1, (items[i].bw + 1) / 2);
		items[i].ovh = std::max(1, (items[i].bh + 1) / 2);
		overviewOrder[i] = i;
	}
	std::sort(overviewOrder.begin(), overviewOrder.end(), [&](size_t a, size_t b) {
		if (items[a].ovh != items[b].ovh)
			return items[a].ovh > items[b].ovh;
		return items[a].id < items[b].id;
	});
	{
		int x = 0;
		int y = 0;
		int rowHeight = 0;
		for (size_t index : overviewOrder)
		{
			Item& item = items[index];
			if (x + item.ovw > kOverviewWidth)
			{
				x = 0;
				y += rowHeight + 2;
				rowHeight = 0;
			}
			item.ovx = x;
			item.ovy = y;
			x += item.ovw + 2;
			if (item.ovh > rowHeight)
				rowHeight = item.ovh;
		}
		result.overviewWidth = kOverviewWidth;
		result.overviewHeight = y + rowHeight;
	}

	// ------------------------------------------------------------ render PNGs
	RgbaImage overview;
	overview.width = result.overviewWidth;
	overview.height = result.overviewHeight;
	overview.pixels.assign(static_cast<size_t>(overview.width) * overview.height * 4, 0);
	fillImage(overview, 20, 22, 28);
	for (size_t index : overviewOrder)
	{
		const Item& item = items[index];
		const DiagnosticsSprite& sprite = *item.sprite;
		for (int y = 0; y < item.ovh; ++y)
		{
			const int sy = std::min(item.bh - 1,
				static_cast<int>(std::floor((y + 0.5) * static_cast<double>(item.bh) / item.ovh)));
			for (int x = 0; x < item.ovw; ++x)
			{
				const int sx = std::min(item.bw - 1,
					static_cast<int>(std::floor((x + 0.5) * static_cast<double>(item.bw) / item.ovw)));
				const uint8_t idx = sprite.indices[static_cast<size_t>(item.by + sy) * sprite.width +
					static_cast<size_t>(item.bx + sx)];
				if (idx == 0)
					continue;
				uint8_t* const dst = overview.pixels.data() +
					(static_cast<size_t>(item.ovy + y) * overview.width + item.ovx + x) * 4;
				const uint8_t* const rgb = diag.data() + static_cast<size_t>(idx) * 4;
				dst[0] = rgb[0];
				dst[1] = rgb[1];
				dst[2] = rgb[2];
				dst[3] = 255;
			}
		}
	}
	RgbaImage chart = buildChart(characterName, source.characterId, source, diag, counts, occurrences,
		usedIndices, opaquePixels, items.size());

	result.outputDir = outDir;
	result.label = label;
	result.language = language;
	result.sourceKind = source.sourceKind;
	result.sourceName = source.sourceName;
	result.characterId = source.characterId;
	result.characterName = characterName;
	result.spriteSource = spriteSource;
	result.paletteMode = paletteMode;
	result.paletteFile = source.paletteFile.empty() ? (source.characterId + ".pal") : source.paletteFile;
	result.paletteSha256 = source.paletteSha256.empty() ? sha256Hex(source.palette.data(), source.palette.size()) : source.paletteSha256;
	result.paletteRows = source.paletteRows > 0 ? source.paletteRows : 1;
	result.paletteUsedRow = source.paletteUsedRow;
	result.paletteDescription = source.paletteDescription.empty()
		? (result.paletteFile + ", row 0") : source.paletteDescription;
	result.spriteCount = items.size();
	result.totalPixels = totalPixels;
	result.opaquePixels = opaquePixels;
	result.transparentPixels = transparentPixels;
	result.usedIndexList = usedIndices;
	result.maskCount = usedIndices.size();
	result.maskSheetWidth = kMaskSheetWidth;
	result.diagnosticPalette = label + "_Diagnostic.pal";
	result.chart = label + "_UsedIndices.png";
	result.overview = label + "_DiagnosticSprites.png";
	result.indexCountsCsv = label + "_IndexCounts.csv";
	result.layout = "layout.json";
	result.readme = "README.txt";
	result.manifest = "manifest.json";

	ArtifactWriter writer;
	writer.root = outDir;

	// 1. Diagnostic palette (.pal): valid counted UNI2-IM format.
	{
		PaletteRow diagRow = rowFromArray(diag);
		PaletteInfo info;
		info.name = label + " Diagnostic Indices";
		info.creator = "MrWest";
		const std::string origin = lowerCopy(result.paletteMode) == "original" ? "original palette row 0"
			: lowerCopy(result.paletteMode) == "active" ? "active palette row 0"
				: lowerCopy(result.paletteMode) == "embedded" ? "embedded palette row 0" : "custom palette row 0";
		info.description = "Artificial index colors for " + source.characterId + " (" + origin +
			" used for CSV/masks)";
		const std::vector<uint8_t> palBytes = pal::serializeFile(diagRow, info);
		if (!writer.write(result.diagnosticPalette, palBytes, error))
			return false;
	}

	// 2. Used-index chart and sprite overview.
	{
		std::vector<uint8_t> bytes;
		if (!encodePngRgba(chart, bytes, &detail))
		{
			setError(error, "chart PNG: " + detail);
			return false;
		}
		if (!writer.write(result.chart, bytes, error))
			return false;
	}
	{
		std::vector<uint8_t> bytes;
		if (!encodePngRgba(overview, bytes, &detail))
		{
			setError(error, "overview PNG: " + detail);
			return false;
		}
		if (!writer.write(result.overview, bytes, error))
			return false;
	}
	// Release the large RGBA buffers before mask generation.
	overview.pixels.clear();
	overview.pixels.shrink_to_fit();
	chart.pixels.clear();
	chart.pixels.shrink_to_fit();

	// 3. Layout JSON.
	const std::string spritesDesc = spritesDescription(source, spriteSource, items.size());
	{
		const std::string layoutText = buildLayoutJson(source, result, items, layoutOrder, spritesDesc);
		if (!writer.writeText(result.layout, layoutText, error))
			return false;
	}

	// 4. Index counts CSV.
	{
		const std::string csv = buildCsv(source, diag, counts, occurrences, usedIndices, items.size());
		if (!writer.writeText(result.indexCountsCsv, csv, error))
			return false;
	}

	// 5. Masks, batched to scan each sprite crop once per batch of indices.
	const size_t rowBytes = static_cast<size_t>(kMaskSheetWidth / 8);
	const size_t maskBytes = rowBytes * static_cast<size_t>(result.maskSheetHeight);
	for (size_t start = 0; start < usedIndices.size(); start += kMaskBatch)
	{
		const size_t count = std::min(kMaskBatch, usedIndices.size() - start);
		std::vector<int> batch(usedIndices.begin() + static_cast<std::ptrdiff_t>(start),
			usedIndices.begin() + static_cast<std::ptrdiff_t>(start + count));
		std::array<uint8_t, 256> lookup = {};
		for (size_t slot = 0; slot < batch.size(); ++slot)
			lookup[static_cast<size_t>(batch[slot])] = static_cast<uint8_t>(slot + 1);
		std::vector<std::vector<uint8_t>> sheets(count, std::vector<uint8_t>(maskBytes, 0));
		for (size_t index : layoutOrder)
		{
			const Item& item = items[index];
			if (!intersectsBatch(item.used, batch))
				continue;
			const DiagnosticsSprite& sprite = *item.sprite;
			for (int y = 0; y < item.bh; ++y)
			{
				const uint8_t* const srcRow = sprite.indices.data() +
					static_cast<size_t>(item.by + y) * sprite.width + item.bx;
				const size_t sheetRow = static_cast<size_t>(item.y + y) * rowBytes;
				for (int x = 0; x < item.bw; ++x)
				{
					const uint8_t code = lookup[static_cast<size_t>(srcRow[x])];
					if (code == 0)
						continue;
					const int sheetX = item.x + x;
					sheets[static_cast<size_t>(code - 1)][sheetRow + static_cast<size_t>(sheetX >> 3)] |=
						static_cast<uint8_t>(0x80u >> (sheetX & 7));
				}
			}
		}
		for (size_t slot = 0; slot < batch.size(); ++slot)
		{
			char name[64] = {};
			std::snprintf(name, sizeof(name), "masks/index_%03d.png", batch[slot]);
			std::vector<uint8_t> png;
			if (!encodePngGray1(kMaskSheetWidth, result.maskSheetHeight, sheets[slot], png, &detail))
			{
				setError(error, std::string("mask PNG: ") + detail);
				return false;
			}
			if (!writer.write(name, png, error))
				return false;
			result.maskFiles.push_back(name);
		}
	}

	// 6. Localized README.
	{
		const std::string readmeText = buildReadme(language, source, result, spritesDesc);
		if (!writer.writeText(result.readme, readmeText, error))
			return false;
	}

	// 7. Manifest (excludes itself from files[]).
	std::sort(writer.files.begin(), writer.files.end(),
		[](const DiagnosticsFileInfo& a, const DiagnosticsFileInfo& b) { return a.path < b.path; });
	const std::string manifestText = buildManifestJson(source, result, writer.files);
	{
		const std::vector<uint8_t> manifestBytes(manifestText.begin(), manifestText.end());
		if (!fs::writeFile(fs::join(outDir, "manifest.json"), manifestBytes, error))
			return false;
		result.manifestSha256 = sha256Hex(manifestBytes);
		result.manifestBytes = manifestBytes.size();
		result.totalBytes = writer.totalBytes + manifestBytes.size();
	}
	result.files = writer.files;

	// 8. Optional zip archive (entries prefixed with the output folder name).
	if (options.createZip)
	{
		std::vector<std::string> allPaths;
		allPaths.reserve(result.files.size() + 1);
		for (const DiagnosticsFileInfo& info : result.files)
			allPaths.push_back(info.path);
		allPaths.push_back("manifest.json");
		std::sort(allPaths.begin(), allPaths.end());
		const std::string prefix = fs::fileName(outDir) + "/";
		std::vector<std::pair<std::string, std::vector<uint8_t>>> entries;
		entries.reserve(allPaths.size());
		for (const std::string& rel : allPaths)
		{
			std::vector<uint8_t> bytes;
			if (!fs::readFile(fs::join(outDir, rel), bytes, &detail))
			{
				setError(error, "zip input: " + detail);
				return false;
			}
			entries.emplace_back(prefix + rel, std::move(bytes));
		}
		std::vector<uint8_t> zipBytes;
		if (!writeZipArchive(entries, zipBytes, &detail))
		{
			setError(error, "zip archive: " + detail);
			return false;
		}
		if (!fs::writeFile(zipPath, zipBytes, error))
			return false;
		result.zipPath = zipPath;
		result.zipBytes = zipBytes.size();
		result.zipSha256 = sha256Hex(zipBytes);
	}
	return true;
}

bool exportProjectDiagnostics(const Project& project, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error)
{
	bool modeOk = false;
	const std::string mode = normalizePaletteMode(options.paletteMode, modeOk);
	if (!modeOk)
	{
		setError(error, "unsupported palette mode '" + options.paletteMode +
			"' (expected original, active, embedded or custom)");
		return false;
	}
	if (mode == "custom")
	{
		if (trimCopy(options.paletteFile).empty())
		{
			setError(error, "palette mode 'custom' requires paletteFile");
			return false;
		}
	}
	else if (!trimCopy(options.paletteFile).empty())
	{
		setError(error, "paletteFile is only valid with palette mode 'custom'");
		return false;
	}

	std::string detail;
	DiagnosticsSource source;
	if (!loadProjectDiagnosticsSource(project, source, &detail, options.spriteSource))
	{
		setError(error, detail);
		return false;
	}

	if (mode == "active")
	{
		if (project.hasCustomPalette)
		{
			applyPaletteRow(source, project.customPalette, "palette/palette.pal",
				sha256Hex(project.customPaletteBytes), 1,
				"active custom palette (palette/palette.pal), row 0");
		}
		else
		{
			source.paletteDescription = "active palette (no custom project palette set; using " +
				source.paletteFile + "), row 0 (default/original)";
		}
	}
	else if (mode == "embedded")
	{
		applyEmbeddedPalette(source, project.characterId + ".cg (embedded)",
			"embedded palette from " + project.characterId + ".cg (offset 0x14), alpha forced to 255");
	}
	else if (mode == "custom")
	{
		const std::string path = trimCopy(options.paletteFile);
		PaletteRow row;
		std::string sha;
		int rows = 1;
		if (!loadPaletteFile(path, row, sha, rows, &detail))
		{
			setError(error, detail);
			return false;
		}
		applyPaletteFile(source, path, row, sha, rows, "custom palette");
	}

	DiagnosticsOptions effective = options;
	effective.paletteMode = mode;
	return exportDiagnostics(source, effective, result, error);
}

bool exportPackageDiagnostics(const std::string& packageDir, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error)
{
	bool modeOk = false;
	const std::string mode = normalizePaletteMode(options.paletteMode, modeOk);
	if (!modeOk)
	{
		setError(error, "unsupported palette mode '" + options.paletteMode +
			"' (expected original, active, embedded or custom)");
		return false;
	}
	if (mode == "custom")
	{
		if (trimCopy(options.paletteFile).empty())
		{
			setError(error, "palette mode 'custom' requires paletteFile");
			return false;
		}
	}
	else if (!trimCopy(options.paletteFile).empty())
	{
		setError(error, "paletteFile is only valid with palette mode 'custom'");
		return false;
	}

	std::string detail;
	DiagnosticsSource source;
	if (!loadPackageDiagnosticsSource(packageDir, source, &detail, options.spriteSource))
	{
		setError(error, detail);
		return false;
	}

	if (mode == "embedded")
	{
		applyEmbeddedPalette(source, source.characterId + ".cg (embedded)",
			"embedded palette from package " + source.characterId +
			".cg (offset 0x14), alpha forced to 255");
	}
	else if (mode == "custom")
	{
		const std::string path = trimCopy(options.paletteFile);
		PaletteRow row;
		std::string sha;
		int rows = 1;
		if (!loadPaletteFile(path, row, sha, rows, &detail))
		{
			setError(error, detail);
			return false;
		}
		applyPaletteFile(source, path, row, sha, rows, "custom palette");
	}

	DiagnosticsOptions effective = options;
	effective.paletteMode = mode;
	return exportDiagnostics(source, effective, result, error);
}

} // namespace uni2
