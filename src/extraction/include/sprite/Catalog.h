#pragma once

#include "sprite/CgFile.h"
#include "sprite/Ha6File.h"
#include "sprite/PalFile.h"
#include "sprite/PatFile.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// One visual layer use of a `.cg` sprite inside a `.ha6` animation.
struct SpriteUsage
{
	uint32_t sequenceId = 0;
	int frameIndex = 0;
	int layerIndex = 0;
	int slot = 0;
	int offsetX = 0;
	int offsetY = 0;
};

struct SequenceSummary
{
	uint32_t id = 0;
	std::string rawName;
	std::string name;
	int frameCount = 0;
	int cgLayerCount = 0;
	int patLayerCount = 0;
	int totalDuration = 0;
	std::vector<int> spriteIds; // unique `.cg` indices referenced by this sequence
};

struct SpriteEntry
{
	int id = 0;
	std::string name;
	int width = 0;
	int height = 0;
	int boundsX1 = 0;
	int boundsY1 = 0;
	int boundsX2 = 0;
	int boundsY2 = 0;
	int typeId = 0;
	int bpp = 0;
	bool editable = false;
	bool unused = false;
	bool referenced = false;
	std::string issue;
	uint32_t referenceCount = 0;
	std::vector<SpriteUsage> usages;
};

// Read-only, decoded view of every visual file belonging to one character.
// `.ha6` is parsed only to map sprites to animations; its bytes are never
// part of the catalog and can never be rebuilt.
struct CharacterCatalog
{
	std::string characterId;   // "chr007"
	int characterNumber = -1;  // 7
	std::string characterName; // "Vatista"
	std::string characterFolder; // "Vatista"

	bool hasCg = false;
	bool hasPal = false;
	bool hasPat = false;
	bool hasHa6 = false;

	CgFormatStats cgStats;
	std::array<uint8_t, 1024> embeddedPalette = {};
	std::array<uint8_t, 1024> previewPalette = {};
	bool previewPaletteFromStock = false;
	int stockPaletteRows = 0;

	uint32_t patPatterns = 0;
	uint32_t patParts = 0;
	uint32_t patAtlases = 0;
	uint32_t patLayerUses = 0;
	uint32_t invalidCgReferences = 0;

	std::vector<SpriteEntry> sprites;
	std::vector<SequenceSummary> sequences;
};

const std::vector<std::string>& characterNames();

// Resolves `chrNNN` to its display name ("chr007" -> "Vatista"). Unknown ids
// keep a deterministic fallback so third-party characters still load.
bool describeCharacterId(const std::string& id, int& number, std::string& displayName, std::string* error = nullptr);
std::string characterIdForNumber(int number);

// Builds the full catalog from an original files folder. The cg path is
// mandatory; `palPath`, `patPath` and `ha6Path` may be empty when the
// corresponding file does not exist.
bool buildCatalog(const std::string& cgPath, const std::string& palPath,
	const std::string& patPath, const std::string& ha6Path,
	CharacterCatalog& out, std::string* error = nullptr);

// Builds a catalog from already-loaded file bytes.
bool buildCatalogFromData(const std::string& characterId,
	const std::vector<uint8_t>& cgData,
	const std::vector<uint8_t>* palData,
	const std::vector<uint8_t>* patData,
	const std::vector<uint8_t>* ha6Data,
	CharacterCatalog& out, std::string* error = nullptr);

} // namespace uni2
