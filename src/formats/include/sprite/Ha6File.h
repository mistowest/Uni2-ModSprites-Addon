#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// One `AFGX` layer reference inside a `.ha6` frame. `kind == 0` selects an
// 8bpp image index in the character's `.cg`; any other value is a `.pat`
// pattern/parts reference. Only visual layer selection and offsets are read;
// gameplay tables (`ASST`/`ATST`) are skipped untouched.
struct Ha6Layer
{
	int32_t slot = 0;
	int32_t kind = 0;
	int32_t sprite = -1;
	int32_t offsetX = 0;
	int32_t offsetY = 0;
};

struct Ha6Frame
{
	std::vector<Ha6Layer> layers;
	int duration = 1;
	int hitboxCount = 0;
	int attackboxCount = 0;
};

struct Ha6Sequence
{
	uint32_t id = 0;
	std::string name; // raw bytes as stored (Shift-JIS in the inspected data)
	std::string code;
	std::vector<Ha6Frame> frames;
};

struct Ha6Document
{
	std::vector<Ha6Sequence> sequences;
	size_t endOffset = 0;
	bool complete = false;
};

// Read-only structural walker for Hantei6DataFile (`.ha6`). It validates every
// tag length it consumes and refuses to continue on unknown tags; it never
// writes `.ha6` data.
bool parseHa6(const std::vector<uint8_t>& blob, Ha6Document& out, std::string* error = nullptr);
bool loadHa6File(const std::string& path, Ha6Document& out, std::string* error = nullptr);

// Printable ASCII rendering of a Shift-JIS name (non-ASCII bytes become '?').
std::string asciiPreview(const std::string& raw);

} // namespace uni2
