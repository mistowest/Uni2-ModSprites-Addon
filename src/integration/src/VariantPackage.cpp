#include "sprite/VariantPackage.h"

#include "sprite/Catalog.h"
#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Json.h"
#include "sprite/JsonRead.h"
#include "sprite/PalFile.h"
#include "sprite/Reconstructor.h"
#include "sprite/Sha256.h"
#include "sprite/Version.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>

namespace uni2 {

namespace {

std::string lowerCopy(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

bool startsWith(const std::string& s, const std::string& prefix)
{
	return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& s, const std::string& suffix)
{
	return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isReservedDeviceName(const std::string& value)
{
	std::string base = value;
	const size_t dot = base.find('.');
	if (dot != std::string::npos)
		base.resize(dot);
	base = lowerCopy(base);
	while (!base.empty() && base.back() == ' ')
		base.pop_back();
	static const char* const kReserved[] = { "con", "prn", "aux", "nul",
		"com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
		"lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
	for (const char* r : kReserved)
		if (base == r)
			return true;
	return false;
}

bool isSafeRelPath(const std::string& path)
{
	if (path.empty() || path.size() > 240)
		return false;
	if (path.front() == '/' || path.back() == '/' || path.find('\\') != std::string::npos ||
		path.find(':') != std::string::npos)
		return false;

	size_t start = 0;
	while (start <= path.size())
	{
		const size_t slash = path.find('/', start);
		const std::string segment = slash == std::string::npos ? path.substr(start) : path.substr(start, slash - start);
		if (segment.empty() || segment == "." || segment == ".." || segment.front() == '.' || segment.back() == ' ')
			return false;
		for (unsigned char c : segment)
		{
			const bool allowed = std::isalnum(c) || c == '.' || c == '_' || c == '-';
			if (!allowed)
				return false;
		}
		if (isReservedDeviceName(segment))
			return false;
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	return true;
}

bool parseVisualTarget(const std::string& target, const std::string& characterId, std::string& extOut)
{
	const std::string base = "data/" + characterId + "/" + characterId;
	if (target == base + ".cg")
	{
		extOut = ".cg";
		return true;
	}
	return false;
}

bool getString(const JsonValue& obj, const std::string& key, std::string& out, bool required,
	const std::string& context, std::string* error)
{
	const JsonValue* const v = obj.find(key);
	if (v == nullptr || v->isNull())
	{
		if (required)
		{
			setError(error, context + "." + key + " is required");
			return false;
		}
		out.clear();
		return true;
	}
	if (!v->isString())
	{
		setError(error, context + "." + key + " must be a string");
		return false;
	}
	out = v->string;
	return true;
}

bool getUInt(const JsonValue& obj, const std::string& key, uint64_t& out, const std::string& context,
	std::string* error)
{
	const JsonValue* const v = obj.find(key);
	if (v == nullptr || !v->isNumber() || v->number < 0 || v->number > 9007199254740992.0 ||
		static_cast<double>(static_cast<uint64_t>(v->number)) != v->number)
	{
		setError(error, context + "." + key + " must be a non-negative integer");
		return false;
	}
	out = static_cast<uint64_t>(v->number);
	return true;
}

bool getInt(const JsonValue& obj, const std::string& key, int& out, const std::string& context,
	std::string* error)
{
	const JsonValue* const v = obj.find(key);
	if (v == nullptr || !v->isNumber() || v->number < -2147483648.0 || v->number > 2147483647.0 ||
		static_cast<double>(static_cast<int>(v->number)) != v->number)
	{
		setError(error, context + "." + key + " must be an integer");
		return false;
	}
	out = static_cast<int>(v->number);
	return true;
}

bool getBool(const JsonValue& obj, const std::string& key, bool& out, const std::string& context,
	std::string* error)
{
	const JsonValue* const v = obj.find(key);
	if (v == nullptr || !v->isBool())
	{
		setError(error, context + "." + key + " must be a boolean");
		return false;
	}
	out = v->boolean;
	return true;
}

bool getSha(const JsonValue& obj, const std::string& key, std::string& out, const std::string& context,
	std::string* error)
{
	if (!getString(obj, key, out, true, context, error))
		return false;
	if (out.size() != 64)
	{
		setError(error, context + "." + key + " must be a 64-character SHA-256 hex digest");
		return false;
	}
	for (char c : out)
	{
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
		{
			setError(error, context + "." + key + " must be lowercase hexadecimal");
			return false;
		}
	}
	return true;
}

std::string sanitizeFolder(const std::string& displayName)
{
	std::string folder = displayName;
	for (char& c : folder)
		if (c == ' ')
			c = '_';
	return folder;
}

} // namespace

bool isValidVariantSlug(const std::string& value)
{
	if (value.empty() || value.size() > 64)
		return false;
	if (!(std::islower(static_cast<unsigned char>(value[0])) || std::isdigit(static_cast<unsigned char>(value[0]))))
		return false;
	if (value.find("..") != std::string::npos)
		return false;
	for (char c : value)
	{
		const bool ok = std::islower(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) ||
			c == '.' || c == '_' || c == '-';
		if (!ok)
			return false;
	}
	return true;
}

bool isValidFolderName(const std::string& value)
{
	if (value.empty() || value.size() > 80)
		return false;
	if (value.front() == ' ' || value.back() == ' ' || value.front() == '.' || value.back() == '.')
		return false;
	for (unsigned char c : value)
	{
		if (c < 0x20 || c == 0x7f)
			return false;
		switch (c)
		{
		case '<': case '>': case ':': case '"': case '/': case '\\': case '|': case '?': case '*':
			return false;
		default:
			break;
		}
	}
	return !isReservedDeviceName(value);
}

bool buildVariantPackage(const Project& project, const VariantPackageOptions& options,
	VariantBuildResult& result, std::string* error)
{
	result = VariantBuildResult{};
	if (options.outputRoot.empty())
	{
		setError(error, "output root is required");
		return false;
	}
	if (!isValidVariantSlug(options.id))
	{
		setError(error, "variant id must match [a-z0-9][a-z0-9._-]{0,63} without '..'");
		return false;
	}
	if (!isValidFolderName(options.name))
	{
		setError(error, "variant name is not a safe folder/display name");
		return false;
	}
	if (options.version.empty() || options.version.size() > 32)
	{
		setError(error, "variant version is required (at most 32 characters)");
		return false;
	}
	const std::string folder = project.catalog.characterFolder;
	if (!isValidFolderName(folder))
	{
		setError(error, "character folder name is not safe");
		return false;
	}

	const std::vector<int> editedIds = modifiedSpriteIds(project);
	if (editedIds.empty())
	{
		setError(error, "no edited sprites: edit at least one sprite before building a variation package");
		return false;
	}

	std::vector<uint8_t> cgBytes;
	ReconstructReport report;
	std::string detail;
	std::vector<SpriteEdit> edits;
	if (!collectSpriteEdits(project, edits, &detail) ||
		!reconstructCg(project.cgFile, edits, cgBytes, report, &detail))
	{
		setError(error, "cannot reconstruct cg: " + detail);
		return false;
	}

	// Edited sprite PNGs are copied byte-for-byte after decoding checks.
	std::vector<std::pair<int, std::vector<uint8_t>>> spritePngs;
	for (int id : editedIds)
	{
		std::vector<uint8_t> bytes;
		if (!fs::readFile(editedSpritePath(project, id), bytes, &detail))
		{
			setError(error, "edited sprite " + std::to_string(id) + ": " + detail);
			return false;
		}
		IndexedImage decoded;
		if (!decodePngIndexed(bytes, decoded, &detail))
		{
			setError(error, "edited sprite " + std::to_string(id) + ": " + detail);
			return false;
		}
		spritePngs.emplace_back(id, std::move(bytes));
	}

	bool paletteIncluded = false;
	std::vector<uint8_t> paletteBytes;
	std::string paletteName;
	if (!options.paletteOverride.empty())
	{
		if (!fs::readFile(options.paletteOverride, paletteBytes, error))
			return false;
		PaletteRow row;
		PaletteInfo info;
		if (!pal::parseFile(paletteBytes, row, &info, &detail))
		{
			setError(error, "palette override: " + detail);
			return false;
		}
		paletteName = info.name.empty() ? fs::stem(options.paletteOverride) : info.name;
		paletteIncluded = true;
	}
	else if (project.hasCustomPalette)
	{
		paletteBytes = project.customPaletteBytes;
		paletteName = project.customPaletteInfo.name;
		paletteIncluded = true;
	}

	const std::string characterId = project.characterId;
	const std::string cgRel = "sprites/" + characterId + ".cg";
	const std::string target = "data/" + characterId + "/" + characterId + ".cg";

	struct ManifestSprite
	{
		int id = 0;
		std::string rel;
		std::string sha;
		uint64_t size = 0;
		int width = 0;
		int height = 0;
	};
	std::vector<ManifestSprite> manifestSprites;
	for (const auto& item : spritePngs)
	{
		const int id = item.first;
		const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(id)];
		char name[32] = {};
		std::snprintf(name, sizeof(name), "sprites/%04d.png", id);
		ManifestSprite ms;
		ms.id = id;
		ms.rel = name;
		ms.sha = sha256Hex(item.second);
		ms.size = item.second.size();
		ms.width = entry.width;
		ms.height = entry.height;
		manifestSprites.push_back(ms);
	}

	const uint64_t paletteSize = paletteBytes.size();
	const std::string paletteHash = paletteIncluded ? sha256Hex(paletteBytes) : std::string();

	JsonWriter w;
	w.beginObject();
	w.field("format", kVariantManifestFormat);
	w.field("kind", "uni2-sprite-variant");
	w.field("generator", kGenerator);
	w.field("id", options.id);
	w.field("name", options.name);
	w.field("version", options.version);
	w.field("author", options.author);
	w.field("description", options.description);

	w.key("character");
	w.beginObject();
	w.field("id", characterId);
	w.field("name", project.catalog.characterName);
	w.field("folder", folder);
	w.endObject();

	w.key("assets");
	w.beginArray();
	w.beginObject();
	w.field("target", target);
	w.field("path", cgRel);
	w.field("size", static_cast<uint64_t>(cgBytes.size()));
	w.field("sha256", sha256Hex(cgBytes));
	w.endObject();
	w.endArray();

	w.key("sprites");
	w.beginArray();
	for (const ManifestSprite& ms : manifestSprites)
	{
		w.beginObject();
		w.field("id", ms.id);
		w.field("path", ms.rel);
		w.field("size", ms.size);
		w.field("sha256", ms.sha);
		w.field("width", ms.width);
		w.field("height", ms.height);
		w.endObject();
	}
	w.endArray();

	w.key("palette");
	if (!paletteIncluded)
	{
		w.null();
	}
	else
	{
		w.beginObject();
		w.field("path", "palette.pal");
		w.field("size", paletteSize);
		w.field("sha256", paletteHash);
		w.field("name", paletteName);
		w.endObject();
	}

	w.key("safety");
	w.beginObject();
	w.field("gameplayDataModified", false);
	w.field("ha6Modified", false);
	w.field("scriptFilesModified", false);
	w.field("allowedTargetsOnly", true);
	w.endObject();

	w.key("source");
	w.beginObject();
	w.field("tool", kGenerator);
	w.field("originalCgSha256", report.originalSha256);
	w.field("rebuiltCgSha256", report.rebuiltSha256);
	w.field("editedSprites", static_cast<uint64_t>(editedIds.size()));
	w.endObject();
	w.endObject();
	const std::string manifestText = w.str();

	const std::string packageDir = fs::join(fs::join(options.outputRoot, folder), options.name);
	if (fs::exists(packageDir))
	{
		if (!options.overwrite)
		{
			setError(error, "package directory already exists (use overwrite to replace): " + packageDir);
			return false;
		}
		if (!fs::removeDirectoryRecursive(packageDir, error))
			return false;
	}
	if (!fs::createDirectories(fs::join(packageDir, "sprites"), error))
		return false;

	auto failAndClean = [&](const std::string& message) -> bool
	{
		std::string ignored;
		fs::removeDirectoryRecursive(packageDir, &ignored);
		setError(error, message);
		return false;
	};

	if (!fs::writeFile(fs::join(packageDir, cgRel), cgBytes, &detail))
		return failAndClean(detail);
	for (const auto& item : spritePngs)
	{
		char name[32] = {};
		std::snprintf(name, sizeof(name), "sprites/%04d.png", item.first);
		if (!fs::writeFile(fs::join(packageDir, name), item.second, &detail))
			return failAndClean(detail);
	}
	if (paletteIncluded && !fs::writeFile(fs::join(packageDir, "palette.pal"), paletteBytes, &detail))
		return failAndClean(detail);
	if (!fs::writeFile(fs::join(packageDir, "manifest.json"), manifestText, &detail))
		return failAndClean(detail);

	VariantValidation validation;
	if (!validateVariantPackage(packageDir, validation, &detail))
		return failAndClean("generated package failed validation: " + detail);

	VariantBuildResult r;
	r.packageDir = fs::absolute(packageDir);
	r.manifestPath = fs::join(r.packageDir, "manifest.json");
	r.cgPath = fs::join(r.packageDir, cgRel);
	r.characterId = characterId;
	r.characterFolder = folder;
	r.variantId = options.id;
	r.variantName = options.name;
	r.cgSha256 = sha256Hex(cgBytes);
	r.cgSize = cgBytes.size();
	for (const ManifestSprite& ms : manifestSprites)
		r.spriteIds.push_back(ms.id);
	r.pngCount = manifestSprites.size();
	r.paletteIncluded = paletteIncluded;
	if (paletteIncluded)
	{
		r.palettePath = fs::join(r.packageDir, "palette.pal");
		r.paletteSha256 = paletteHash;
	}
	r.files.push_back("manifest.json");
	r.files.push_back(cgRel);
	for (const ManifestSprite& ms : manifestSprites)
		r.files.push_back(ms.rel);
	if (paletteIncluded)
		r.files.push_back("palette.pal");
	result = std::move(r);
	return true;
}

bool validateVariantPackage(const std::string& packageDir, VariantValidation& out, std::string* error)
{
	out = VariantValidation{};
	out.packageDir = fs::absolute(packageDir);

	JsonValue manifest;
	std::string detail;
	if (!JsonValue::parseFile(fs::join(packageDir, "manifest.json"), manifest, &detail))
	{
		setError(error, "manifest.json: " + detail);
		return false;
	}
	if (!manifest.isObject())
	{
		setError(error, "manifest.json must be an object");
		return false;
	}
	const int64_t format = manifest.intOr("format", 0);
	if (format != kVariantManifestFormat)
	{
		setError(error, "unsupported variant manifest format " + std::to_string(format));
		return false;
	}
	std::string kind;
	if (!getString(manifest, "kind", kind, true, "manifest", error) || kind != "uni2-sprite-variant")
	{
		setError(error, "manifest.kind must be 'uni2-sprite-variant'");
		return false;
	}
	if (!getString(manifest, "id", out.variantId, true, "manifest", error) ||
		!isValidVariantSlug(out.variantId))
	{
		setError(error, "manifest.id is missing or not a valid slug");
		return false;
	}
	if (!getString(manifest, "name", out.variantName, true, "manifest", error) ||
		!isValidFolderName(out.variantName))
	{
		setError(error, "manifest.name is missing or not a safe folder/display name");
		return false;
	}
	if (!getString(manifest, "version", out.version, true, "manifest", error) ||
		out.version.empty() || out.version.size() > 32)
	{
		setError(error, "manifest.version is missing or too long");
		return false;
	}
	std::string ignoredText;
	if (!getString(manifest, "generator", ignoredText, false, "manifest", error) ||
		!getString(manifest, "author", ignoredText, false, "manifest", error) ||
		!getString(manifest, "description", ignoredText, false, "manifest", error))
		return false;

	const JsonValue* const character = manifest.find("character");
	if (character == nullptr || !character->isObject())
	{
		setError(error, "manifest.character is required");
		return false;
	}
	if (!getString(*character, "id", out.characterId, true, "manifest.character", error))
		return false;
	int number = -1;
	std::string expectedName;
	if (!describeCharacterId(out.characterId, number, expectedName, error))
		return false;
	if (characterIdForNumber(number) != out.characterId)
	{
		setError(error, "manifest.character.id must be canonical lowercase chrNNN");
		return false;
	}
	out.characterName = expectedName;
	const std::string expectedFolder = sanitizeFolder(expectedName);
	if (!getString(*character, "name", ignoredText, true, "manifest.character", error) ||
		ignoredText != expectedName)
	{
		setError(error, "manifest.character.name does not match character id " + out.characterId);
		return false;
	}
	if (!getString(*character, "folder", out.characterFolder, true, "manifest.character", error) ||
		out.characterFolder != expectedFolder)
	{
		setError(error, "manifest.character.folder must be '" + expectedFolder + "'");
		return false;
	}

	const JsonValue* const safety = manifest.find("safety");
	if (safety == nullptr || !safety->isObject())
	{
		setError(error, "manifest.safety is required");
		return false;
	}
	bool flag = false;
	if (!getBool(*safety, "gameplayDataModified", flag, "manifest.safety", error) || flag)
	{
		setError(error, "manifest.safety.gameplayDataModified must be false");
		return false;
	}
	if (!getBool(*safety, "ha6Modified", flag, "manifest.safety", error) || flag)
	{
		setError(error, "manifest.safety.ha6Modified must be false");
		return false;
	}
	if (!getBool(*safety, "scriptFilesModified", flag, "manifest.safety", error) || flag)
	{
		setError(error, "manifest.safety.scriptFilesModified must be false");
		return false;
	}
	if (!getBool(*safety, "allowedTargetsOnly", flag, "manifest.safety", error) || !flag)
	{
		setError(error, "manifest.safety.allowedTargetsOnly must be true");
		return false;
	}

	const JsonValue* const assets = manifest.find("assets");
	if (assets == nullptr || !assets->isArray() || assets->array.size() != 1)
	{
		setError(error, "manifest.assets must contain exactly one visual archive entry");
		return false;
	}
	const JsonValue& asset = assets->array[0];
	if (!asset.isObject())
	{
		setError(error, "manifest.assets[0] must be an object");
		return false;
	}
	std::string target;
	std::string assetRel;
	std::string assetExt;
	if (!getString(asset, "target", target, true, "manifest.assets[0]", error) ||
		!parseVisualTarget(target, out.characterId, assetExt))
	{
		setError(error, "asset target must be data/" + out.characterId + "/" + out.characterId + ".cg (got '" + target + "')");
		return false;
	}
	if (!getString(asset, "path", assetRel, true, "manifest.assets[0]", error) ||
		!isSafeRelPath(assetRel) || !startsWith(assetRel, "sprites/") || !endsWith(assetRel, assetExt))
	{
		setError(error, "asset path must be a safe relative sprites/ path matching the target extension");
		return false;
	}
	uint64_t assetSize = 0;
	std::string assetSha;
	if (!getUInt(asset, "size", assetSize, "manifest.assets[0]", error) ||
		!getSha(asset, "sha256", assetSha, "manifest.assets[0]", error))
		return false;

	std::vector<uint8_t> assetBytes;
	const std::string assetFull = fs::join(packageDir, assetRel);
	if (!fs::readFile(assetFull, assetBytes, &detail))
	{
		setError(error, "asset: " + detail);
		return false;
	}
	if (assetBytes.size() != assetSize)
	{
		setError(error, "asset size mismatch for " + assetRel);
		return false;
	}
	if (sha256Hex(assetBytes) != assetSha)
	{
		setError(error, "asset SHA-256 mismatch for " + assetRel);
		return false;
	}

	std::set<std::string> expectedFiles;
	expectedFiles.insert("manifest.json");
	expectedFiles.insert(assetRel);
	out.targetPaths.push_back(target);
	out.cgSha256 = assetSha;
	out.cgSize = assetSize;

	CgFile cgFile;
	if (!cgFile.parse(assetBytes, &detail))
	{
		setError(error, "asset .cg does not parse: " + detail);
		return false;
	}
	if (!cgFile.inPlaceSafe())
	{
		setError(error, "asset .cg is not in-place safe");
		return false;
	}
	if (cgFile.imageCount() == 0)
	{
		setError(error, "asset .cg contains no images");
		return false;
	}
	out.cgImages = cgFile.imageCount();

	const JsonValue* const sprites = manifest.find("sprites");
	if (sprites == nullptr || !sprites->isArray())
	{
		setError(error, "manifest.sprites must be an array");
		return false;
	}
	if (sprites->array.empty())
	{
		setError(error, ".cg variation must override at least one sprite");
		return false;
	}
	std::set<int> seenIds;
	for (size_t i = 0; i < sprites->array.size(); ++i)
	{
		const JsonValue& s = sprites->array[i];
		const std::string ctx = "manifest.sprites[" + std::to_string(i) + "]";
		if (!s.isObject())
		{
			setError(error, ctx + " must be an object");
			return false;
		}
		int id = -1;
		std::string rel;
		std::string sha;
		uint64_t size = 0;
		int width = 0;
		int height = 0;
		if (!getInt(s, "id", id, ctx, error) || id < 0 || static_cast<size_t>(id) >= cgFile.imageCount())
		{
			setError(error, ctx + ".id is out of range for " + assetRel);
			return false;
		}
		if (!seenIds.insert(id).second)
		{
			setError(error, "duplicate sprite id " + std::to_string(id) + " in manifest.sprites");
			return false;
		}
		if (!getString(s, "path", rel, true, ctx, error) || !isSafeRelPath(rel) ||
			!startsWith(rel, "sprites/") || !endsWith(rel, ".png"))
		{
			setError(error, ctx + ".path must be a safe relative sprites/*.png path");
			return false;
		}
		if (!getUInt(s, "size", size, ctx, error) || !getSha(s, "sha256", sha, ctx, error) ||
			!getInt(s, "width", width, ctx, error) || !getInt(s, "height", height, ctx, error))
			return false;

		const CgImageInfo& info = cgFile.image(static_cast<size_t>(id));
		if (!info.supported)
		{
			setError(error, ctx + " references an unsupported image slot");
			return false;
		}
		if (width != info.width() || height != info.height())
		{
			setError(error, ctx + " dimensions do not match cg image bounds");
			return false;
		}

		std::vector<uint8_t> pngBytes;
		if (!fs::readFile(fs::join(packageDir, rel), pngBytes, &detail))
		{
			setError(error, ctx + ": " + detail);
			return false;
		}
		if (pngBytes.size() != size || sha256Hex(pngBytes) != sha)
		{
			setError(error, ctx + " PNG size/hash mismatch");
			return false;
		}
		IndexedImage indexed;
		if (!decodePngIndexed(pngBytes, indexed, &detail))
		{
			setError(error, ctx + " sprite PNG: " + detail);
			return false;
		}
		CgBitmap bitmap;
		if (!cgFile.readImage(static_cast<size_t>(id), bitmap, &detail))
		{
			setError(error, ctx + " cannot decode cg image: " + detail);
			return false;
		}
		if (indexed.width != bitmap.width || indexed.height != bitmap.height ||
			indexed.indices != bitmap.pixels)
		{
			setError(error, ctx + " PNG pixels do not match the pixels stored in the .cg asset");
			return false;
		}
		expectedFiles.insert(rel);
		out.spriteIds.push_back(id);
	}
	std::sort(out.spriteIds.begin(), out.spriteIds.end());

	const JsonValue* const palette = manifest.find("palette");
	if (palette != nullptr && !palette->isNull())
	{
		if (!palette->isObject())
		{
			setError(error, "manifest.palette must be an object or null");
			return false;
		}
		std::string rel;
		std::string sha;
		std::string name;
		uint64_t size = 0;
		if (!getString(*palette, "path", rel, true, "manifest.palette", error) || rel != "palette.pal" ||
			!getUInt(*palette, "size", size, "manifest.palette", error) ||
			!getSha(*palette, "sha256", sha, "manifest.palette", error) ||
			!getString(*palette, "name", name, false, "manifest.palette", error))
			return false;

		std::vector<uint8_t> palBytes;
		if (!fs::readFile(fs::join(packageDir, rel), palBytes, &detail))
		{
			setError(error, "palette: " + detail);
			return false;
		}
		if (palBytes.size() != size || sha256Hex(palBytes) != sha)
		{
			setError(error, "palette size/hash mismatch");
			return false;
		}
		PaletteRow row;
		if (!pal::parseFile(palBytes, row, nullptr, &detail))
		{
			setError(error, "palette.pal does not parse: " + detail);
			return false;
		}
		expectedFiles.insert(rel);
		out.hasPalette = true;
		out.paletteSha256 = sha;
	}

	// Only the declared regular files may exist in the package.
	std::error_code ec;
	const std::filesystem::path root(packageDir);
	std::filesystem::recursive_directory_iterator it(root, ec);
	std::filesystem::recursive_directory_iterator end;
	if (ec)
	{
		setError(error, "cannot enumerate package directory: " + ec.message());
		return false;
	}
	for (; it != end; it.increment(ec))
	{
		if (ec)
		{
			setError(error, "cannot enumerate package directory: " + ec.message());
			return false;
		}
		const std::filesystem::file_status st = it->symlink_status(ec);
		if (ec)
		{
			setError(error, "cannot inspect package entry: " + ec.message());
			return false;
		}
		if (std::filesystem::is_symlink(st))
		{
			setError(error, "symlinks are not allowed in a variation package: " + it->path().string());
			return false;
		}
		if (std::filesystem::is_directory(st))
			continue;
		const std::string rel = fs::withForwardSlashes(std::filesystem::relative(it->path(), root, ec).generic_string());
		if (ec)
		{
			setError(error, "cannot resolve package entry path");
			return false;
		}
		if (!std::filesystem::is_regular_file(st))
		{
			setError(error, "non-regular file in package: " + rel);
			return false;
		}
		if (expectedFiles.count(rel) == 0)
		{
			setError(error, "unexpected file in variation package: " + rel);
			return false;
		}
	}

	return true;
}

bool installVariantPackage(const std::string& packageDir, const std::string& uni2ImRoot,
	bool overwrite, std::string& installedPath, std::string* error)
{
	installedPath.clear();
	VariantValidation validation;
	if (!validateVariantPackage(packageDir, validation, error))
		return false;

	if (uni2ImRoot.empty())
	{
		setError(error, "UNI2-IM root is required");
		return false;
	}
	const std::string palettes = fs::join(uni2ImRoot, "Palettes");
	const std::string destination = fs::join(fs::join(palettes, validation.characterFolder), validation.variantName);
	if (fs::absolute(destination) == fs::absolute(packageDir))
	{
		installedPath = fs::absolute(destination);
		return true;
	}
	if (fs::exists(destination))
	{
		if (!overwrite)
		{
			setError(error, "variation already installed at " + destination + " (use overwrite to replace)");
			return false;
		}
		if (!fs::removeDirectoryRecursive(destination, error))
			return false;
	}
	const std::string parent = fs::parent(destination);
	if (!fs::createDirectories(parent, error))
		return false;
	std::string detail;
	if (!fs::copyDirectory(packageDir, destination, &detail))
	{
		std::string ignored;
		fs::removeDirectoryRecursive(destination, &ignored);
		setError(error, "cannot install variation: " + detail);
		return false;
	}
	VariantValidation check;
	if (!validateVariantPackage(destination, check, &detail))
	{
		std::string ignored;
		fs::removeDirectoryRecursive(destination, &ignored);
		setError(error, "installed variation failed validation: " + detail);
		return false;
	}
	installedPath = fs::absolute(destination);
	return true;
}

bool listInstalledVariants(const std::string& uni2ImRoot, std::vector<InstalledVariantInfo>& out,
	std::string* error)
{
	out.clear();
	const std::string palettes = fs::join(uni2ImRoot, "Palettes");
	if (!fs::exists(palettes))
		return true;
	if (!fs::isDirectory(palettes))
	{
		setError(error, "Palettes path is not a directory: " + palettes);
		return false;
	}
	std::vector<std::string> characterDirs;
	if (!fs::listSubdirectories(palettes, characterDirs, error))
		return false;
	for (const std::string& characterDir : characterDirs)
	{
		const std::string characterPath = fs::join(palettes, characterDir);
		std::vector<std::string> variationDirs;
		std::string detail;
		if (!fs::listSubdirectories(characterPath, variationDirs, &detail))
		{
			setError(error, detail);
			return false;
		}
		for (const std::string& variationDir : variationDirs)
		{
			const std::string candidate = fs::join(characterPath, variationDir);
			if (!fs::exists(fs::join(candidate, "manifest.json")))
				continue;
			InstalledVariantInfo info;
			info.path = fs::absolute(candidate);
			info.characterFolder = characterDir;
			VariantValidation validation;
			if (validateVariantPackage(candidate, validation, &detail))
			{
				info.valid = true;
				info.variantId = validation.variantId;
				info.variantName = validation.variantName;
				info.characterId = validation.characterId;
			}
			else
			{
				info.valid = false;
				info.variantName = variationDir;
				info.problem = detail;
			}
			out.push_back(std::move(info));
		}
	}
	return true;
}

} // namespace uni2
