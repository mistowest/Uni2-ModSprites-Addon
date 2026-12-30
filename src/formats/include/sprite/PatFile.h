#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace uni2 {

// Read-only summary of a `.pat` (PAniDataFile) effect/parts archive.
// Only metadata needed for inspection and reporting is extracted; pixel
// (DDS/DXT5) payloads are located but never decoded.
struct PatPattern
{
	int32_t id = 0;
	std::string name;
	int spriteCount = 0;
};

struct PatPart
{
	int32_t id = 0;
	std::string name;
	int32_t atlas = 0;
	int32_t u = 0, v = 0, w = 0, h = 0;
	int32_t width = 0, height = 0;
	uint32_t occurrences = 0;
};

struct PatAtlas
{
	int32_t id = 0;
	std::string name;
	int32_t width = 0;
	int32_t height = 0;
	std::string format;
	uint32_t dataOffset = 0;
	uint32_t dataSize = 0;
};

struct PatDocument
{
	std::vector<PatPattern> patterns;
	std::map<int32_t, PatPart> parts;
	std::vector<PatAtlas> atlases;
	uint32_t shapeCount = 0;
	size_t endOffset = 0;
	bool complete = false;
};

bool parsePat(const std::vector<uint8_t>& blob, PatDocument& out, std::string* error = nullptr);
bool loadPatFile(const std::string& path, PatDocument& out, std::string* error = nullptr);

} // namespace uni2
