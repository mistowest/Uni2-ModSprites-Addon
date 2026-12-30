#include "sprite/PatFile.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include <algorithm>
#include <cstring>

namespace uni2 {

// Read-only structural reader for PAniDataFile (`.pat`). The tag-walking
// strategy mirrors UNI2-IM's `PatReader` (GPL-3.0-or-later) so that counts and
// offsets stay comparable with the integration target; DDS payloads and RLE
// streams are skipped, never materialised.

namespace {

constexpr size_t kBodyOffset = 0x20;

bool tagIs(const std::vector<uint8_t>& blob, size_t at, const char* name)
{
	return at + 4 <= blob.size() && std::memcmp(blob.data() + at, name, 4) == 0;
}

size_t resync(const std::vector<uint8_t>& blob, size_t at, const char* const* tags, size_t tagCount)
{
	size_t probe = at + 4;
	while (probe + 4 <= blob.size())
	{
		for (size_t i = 0; i < tagCount; ++i)
		{
			if (tagIs(blob, probe, tags[i]))
				return probe;
		}
		++probe;
	}
	return blob.size();
}

int32_t i32(const std::vector<uint8_t>& blob, size_t at)
{
	return at + 4 <= blob.size() ? readI32(blob.data() + at) : 0;
}

uint32_t u32(const std::vector<uint8_t>& blob, size_t at)
{
	return at + 4 <= blob.size() ? readU32(blob.data() + at) : 0;
}

uint64_t blocks(int width, int height, uint64_t blockBytes)
{
	const uint64_t across = static_cast<uint64_t>((width + 3) / 4);
	const uint64_t down = static_cast<uint64_t>((height + 3) / 4);
	return across * down * blockBytes;
}

uint64_t surfaceBytes(const std::vector<uint8_t>& blob, size_t at, int width, int height)
{
	if (at + 4 > blob.size() || width <= 0 || height <= 0)
		return 0;

	if (std::memcmp(blob.data() + at, "DXT5", 4) == 0)
		return blocks(width, height, 16);
	if (std::memcmp(blob.data() + at, "DXT1", 4) == 0)
		return blocks(width, height, 8);

	const uint32_t format = u32(blob, at);
	const uint64_t pixels = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
	if (format == 21 || format == 22)
		return pixels * 4;
	if (format == 23 || format == 25 || format == 26)
		return pixels * 2;
	return 0;
}

} // namespace

bool parsePat(const std::vector<uint8_t>& blob, PatDocument& out, std::string* error)
{
	out = PatDocument{};

	if (blob.size() < kBodyOffset + 8)
	{
		setError(error, "file is too small to be a PAniDataFile");
		return false;
	}
	if (std::memcmp(blob.data(), "PAniDataFile", 12) != 0)
	{
		setError(error, "missing 'PAniDataFile' signature");
		return false;
	}

	size_t at = kBodyOffset;
	if (tagIs(blob, at, "_STR"))
		at += 4;

	// Patterns.
	while (at + 8 <= blob.size() && tagIs(blob, at, "P_ST"))
	{
		PatPattern pattern;
		pattern.id = i32(blob, at + 4);
		at += 8;

		if (!tagIs(blob, at, "PANA"))
		{
			setError(error, "pattern " + std::to_string(pattern.id) + " has no PANA tag");
			return false;
		}

		if (at + 5 > blob.size())
		{
			setError(error, "truncated PANA tag");
			return false;
		}
		const size_t length = blob[at + 4];
		if (at + 5 + length > blob.size())
		{
			setError(error, "truncated PANA name");
			return false;
		}
		pattern.name.assign(reinterpret_cast<const char*>(blob.data() + at + 5), length);
		const size_t zero = pattern.name.find('\0');
		if (zero != std::string::npos)
			pattern.name.resize(zero);
		at += 5 + length;

		while (at + 4 <= blob.size())
		{
			if (tagIs(blob, at, "P_ED"))
			{
				at += 4;
				break;
			}

			size_t payload = static_cast<size_t>(-1);
			if (tagIs(blob, at, "PRXY") || tagIs(blob, at, "PRZM"))
				payload = 8;
			else if (tagIs(blob, at, "PRST") || tagIs(blob, at, "PRID") || tagIs(blob, at, "PRPR") ||
				tagIs(blob, at, "PRCL") || tagIs(blob, at, "PRSP"))
				payload = 4;
			else if (tagIs(blob, at, "PRFL") || tagIs(blob, at, "PRAL") || tagIs(blob, at, "PRRV"))
				payload = 1;
			else if (tagIs(blob, at, "PRA3"))
				payload = 16;
			else if (tagIs(blob, at, "PRED") || tagIs(blob, at, "APRC") || tagIs(blob, at, "LPRA"))
				payload = 0;

			if (payload == static_cast<size_t>(-1))
			{
				++at;
				continue;
			}

			if (tagIs(blob, at, "PRST"))
				++pattern.spriteCount;

			at += 4 + payload;
			if (at > blob.size())
				at = blob.size();
		}

		out.patterns.push_back(std::move(pattern));
	}

	// Parts and atlases.
	const char* const topTags[] = { "P_ST", "PPST", "PGST", "VEST", "_END" };
	const char* const cutTags[] = { "PPNA", "PPNM", "PPUV", "PPCC", "PPSS", "PPPA", "PPTP", "PPPP",
		"PPTE", "PPJP", "PPED" };
	const char* const atlasTags[] = { "PGST", "PPST", "P_ST", "VEST", "_END" };

	while (at + 4 <= blob.size())
	{
		if (tagIs(blob, at, "_END"))
		{
			out.endOffset = at + 4;
			out.complete = true;
			break;
		}

		if (tagIs(blob, at, "PPST") && at + 8 <= blob.size())
		{
			PatPart part;
			part.id = i32(blob, at + 4);
			at += 8;

			while (at + 4 <= blob.size())
			{
				if (tagIs(blob, at, "PPED"))
				{
					at += 4;
					break;
				}
				if (tagIs(blob, at, "PPNA"))
				{
					if (at + 5 > blob.size())
						break;
					const size_t length = blob[at + 4];
					if (at + 5 + length > blob.size())
						break;
					part.name.assign(reinterpret_cast<const char*>(blob.data() + at + 5), length);
					const size_t zero = part.name.find('\0');
					if (zero != std::string::npos)
						part.name.resize(zero);
					at += 5 + length;
					continue;
				}
				if (tagIs(blob, at, "PPNM"))
				{
					at += 8;
					continue;
				}
				if (tagIs(blob, at, "PPUV"))
				{
					part.u = i32(blob, at + 4);
					part.v = i32(blob, at + 8);
					part.w = i32(blob, at + 12);
					part.h = i32(blob, at + 16);
					at += 20;
					continue;
				}
				if (tagIs(blob, at, "PPCC"))
				{
					at += 12;
					continue;
				}
				if (tagIs(blob, at, "PPSS"))
				{
					part.width = i32(blob, at + 4);
					part.height = i32(blob, at + 8);
					at += 12;
					continue;
				}
				if (tagIs(blob, at, "PPTP"))
				{
					part.atlas = i32(blob, at + 4);
					at += 8;
					continue;
				}
				if (tagIs(blob, at, "PPPA") || tagIs(blob, at, "PPTE") || tagIs(blob, at, "PPPP"))
				{
					at += 8;
					continue;
				}
				if (tagIs(blob, at, "PPJP"))
				{
					at += 12;
					continue;
				}
				at = resync(blob, at, cutTags, sizeof(cutTags) / sizeof(cutTags[0]));
			}

			auto it = out.parts.find(part.id);
			if (it == out.parts.end())
			{
				part.occurrences = 1;
				out.parts.emplace(part.id, std::move(part));
			}
			else
			{
				++it->second.occurrences;
			}
			continue;
		}

		if (tagIs(blob, at, "PGST") && at + 8 <= blob.size())
		{
			PatAtlas atlas;
			atlas.id = i32(blob, at + 4);
			at += 8;
			size_t after = at;

			while (at + 4 <= blob.size() && !tagIs(blob, at, "PGED"))
			{
				if (tagIs(blob, at, "PGNM"))
				{
					if (at + 4 + 0x20 > blob.size())
						break;
					std::string name(reinterpret_cast<const char*>(blob.data() + at + 4), 0x20);
					const size_t zero = name.find('\0');
					if (zero != std::string::npos)
						name.resize(zero);
					atlas.name = name;
					at += 4 + 0x20;
					continue;
				}

				if (!tagIs(blob, at, "PGT2"))
				{
					at += 8;
					continue;
				}

				if (at + 44 > blob.size())
					break;

				const uint32_t packed = u32(blob, at + 4);
				atlas.width = i32(blob, at + 8);
				atlas.height = i32(blob, at + 12);
				atlas.format.assign(reinterpret_cast<const char*>(blob.data() + at + 16), 4);
				const uint64_t surface = surfaceBytes(blob, at + 16, atlas.width, atlas.height);
				atlas.dataSize = packed;

				if (surface != 0 && packed == surface + 128 && at + 28 + packed <= blob.size())
				{
					atlas.dataOffset = static_cast<uint32_t>(at + 28);
					after = at + 28 + packed;
				}
				else
				{
					const uint32_t streamLen = u32(blob, at + 36);
					const uint32_t plainLen = u32(blob, at + 40);
					if (at + 44 + static_cast<uint64_t>(streamLen) > blob.size())
					{
						setError(error, "atlas " + std::to_string(atlas.id) + " stream lies outside the file");
						return false;
					}
					atlas.dataOffset = static_cast<uint32_t>(at + 44);
					atlas.dataSize = plainLen;
					after = at + 44 + streamLen;
				}
				break;
			}

			if (atlas.width > 0 && atlas.height > 0)
				out.atlases.push_back(std::move(atlas));

			at = resync(blob, after, atlasTags, sizeof(atlasTags) / sizeof(atlasTags[0]));
			continue;
		}

		if (tagIs(blob, at, "VEST") && at + 12 <= blob.size())
		{
			const uint32_t count = u32(blob, at + 4);
			const uint32_t stride = u32(blob, at + 8);
			out.shapeCount += count;
			const uint64_t block = 12ull + static_cast<uint64_t>(count) * stride;
			at = resync(blob, static_cast<size_t>(std::min<uint64_t>(blob.size(), at + block)), topTags,
				sizeof(topTags) / sizeof(topTags[0]));
			continue;
		}

		at = resync(blob, at, topTags, sizeof(topTags) / sizeof(topTags[0]));
	}

	if (!out.complete)
	{
		setError(error, "PAniDataFile has no _END marker");
		return false;
	}
	return true;
}

bool loadPatFile(const std::string& path, PatDocument& out, std::string* error)
{
	std::vector<uint8_t> blob;
	if (!fs::readFile(path, blob))
	{
		setError(error, "cannot read PAT file '" + path + "'");
		return false;
	}

	std::string detail;
	if (!parsePat(blob, out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

} // namespace uni2
