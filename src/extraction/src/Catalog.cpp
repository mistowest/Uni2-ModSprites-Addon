#include "sprite/Catalog.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace uni2 {

const std::vector<std::string>& characterNames()
{
	static const std::vector<std::string> names = {
		"Hyde", "Linne", "Waldstein", "Carmine", "Orie", "Gordeau", "Merkava", "Vatista",
		"Seth", "Yuzuriha", "Hilda", "Eltnum", "Nanase", "Byakuya", "Akatsuki", "Chaos",
		"Wagner", "Enkidu", "Londrekia", "Tsurugi", "Uzuki", "Mika", "Kaguya", "Kuon",
		"Phonon", "Ogre", "Izumi", "Zohar"
	};
	return names;
}

bool describeCharacterId(const std::string& id, int& number, std::string& displayName, std::string* error)
{
	number = -1;
	displayName.clear();

	std::string lower = id;
	std::transform(lower.begin(), lower.end(), lower.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });

	if (lower.size() != 6 || lower.compare(0, 3, "chr") != 0 ||
		!std::isdigit(static_cast<unsigned char>(lower[3])) ||
		!std::isdigit(static_cast<unsigned char>(lower[4])) ||
		!std::isdigit(static_cast<unsigned char>(lower[5])))
	{
		setError(error, "character id must look like 'chrNNN' (got '" + id + "')");
		return false;
	}

	number = std::stoi(lower.substr(3));
	const auto& names = characterNames();
	if (number >= 0 && number < static_cast<int>(names.size()))
		displayName = names[static_cast<size_t>(number)];
	else
		displayName = "Character " + std::to_string(number);
	return true;
}

std::string characterIdForNumber(int number)
{
	if (number < 0)
		return {};
	char buffer[16] = {};
	std::snprintf(buffer, sizeof(buffer), "chr%03d", number);
	return buffer;
}

bool buildCatalog(const std::string& cgPath, const std::string& palPath,
	const std::string& patPath, const std::string& ha6Path,
	CharacterCatalog& out, std::string* error)
{
	std::vector<uint8_t> cgData;
	if (!fs::readFile(cgPath, cgData, error))
		return false;

	std::vector<uint8_t> palData;
	std::vector<uint8_t> patData;
	std::vector<uint8_t> ha6Data;
	const std::vector<uint8_t>* palPtr = nullptr;
	const std::vector<uint8_t>* patPtr = nullptr;
	const std::vector<uint8_t>* ha6Ptr = nullptr;

	if (!palPath.empty())
	{
		if (!fs::readFile(palPath, palData, error))
			return false;
		palPtr = &palData;
	}
	if (!patPath.empty())
	{
		if (!fs::readFile(patPath, patData, error))
			return false;
		patPtr = &patData;
	}
	if (!ha6Path.empty())
	{
		if (!fs::readFile(ha6Path, ha6Data, error))
			return false;
		ha6Ptr = &ha6Data;
	}

	return buildCatalogFromData(fs::stem(cgPath), cgData, palPtr, patPtr, ha6Ptr, out, error);
}

bool buildCatalogFromData(const std::string& characterId,
	const std::vector<uint8_t>& cgData,
	const std::vector<uint8_t>* palData,
	const std::vector<uint8_t>* patData,
	const std::vector<uint8_t>* ha6Data,
	CharacterCatalog& out, std::string* error)
{
	out = CharacterCatalog{};
	if (!describeCharacterId(characterId, out.characterNumber, out.characterName, error))
		return false;
	out.characterId = characterId;
	out.characterFolder = out.characterName;
	for (char& c : out.characterFolder)
	{
		if (c == ' ')
			c = '_';
	}

	std::string detail;
	CgFile cg;
	if (!cg.parse(cgData, &detail))
	{
		setError(error, "cannot parse " + characterId + ".cg: " + detail);
		return false;
	}
	out.hasCg = true;
	out.cgStats = cg.stats();
	out.embeddedPalette = cg.embeddedPalette();
	out.previewPalette = cgPaletteFromEmbedded(cg.embeddedPalette(), true);

	if (palData != nullptr)
	{
		PaletteSet set;
		if (!pal::loadStock(*palData, set, &detail))
		{
			setError(error, "cannot parse " + characterId + ".pal: " + detail);
			return false;
		}
		out.hasPal = true;
		out.stockPaletteRows = static_cast<int>(set.count());
		if (!set.rows.empty())
		{
			out.previewPalette = set.rows[0].bytes;
			out.previewPaletteFromStock = true;
		}
	}

	if (patData != nullptr)
	{
		PatDocument pat;
		if (!parsePat(*patData, pat, &detail))
		{
			setError(error, "cannot parse " + characterId + ".pat: " + detail);
			return false;
		}
		out.hasPat = true;
		out.patPatterns = static_cast<uint32_t>(pat.patterns.size());
		out.patParts = static_cast<uint32_t>(pat.parts.size());
		out.patAtlases = static_cast<uint32_t>(pat.atlases.size());
	}

	Ha6Document ha6;
	if (ha6Data != nullptr)
	{
		if (!parseHa6(*ha6Data, ha6, &detail))
		{
			setError(error, "cannot parse " + characterId + ".ha6: " + detail);
			return false;
		}
		out.hasHa6 = true;
	}

	out.sprites.reserve(cg.imageCount());
	for (size_t i = 0; i < cg.imageCount(); ++i)
	{
		const CgImageInfo& info = cg.image(i);
		SpriteEntry entry;
		entry.id = static_cast<int>(i);
		entry.name = info.name;
		entry.typeId = info.typeId;
		entry.bpp = info.bpp;
		entry.editable = info.supported;
		entry.unused = info.unused;
		entry.issue = info.issue;
		if (info.supported)
		{
			entry.width = info.width();
			entry.height = info.height();
			entry.boundsX1 = info.boundsX1;
			entry.boundsY1 = info.boundsY1;
			entry.boundsX2 = info.boundsX2;
			entry.boundsY2 = info.boundsY2;
		}
		out.sprites.push_back(std::move(entry));
	}

	// Map `.ha6` AFGX layers to catalog entries. kind == 0 selects a `.cg`
	// image; other kinds reference `.pat` parts (read-only).
	for (const Ha6Sequence& sequence : ha6.sequences)
	{
		SequenceSummary summary;
		summary.id = sequence.id;
		summary.rawName = sequence.name;
		summary.name = asciiPreview(sequence.name);
		summary.frameCount = static_cast<int>(sequence.frames.size());

		for (size_t fi = 0; fi < sequence.frames.size(); ++fi)
		{
			const Ha6Frame& frame = sequence.frames[fi];
			summary.totalDuration += frame.duration;
			for (size_t li = 0; li < frame.layers.size(); ++li)
			{
				const Ha6Layer& layer = frame.layers[li];
				if (layer.kind == 0)
				{
					++summary.cgLayerCount;
					if (layer.sprite >= 0 && static_cast<size_t>(layer.sprite) < out.sprites.size())
					{
						SpriteUsage usage;
						usage.sequenceId = sequence.id;
						usage.frameIndex = static_cast<int>(fi);
						usage.layerIndex = static_cast<int>(li);
						usage.slot = layer.slot;
						usage.offsetX = layer.offsetX;
						usage.offsetY = layer.offsetY;
						SpriteEntry& sprite = out.sprites[static_cast<size_t>(layer.sprite)];
						sprite.usages.push_back(usage);
						++sprite.referenceCount;
						sprite.referenced = true;
						summary.spriteIds.push_back(layer.sprite);
					}
					else if (layer.sprite >= 0)
					{
						++out.invalidCgReferences;
					}
				}
				else
				{
					++summary.patLayerCount;
					++out.patLayerUses;
				}
			}
		}

		std::sort(summary.spriteIds.begin(), summary.spriteIds.end());
		summary.spriteIds.erase(std::unique(summary.spriteIds.begin(), summary.spriteIds.end()), summary.spriteIds.end());
		out.sequences.push_back(std::move(summary));
	}

	return true;
}

} // namespace uni2
