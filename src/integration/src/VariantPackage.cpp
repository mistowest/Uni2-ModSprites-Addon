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
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <utility>

namespace uni2 {

namespace {

// Package validation is strict but expensive (it reads, hashes and parses the
// multi-megabyte .cg archive). The add-on validates the whole package tree on
// every selection reconciliation, so cache a successful or failed validation
// together with a cheap fingerprint of every file in the package directory.
// Any added/removed/renamed/edited file changes the fingerprint and forces a
// full revalidation.
struct PackageFileStamp
{
	std::string rel;
	bool directory = false;
	bool symlink = false;
	uint64_t size = 0;
	int64_t mtime = 0;
	std::string contentHash; // digest of small files (manifest, palette)

	bool operator==(const PackageFileStamp& other) const
	{
		return rel == other.rel && directory == other.directory && symlink == other.symlink &&
			size == other.size && mtime == other.mtime && contentHash == other.contentHash;
	}
};

struct PackageCacheEntry
{
	std::vector<PackageFileStamp> stamps;
	bool valid = false;
	VariantValidation validation;
	std::string problem;
};

std::mutex g_packageCacheLock;
std::map<std::string, PackageCacheEntry> g_packageCache;

bool fingerprintPackage(const std::string& packageDir, std::vector<PackageFileStamp>& out)
{
	out.clear();
	std::error_code ec;
	const std::filesystem::path root(packageDir);
	std::filesystem::recursive_directory_iterator it(root, ec);
	const std::filesystem::recursive_directory_iterator end;
	if (ec)
		return false;
	for (; it != end; it.increment(ec))
	{
		if (ec)
			return false;
		const std::filesystem::file_status status = it->symlink_status(ec);
		if (ec)
			return false;
		PackageFileStamp stamp;
		stamp.rel = fs::withForwardSlashes(it->path().lexically_relative(root).generic_string());
		stamp.symlink = std::filesystem::is_symlink(status);
		stamp.directory = std::filesystem::is_directory(status);
		if (!stamp.symlink && !stamp.directory && std::filesystem::is_regular_file(status))
		{
			stamp.size = std::filesystem::file_size(it->path(), ec);
			if (ec)
				return false;
			const std::filesystem::file_time_type modified = std::filesystem::last_write_time(it->path(), ec);
			if (ec)
				return false;
			stamp.mtime = static_cast<int64_t>(modified.time_since_epoch().count());
			// Small files (manifest.json, palette.pal) are cheap to hash and
			// catching same-size edits within one filesystem timestamp tick
			// avoids stale cache hits. Large .cg archives rely on size/mtime:
			// hashing them here would defeat the cache.
			constexpr uint64_t kHashedFileLimit = 1024 * 1024;
			if (stamp.size <= kHashedFileLimit)
			{
				std::vector<uint8_t> bytes;
				if (!fs::readFile(it->path().string(), bytes, nullptr))
					return false;
				stamp.contentHash = sha256Hex(bytes);
			}
		}
		out.push_back(std::move(stamp));
	}
	std::sort(out.begin(), out.end(),
		[](const PackageFileStamp& a, const PackageFileStamp& b) { return a.rel < b.rel; });
	return true;
}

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

enum class VisualTargetKind
{
	Invalid,
	Battle,
	Csel,
	Ava,
};

VisualTargetKind parseVisualTarget(const std::string& target, const std::string& characterId)
{
	if (target == "data/" + characterId + "/" + characterId + ".cg")
		return VisualTargetKind::Battle;
	if (target == "data/_csel/csel_" + characterId + ".cg")
		return VisualTargetKind::Csel;
	if (target == "grpdat/Network/new/avater/ava_" + characterId + ".cg")
		return VisualTargetKind::Ava;
	return VisualTargetKind::Invalid;
}

const char* visualTargetDescription(const std::string& characterId)
{
	static thread_local std::string description;
	description = "data/" + characterId + "/" + characterId + ".cg, data/_csel/csel_" +
		characterId + ".cg or grpdat/Network/new/avater/ava_" + characterId + ".cg";
	return description.c_str();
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

	struct ManifestSprite
	{
		int id = 0;
		int width = 0;
		int height = 0;
	};
	struct BuiltAsset
	{
		std::string target;
		std::string rel;
		std::string sha256;
		uint64_t size = 0;
		uint64_t images = 0;
		std::vector<ManifestSprite> sprites;
		std::vector<uint8_t> bytes;
	};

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

	const std::string characterId = project.characterId;
	const std::string cgRel = "sprites/" + characterId + ".cg";
	std::vector<BuiltAsset> builtAssets;
	{
		BuiltAsset primary;
		primary.target = "data/" + characterId + "/" + characterId + ".cg";
		primary.rel = cgRel;
		primary.sha256 = sha256Hex(cgBytes);
		primary.size = cgBytes.size();
		primary.images = project.cgFile.imageCount();
		for (int id : editedIds)
		{
			const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(id)];
			primary.sprites.push_back(ManifestSprite{ id, entry.width, entry.height });
		}
		primary.bytes = cgBytes;
		builtAssets.push_back(std::move(primary));
	}

	auto deriveOptional = [&](const OriginalFile& source, const CgFile& templateCg, const char* kind) -> bool
	{
		if (source.file.empty() || templateCg.imageCount() == 0)
			return true;
		std::map<std::string, std::vector<const SpriteEdit*>> editsByName;
		for (const SpriteEdit& edit : edits)
		{
			if (edit.id < 0 || static_cast<size_t>(edit.id) >= project.cgFile.imageCount())
				continue;
			const std::string& name = project.cgFile.image(static_cast<size_t>(edit.id)).name;
			if (!name.empty())
				editsByName[name].push_back(&edit);
		}
		std::vector<SpriteEdit> derivedEdits;
		std::vector<ManifestSprite> derivedSprites;
		for (size_t tid = 0; tid < templateCg.imageCount(); ++tid)
		{
			const CgImageInfo& info = templateCg.image(tid);
			if (!info.supported || info.name.empty())
				continue;
			const auto found = editsByName.find(info.name);
			if (found == editsByName.end())
				continue;
			for (const SpriteEdit* edit : found->second)
			{
				if (edit == nullptr || edit->image.width != info.width() || edit->image.height != info.height())
					continue;
				CgBitmap existing;
				std::string readDetail;
				if (!templateCg.readImage(tid, existing, &readDetail))
					continue;
				if (existing.pixels == edit->image.indices)
					continue;
				SpriteEdit derived = *edit;
				derived.id = static_cast<int>(tid);
				derivedEdits.push_back(std::move(derived));
				derivedSprites.push_back(ManifestSprite{ static_cast<int>(tid), info.width(), info.height() });
				break;
			}
		}
		if (derivedEdits.empty())
			return true;
		std::vector<uint8_t> derivedBytes;
		ReconstructReport derivedReport;
		std::string derivedDetail;
		if (!reconstructCg(templateCg, derivedEdits, derivedBytes, derivedReport, &derivedDetail))
		{
			setError(error, std::string("cannot reconstruct ") + kind + " cg: " + derivedDetail);
			return false;
		}
		BuiltAsset asset;
		asset.target = std::string(kind) == "csel"
			? "data/_csel/csel_" + characterId + ".cg"
			: "grpdat/Network/new/avater/ava_" + characterId + ".cg";
		asset.rel = std::string("sprites/") + kind + "_" + characterId + ".cg";
		asset.sha256 = derivedReport.rebuiltSha256;
		asset.size = derivedBytes.size();
		asset.images = templateCg.imageCount();
		asset.sprites = std::move(derivedSprites);
		asset.bytes = std::move(derivedBytes);
		builtAssets.push_back(std::move(asset));
		return true;
	};

	if (!deriveOptional(project.csel, project.cselCgFile, "csel") ||
		!deriveOptional(project.ava, project.avaCgFile, "ava"))
		return false;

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
	for (size_t assetIndex = 0; assetIndex < builtAssets.size(); ++assetIndex)
	{
		const BuiltAsset& asset = builtAssets[assetIndex];
		w.beginObject();
		w.field("target", asset.target);
		w.field("path", asset.rel);
		w.field("size", asset.size);
		w.field("sha256", asset.sha256);
		if (assetIndex != 0)
		{
			// Optional derived archives (csel/ava) carry their own edited
			// sprite metadata so validation can check IDs and dimensions.
			w.key("sprites");
			w.beginArray();
			for (const ManifestSprite& ms : asset.sprites)
			{
				w.beginObject();
				w.field("id", ms.id);
				w.field("width", ms.width);
				w.field("height", ms.height);
				w.endObject();
			}
			w.endArray();
		}
		w.endObject();
	}
	w.endArray();

	w.key("sprites");
	w.beginArray();
	for (const ManifestSprite& ms : builtAssets[0].sprites)
	{
		w.beginObject();
		w.field("id", ms.id);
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

	for (const BuiltAsset& asset : builtAssets)
	{
		if (!fs::writeFile(fs::join(packageDir, asset.rel), asset.bytes, &detail))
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
	r.cgPath = fs::join(r.packageDir, builtAssets[0].rel);
	r.characterId = characterId;
	r.characterFolder = folder;
	r.variantId = options.id;
	r.variantName = options.name;
	r.cgSha256 = builtAssets[0].sha256;
	r.cgSize = builtAssets[0].size;
	for (const ManifestSprite& ms : builtAssets[0].sprites)
		r.spriteIds.push_back(ms.id);
	r.spriteCount = builtAssets[0].sprites.size();
	r.manifestFormat = kVariantManifestFormat;
	r.paletteIncluded = paletteIncluded;
	if (paletteIncluded)
	{
		r.palettePath = fs::join(r.packageDir, "palette.pal");
		r.paletteSha256 = paletteHash;
	}
	r.files.push_back("manifest.json");
	for (const BuiltAsset& asset : builtAssets)
	{
		r.files.push_back(asset.rel);
		VariantAssetResult ar;
		ar.target = asset.target;
		ar.path = asset.rel;
		ar.sha256 = asset.sha256;
		ar.size = asset.size;
		ar.images = asset.images;
		for (const ManifestSprite& ms : asset.sprites)
			ar.spriteIds.push_back(ms.id);
		r.assets.push_back(std::move(ar));
	}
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
	if (format != kVariantManifestFormat && format != kLegacyVariantManifestFormat)
	{
		setError(error, "unsupported variant manifest format " + std::to_string(format));
		return false;
	}
	const bool legacyFormat = format == kLegacyVariantManifestFormat;
	out.manifestFormat = static_cast<int>(format);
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
	if (assets == nullptr || !assets->isArray() || assets->array.empty() || assets->array.size() > 3)
	{
		setError(error, "manifest.assets must contain between 1 and 3 visual archive entries");
		return false;
	}

	std::set<std::string> expectedFiles;
	expectedFiles.insert("manifest.json");
	std::set<std::string> seenTargets;

	auto validateSpriteList = [&](const JsonValue& list, const CgFile& cgFile, const std::string& assetRel,
		const std::string& listName, std::vector<int>& idsOut) -> bool
	{
		if (!list.isArray())
		{
			setError(error, listName + " must be an array");
			return false;
		}
		if (list.array.empty())
		{
			setError(error, listName + " must override at least one sprite");
			return false;
		}
		std::set<int> seenIds;
		for (size_t i = 0; i < list.array.size(); ++i)
		{
			const JsonValue& s = list.array[i];
			const std::string ctx = listName + "[" + std::to_string(i) + "]";
			if (!s.isObject())
			{
				setError(error, ctx + " must be an object");
				return false;
			}
			int id = -1;
			int width = 0;
			int height = 0;
			if (!legacyFormat)
			{
				for (const auto& entry : s.object)
				{
					if (entry.first != "id" && entry.first != "width" && entry.first != "height")
					{
						setError(error, ctx + " has unsupported field '" + entry.first + "' in manifest format 2");
						return false;
					}
				}
			}
			if (!getInt(s, "id", id, ctx, error) || id < 0 || static_cast<size_t>(id) >= cgFile.imageCount())
			{
				setError(error, ctx + ".id is out of range for " + assetRel);
				return false;
			}
			if (!seenIds.insert(id).second)
			{
				setError(error, "duplicate sprite id " + std::to_string(id) + " in " + listName);
				return false;
			}
			if (!getInt(s, "width", width, ctx, error) || !getInt(s, "height", height, ctx, error))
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

			if (legacyFormat)
			{
				std::string rel;
				std::string sha;
				uint64_t size = 0;
				if (!getString(s, "path", rel, true, ctx, error) || !isSafeRelPath(rel) ||
					!startsWith(rel, "sprites/") || !endsWith(rel, ".png"))
				{
					setError(error, ctx + ".path must be a safe relative sprites/*.png path");
					return false;
				}
				if (!getUInt(s, "size", size, ctx, error) || !getSha(s, "sha256", sha, ctx, error))
					return false;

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
			}
			idsOut.push_back(id);
		}
		std::sort(idsOut.begin(), idsOut.end());
		return true;
	};

	std::vector<int> primarySpriteIds;
	for (size_t ai = 0; ai < assets->array.size(); ++ai)
	{
		const JsonValue& asset = assets->array[ai];
		const std::string actx = "manifest.assets[" + std::to_string(ai) + "]";
		if (!asset.isObject())
		{
			setError(error, actx + " must be an object");
			return false;
		}
		std::string target;
		std::string assetRel;
		VisualTargetKind kind = VisualTargetKind::Invalid;
		if (!getString(asset, "target", target, true, actx, error))
			return false;
		kind = parseVisualTarget(target, out.characterId);
		if (kind == VisualTargetKind::Invalid)
		{
			setError(error, "asset target must be " + std::string(visualTargetDescription(out.characterId)) + " (got '" + target + "')");
			return false;
		}
		if (ai == 0 && kind != VisualTargetKind::Battle)
		{
			setError(error, actx + " must be the battle archive target data/" + out.characterId + "/" + out.characterId + ".cg");
			return false;
		}
		if (kind == VisualTargetKind::Battle && ai != 0)
		{
			setError(error, "battle archive must be the first manifest asset");
			return false;
		}
		if (legacyFormat && kind != VisualTargetKind::Battle)
		{
			setError(error, "manifest format 1 allows only the battle archive target");
			return false;
		}
		if (!seenTargets.insert(target).second)
		{
			setError(error, "duplicate asset target '" + target + "'");
			return false;
		}
		std::string expectedRel = "sprites/" + out.characterId + ".cg";
		if (kind == VisualTargetKind::Csel)
			expectedRel = "sprites/csel_" + out.characterId + ".cg";
		else if (kind == VisualTargetKind::Ava)
			expectedRel = "sprites/ava_" + out.characterId + ".cg";
		if (!getString(asset, "path", assetRel, true, actx, error) || assetRel != expectedRel)
		{
			setError(error, actx + ".path must be '" + expectedRel + "'");
			return false;
		}
		if (!legacyFormat)
		{
			for (const auto& entry : asset.object)
			{
				if (entry.first == "target" || entry.first == "path" || entry.first == "size" || entry.first == "sha256")
					continue;
				if (entry.first == "sprites" && kind != VisualTargetKind::Battle)
					continue;
				setError(error, actx + " has unsupported field '" + entry.first + "' in manifest format 2");
				return false;
			}
		}
		uint64_t assetSize = 0;
		std::string assetSha;
		if (!getUInt(asset, "size", assetSize, actx, error) ||
			!getSha(asset, "sha256", assetSha, actx, error))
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
		expectedFiles.insert(assetRel);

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

		VariantAssetValidation av;
		av.target = target;
		av.path = assetRel;
		av.sha256 = assetSha;
		av.size = assetSize;
		av.images = cgFile.imageCount();
		std::memcpy(av.embeddedPalette.bytes.data(), cgFile.embeddedPalette().data(), pal::kRowBytes);

		out.targetPaths.push_back(target);
		if (kind == VisualTargetKind::Battle)
		{
			out.sourceRel = assetRel;
			out.cgSha256 = assetSha;
			out.cgSize = assetSize;
			out.cgImages = cgFile.imageCount();
			out.embeddedPalette = av.embeddedPalette;

			const JsonValue* const sprites = manifest.find("sprites");
			if (sprites == nullptr)
			{
				setError(error, "manifest.sprites is required");
				return false;
			}
			if (!validateSpriteList(*sprites, cgFile, assetRel, "manifest.sprites", primarySpriteIds))
				return false;
		}
		else
		{
			const JsonValue* sprites = asset.find("sprites");
			if (sprites == nullptr)
			{
				setError(error, actx + ".sprites is required for optional derived archives");
				return false;
			}
			if (!validateSpriteList(*sprites, cgFile, assetRel, actx + ".sprites", av.spriteIds))
				return false;
		}
		out.assets.push_back(std::move(av));
	}
	out.spriteIds = std::move(primarySpriteIds);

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
		PaletteInfo info;
		if (!pal::parseFile(palBytes, row, &info, &detail))
		{
			setError(error, "palette.pal does not parse: " + detail);
			return false;
		}
		expectedFiles.insert(rel);
		out.hasPalette = true;
		out.paletteSha256 = sha;
		out.paletteRow = row;
		out.paletteInfo = info;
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
	const std::string packages = fs::join(fs::join(uni2ImRoot, "Packs"), "ModSprites");
	const std::string destination = fs::join(fs::join(packages, validation.characterFolder), validation.variantName);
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
	const std::string packages = fs::join(fs::join(uni2ImRoot, "Packs"), "ModSprites");
	if (!fs::exists(packages))
		return true;
	if (!fs::isDirectory(packages))
	{
		setError(error, "Packs/ModSprites path is not a directory: " + packages);
		return false;
	}
	std::vector<std::string> characterDirs;
	if (!fs::listSubdirectories(packages, characterDirs, error))
		return false;
	std::set<std::string> seenPackages;
	for (const std::string& characterDir : characterDirs)
	{
		const std::string characterPath = fs::join(packages, characterDir);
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
			seenPackages.insert(info.path);

			std::vector<PackageFileStamp> stamps;
			const bool fingerprinted = fingerprintPackage(candidate, stamps);
			PackageCacheEntry cached;
			bool cacheHit = false;
			if (fingerprinted)
			{
				std::lock_guard<std::mutex> lock(g_packageCacheLock);
				const auto found = g_packageCache.find(info.path);
				if (found != g_packageCache.end() && found->second.stamps == stamps)
				{
					cached = found->second;
					cacheHit = true;
				}
			}

			if (!cacheHit)
			{
				VariantValidation validation;
				const bool valid = validateVariantPackage(candidate, validation, &detail);
				PackageCacheEntry entry;
				entry.stamps = std::move(stamps);
				entry.valid = valid;
				entry.validation = validation;
				entry.problem = valid ? std::string() : detail;
				if (fingerprinted)
				{
					std::lock_guard<std::mutex> lock(g_packageCacheLock);
					if (g_packageCache.size() >= 1024)
						g_packageCache.clear();
					g_packageCache[info.path] = entry;
				}
				cached = std::move(entry);
			}

			info.validation = cached.validation;
			if (cached.valid)
			{
				info.valid = true;
				info.variantId = cached.validation.variantId;
				info.variantName = cached.validation.variantName;
				info.characterId = cached.validation.characterId;
				info.manifestFormat = cached.validation.manifestFormat;
			}
			else
			{
				info.valid = false;
				info.variantName = variationDir;
				info.problem = cached.problem.empty() ? std::string("invalid variation package") : cached.problem;
				info.manifestFormat = cached.validation.manifestFormat;
			}
			out.push_back(std::move(info));
		}
	}
	{
		// Drop entries for packages that disappeared from the tree so the
		// cache stays bounded to the currently installed variations.
		std::lock_guard<std::mutex> lock(g_packageCacheLock);
		for (auto it = g_packageCache.begin(); it != g_packageCache.end();)
		{
			if (seenPackages.count(it->first) == 0)
				it = g_packageCache.erase(it);
			else
				++it;
		}
	}
	return true;
}

} // namespace uni2
