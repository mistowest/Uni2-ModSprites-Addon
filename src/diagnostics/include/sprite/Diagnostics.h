#pragma once

#include "sprite/Image.h"
#include "sprite/Project.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// Generic AI-oriented palette-index diagnostics for any character. One
// reusable module works from project metadata (all characters) or a validated
// Type B variation package; there are no per-character tables or branches.
// Outputs are written by the caller under `outputDir` (never into game data).

struct DiagnosticsSprite
{
	int id = 0;
	std::string file; // "sprites/NNNN.png"
	int width = 0;
	int height = 0;
	std::vector<uint8_t> indices; // width * height, 8-bit palette indices (0 = transparent)
};

struct DiagnosticsSource
{
	std::string sourceKind; // "project" or "package"
	std::string sourceName; // project name or variant name
	std::string sourceRoot; // project root or package directory (write guard)
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	std::string cgSha256;

	// Selected palette row 0 used for CSV original colours and masks.
	std::array<uint8_t, 1024> palette = {}; // RGBA entries, row 0
	std::string paletteFile; // display name of the palette source
	std::string paletteSha256;
	int paletteRows = 1;
	int paletteUsedRow = 0;
	std::string paletteDescription;

	// Embedded .cg palette (alpha forced to 255) used by the "embedded" mode.
	std::array<uint8_t, 1024> embeddedPalette = {};

	std::vector<DiagnosticsSprite> sprites;
};

struct DiagnosticsOptions
{
	std::string outputDir; // required output folder (created/replaced per overwrite)
	std::string label; // artifact prefix; default = sanitized character name
	std::string language = "en"; // en, pt-BR or es (normalized)
	std::string paletteMode = "original"; // original, active, embedded or custom
	std::string paletteFile; // custom .pal input when paletteMode == "custom"
	std::string spriteSource = "working"; // project sprites: working or original
	bool createZip = false; // also write a zip archive of the output folder
	std::string zipPath; // optional; default <outputDir>.zip
	bool overwrite = false; // replace an existing non-empty output folder / zip
};

struct DiagnosticsFileInfo
{
	std::string path; // relative to outputDir, forward slashes
	uint64_t bytes = 0;
	std::string sha256;
};

struct DiagnosticsResult
{
	std::string outputDir;
	std::string label;
	std::string language;
	std::string sourceKind;
	std::string sourceName;
	std::string characterId;
	std::string characterName;
	std::string spriteSource;
	std::string paletteMode;
	std::string paletteFile;
	std::string paletteSha256;
	int paletteRows = 0;
	int paletteUsedRow = 0;
	std::string paletteDescription;

	std::string diagnosticPalette; // relative artifact names
	std::string chart;
	std::string overview;
	std::string indexCountsCsv;
	std::string layout;
	std::string readme;
	std::string manifest;
	std::string manifestSha256;
	uint64_t manifestBytes = 0;

	size_t spriteCount = 0;
	uint64_t totalPixels = 0;
	uint64_t opaquePixels = 0;
	uint64_t transparentPixels = 0;
	std::vector<int> usedIndexList;
	size_t maskCount = 0;
	std::vector<std::string> maskFiles; // relative paths in ascending index order
	int maskSheetWidth = 0;
	int maskSheetHeight = 0;
	int overviewWidth = 0;
	int overviewHeight = 0;

	std::vector<DiagnosticsFileInfo> files; // sorted relative files, excludes manifest.json
	uint64_t totalBytes = 0; // sum of all regular files in outputDir, including manifest.json
	std::string zipPath;
	uint64_t zipBytes = 0;
	std::string zipSha256;
};

// Loads all editable sprites and palette metadata from a project.
bool loadProjectDiagnosticsSource(const Project& project, DiagnosticsSource& out,
	std::string* error = nullptr, const std::string& spriteSource = "working");

// Validates a Type B package, loads every supported .cg image and selects the
// package palette (palette.pal row 0 when present, otherwise the .cg embedded
// palette).
bool loadPackageDiagnosticsSource(const std::string& packageDir, DiagnosticsSource& out,
	std::string* error = nullptr, const std::string& spriteSource = "working");

// Exports diagnostics from an already loaded source using source.palette.
bool exportDiagnostics(const DiagnosticsSource& source, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error = nullptr);

// Convenience wrappers: load + resolve palette mode + export. Palette modes:
// original (stock/original row 0), active (project custom palette when set,
// otherwise original; package palette when present, otherwise embedded),
// embedded (.cg palette at 0x14 with alpha forced to 255), custom (paletteFile).
bool exportProjectDiagnostics(const Project& project, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error = nullptr);
bool exportPackageDiagnostics(const std::string& packageDir, const DiagnosticsOptions& options,
	DiagnosticsResult& result, std::string* error = nullptr);

// Default artifact label: character name restricted to [A-Za-z0-9._-] with
// whitespace replaced by '_'.
std::string defaultDiagnosticsLabel(const std::string& characterName);

} // namespace uni2
