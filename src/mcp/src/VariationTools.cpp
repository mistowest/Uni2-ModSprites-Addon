#include "McpInternal.h"

#include "sprite/Fs.h"
#include "sprite/Project.h"
#include "sprite/VariantPackage.h"

#include <algorithm>
#include <cctype>

namespace uni2 {
namespace mcp {

namespace {

JsonValue parseSchema(const char* text)
{
	JsonValue value;
	std::string error;
	if (!JsonValue::parse(text, value, &error))
		throw ToolFailure(std::string("internal schema parse error: ") + error);
	return value;
}

std::string slugify(const std::string& text)
{
	std::string out;
	for (char c : text)
	{
		const unsigned char u = static_cast<unsigned char>(c);
		if (std::isalnum(u))
			out.push_back(static_cast<char>(std::tolower(u)));
		else if (!out.empty() && out.back() != '-')
			out.push_back('-');
	}
	while (!out.empty() && out.back() == '-')
		out.pop_back();
	return out;
}

std::string uniqueBackupDirectory(const std::string& characterFolder, const std::string& variantName)
{
	const std::string base = makeBackupPath(characterFolder, variantName);
	if (!fs::exists(base))
		return base;
	for (int i = 2; i < 1000; ++i)
	{
		const std::string candidate = base + "-" + std::to_string(i);
		if (!fs::exists(candidate))
			return candidate;
	}
	throw ToolFailure("cannot allocate a unique backup directory under " + base);
}

std::string backupCurrent(const std::string& destination, const std::string& characterFolder,
	const std::string& variantName, const std::string& tool)
{
	const std::string backupDir = uniqueBackupDirectory(characterFolder, variantName);
	std::string error;
	const std::string parent = fs::parent(backupDir);
	if (!parent.empty() && !fs::createDirectories(parent, &error))
		throw ToolFailure(tool + ": cannot create backup parent directory: " + error);
	if (!fs::copyDirectory(destination, backupDir, &error))
		throw ToolFailure(tool + ": cannot back up existing destination '" + destination + "': " + error);
	return fs::absolute(backupDir);
}

JsonValue targetPathsJson(const std::vector<std::string>& paths)
{
	JsonValue array = jArr();
	for (const std::string& path : paths)
		push(array, jStr(path));
	return array;
}

JsonValue idsJson(const std::vector<int>& ids)
{
	JsonValue array = jArr();
	for (int id : ids)
		push(array, jInt(id));
	return array;
}

JsonValue assetsJson(const std::vector<VariantAssetValidation>& assets)
{
	JsonValue array = jArr();
	for (const VariantAssetValidation& a : assets)
	{
		JsonValue item = jObj();
		put(item, "target", jStr(a.target));
		put(item, "path", jStr(a.path));
		put(item, "size", jUInt(a.size));
		put(item, "sha256", jStr(a.sha256));
		put(item, "images", jUInt(a.images));
		put(item, "sprite_ids", idsJson(a.spriteIds));
		push(array, item);
	}
	return array;
}

ToolResult variationBuild(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string outputRoot = needString(args, "output_root");
	const std::string name = needString(args, "name");
	if (looksLikeGameDataPath(outputRoot))
		throw ToolFailure("variation_build: output_root must not be inside a game data/chrNNN path: " + outputRoot);
	if (fs::exists(outputRoot) && !fs::isDirectory(outputRoot))
		throw ToolFailure("variation_build: output_root exists and is not a directory: " + outputRoot);

	VariantPackageOptions options;
	options.outputRoot = outputRoot;
	options.name = name;
	options.id = optString(args, "id");
	if (options.id.empty())
		options.id = slugify(name);
	options.version = optString(args, "version", "1.0.0");
	options.author = optString(args, "author");
	options.description = optString(args, "description");
	options.paletteOverride = optString(args, "palette_override");
	options.overwrite = optBool(args, "overwrite", false);

	if (!isValidVariantSlug(options.id))
		throw ToolFailure("variation_build: id '" + options.id + "' is not a valid slug (use lowercase letters, digits and hyphens)");
	if (!isValidFolderName(options.name))
		throw ToolFailure("variation_build: name '" + options.name + "' is not a safe folder/variant name");
	if (!options.paletteOverride.empty() && !fs::exists(options.paletteOverride))
		throw ToolFailure("variation_build: palette_override does not exist: " + options.paletteOverride);

	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure("variation_build: " + error);
	if (!integrityCheck(project, &error))
		throw ToolFailure("variation_build: project integrity check failed: " + error);

	VariantBuildResult build;
	error.clear();
	if (!buildVariantPackage(project, options, build, &error))
		throw ToolFailure("variation_build: " + error);
	VariantValidation validation;
	error.clear();
	if (!validateVariantPackage(build.packageDir, validation, &error))
		throw ToolFailure("variation_build: generated package failed validation: " + error);

	JsonValue files = jArr();
	for (const std::string& file : build.files)
		push(files, jStr(file));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "package_dir", jStr(absoluteNormalized(build.packageDir)));
	put(out, "manifest_path", jStr(absoluteNormalized(build.manifestPath)));
	put(out, "cg_path", jStr(absoluteNormalized(build.cgPath)));
	put(out, "character_id", jStr(validation.characterId));
	put(out, "character_name", jStr(validation.characterName));
	put(out, "character_folder", jStr(validation.characterFolder));
	put(out, "variant_id", jStr(validation.variantId));
	put(out, "variant_name", jStr(validation.variantName));
	put(out, "version", jStr(validation.version));
	put(out, "cg_bytes", jUInt(validation.cgSize));
	put(out, "cg_sha256", jStr(validation.cgSha256));
	put(out, "cg_images", jUInt(validation.cgImages));
	put(out, "manifest_format", jInt(validation.manifestFormat));
	put(out, "sprite_ids", idsJson(validation.spriteIds));
	put(out, "sprite_count", jUInt(build.spriteCount));
	put(out, "palette_included", jBool(validation.hasPalette));
	put(out, "palette_sha256", jStr(validation.paletteSha256));
	put(out, "target_paths", targetPathsJson(validation.targetPaths));
	put(out, "assets", assetsJson(validation.assets));
	put(out, "files", files);
	put(out, "overwrote_existing", jBool(options.overwrite));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Type B package written outside the game; install into UNI2-IM with variation_install (explicit confirm required)."));
	ToolResult result;
	result.structured = out;
	result.text = "built variation package '" + validation.variantName + "' at " + absoluteNormalized(build.packageDir);
	return result;
}

ToolResult variationValidate(const JsonValue& args, ToolContext&)
{
	const std::string packageDir = needString(args, "package_dir");
	if (!fs::isDirectory(packageDir))
		throw ToolFailure("variation_validate: package_dir is not a directory: " + packageDir);
	VariantValidation validation;
	std::string error;
	if (!validateVariantPackage(packageDir, validation, &error))
		throw ToolFailure("variation_validate: " + error);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "package_dir", jStr(absoluteNormalized(packageDir)));
	put(out, "valid", jBool(true));
	put(out, "character_id", jStr(validation.characterId));
	put(out, "character_name", jStr(validation.characterName));
	put(out, "character_folder", jStr(validation.characterFolder));
	put(out, "variant_id", jStr(validation.variantId));
	put(out, "variant_name", jStr(validation.variantName));
	put(out, "version", jStr(validation.version));
	put(out, "target_paths", targetPathsJson(validation.targetPaths));
	put(out, "assets", assetsJson(validation.assets));
	put(out, "manifest_format", jInt(validation.manifestFormat));
	put(out, "sprite_ids", idsJson(validation.spriteIds));
	put(out, "sprite_count", jUInt(validation.spriteIds.size()));
	put(out, "cg_bytes", jUInt(validation.cgSize));
	put(out, "cg_sha256", jStr(validation.cgSha256));
	put(out, "cg_images", jUInt(validation.cgImages));
	put(out, "palette_included", jBool(validation.hasPalette));
	put(out, "palette_sha256", jStr(validation.paletteSha256));
	put(out, "writes_performed", jBool(false));
	ToolResult result;
	result.structured = out;
	result.text = "package valid: " + validation.variantName + " (" + validation.characterId + ")";
	return result;
}

ToolResult variationList(const JsonValue& args, ToolContext&)
{
	const std::string root = needString(args, "uni2_im_root");
	if (!fs::isDirectory(root))
		throw ToolFailure("variation_list: uni2_im_root is not a directory: " + root);
	const bool includeBackups = optBool(args, "include_backups", true);
	const int64_t rawMax = optInt(args, "max_backups", 20);
	const size_t maxBackups = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(100, rawMax)));

	std::vector<InstalledVariantInfo> installed;
	std::string error;
	if (!listInstalledVariants(root, installed, &error))
		throw ToolFailure("variation_list: " + error);
	JsonValue installedJson = jArr();
	size_t validCount = 0;
	for (const InstalledVariantInfo& info : installed)
	{
		if (info.valid)
			++validCount;
		JsonValue item = jObj();
		put(item, "path", jStr(absoluteNormalized(info.path)));
		put(item, "character_folder", jStr(info.characterFolder));
		put(item, "character_id", jStr(info.characterId));
		put(item, "variant_id", jStr(info.variantId));
		put(item, "variant_name", jStr(info.variantName));
		put(item, "valid", jBool(info.valid));
		put(item, "problem", jStr(info.problem));
		push(installedJson, item);
	}

	JsonValue backupsJson = jArr();
	const std::string backupsRoot = fs::join(stateDirectory(), "backups");
	size_t totalBackups = 0;
	if (includeBackups && fs::isDirectory(backupsRoot))
	{
		std::vector<std::string> stamps;
		std::string detail;
		if (fs::listSubdirectories(backupsRoot, stamps, &detail))
		{
			std::sort(stamps.begin(), stamps.end(), std::greater<std::string>());
			for (const std::string& stamp : stamps)
			{
				const std::string stampPath = fs::join(backupsRoot, stamp);
				std::vector<std::string> charDirs;
				if (!fs::listSubdirectories(stampPath, charDirs, &detail))
					continue;
				for (const std::string& charDir : charDirs)
				{
					const std::string charPath = fs::join(stampPath, charDir);
					std::vector<std::string> variantDirs;
					if (!fs::listSubdirectories(charPath, variantDirs, &detail))
						continue;
					for (const std::string& variantDir : variantDirs)
					{
						const std::string candidate = fs::join(charPath, variantDir);
						if (!fs::exists(fs::join(candidate, "manifest.json")))
							continue;
						++totalBackups;
						if (backupsJson.array.size() >= maxBackups)
							continue;
						VariantValidation validation;
						const bool valid = validateVariantPackage(candidate, validation, &detail);
						JsonValue item = jObj();
						put(item, "path", jStr(absoluteNormalized(candidate)));
						put(item, "timestamp", jStr(stamp));
						put(item, "character_folder", jStr(valid ? validation.characterFolder : charDir));
						put(item, "variant_name", jStr(valid ? validation.variantName : variantDir));
						put(item, "variant_id", jStr(valid ? validation.variantId : std::string()));
						put(item, "valid", jBool(valid));
						put(item, "problem", jStr(valid ? std::string() : detail));
						push(backupsJson, item);
					}
				}
			}
		}
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "uni2_im_root", jStr(absoluteNormalized(root)));
	put(out, "installed_count", jUInt(installed.size()));
	put(out, "valid_installed_count", jUInt(validCount));
	put(out, "installed", installedJson);
	put(out, "backups_root", jStr(absoluteNormalized(backupsRoot)));
	put(out, "backups_count", jUInt(totalBackups));
	put(out, "backups", backupsJson);
	put(out, "backups_truncated", jBool(totalBackups > backupsJson.array.size()));
	put(out, "writes_performed", jBool(false));
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(installed.size()) + " installed variation(s), " + std::to_string(validCount) + " valid";
	return result;
}

ToolResult variationInstall(const JsonValue& args, ToolContext&)
{
	const std::string packageDir = needString(args, "package_dir");
	const std::string root = needString(args, "uni2_im_root");
	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirm = optBool(args, "confirm", false);
	if (!confirm)
		throw ToolFailure("variation_install requires explicit confirm=true; no files were written. Installation copies the "
			"package into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/ and never touches game data/chrNNN files.");
	if (!fs::isDirectory(root))
		throw ToolFailure("variation_install: uni2_im_root is not a directory: " + root);
	if (!fs::isDirectory(packageDir))
		throw ToolFailure("variation_install: package_dir is not a directory: " + packageDir);

	VariantValidation validation;
	std::string error;
	if (!validateVariantPackage(packageDir, validation, &error))
		throw ToolFailure("variation_install: package validation failed: " + error);

	const std::string destination = fs::join(fs::join(fs::join(fs::join(root, "Packs"), "ModSprites"),
		validation.characterFolder), validation.variantName);
	const bool samePath = fs::absolute(destination) == fs::absolute(packageDir);
	if (!samePath && fs::exists(destination) && !overwrite)
		throw ToolFailure("variation_install: a variation named '" + validation.variantName + "' is already installed at " +
			destination + "; pass overwrite=true (and confirm=true) to replace it (a backup is created first)");

	std::string backupDir;
	if (!samePath && fs::exists(destination))
		backupDir = backupCurrent(destination, validation.characterFolder, validation.variantName, "variation_install");

	std::string installedPath;
	if (!installVariantPackage(packageDir, root, overwrite || !backupDir.empty(), installedPath, &error))
	{
		std::string restoreNote;
		if (!backupDir.empty())
		{
			std::string restored;
			std::string detail;
			if (installVariantPackage(backupDir, root, true, restored, &detail))
				restoreNote = "; previous installation was restored from backup " + backupDir;
			else
				restoreNote = "; WARNING: could not restore backup " + backupDir + ": " + detail;
		}
		throw ToolFailure("variation_install: " + error + restoreNote);
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "package_dir", jStr(absoluteNormalized(packageDir)));
	put(out, "uni2_im_root", jStr(absoluteNormalized(root)));
	put(out, "installed_path", jStr(absoluteNormalized(installedPath)));
	put(out, "replaced_existing", jBool(!backupDir.empty()));
	put(out, "backup_path", jStr(backupDir));
	put(out, "character_id", jStr(validation.characterId));
	put(out, "character_name", jStr(validation.characterName));
	put(out, "character_folder", jStr(validation.characterFolder));
	put(out, "variant_id", jStr(validation.variantId));
	put(out, "variant_name", jStr(validation.variantName));
	put(out, "version", jStr(validation.version));
	put(out, "cg_sha256", jStr(validation.cgSha256));
	put(out, "cg_bytes", jUInt(validation.cgSize));
	put(out, "manifest_format", jInt(validation.manifestFormat));
	put(out, "sprite_count", jUInt(validation.spriteIds.size()));
	put(out, "palette_included", jBool(validation.hasPalette));
	put(out, "target_paths", targetPathsJson(validation.targetPaths));
	put(out, "game_data_modified", jBool(false));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Installed under UNI2-IM Packs/ModSprites only. The native add-on generates the selectable "
		"<Variation>.pal palette under UNI2-IM/Palettes/<Character>/ and bridges the local in-game palette choice "
		"to the matching .cg; reload/refresh after installing."));
	ToolResult result;
	result.structured = out;
	result.text = "installed '" + validation.variantName + "' into " + absoluteNormalized(installedPath) +
		(backupDir.empty() ? std::string() : " (previous backed up to " + backupDir + ")");
	return result;
}

ToolResult variationRestoreBackup(const JsonValue& args, ToolContext&)
{
	const std::string backupDir = needString(args, "backup_dir");
	const std::string root = needString(args, "uni2_im_root");
	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirm = optBool(args, "confirm", false);
	if (!confirm)
		throw ToolFailure("variation_restore_backup requires explicit confirm=true; no files were written.");
	if (!fs::isDirectory(root))
		throw ToolFailure("variation_restore_backup: uni2_im_root is not a directory: " + root);
	if (!fs::isDirectory(backupDir))
		throw ToolFailure("variation_restore_backup: backup_dir is not a directory: " + backupDir);

	VariantValidation validation;
	std::string error;
	if (!validateVariantPackage(backupDir, validation, &error))
		throw ToolFailure("variation_restore_backup: backup is not a valid variation package: " + error);
	const std::string destination = fs::join(fs::join(fs::join(fs::join(root, "Packs"), "ModSprites"),
		validation.characterFolder), validation.variantName);
	if (fs::exists(destination) && !overwrite)
		throw ToolFailure("variation_restore_backup: destination already exists at " + destination +
			"; pass overwrite=true (and confirm=true) to replace it (a backup of the current variation is created first)");

	std::string backupOfReplaced;
	if (fs::exists(destination))
		backupOfReplaced = backupCurrent(destination, validation.characterFolder, validation.variantName, "variation_restore_backup");
	std::string restoredPath;
	if (!installVariantPackage(backupDir, root, true, restoredPath, &error))
	{
		std::string restoreNote;
		if (!backupOfReplaced.empty())
		{
			std::string restored;
			std::string detail;
			if (installVariantPackage(backupOfReplaced, root, true, restored, &detail))
				restoreNote = "; current installation was preserved at " + backupOfReplaced;
			else
				restoreNote = "; WARNING: could not reinstall current variation from " + backupOfReplaced + ": " + detail;
		}
		throw ToolFailure("variation_restore_backup: " + error + restoreNote);
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "backup_dir", jStr(absoluteNormalized(backupDir)));
	put(out, "uni2_im_root", jStr(absoluteNormalized(root)));
	put(out, "restored_path", jStr(absoluteNormalized(restoredPath)));
	put(out, "replaced_existing", jBool(!backupOfReplaced.empty()));
	put(out, "backup_of_replaced", jStr(backupOfReplaced));
	put(out, "character_id", jStr(validation.characterId));
	put(out, "character_folder", jStr(validation.characterFolder));
	put(out, "variant_id", jStr(validation.variantId));
	put(out, "variant_name", jStr(validation.variantName));
	put(out, "version", jStr(validation.version));
	put(out, "cg_sha256", jStr(validation.cgSha256));
	put(out, "manifest_format", jInt(validation.manifestFormat));
	put(out, "sprite_count", jUInt(validation.spriteIds.size()));
	put(out, "palette_included", jBool(validation.hasPalette));
	put(out, "game_data_modified", jBool(false));
	put(out, "writes_performed", jBool(true));
	ToolResult result;
	result.structured = out;
	result.text = "restored backup '" + validation.variantName + "' into " + absoluteNormalized(restoredPath);
	return result;
}

} // namespace

void registerVariationTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "variation_build";
		tool.title = "Build Type B variation package";
		tool.domain = "variations";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Creates <output_root>/<CharacterFolder>/<Name>/{manifest.json,sprites/chrNNN.cg,sprites/csel_chrNNN.cg?,sprites/ava_chrNNN.cg?,palette.pal?} outside the game (manifest format 2)";
		tool.description =
			"Build and validate a compiled Type B sprite variation package from a project with saved edits: "
			"rebuilt full .cg archive, optional palette and manifest format 2 with sprite metadata, hashes and "
			"safety flags. When the project has optional original csel/ava templates, battle edits matched by "
			"image name also derive data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg. "
			"Never target game data files directly; refuses existing package folders unless overwrite=true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "output_root": {"type": "string", "minLength": 1, "description": "Root folder that receives <CharacterFolder>/<Name>/ (not inside game data/chrNNN)"},
    "name": {"type": "string", "minLength": 1, "description": "Display name and package folder name, e.g. 'Variant'"},
    "id": {"type": "string", "description": "Optional slug (default derived from name)"},
    "version": {"type": "string", "description": "Semantic-ish version string (default 1.0.0)"},
    "author": {"type": "string"},
    "description": {"type": "string"},
    "palette_override": {"type": "string", "description": "Optional UNI2-IM .pal path packaged instead of the project palette"},
    "overwrite": {"type": "boolean", "description": "Replace an existing package directory (default false)"}
  },
  "required": ["project_dir", "output_root", "name"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "package_dir": {"type": "string"}, "manifest_path": {"type": "string"},
    "cg_path": {"type": "string"}, "character_id": {"type": "string"}, "character_name": {"type": "string"},
    "character_folder": {"type": "string"}, "variant_id": {"type": "string"}, "variant_name": {"type": "string"},
    "version": {"type": "string"}, "cg_bytes": {"type": "integer"}, "cg_sha256": {"type": "string"},
    "cg_images": {"type": "integer"}, "manifest_format": {"type": "integer"},
    "sprite_ids": {"type": "array", "items": {"type": "integer"}}, "sprite_count": {"type": "integer"},
    "palette_included": {"type": "boolean"},
    "palette_sha256": {"type": "string"}, "target_paths": {"type": "array", "items": {"type": "string"}},
    "assets": {"type": "array", "items": {"type": "object"}},
    "files": {"type": "array", "items": {"type": "string"}}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "package_dir", "manifest_path", "cg_path", "character_id", "character_folder", "variant_id", "variant_name", "version", "cg_bytes", "cg_sha256", "manifest_format", "sprite_ids", "sprite_count", "palette_included", "target_paths", "assets", "files", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = variationBuild;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "variation_validate";
		tool.title = "Validate variation package";
		tool.domain = "variations";
		tool.description =
			"Strictly validate a Type B variation package directory: manifest schema (format 2 with up to three "
			"assets, battle data/chrNNN/chrNNN.cg plus optional data/_csel/csel_chrNNN.cg and "
			"grpdat/Network/new/avater/ava_chrNNN.cg; plus legacy format 1 PNG round-trip), allowed target paths, "
			"safe relative paths, sizes/hashes, archive parse, sprite metadata against .cg bounds, palette and "
			"absence of unexpected/PNG/gameplay files. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "package_dir": {"type": "string", "minLength": 1}
  },
  "required": ["package_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "package_dir": {"type": "string"}, "valid": {"type": "boolean"},
    "character_id": {"type": "string"}, "character_name": {"type": "string"}, "character_folder": {"type": "string"},
    "variant_id": {"type": "string"}, "variant_name": {"type": "string"}, "version": {"type": "string"},
    "target_paths": {"type": "array", "items": {"type": "string"}},
    "assets": {"type": "array", "items": {"type": "object"}},
    "manifest_format": {"type": "integer"}, "sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "sprite_count": {"type": "integer"},
    "cg_bytes": {"type": "integer"}, "cg_sha256": {"type": "string"}, "cg_images": {"type": "integer"},
    "palette_included": {"type": "boolean"}, "palette_sha256": {"type": "string"},
    "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "package_dir", "valid", "character_id", "character_folder", "variant_id", "variant_name", "version", "target_paths", "assets", "manifest_format", "sprite_ids", "sprite_count", "cg_sha256", "palette_included", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = variationValidate;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "variation_list";
		tool.title = "List installed variations and backups";
		tool.domain = "variations";
		tool.description =
			"Enumerate installed variations under <uni2_im_root>/Packs/ModSprites/<Character>/<Variation>/manifest.json with "
			"validation status, and optionally recent overwrite backups stored in the MCP state directory. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "uni2_im_root": {"type": "string", "minLength": 1, "description": "UNI2-IM installation root (contains Packs/ModSprites/)"},
    "include_backups": {"type": "boolean", "description": "Include backup packages created before overwrites (default true)"},
    "max_backups": {"type": "integer", "minimum": 0, "maximum": 100, "description": "Maximum backup entries to list (default 20)"}
  },
  "required": ["uni2_im_root"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "uni2_im_root": {"type": "string"}, "installed_count": {"type": "integer"},
    "valid_installed_count": {"type": "integer"}, "installed": {"type": "array", "items": {"type": "object"}},
    "backups_root": {"type": "string"}, "backups_count": {"type": "integer"},
    "backups": {"type": "array", "items": {"type": "object"}}, "backups_truncated": {"type": "boolean"},
    "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "uni2_im_root", "installed_count", "valid_installed_count", "installed", "backups_root", "backups_count", "backups", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = variationList;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "variation_install";
		tool.title = "Install variation into UNI2-IM";
		tool.domain = "variations";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.destructive = true;
		tool.writes = "Copies a validated package into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first; never writes game data/chrNNN files";
		tool.description =
			"Install a validated multi-file variation package into a UNI2-IM installation's Packs/ModSprites folder. "
			"Requires explicit confirm=true. If a variation with the same folder already exists, overwrite=true "
			"is required and the existing folder is backed up first so variation_restore_backup can recover it. "
			"Never modifies original game files under data/chrNNN.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "package_dir": {"type": "string", "minLength": 1},
    "uni2_im_root": {"type": "string", "minLength": 1, "description": "UNI2-IM installation root (contains Packs/ModSprites/)"},
    "overwrite": {"type": "boolean", "description": "Replace an existing variation folder after backing it up (default false)"},
    "confirm": {"type": "boolean", "description": "Must be true: explicit authorization to install into UNI2-IM"}
  },
  "required": ["package_dir", "uni2_im_root", "confirm"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "package_dir": {"type": "string"}, "uni2_im_root": {"type": "string"},
    "installed_path": {"type": "string"}, "replaced_existing": {"type": "boolean"},
    "backup_path": {"type": "string"}, "character_id": {"type": "string"}, "character_name": {"type": "string"},
    "character_folder": {"type": "string"}, "variant_id": {"type": "string"}, "variant_name": {"type": "string"},
    "version": {"type": "string"}, "cg_sha256": {"type": "string"}, "cg_bytes": {"type": "integer"},
    "manifest_format": {"type": "integer"}, "sprite_count": {"type": "integer"},
    "palette_included": {"type": "boolean"}, "target_paths": {"type": "array", "items": {"type": "string"}},
    "game_data_modified": {"type": "boolean"}, "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "installed_path", "replaced_existing", "backup_path", "character_id", "character_folder", "variant_id", "variant_name", "game_data_modified", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = variationInstall;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "variation_restore_backup";
		tool.title = "Restore variation backup";
		tool.domain = "variations";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.destructive = true;
		tool.writes = "Copies a validated backup package back into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first";
		tool.description =
			"Restore a previously backed-up variation package (for example backup_path returned by "
			"variation_install) back into UNI2-IM Packs/ModSprites. Requires explicit confirm=true; if the destination "
			"already exists, overwrite=true is required and the current variation is backed up first. "
			"Never modifies game data/chrNNN.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "backup_dir": {"type": "string", "minLength": 1, "description": "Backup package directory to restore"},
    "uni2_im_root": {"type": "string", "minLength": 1},
    "overwrite": {"type": "boolean", "description": "Replace an existing variation folder after backing it up (default false)"},
    "confirm": {"type": "boolean", "description": "Must be true: explicit authorization to modify UNI2-IM Packs/ModSprites"}
  },
  "required": ["backup_dir", "uni2_im_root", "confirm"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "backup_dir": {"type": "string"}, "uni2_im_root": {"type": "string"},
    "restored_path": {"type": "string"}, "replaced_existing": {"type": "boolean"},
    "backup_of_replaced": {"type": "string"}, "character_id": {"type": "string"},
    "character_folder": {"type": "string"}, "variant_id": {"type": "string"}, "variant_name": {"type": "string"},
    "version": {"type": "string"}, "cg_sha256": {"type": "string"},
    "manifest_format": {"type": "integer"}, "sprite_count": {"type": "integer"},
    "palette_included": {"type": "boolean"},
    "game_data_modified": {"type": "boolean"}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "restored_path", "replaced_existing", "character_id", "character_folder", "variant_id", "variant_name", "game_data_modified", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = variationRestoreBackup;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
