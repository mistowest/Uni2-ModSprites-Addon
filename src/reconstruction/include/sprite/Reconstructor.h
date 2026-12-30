#pragma once

#include "sprite/CgFile.h"
#include "sprite/Image.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uni2 {

// One validated sprite edit: pixels are palette indices and dimensions must
// match the original `.cg` image. Edits are keyed by `CgFile` image index.
struct SpriteEdit
{
	int id = -1;
	IndexedImage image;
};

struct ReconstructReport
{
	size_t totalSprites = 0;
	std::vector<int> editedSpriteIds;
	uint64_t originalBytes = 0;
	uint64_t rebuiltBytes = 0;
	uint64_t changedBytes = 0;
	uint64_t editedPixelBytes = 0;
	std::string originalSha256;
	std::string rebuiltSha256;
	std::vector<std::pair<uint64_t, uint64_t>> changedRanges; // [begin, end)
	bool unmodifiedByteIdentical = false;
	bool validationPassed = false;
};

// Rebuilds the complete `.cg` archive from the immutable original plus
// indexed sprite edits. Only the inline pixel spans of edited sprites are
// written; every other byte is copied verbatim from the original.
bool reconstructCg(const CgFile& original, const std::vector<SpriteEdit>& edits,
	std::vector<uint8_t>& rebuilt, ReconstructReport& report, std::string* error = nullptr);

// Independent validation of a rebuilt archive: file size, table/header
// metadata, embedded palette, alignments, byte identity outside edited pixel
// spans, per-sprite bitmap round-trip and in-place safety.
bool validateRebuiltCg(const CgFile& original, const std::vector<SpriteEdit>& edits,
	const std::vector<uint8_t>& rebuilt, std::string* error = nullptr);

// Re-parses the rebuilt archive, checks every edited bitmap and re-runs the
// reconstruction; the two outputs must be byte-identical.
bool verifyRoundTrip(const CgFile& original, const std::vector<SpriteEdit>& edits,
	std::string* error = nullptr);

} // namespace uni2
