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
	size_t pngCount = 0;
	bool paletteIncluded = false;
	std::string palettePath;
	std::string paletteSha256;
	std::vector<std::string> files; // relative paths inside the package
};

struct VariantValidation
{
	std::string packageDir;
	std::string variantId;
	std::string variantName;
	std::string version;
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	std::vector<std::string> targetPaths;
	std::vector<int> spriteIds;
	std::string cgSha256;
	bool hasPalette = false;
	std::string paletteSha256;
	uint64_t cgSize = 0;
	uint64_t cgImages = 0;
};

// Builds a Type B variation package: full rebuilt visual archive(s) plus
// optional palette.pal and manifest.json. Fails when the project has no
// sprite edits, when reconstruction validation fails, or when the target
// directory already exists (unless overwrite is requested).
bool buildVariantPackage(const Project& project, const VariantPackageOptions& options,
	VariantBuildResult& result, std::string* error = nullptr);

// Strict validation of a package directory: manifest schema, allowed target
// path (`data/<character>/<character>.cg` only), path traversal, sizes and
// hashes, archive parse, sprite PNG/index round-trip, optional palette and
// absence of unexpected or gameplay files.
bool validateVariantPackage(const std::string& packageDir, VariantValidation& out,
	std::string* error = nullptr);

// Copies a validated package to <uni2ImRoot>/Palettes/<Character>/<Name>/.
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
	bool valid = false;
	std::string problem;
};

// Enumerates candidate Palettes/<Character>/<Variation>/manifest.json
// packages under a UNI2-IM root. Entries that fail validation are returned
// with valid=false and a reason instead of being hidden.
bool listInstalledVariants(const std::string& uni2ImRoot, std::vector<InstalledVariantInfo>& out,
	std::string* error = nullptr);

bool isValidVariantSlug(const std::string& value);
bool isValidFolderName(const std::string& value);

} // namespace uni2
