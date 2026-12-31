#pragma once

#include "sprite/Catalog.h"
#include "sprite/CgFile.h"
#include "sprite/Image.h"
#include "sprite/PalFile.h"
#include "sprite/Reconstructor.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

struct CreateProjectOptions
{
	std::string name;
	std::string projectDir;
	std::string cgPath;
	std::string palPath;
	std::string patPath;
	std::string ha6Path;
	std::string palettePath; // optional custom UNI2-IM .pal
	std::string cselCgPath; // optional data/_csel/csel_chrNNN.cg template
	std::string avaCgPath;  // optional grpdat/Network/new/avater/ava_chrNNN.cg template
};

struct ExtractionReport
{
	size_t total = 0;
	size_t extracted = 0;
	size_t alreadyPresent = 0;
	size_t skippedUnsupported = 0;
};

struct ImportResult
{
	bool changed = false;
	size_t changedPixels = 0;
};

struct OriginalFile
{
	std::string file; // relative to project root, empty when absent
	uint64_t size = 0;
	std::string sha256;
};

struct Project
{
	std::string root;
	std::string name;

	std::string characterId;
	int characterNumber = -1;
	std::string characterName;
	std::string characterFolder;

	OriginalFile cg;
	OriginalFile pal;
	OriginalFile pat;
	OriginalFile ha6;
	OriginalFile csel; // optional template data/_csel/csel_chrNNN.cg
	OriginalFile ava;  // optional template grpdat/Network/new/avater/ava_chrNNN.cg

	bool hasCustomPalette = false;
	PaletteRow customPalette;
	PaletteInfo customPaletteInfo;
	std::vector<uint8_t> customPaletteBytes;

	CharacterCatalog catalog;
	CgFile cgFile;
	CgFile cselCgFile;
	CgFile avaCgFile;
};

// Project directory layout (all relative paths are fixed):
//   project.json
//   original/chrNNN.{cg,pal,pat,ha6}
//   original/csel_chrNNN.cg and/or original/ava_chrNNN.cg (optional templates)
//   extracted/{catalog.json,sprites/NNNN.png,metadata/NNNN.json}
//   edits/{edits.json,sprites/NNNN.png}
//   palette/palette.pal            (only when a custom palette is set)
//   automation/                    (optional Lua scripts, never required)

bool createProject(const CreateProjectOptions& options, Project& out, std::string* error = nullptr);
bool loadProject(const std::string& root, Project& out, std::string* error = nullptr);
bool saveProjectMetadata(const Project& project, std::string* error = nullptr);
bool integrityCheck(const Project& project, std::string* error = nullptr);

std::array<uint8_t, 1024> activePalette(const Project& project);
// Palette written into editable indexed PNGs: index 0 fully transparent,
// active colours for indices 1..255.
std::array<uint8_t, 1024> workingPngPalette(const Project& project);

bool setProjectPalette(Project& project, const std::string& palPath, std::string* error = nullptr);
bool setProjectPaletteBytes(Project& project, const std::vector<uint8_t>& bytes,
	const std::string& fallbackName = "Custom", std::string* error = nullptr);
bool setProjectPaletteRow(Project& project, const PaletteRow& row, const PaletteInfo& info,
	std::string* error = nullptr);
bool clearProjectPalette(Project& project, std::string* error = nullptr);

// Captures colours from the PLTE chunk of indexed PNGs at the palette indices
// each sprite actually uses (index 0 is transparent and ignored). When the
// sprite uses colours different from the active stock palette, applying the
// capture switches the project to a custom palette; when the project already
// has a custom palette, mismatching PNG colours are rejected instead of being
// silently remapped. Several indexed images (for example every sprite of a
// bundle) can be added to one capture so inconsistencies are reported.
struct PngPaletteCapture
{
	bool projectCustom = false;
	bool needsCustom = false;
	PaletteRow row;
	std::array<uint8_t, 256> fromPng = {};
};

bool beginPngPaletteCapture(const Project& project, PngPaletteCapture& capture);
bool addIndexedImageToPaletteCapture(PngPaletteCapture& capture, const IndexedImage& image,
	std::string* error = nullptr);
bool applyPngPaletteCapture(Project& project, const PngPaletteCapture& capture,
	std::string* error = nullptr);

bool extractAll(Project& project, bool force, ExtractionReport& report, std::string* error = nullptr);
bool extractSprite(Project& project, int id, bool force, bool& wrote, std::string* error = nullptr);

std::string extractedSpritePath(const Project& project, int id);
std::string extractedMetadataPath(const Project& project, int id);
std::string editedSpritePath(const Project& project, int id);

bool loadOriginalSprite(const Project& project, int id, IndexedImage& out, std::string* error = nullptr);
// Returns the edited indexed sprite when one exists, otherwise the original.
bool loadWorkingSprite(const Project& project, int id, IndexedImage& out, bool& modified, std::string* error = nullptr);

bool isModified(const Project& project, int id);
std::vector<int> modifiedSpriteIds(const Project& project);

// Imports an indexed PNG (preferred) or, when `acceptRgba` is set, an RGBA
// PNG whose opaque colours map unambiguously onto the active palette.
bool importSpriteFile(Project& project, int id, const std::string& pngPath, bool acceptRgba,
	ImportResult& result, std::string* error = nullptr);
// Direct in-editor import: only indices and dimensions are used.
bool importSpriteImage(Project& project, int id, const IndexedImage& image, ImportResult& result,
	std::string* error = nullptr);
bool revertSprite(Project& project, int id, bool& reverted, std::string* error = nullptr);
size_t revertAllSprites(Project& project, std::string* error = nullptr);

// Writes edits/edits.json from the files currently present in edits/sprites.
bool writeEditsIndex(const Project& project, std::string* error = nullptr);

// Loads every saved sprite edit from edits/sprites into validated SpriteEdit
// records (pixels and dimensions checked against the original .cg).
bool collectSpriteEdits(const Project& project, std::vector<SpriteEdit>& edits,
	std::string* error = nullptr);

// Convenience wrappers combining project edit loading with reconstruction.
bool reconstructProjectCg(const Project& project, std::vector<uint8_t>& rebuilt,
	ReconstructReport& report, std::string* error = nullptr);
bool verifyProjectRoundTrip(const Project& project, std::string* error = nullptr);

} // namespace uni2
