#include "sprite/Project.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Json.h"
#include "sprite/JsonRead.h"
#include "sprite/Sha256.h"
#include "sprite/Version.h"

#include <algorithm>
#include <cstdio>
#include <set>

namespace uni2 {

namespace {

std::string idDigits(int id)
{
	char buffer[16] = {};
	std::snprintf(buffer, sizeof(buffer), "%04d", id);
	return buffer;
}

bool parseIdName(const std::string& fileName, int& id)
{
	id = -1;
	if (fs::extension(fileName) != ".png")
		return false;
	const std::string s = fs::stem(fileName);
	if (s.empty())
		return false;
	int value = 0;
	for (char c : s)
	{
		if (c < '0' || c > '9')
			return false;
		value = value * 10 + (c - '0');
		if (value > 100000)
			return false;
	}
	id = value;
	return true;
}

std::string relProject(const std::string& root, const std::string& relative)
{
	return fs::join(root, fs::withForwardSlashes(relative));
}

std::string expectedOriginalRel(const Project& p, const char* ext)
{
	return "original/" + p.characterId + ext;
}

bool readAndCheckFile(const std::string& path, const OriginalFile& expected, const std::string& label,
	std::vector<uint8_t>* bytesOut, std::string* error)
{
	std::vector<uint8_t> bytes;
	std::string detail;
	if (!fs::readFile(path, bytes, &detail))
	{
		setError(error, label + ": " + detail);
		return false;
	}
	if (bytes.size() != expected.size)
	{
		setError(error, label + " size mismatch: expected " + std::to_string(expected.size) +
			" bytes, found " + std::to_string(bytes.size()));
		return false;
	}
	const std::string hash = sha256Hex(bytes);
	if (hash != expected.sha256)
	{
		setError(error, label + " SHA-256 mismatch: expected " + expected.sha256 + ", found " + hash);
		return false;
	}
	if (bytesOut != nullptr)
		*bytesOut = std::move(bytes);
	return true;
}

bool parseOriginalEntry(const JsonValue& source, const std::string& key, const std::string& expected,
	OriginalFile& out, std::string* error)
{
	const JsonValue* const value = source.find(key);
	if (value == nullptr || value->isNull())
	{
		out = OriginalFile{};
		return true;
	}
	if (!value->isObject())
	{
		setError(error, "source." + key + " must be an object or null");
		return false;
	}
	const std::string file = value->stringOr("file");
	if (file != expected)
	{
		setError(error, "source." + key + ".file must be '" + expected + "'");
		return false;
	}
	out.file = file;
	out.size = static_cast<uint64_t>(value->intOr("size", -1));
	out.sha256 = value->stringOr("sha256");
	if (out.sha256.size() != 64)
	{
		setError(error, "source." + key + ".sha256 is missing or invalid");
		return false;
	}
	return true;
}

bool validateOptionalTemplate(const std::string& label, const std::vector<uint8_t>& bytes,
	CgFile& parsed, std::string* error)
{
	std::string detail;
	if (!parsed.parse(bytes, &detail))
	{
		setError(error, label + ": " + detail);
		return false;
	}
	if (!parsed.inPlaceSafe())
	{
		setError(error, label + " is not safe for in-place sprite editing");
		return false;
	}
	if (parsed.imageCount() == 0)
	{
		setError(error, label + " contains no images");
		return false;
	}
	return true;
}

void writeOriginalEntry(JsonWriter& w, const std::string& key, const OriginalFile& file)
{
	w.key(key);
	if (file.file.empty())
	{
		w.null();
		return;
	}
	w.beginObject();
	w.field("file", file.file);
	w.field("size", file.size);
	w.field("sha256", file.sha256);
	w.endObject();
}

std::string spriteRel(int id)
{
	return idDigits(id) + ".png";
}

std::array<uint8_t, 1024> pngPaletteFromActive(const std::array<uint8_t, 1024>& active)
{
	std::array<uint8_t, 1024> out = active;
	out[0] = 0;
	out[1] = 0;
	out[2] = 0;
	out[3] = 0;
	for (int i = 1; i < 256; ++i)
		out[static_cast<size_t>(i) * 4 + 3] = 255;
	return out;
}

bool writeSpriteMetadata(const Project& project, const SpriteEntry& sprite, std::string* error)
{
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.field("id", sprite.id);
	w.field("name", sprite.name);
	w.field("file", "sprites/" + spriteRel(sprite.id));
	w.field("width", sprite.width);
	w.field("height", sprite.height);
	w.field("typeId", sprite.typeId);
	w.field("bpp", sprite.bpp);
	w.key("bounds");
	w.beginObject();
	w.field("x1", sprite.boundsX1);
	w.field("y1", sprite.boundsY1);
	w.field("x2", sprite.boundsX2);
	w.field("y2", sprite.boundsY2);
	w.endObject();
	w.field("editable", sprite.editable);
	w.field("unused", sprite.unused);
	w.field("issue", sprite.issue);
	w.field("referenceCount", sprite.referenceCount);

	// Unique animation list, preserving first-use order.
	std::vector<uint32_t> sequenceOrder;
	std::set<uint32_t> seen;
	for (const SpriteUsage& usage : sprite.usages)
	{
		if (seen.insert(usage.sequenceId).second)
			sequenceOrder.push_back(usage.sequenceId);
	}

	w.key("animations");
	w.beginArray();
	for (uint32_t seqId : sequenceOrder)
	{
		const SequenceSummary* summary = nullptr;
		for (const SequenceSummary& s : project.catalog.sequences)
		{
			if (s.id == seqId)
			{
				summary = &s;
				break;
			}
		}
		w.beginObject();
		w.field("sequenceId", seqId);
		w.field("name", summary != nullptr ? summary->name : std::string());
		w.endObject();
	}
	w.endArray();

	w.key("uses");
	w.beginArray();
	for (const SpriteUsage& usage : sprite.usages)
	{
		w.beginObject();
		w.field("sequenceId", usage.sequenceId);
		w.field("frame", usage.frameIndex);
		w.field("layer", usage.layerIndex);
		w.field("slot", usage.slot);
		w.field("x", usage.offsetX);
		w.field("y", usage.offsetY);
		w.endObject();
	}
	w.endArray();
	w.endObject();

	return fs::writeFile(extractedMetadataPath(project, sprite.id), w.str(), error);
}

bool writeCatalogJson(const Project& project, std::string* error)
{
	const CharacterCatalog& c = project.catalog;
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.field("generator", kGenerator);
	w.key("character");
	w.beginObject();
	w.field("id", c.characterId);
	w.field("number", c.characterNumber);
	w.field("name", c.characterName);
	w.field("folder", c.characterFolder);
	w.endObject();

	w.key("source");
	w.beginObject();
	w.field("paletteFromStock", c.previewPaletteFromStock);
	w.field("stockPaletteRows", c.stockPaletteRows);
	w.field("stockPalettePresent", c.hasPal);
	w.endObject();

	w.key("ha6");
	w.beginObject();
	w.field("present", c.hasHa6);
	w.field("sequences", static_cast<uint64_t>(c.sequences.size()));
	w.field("patLayerUses", c.patLayerUses);
	w.field("invalidCgReferences", c.invalidCgReferences);
	w.endObject();

	w.key("pat");
	w.beginObject();
	w.field("present", c.hasPat);
	w.field("patterns", c.patPatterns);
	w.field("parts", c.patParts);
	w.field("atlases", c.patAtlases);
	w.endObject();

	w.key("cg");
	w.beginObject();
	w.field("pages", c.cgStats.pages);
	w.field("images", c.cgStats.imageCount);
	w.field("unusedImages", c.cgStats.unusedImages);
	w.field("unsupportedImages", c.cgStats.unsupportedImages);
	w.field("alignments", c.cgStats.alignCount);
	w.field("pixelBytes", c.cgStats.pixelBytes);
	w.field("fileBytes", c.cgStats.fileBytes);
	w.field("overlappingSpans", c.cgStats.overlappingSpans);
	w.field("outOfBoundsSpans", c.cgStats.outOfBoundsSpans);
	w.field("inPlaceSafe", c.cgStats.inPlaceSafe);
	w.endObject();

	w.key("sprites");
	w.beginArray();
	for (const SpriteEntry& s : c.sprites)
	{
		w.beginObject();
		w.field("id", s.id);
		w.field("name", s.name);
		w.field("file", "sprites/" + spriteRel(s.id));
		w.field("width", s.width);
		w.field("height", s.height);
		w.field("editable", s.editable);
		w.field("unused", s.unused);
		w.field("issue", s.issue);
		w.field("referenceCount", s.referenceCount);
		w.endObject();
	}
	w.endArray();

	w.key("sequences");
	w.beginArray();
	for (const SequenceSummary& s : c.sequences)
	{
		w.beginObject();
		w.field("id", s.id);
		w.field("name", s.name);
		w.field("frameCount", s.frameCount);
		w.field("totalDuration", s.totalDuration);
		w.field("cgLayerCount", s.cgLayerCount);
		w.field("patLayerCount", s.patLayerCount);
		w.key("sprites");
		w.beginArray();
		for (int id : s.spriteIds)
			w.value(id);
		w.endArray();
		w.endObject();
	}
	w.endArray();
	w.endObject();

	return fs::writeFile(relProject(project.root, "extracted/catalog.json"), w.str(), error);
}

} // namespace

std::string extractedSpritePath(const Project& project, int id)
{
	return relProject(project.root, "extracted/sprites/" + spriteRel(id));
}

std::string extractedMetadataPath(const Project& project, int id)
{
	return relProject(project.root, "extracted/metadata/" + idDigits(id) + ".json");
}

std::string editedSpritePath(const Project& project, int id)
{
	return relProject(project.root, "edits/sprites/" + spriteRel(id));
}

bool saveProjectMetadata(const Project& project, std::string* error)
{
	JsonWriter w;
	w.beginObject();
	w.field("format", kProjectFormat);
	w.field("name", project.name);
	w.field("generator", kGenerator);

	w.key("character");
	w.beginObject();
	w.field("id", project.characterId);
	w.field("number", project.characterNumber);
	w.field("name", project.characterName);
	w.field("folder", project.characterFolder);
	w.endObject();

	w.key("source");
	w.beginObject();
	writeOriginalEntry(w, "cg", project.cg);
	writeOriginalEntry(w, "pal", project.pal);
	writeOriginalEntry(w, "pat", project.pat);
	writeOriginalEntry(w, "ha6", project.ha6);
	writeOriginalEntry(w, "csel", project.csel);
	writeOriginalEntry(w, "ava", project.ava);
	w.endObject();

	w.key("palette");
	w.beginObject();
	w.field("mode", project.hasCustomPalette ? "custom" : "stock");
	if (project.hasCustomPalette)
	{
		w.field("file", "palette/palette.pal");
		w.field("size", static_cast<uint64_t>(project.customPaletteBytes.size()));
		w.field("sha256", sha256Hex(project.customPaletteBytes));
		w.field("name", project.customPaletteInfo.name);
	}
	w.endObject();
	w.endObject();

	return fs::writeFile(relProject(project.root, "project.json"), w.str(), error);
}

std::array<uint8_t, 1024> activePalette(const Project& project)
{
	if (project.hasCustomPalette)
		return project.customPalette.bytes;
	return project.catalog.previewPalette;
}

std::array<uint8_t, 1024> workingPngPalette(const Project& project)
{
	return pngPaletteFromActive(activePalette(project));
}

bool createProject(const CreateProjectOptions& options, Project& out, std::string* error)
{
	out = Project{};

	if (options.projectDir.empty())
	{
		setError(error, "project directory is required");
		return false;
	}
	if (options.name.empty())
	{
		setError(error, "project name is required");
		return false;
	}
	if (!fs::exists(options.projectDir))
	{
		if (!fs::createDirectories(options.projectDir, error))
			return false;
	}
	else if (!fs::isDirectory(options.projectDir))
	{
		setError(error, "project path exists and is not a directory: " + options.projectDir);
		return false;
	}
	else
	{
		std::vector<std::string> files;
		std::vector<std::string> dirs;
		std::string detail;
		if (!fs::listDirectory(options.projectDir, files, &detail) ||
			!fs::listSubdirectories(options.projectDir, dirs, &detail))
		{
			setError(error, "cannot inspect project directory: " + detail);
			return false;
		}
		if (!files.empty() || !dirs.empty())
		{
			setError(error, "project directory is not empty (refusing to overwrite): " + options.projectDir);
			return false;
		}
	}

	std::vector<uint8_t> cgBytes;
	if (!fs::readFile(options.cgPath, cgBytes, error))
		return false;

	std::string displayName;
	int number = -1;
	if (!describeCharacterId(fs::stem(options.cgPath), number, displayName, error))
		return false;
	const std::string canonical = characterIdForNumber(number);

	Project p;
	p.root = fs::trimTrailingSeparators(fs::absolute(options.projectDir));
	p.name = options.name;
	p.characterId = canonical;
	p.characterNumber = number;
	p.characterName = displayName;
	p.characterFolder = displayName;
	for (char& ch : p.characterFolder)
		if (ch == ' ')
			ch = '_';

	std::string palPath = options.palPath;
	std::string patPath = options.patPath;
	std::string ha6Path = options.ha6Path;
	const std::string siblingDir = fs::parent(options.cgPath);
	auto sibling = [&](const char* ext)
	{
		return fs::join(siblingDir, canonical + ext);
	};
	if (palPath.empty() && fs::exists(sibling(".pal")))
		palPath = sibling(".pal");
	if (patPath.empty() && fs::exists(sibling(".pat")))
		patPath = sibling(".pat");
	if (ha6Path.empty() && fs::exists(sibling(".ha6")))
		ha6Path = sibling(".ha6");

	std::string cselPath = options.cselCgPath;
	std::string avaPath = options.avaCgPath;
	if (cselPath.empty())
	{
		const std::string inferred = fs::join(fs::parent(siblingDir), "_csel",
			"csel_" + canonical + ".cg");
		if (fs::exists(inferred))
			cselPath = inferred;
	}
	if (avaPath.empty())
	{
		const std::string gameRoot = fs::parent(fs::parent(siblingDir));
		const std::string inferred = fs::join(
			fs::join(fs::join(fs::join(fs::join(gameRoot, "grpdat"), "Network"), "new"), "avater"),
			"ava_" + canonical + ".cg");
		if (fs::exists(inferred))
			avaPath = inferred;
	}

	std::vector<uint8_t> palBytes;
	std::vector<uint8_t> patBytes;
	std::vector<uint8_t> ha6Bytes;
	std::vector<uint8_t> cselBytes;
	std::vector<uint8_t> avaBytes;
	if (!palPath.empty() && !fs::readFile(palPath, palBytes, error))
		return false;
	if (!patPath.empty() && !fs::readFile(patPath, patBytes, error))
		return false;
	if (!ha6Path.empty() && !fs::readFile(ha6Path, ha6Bytes, error))
		return false;
	if (!cselPath.empty() && !fs::readFile(cselPath, cselBytes, error))
		return false;
	if (!avaPath.empty() && !fs::readFile(avaPath, avaBytes, error))
		return false;

	std::string detail;
	if (!buildCatalogFromData(canonical, cgBytes, palBytes.empty() ? nullptr : &palBytes,
		patBytes.empty() ? nullptr : &patBytes, ha6Bytes.empty() ? nullptr : &ha6Bytes, p.catalog, &detail))
	{
		setError(error, detail);
		return false;
	}

	CgFile cgFile;
	if (!cgFile.parse(cgBytes, &detail))
	{
		setError(error, detail);
		return false;
	}
	if (!cgFile.inPlaceSafe())
	{
		setError(error, "cg archive is not safe for in-place sprite editing (" +
			std::to_string(cgFile.stats().overlappingSpans) + " overlapping spans, " +
			std::to_string(cgFile.stats().outOfBoundsSpans) + " out-of-bounds spans, " +
			std::to_string(cgFile.stats().unsupportedImages) + " unsupported used images)");
		return false;
	}
	p.cgFile = cgFile;
	if (!cselBytes.empty() && !validateOptionalTemplate("csel template", cselBytes, p.cselCgFile, error))
		return false;
	if (!avaBytes.empty() && !validateOptionalTemplate("ava template", avaBytes, p.avaCgFile, error))
		return false;

	if (!fs::createDirectories(relProject(p.root, "original"), error) ||
		!fs::createDirectories(relProject(p.root, "extracted/sprites"), error) ||
		!fs::createDirectories(relProject(p.root, "extracted/metadata"), error) ||
		!fs::createDirectories(relProject(p.root, "edits/sprites"), error) ||
		!fs::createDirectories(relProject(p.root, "automation"), error))
	{
		return false;
	}

	p.cg = OriginalFile{ "original/" + canonical + ".cg", cgBytes.size(), sha256Hex(cgBytes) };
	if (!fs::writeFile(relProject(p.root, p.cg.file), cgBytes, error))
		return false;
	if (!palBytes.empty())
	{
		p.pal = OriginalFile{ "original/" + canonical + ".pal", palBytes.size(), sha256Hex(palBytes) };
		if (!fs::writeFile(relProject(p.root, p.pal.file), palBytes, error))
			return false;
	}
	if (!patBytes.empty())
	{
		p.pat = OriginalFile{ "original/" + canonical + ".pat", patBytes.size(), sha256Hex(patBytes) };
		if (!fs::writeFile(relProject(p.root, p.pat.file), patBytes, error))
			return false;
	}
	if (!ha6Bytes.empty())
	{
		p.ha6 = OriginalFile{ "original/" + canonical + ".ha6", ha6Bytes.size(), sha256Hex(ha6Bytes) };
		if (!fs::writeFile(relProject(p.root, p.ha6.file), ha6Bytes, error))
			return false;
	}
	if (!cselBytes.empty())
	{
		p.csel = OriginalFile{ "original/csel_" + canonical + ".cg", cselBytes.size(), sha256Hex(cselBytes) };
		if (!fs::writeFile(relProject(p.root, p.csel.file), cselBytes, error))
			return false;
	}
	if (!avaBytes.empty())
	{
		p.ava = OriginalFile{ "original/ava_" + canonical + ".cg", avaBytes.size(), sha256Hex(avaBytes) };
		if (!fs::writeFile(relProject(p.root, p.ava.file), avaBytes, error))
			return false;
	}

	if (!saveProjectMetadata(p, error))
		return false;

	if (!options.palettePath.empty())
	{
		if (!setProjectPalette(p, options.palettePath, error))
			return false;
	}

	out = std::move(p);
	return true;
}

bool loadProject(const std::string& root, Project& out, std::string* error)
{
	out = Project{};
	Project p;
	p.root = fs::trimTrailingSeparators(fs::absolute(root));

	JsonValue doc;
	std::string detail;
	if (!JsonValue::parseFile(relProject(p.root, "project.json"), doc, &detail))
	{
		setError(error, "cannot read project.json: " + detail);
		return false;
	}
	if (!doc.isObject())
	{
		setError(error, "project.json must contain a JSON object");
		return false;
	}
	if (doc.intOr("format", 0) != kProjectFormat)
	{
		setError(error, "unsupported project format " + std::to_string(doc.intOr("format", 0)));
		return false;
	}
	p.name = doc.stringOr("name");
	if (p.name.empty())
	{
		setError(error, "project.json is missing the project name");
		return false;
	}

	const JsonValue* const character = doc.find("character");
	const JsonValue* const source = doc.find("source");
	const JsonValue* const palette = doc.find("palette");
	if (character == nullptr || !character->isObject() || source == nullptr || !source->isObject() ||
		palette == nullptr || !palette->isObject())
	{
		setError(error, "project.json is missing character, source or palette sections");
		return false;
	}

	const std::string charId = character->stringOr("id");
	int number = -1;
	std::string display; 
	if (!describeCharacterId(charId, number, display, error))
		return false;
	if (characterIdForNumber(number) != charId)
	{
		setError(error, "character.id must be canonical lowercase chrNNN");
		return false;
	}
	p.characterId = charId;
	p.characterNumber = number;
	p.characterName = character->stringOr("name", display);
	p.characterFolder = character->stringOr("folder", display);

	if (!parseOriginalEntry(*source, "cg", expectedOriginalRel(p, ".cg"), p.cg, error) ||
		!parseOriginalEntry(*source, "pal", expectedOriginalRel(p, ".pal"), p.pal, error) ||
		!parseOriginalEntry(*source, "pat", expectedOriginalRel(p, ".pat"), p.pat, error) ||
		!parseOriginalEntry(*source, "ha6", expectedOriginalRel(p, ".ha6"), p.ha6, error) ||
		!parseOriginalEntry(*source, "csel", "original/csel_" + p.characterId + ".cg", p.csel, error) ||
		!parseOriginalEntry(*source, "ava", "original/ava_" + p.characterId + ".cg", p.ava, error))
	{
		return false;
	}
	if (p.cg.file.empty())
	{
		setError(error, "project.json has no source.cg entry");
		return false;
	}

	std::vector<uint8_t> cgBytes;
	if (!readAndCheckFile(relProject(p.root, p.cg.file), p.cg, "original cg", &cgBytes, error))
		return false;

	std::vector<uint8_t> palBytes;
	std::vector<uint8_t> patBytes;
	std::vector<uint8_t> ha6Bytes;
	std::vector<uint8_t> cselBytes;
	std::vector<uint8_t> avaBytes;
	if (!p.pal.file.empty() && !readAndCheckFile(relProject(p.root, p.pal.file), p.pal, "original pal", &palBytes, error))
		return false;
	if (!p.pat.file.empty() && !readAndCheckFile(relProject(p.root, p.pat.file), p.pat, "original pat", &patBytes, error))
		return false;
	if (!p.ha6.file.empty() && !readAndCheckFile(relProject(p.root, p.ha6.file), p.ha6, "original ha6", &ha6Bytes, error))
		return false;
	if (!p.csel.file.empty() && !readAndCheckFile(relProject(p.root, p.csel.file), p.csel, "original csel", &cselBytes, error))
		return false;
	if (!p.ava.file.empty() && !readAndCheckFile(relProject(p.root, p.ava.file), p.ava, "original ava", &avaBytes, error))
		return false;

	if (!buildCatalogFromData(p.characterId, cgBytes, palBytes.empty() ? nullptr : &palBytes,
		patBytes.empty() ? nullptr : &patBytes, ha6Bytes.empty() ? nullptr : &ha6Bytes, p.catalog, &detail))
	{
		setError(error, detail);
		return false;
	}
	if (!p.cgFile.parse(cgBytes, &detail))
	{
		setError(error, detail);
		return false;
	}
	if (!p.cgFile.inPlaceSafe())
	{
		setError(error, "original cg is not safe for in-place sprite editing");
		return false;
	}
	if (!cselBytes.empty() && !validateOptionalTemplate("original csel", cselBytes, p.cselCgFile, error))
		return false;
	if (!avaBytes.empty() && !validateOptionalTemplate("original ava", avaBytes, p.avaCgFile, error))
		return false;

	const std::string mode = palette->stringOr("mode", "stock");
	if (mode == "custom")
	{
		const std::string file = palette->stringOr("file");
		const std::string expected = "palette/palette.pal";
		if (file != expected)
		{
			setError(error, "palette.file must be '" + expected + "'");
			return false;
		}
		std::string palDetail;
		if (!fs::readFile(relProject(p.root, file), p.customPaletteBytes, &palDetail))
		{
			setError(error, "custom palette: " + palDetail);
			return false;
		}
		const uint64_t expectedSize = static_cast<uint64_t>(palette->intOr("size", -1));
		const std::string expectedHash = palette->stringOr("sha256");
		if (p.customPaletteBytes.size() != expectedSize || sha256Hex(p.customPaletteBytes) != expectedHash)
		{
			setError(error, "custom palette file does not match project.json size/sha256");
			return false;
		}
		if (!pal::parseFile(p.customPaletteBytes, p.customPalette, &p.customPaletteInfo, &palDetail))
		{
			setError(error, "custom palette: " + palDetail);
			return false;
		}
		if (p.customPaletteInfo.name.empty())
			p.customPaletteInfo.name = palette->stringOr("name", "Custom");
		p.hasCustomPalette = true;
	}
	else if (mode != "stock")
	{
		setError(error, "unknown palette mode '" + mode + "'");
		return false;
	}

	out = std::move(p);
	return true;
}

bool integrityCheck(const Project& project, std::string* error)
{
	if (project.cg.file.empty())
	{
		setError(error, "project has no original cg entry");
		return false;
	}
	if (!readAndCheckFile(relProject(project.root, project.cg.file), project.cg, "original cg", nullptr, error))
		return false;
	if (!project.pal.file.empty() &&
		!readAndCheckFile(relProject(project.root, project.pal.file), project.pal, "original pal", nullptr, error))
		return false;
	if (!project.pat.file.empty() &&
		!readAndCheckFile(relProject(project.root, project.pat.file), project.pat, "original pat", nullptr, error))
		return false;
	if (!project.ha6.file.empty() &&
		!readAndCheckFile(relProject(project.root, project.ha6.file), project.ha6, "original ha6", nullptr, error))
		return false;
	if (!project.csel.file.empty() &&
		!readAndCheckFile(relProject(project.root, project.csel.file), project.csel, "original csel", nullptr, error))
		return false;
	if (!project.ava.file.empty() &&
		!readAndCheckFile(relProject(project.root, project.ava.file), project.ava, "original ava", nullptr, error))
		return false;
	if (project.hasCustomPalette)
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(relProject(project.root, "palette/palette.pal"), bytes, &detail))
		{
			setError(error, "custom palette: " + detail);
			return false;
		}
		if (bytes != project.customPaletteBytes)
		{
			setError(error, "custom palette file changed on disk since it was loaded");
			return false;
		}
	}
	return true;
}

bool setProjectPaletteBytes(Project& project, const std::vector<uint8_t>& bytes,
	const std::string& fallbackName, std::string* error)
{
	PaletteRow row;
	PaletteInfo info;
	std::string detail;
	if (!pal::parseFile(bytes, row, &info, &detail))
	{
		setError(error, "palette: " + detail);
		return false;
	}
	if (info.name.empty())
		info.name = fallbackName.empty() ? "Custom" : fallbackName;
	if (!fs::writeFile(relProject(project.root, "palette/palette.pal"), bytes, error))
		return false;
	project.hasCustomPalette = true;
	project.customPalette = row;
	project.customPaletteInfo = info;
	project.customPaletteBytes = bytes;
	return saveProjectMetadata(project, error);
}

bool setProjectPalette(Project& project, const std::string& palPath, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(palPath, bytes, error))
		return false;
	return setProjectPaletteBytes(project, bytes, fs::stem(palPath), error);
}

bool setProjectPaletteRow(Project& project, const PaletteRow& row, const PaletteInfo& info,
	std::string* error)
{
	PaletteInfo named = info;
	if (named.name.empty())
		named.name = "Custom";
	return setProjectPaletteBytes(project, pal::serializeFile(row, named), named.name, error);
}

bool beginPngPaletteCapture(const Project& project, PngPaletteCapture& capture)
{
	capture = PngPaletteCapture{};
	capture.projectCustom = project.hasCustomPalette;
	capture.row.bytes = activePalette(project);
	for (int i = 0; i < 256; ++i)
		capture.row.bytes[static_cast<size_t>(i) * 4 + 3] = 255;
	return true;
}

bool addIndexedImageToPaletteCapture(PngPaletteCapture& capture, const IndexedImage& image,
	std::string* error)
{
	std::array<bool, 256> used = {};
	for (const uint8_t index : image.indices)
		used[index] = true;

	for (int i = 1; i < 256; ++i)
	{
		if (!used[static_cast<size_t>(i)])
			continue;
		const size_t at = static_cast<size_t>(i) * 4;
		const uint8_t r = image.palette[at];
		const uint8_t g = image.palette[at + 1];
		const uint8_t b = image.palette[at + 2];
		if (r == capture.row.bytes[at] && g == capture.row.bytes[at + 1] &&
			b == capture.row.bytes[at + 2])
			continue;

		if (capture.projectCustom)
		{
			setError(error, "indexed PNG uses colour (" + std::to_string(r) + "," + std::to_string(g) + "," +
				std::to_string(b) + ") at palette index " + std::to_string(i) +
				" but the project custom palette maps it to (" +
				std::to_string(capture.row.bytes[at]) + "," + std::to_string(capture.row.bytes[at + 1]) + "," +
				std::to_string(capture.row.bytes[at + 2]) +
				"); export the sprite with the project palette or update/clear the project palette first");
			return false;
		}
		if (capture.fromPng[static_cast<size_t>(i)])
		{
			setError(error, "indexed PNGs disagree at palette index " + std::to_string(i) + ": (" +
				std::to_string(capture.row.bytes[at]) + "," + std::to_string(capture.row.bytes[at + 1]) + "," +
				std::to_string(capture.row.bytes[at + 2]) + ") versus (" + std::to_string(r) + "," +
				std::to_string(g) + "," + std::to_string(b) +
				"); all sprites must share one consistent indexed palette or declare palette/palette.pal");
			return false;
		}
		capture.fromPng[static_cast<size_t>(i)] = 1;
		capture.needsCustom = true;
		capture.row.bytes[at] = r;
		capture.row.bytes[at + 1] = g;
		capture.row.bytes[at + 2] = b;
	}
	return true;
}

bool applyPngPaletteCapture(Project& project, const PngPaletteCapture& capture, std::string* error)
{
	if (!capture.needsCustom || project.hasCustomPalette)
		return true;
	PaletteInfo info;
	info.name = "Captured from PNG";
	return setProjectPaletteRow(project, capture.row, info, error);
}

bool clearProjectPalette(Project& project, std::string* error)
{
	const std::string path = relProject(project.root, "palette/palette.pal");
	if (fs::exists(path))
	{
		std::string detail;
		if (!fs::removeFile(path, &detail))
		{
			setError(error, detail);
			return false;
		}
	}
	project.hasCustomPalette = false;
	project.customPalette = PaletteRow{};
	project.customPaletteInfo = PaletteInfo{};
	project.customPaletteBytes.clear();
	return saveProjectMetadata(project, error);
}

bool extractSprite(Project& project, int id, bool force, bool& wrote, std::string* error)
{
	wrote = false;
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}
	const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
	if (!sprite.editable)
	{
		setError(error, "sprite " + std::to_string(id) + " is not editable: " + sprite.issue);
		return false;
	}

	if (!fs::createDirectories(relProject(project.root, "extracted/sprites"), error) ||
		!fs::createDirectories(relProject(project.root, "extracted/metadata"), error))
		return false;

	const std::string pngPath = extractedSpritePath(project, id);
	const std::string metaPath = extractedMetadataPath(project, id);
	if (!force && fs::exists(pngPath) && fs::exists(metaPath))
		return true;

	CgBitmap bitmap;
	std::string detail;
	if (!project.cgFile.readImage(static_cast<size_t>(id), bitmap, &detail))
	{
		setError(error, detail);
		return false;
	}

	IndexedImage image;
	image.width = bitmap.width;
	image.height = bitmap.height;
	image.indices = bitmap.pixels;
	image.palette = workingPngPalette(project);

	if (!savePngIndexed(pngPath, image, &detail))
	{
		setError(error, detail);
		return false;
	}
	if (!writeSpriteMetadata(project, sprite, error))
		return false;
	wrote = true;
	return true;
}

bool extractAll(Project& project, bool force, ExtractionReport& report, std::string* error)
{
	report = ExtractionReport{};
	report.total = project.catalog.sprites.size();

	if (!fs::createDirectories(relProject(project.root, "extracted/sprites"), error) ||
		!fs::createDirectories(relProject(project.root, "extracted/metadata"), error))
		return false;

	for (const SpriteEntry& sprite : project.catalog.sprites)
	{
		if (!sprite.editable)
		{
			++report.skippedUnsupported;
			continue;
		}
		bool wrote = false;
		if (!extractSprite(project, sprite.id, force, wrote, error))
			return false;
		if (wrote)
			++report.extracted;
		else
			++report.alreadyPresent;
	}

	return writeCatalogJson(project, error);
}

bool loadOriginalSprite(const Project& project, int id, IndexedImage& out, std::string* error)
{
	out = IndexedImage{};
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}
	if (!project.catalog.sprites[static_cast<size_t>(id)].editable)
	{
		setError(error, "sprite " + std::to_string(id) + " is not editable: " +
			project.catalog.sprites[static_cast<size_t>(id)].issue);
		return false;
	}
	CgBitmap bitmap;
	std::string detail;
	if (!project.cgFile.readImage(static_cast<size_t>(id), bitmap, &detail))
	{
		setError(error, detail);
		return false;
	}
	out.width = bitmap.width;
	out.height = bitmap.height;
	out.indices = std::move(bitmap.pixels);
	out.palette = workingPngPalette(project);
	return true;
}

bool loadWorkingSprite(const Project& project, int id, IndexedImage& out, bool& modified, std::string* error)
{
	modified = false;
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}

	const std::string editPath = editedSpritePath(project, id);
	if (!fs::exists(editPath))
		return loadOriginalSprite(project, id, out, error);

	IndexedImage edit;
	std::string detail;
	if (!loadPngIndexed(editPath, edit, &detail))
	{
		setError(error, "edited sprite " + std::to_string(id) + ": " + detail);
		return false;
	}
	const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
	if (edit.width != sprite.width || edit.height != sprite.height)
	{
		setError(error, "edited sprite " + std::to_string(id) + " has invalid dimensions");
		return false;
	}
	edit.palette = workingPngPalette(project);
	out = std::move(edit);
	modified = true;
	return true;
}

bool isModified(const Project& project, int id)
{
	return fs::exists(editedSpritePath(project, id));
}

std::vector<int> modifiedSpriteIds(const Project& project)
{
	std::vector<int> ids;
	std::vector<std::string> names;
	std::string detail;
	if (!fs::listDirectory(relProject(project.root, "edits/sprites"), names, &detail))
		return ids;
	for (const std::string& name : names)
	{
		int id = -1;
		if (parseIdName(name, id) && id >= 0 && static_cast<size_t>(id) < project.catalog.sprites.size())
			ids.push_back(id);
	}
	std::sort(ids.begin(), ids.end());
	ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
	return ids;
}

bool importSpriteImage(Project& project, int id, const IndexedImage& image, ImportResult& result,
	std::string* error)
{
	result = ImportResult{};
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}
	const SpriteEntry& sprite = project.catalog.sprites[static_cast<size_t>(id)];
	if (!sprite.editable)
	{
		setError(error, "sprite " + std::to_string(id) + " is not editable: " + sprite.issue);
		return false;
	}
	if (image.width != sprite.width || image.height != sprite.height)
	{
		setError(error, "image dimensions " + std::to_string(image.width) + "x" + std::to_string(image.height) +
			" do not match sprite " + std::to_string(id) + " (" + std::to_string(sprite.width) + "x" +
			std::to_string(sprite.height) + ")");
		return false;
	}
	const size_t expected = static_cast<size_t>(sprite.width) * static_cast<size_t>(sprite.height);
	if (image.indices.size() != expected)
	{
		setError(error, "indexed image has an invalid pixel count");
		return false;
	}

	CgBitmap original;
	std::string detail;
	if (!project.cgFile.readImage(static_cast<size_t>(id), original, &detail))
	{
		setError(error, detail);
		return false;
	}

	size_t diffs = 0;
	for (size_t i = 0; i < expected; ++i)
		if (image.indices[i] != original.pixels[i])
			++diffs;

	const std::string editPath = editedSpritePath(project, id);
	if (diffs == 0)
	{
		if (fs::exists(editPath) && !fs::removeFile(editPath, error))
			return false;
		result.changed = false;
		result.changedPixels = 0;
		return writeEditsIndex(project, error);
	}

	// Verify the edit is representable in the archive before saving it (for
	// example, pixels outside sparse alignment spans must stay transparent).
	{
		CgFile probe = project.cgFile;
		CgBitmap candidate;
		candidate.width = image.width;
		candidate.height = image.height;
		candidate.pixels = image.indices;
		std::string probeError;
		if (!probe.writeImage(static_cast<size_t>(id), candidate, &probeError))
		{
			setError(error, "sprite " + std::to_string(id) + " cannot be edited: " + probeError);
			return false;
		}
	}

	if (!fs::createDirectories(relProject(project.root, "edits/sprites"), error))
		return false;

	IndexedImage normalized;
	normalized.width = image.width;
	normalized.height = image.height;
	normalized.indices = image.indices;
	normalized.palette = workingPngPalette(project);
	if (!savePngIndexed(editPath, normalized, &detail))
	{
		setError(error, detail);
		return false;
	}
	result.changed = true;
	result.changedPixels = diffs;
	return writeEditsIndex(project, error);
}

bool importSpriteFile(Project& project, int id, const std::string& pngPath, bool acceptRgba,
	ImportResult& result, std::string* error)
{
	result = ImportResult{};

	std::vector<uint8_t> bytes;
	if (!fs::readFile(pngPath, bytes, error))
		return false;

	IndexedImage indexed;
	std::string indexedError;
	if (decodePngIndexed(bytes, indexed, &indexedError))
	{
		PngPaletteCapture capture;
		beginPngPaletteCapture(project, capture);
		if (!addIndexedImageToPaletteCapture(capture, indexed, error) ||
			!applyPngPaletteCapture(project, capture, error))
			return false;
		const bool capturedPalette = capture.needsCustom;
		if (importSpriteImage(project, id, indexed, result, error))
			return true;
		if (capturedPalette)
		{
			// The import failed after switching the project to a captured
			// palette; restore the previous stock-palette state.
			std::string ignored;
			clearProjectPalette(project, &ignored);
		}
		return false;
	}

	if (!acceptRgba)
	{
		setError(error, "import requires an 8-bit palette-indexed PNG (indices, not colour quantisation): " + indexedError);
		return false;
	}

	RgbaImage rgba;
	std::string rgbaError;
	if (!decodePngRgba(bytes, rgba, &rgbaError))
	{
		setError(error, "cannot decode PNG as indexed (" + indexedError + ") or RGBA (" + rgbaError + ")");
		return false;
	}
	const std::array<uint8_t, 1024> palette = workingPngPalette(project);
	if (!rgbaToIndicesExact(rgba, palette, indexed, &rgbaError))
	{
		setError(error, "RGBA PNG cannot be mapped losslessly to palette indices: " + rgbaError);
		return false;
	}
	return importSpriteImage(project, id, indexed, result, error);
}

bool revertSprite(Project& project, int id, bool& reverted, std::string* error)
{
	reverted = false;
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}
	const std::string editPath = editedSpritePath(project, id);
	if (fs::exists(editPath))
	{
		if (!fs::removeFile(editPath, error))
			return false;
		reverted = true;
	}
	return writeEditsIndex(project, error);
}

size_t revertAllSprites(Project& project, std::string* error)
{
	const std::vector<int> ids = modifiedSpriteIds(project);
	size_t count = 0;
	for (int id : ids)
	{
		bool reverted = false;
		if (!revertSprite(project, id, reverted, error))
			return count;
		if (reverted)
			++count;
	}
	if (!writeEditsIndex(project, error))
		return count;
	return count;
}

bool collectSpriteEdits(const Project& project, std::vector<SpriteEdit>& edits, std::string* error)
{
	edits.clear();
	for (int id : modifiedSpriteIds(project))
	{
		if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
		{
			setError(error, "edited sprite id " + std::to_string(id) + " is out of range");
			return false;
		}
		IndexedImage working;
		bool modified = false;
		std::string detail;
		if (!loadWorkingSprite(project, id, working, modified, &detail))
		{
			setError(error, "sprite " + std::to_string(id) + ": " + detail);
			return false;
		}
		if (!modified)
			continue;
		SpriteEdit edit;
		edit.id = id;
		edit.image = std::move(working);
		edits.push_back(std::move(edit));
	}
	return true;
}

bool reconstructProjectCg(const Project& project, std::vector<uint8_t>& rebuilt,
	ReconstructReport& report, std::string* error)
{
	std::vector<SpriteEdit> edits;
	if (!collectSpriteEdits(project, edits, error))
		return false;
	return reconstructCg(project.cgFile, edits, rebuilt, report, error);
}

bool verifyProjectRoundTrip(const Project& project, std::string* error)
{
	std::vector<SpriteEdit> edits;
	if (!collectSpriteEdits(project, edits, error))
		return false;
	return verifyRoundTrip(project.cgFile, edits, error);
}

bool writeEditsIndex(const Project& project, std::string* error)
{
	const std::vector<int> ids = modifiedSpriteIds(project);
	JsonWriter w;
	w.beginObject();
	w.field("format", 1);
	w.field("generator", kGenerator);
	w.field("character", project.characterId);
	w.key("edits");
	w.beginArray();
	for (int id : ids)
	{
		const std::string path = editedSpritePath(project, id);
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(path, bytes, &detail))
		{
			setError(error, detail);
			return false;
		}
		w.beginObject();
		w.field("id", id);
		w.field("file", "sprites/" + spriteRel(id));
		w.field("size", static_cast<uint64_t>(bytes.size()));
		w.field("sha256", sha256Hex(bytes));
		w.endObject();
	}
	w.endArray();
	w.endObject();
	return fs::writeFile(relProject(project.root, "edits/edits.json"), w.str(), error);
}

} // namespace uni2
