#pragma once

#include "sprite/Project.h"

#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

struct VariantPackageOptions
{
	std::string outputRoot;   // package is written to <outputRoot>/<CharacterFolder>/<name>/
	std::string id;           // slug, e.g. "variant"
	std::string name;         // display and folder name, e.g. "Variant"
	std::string version = "1.0.0";
	std::string author;
	std::string description;
	std::string paletteOverride; // optional extra .pal path packaged instead of project palette
	bool overwrite = false;
};

struct VariantAssetResult
{
	std::string target;  // game-relative Mods/ path
	std::string path;    // package-relative sprites/*.cg path
	std::string sha256;
	uint64_t size = 0;
	uint64_t images = 0;
	std::vector<int> spriteIds;
};

struct VariantBuildResult
{
	std::string packageDir;
	std::string manifestPath;
	std::string cgPath;
	std::string characterId;
	std::string characterFolder;
	std::string variantId;
	std::string variantName;
	std::string cgSha256;
	uint64_t cgSize = 0;
	std::vector<int> spriteIds;
	size_t spriteCount = 0;
	int manifestFormat = 0;
	bool paletteIncluded = false;
	std::string palettePath;
	std::string paletteSha256;
	std::vector<std::string> files; // relative paths inside the package
	std::vector<VariantAssetResult> assets; // primary battle .cg first, optional csel/ava after
};

struct VariantAssetValidation
{
	std::string target; // game-relative Mods/ path
	std::string path;   // package-relative sprites/*.cg path
	std::string sha256;
	uint64_t size = 0;
	uint64_t images = 0;
	std::vector<int> spriteIds;
	PaletteRow embeddedPalette;
};

struct VariantValidation
{
	std::string packageDir;
	int manifestFormat = 0;
	std::string variantId;
	std::string variantName;
	std::string version;
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	std::vector<std::string> targetPaths;
	std::vector<int> spriteIds;
	std::string sourceRel; // primary asset path inside the package, e.g. sprites/chr000.cg
	std::string cgSha256;
	bool hasPalette = false;
	std::string paletteSha256;
	PaletteRow paletteRow;      // parsed package palette.pal row (when hasPalette)
	PaletteInfo paletteInfo;    // parsed package palette.pal metadata (when hasPalette)
	PaletteRow embeddedPalette; // first palette embedded in the primary .cg (fallback row)
	uint64_t cgSize = 0;
	uint64_t cgImages = 0;
	std::vector<VariantAssetValidation> assets; // primary battle .cg first, optional csel/ava after
};

// Builds a compiled Type B variation package with manifest format 2: full
// rebuilt visual archive plus optional derived csel/ava archives, optional
// palette.pal and manifest.json. Fails when the project has no sprite edits,
// when reconstruction validation fails, or when the target directory already
// exists (unless overwrite is requested). Edited source PNGs are validated
// during reconstruction but are not copied into the package.
bool buildVariantPackage(const Project& project, const VariantPackageOptions& options,
	VariantBuildResult& result, std::string* error = nullptr);

// Strict validation of a package directory: manifest schema (current format 2
// sprite metadata, plus legacy format 1 PNG round-trip checks), allowed target
// paths (battle `data/chrNNN/chrNNN.cg` plus optional `data/_csel/csel_chrNNN.cg`
// and `grpdat/Network/new/avater/ava_chrNNN.cg`), path traversal, sizes and
// hashes, archive parse, optional palette and absence of unexpected or
// gameplay files. Format 2 packages contain only manifest.json, the declared
// .cg assets and optional palette.pal; legacy format 1 allows only the battle
// .cg plus its declared PNGs.
bool validateVariantPackage(const std::string& packageDir, VariantValidation& out,
	std::string* error = nullptr);

// Copies a validated package to <uni2ImRoot>/Packs/ModSprites/<Character>/<Name>/.
// Existing destination is never modified unless overwrite is true (then the
// old variation directory is replaced only after the new package validated).
bool installVariantPackage(const std::string& packageDir, const std::string& uni2ImRoot,
	bool overwrite, std::string& installedPath, std::string* error = nullptr);

struct InstalledVariantInfo
{
	std::string path;
	std::string characterFolder;
	std::string variantId;
	std::string variantName;
	std::string characterId;
	int manifestFormat = 0;
	bool valid = false;
	std::string problem;
	// Validation result from the same scan, so callers that need palette/asset
	// metadata do not have to read, hash and parse the multi-megabyte .cg again.
	VariantValidation validation;
};

// Enumerates candidate Packs/ModSprites/<Character>/<Variation>/manifest.json
// packages under a UNI2-IM root. Entries that fail validation are returned
// with valid=false and a reason instead of being hidden.
bool listInstalledVariants(const std::string& uni2ImRoot, std::vector<InstalledVariantInfo>& out,
	std::string* error = nullptr);

bool isValidVariantSlug(const std::string& value);
bool isValidFolderName(const std::string& value);

} // namespace uni2
