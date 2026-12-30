#include "McpInternal.h"

#include "sprite/Bundle.h"
#include "sprite/Diagnostics.h"
#include "sprite/Fs.h"
#include "sprite/GameImport.h"
#include "sprite/Project.h"

#include <algorithm>
#include <set>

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

Project loadChecked(const std::string& dir, const std::string& tool)
{
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure(tool + ": " + error);
	return project;
}

bool directoryIsEmpty(const std::string& path)
{
	if (!fs::isDirectory(path))
		return false;
	std::vector<std::string> files;
	std::vector<std::string> dirs;
	std::string detail;
	if (!fs::listDirectory(path, files, &detail) || !fs::listSubdirectories(path, dirs, &detail))
		return false;
	return files.empty() && dirs.empty();
}

JsonValue candidateJson(const GameCharacterCandidate& candidate, bool includeHash)
{
	JsonValue out = jObj();
	put(out, "source", jStr(candidate.source));
	put(out, "directory", jStr(candidate.directory));
	put(out, "relative_directory", jStr(candidate.relativeDirectory));
	put(out, "has_cg", jBool(candidate.hasCg));
	put(out, "has_pal", jBool(candidate.hasPal));
	put(out, "has_pat", jBool(candidate.hasPat));
	put(out, "has_ha6", jBool(candidate.hasHa6));
	put(out, "cg_size", jUInt(candidate.cgSize));
	put(out, "pal_size", jUInt(candidate.palSize));
	put(out, "pat_size", jUInt(candidate.patSize));
	put(out, "ha6_size", jUInt(candidate.ha6Size));
	if (includeHash)
		put(out, "cg_sha256", jStr(candidate.cgSha256));
	return out;
}

JsonValue manifestJson(const BundleManifest& manifest)
{
	JsonValue out = jObj();
	put(out, "format", jInt(manifest.format));
	put(out, "kind", jStr(manifest.kind));
	put(out, "generator", jStr(manifest.generator));
	put(out, "character_id", jStr(manifest.characterId));
	put(out, "character_name", jStr(manifest.characterName));
	put(out, "character_folder", jStr(manifest.characterFolder));
	put(out, "project_name", jStr(manifest.projectName));
	put(out, "source_cg_sha256", jStr(manifest.sourceCgSha256));
	put(out, "custom_palette", jBool(manifest.customPalette));
	put(out, "palette_name", jStr(manifest.paletteName));
	put(out, "palette_file", jStr(manifest.paletteFile));
	JsonValue sprites = jArr();
	for (const BundleManifestEntry& entry : manifest.sprites)
	{
		JsonValue item = jObj();
		put(item, "id", jInt(entry.id));
		put(item, "name", jStr(entry.name));
		put(item, "width", jInt(entry.width));
		put(item, "height", jInt(entry.height));
		put(item, "modified", jBool(entry.modified));
		put(item, "file", jStr(entry.file));
		put(item, "size", jUInt(entry.size));
		put(item, "sha256", jStr(entry.sha256));
		push(sprites, item);
	}
	put(out, "sprites", sprites);
	return out;
}

JsonValue bundleIssueJson(const BundleIssue& issue)
{
	JsonValue out = jObj();
	put(out, "code", jStr(issue.code));
	put(out, "severity", jStr(issue.severity));
	put(out, "scope", jStr(issue.scope));
	put(out, "sprite_id", jInt(issue.spriteId));
	put(out, "file", jStr(issue.file));
	put(out, "message", jStr(issue.message));
	return out;
}

JsonValue bundleIssuesJson(const std::vector<BundleIssue>& issues)
{
	JsonValue out = jArr();
	for (const BundleIssue& issue : issues)
		push(out, bundleIssueJson(issue));
	return out;
}

JsonValue bundleSpriteValidationJson(const BundleSpriteValidation& sprite)
{
	JsonValue out = jObj();
	put(out, "id", jInt(sprite.id));
	put(out, "name", jStr(sprite.name));
	put(out, "file", jStr(sprite.file));
	put(out, "present", jBool(sprite.present));
	put(out, "project_sprite_found", jBool(sprite.projectSpriteFound));
	put(out, "manifest_width", jInt(sprite.manifestWidth));
	put(out, "manifest_height", jInt(sprite.manifestHeight));
	put(out, "actual_width", jInt(sprite.actualWidth));
	put(out, "actual_height", jInt(sprite.actualHeight));
	put(out, "project_width", jInt(sprite.projectWidth));
	put(out, "project_height", jInt(sprite.projectHeight));
	put(out, "color_type", jInt(sprite.colorType));
	put(out, "bit_depth", jInt(sprite.bitDepth));
	put(out, "indexed", jBool(sprite.indexed));
	put(out, "mapped_from_rgba", jBool(sprite.mappedFromRgba));
	put(out, "size_matches", jBool(sprite.sizeMatches));
	put(out, "hash_matches", jBool(sprite.hashMatches));
	put(out, "pixel_count", jUInt(sprite.pixelCount));
	put(out, "changed_pixels", jUInt(sprite.changedPixels));
	put(out, "outside_span_nonzero", jUInt(sprite.outsideSpanNonZero));
	put(out, "semi_transparent_pixels", jUInt(sprite.semiTransparentPixels));
	put(out, "unmatched_colors", jUInt(sprite.unmatchedColors));
	put(out, "unmatched_pixels", jUInt(sprite.unmatchedPixels));
	put(out, "ambiguous_colors", jUInt(sprite.ambiguousColors));
	put(out, "ambiguous_pixels", jUInt(sprite.ambiguousPixels));
	put(out, "representable", jBool(sprite.representable));
	put(out, "valid", jBool(sprite.valid));
	put(out, "issues", bundleIssuesJson(sprite.issues));
	return out;
}

ToolResult bundleExport(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string outputPath = needString(args, "output_path");
	const Project project = loadChecked(dir, "bundle_export");
	forbidGameOrOriginalWrite(outputPath, project.root, "bundle_export");

	BundleExportOptions options;
	options.outputPath = outputPath;
	options.format = optString(args, "format");
	options.onlyModified = optBool(args, "only_modified", false);
	options.includePalette = optBool(args, "include_palette", true);
	if (const JsonValue* const ids = args.find("sprite_ids"); ids != nullptr && !ids->isNull())
	{
		if (!ids->isArray())
			throw ToolFailure("bundle_export: sprite_ids must be an array of integers");
		for (const JsonValue& idValue : ids->array)
		{
			if (!idValue.isNumber() || idValue.number != static_cast<double>(static_cast<int64_t>(idValue.number)))
				throw ToolFailure("bundle_export: sprite_ids must contain integers only");
			const int64_t id = static_cast<int64_t>(idValue.number);
			if (id < 0 || id > 1000000)
				throw ToolFailure("bundle_export: sprite id out of range: " + std::to_string(id));
			options.ids.push_back(static_cast<int>(id));
		}
	}

	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirmOverwrite = optBool(args, "confirm_overwrite", false);
	const bool existed = fs::exists(outputPath);
	const bool existingEmptyDir = existed && directoryIsEmpty(outputPath);
	const bool existingNonEmpty = existed && !existingEmptyDir;
	if (existingNonEmpty && !(overwrite && confirmOverwrite))
	{
		throw ToolFailure("bundle_export: output_path already exists (" + absoluteNormalized(outputPath) +
			"); pass overwrite=true and confirm_overwrite=true to replace it");
	}
	options.overwrite = overwrite && confirmOverwrite;

	BundleExportResult result;
	std::string error;
	if (!exportBundle(project, options, result, &error))
		throw ToolFailure("bundle_export: " + error);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "path", jStr(absoluteNormalized(result.path)));
	put(out, "format", jStr(result.format));
	put(out, "manifest_sha256", jStr(result.manifestSha256));
	put(out, "sprite_count", jUInt(result.spriteCount));
	put(out, "modified_count", jUInt(result.modifiedCount));
	put(out, "png_entries", jUInt(result.pngEntries));
	put(out, "archive_bytes", jUInt(result.archiveBytes));
	put(out, "palette_included", jBool(result.paletteIncluded));
	JsonValue ids = jArr();
	for (int id : result.spriteIds)
		push(ids, jInt(id));
	put(out, "sprite_ids", ids);
	put(out, "overwrote_existing", jBool(options.overwrite && existed));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Bundle contains indexed PNGs plus manifest.json; open the PNGs in any editor and re-import the modified bundle with bundle_import."));
	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = "exported " + std::to_string(result.spriteCount) + " sprites to " + result.format +
		" bundle " + absoluteNormalized(result.path);
	return toolResult;
}

ToolResult bundleImport(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string bundlePath = needString(args, "bundle_path");
	Project project = loadChecked(dir, "bundle_import");
	std::set<int> existingEdits;
	for (int id : modifiedSpriteIds(project))
		existingEdits.insert(id);

	BundleImportOptions options;
	options.bundlePath = bundlePath;
	options.format = optString(args, "format");
	options.acceptRgba = optBool(args, "accept_rgba", false);
	options.dryRun = optBool(args, "dry_run", false);
	const bool allowOverwrite = optBool(args, "allow_overwrite", false);
	const bool confirmOverwrite = optBool(args, "confirm_overwrite", false);
	options.overwriteExistingEdits = allowOverwrite && confirmOverwrite;

	BundleImportResult result;
	std::string error;
	if (!importBundle(project, options, result, &error))
		throw ToolFailure("bundle_import: " + error);

	size_t existingTouched = 0;
	for (int id : result.editedIds)
		if (existingEdits.count(id) != 0)
			++existingTouched;
	for (int id : result.revertedIds)
		if (existingEdits.count(id) != 0)
			++existingTouched;
	const bool writes = !result.dryRun && (result.edited + result.reverted > 0 || result.paletteApplied);
	JsonValue editedIds = jArr();
	for (int id : result.editedIds)
		push(editedIds, jInt(id));
	JsonValue revertedIds = jArr();
	for (int id : result.revertedIds)
		push(revertedIds, jInt(id));
	JsonValue unchangedIds = jArr();
	for (int id : result.unchangedIds)
		push(unchangedIds, jInt(id));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "bundle_path", jStr(bundlePath));
	put(out, "format", jStr(result.format));
	put(out, "character_id", jStr(result.characterId));
	put(out, "entries", jUInt(result.entries));
	put(out, "edited", jUInt(result.edited));
	put(out, "reverted", jUInt(result.reverted));
	put(out, "unchanged", jUInt(result.unchanged));
	put(out, "changed_pixels", jUInt(result.changedPixels));
	put(out, "dry_run", jBool(result.dryRun));
	put(out, "palette_present", jBool(result.palettePresent));
	put(out, "palette_applied", jBool(result.paletteApplied));
	put(out, "edited_ids", editedIds);
	put(out, "reverted_ids", revertedIds);
	put(out, "unchanged_ids", unchangedIds);
	put(out, "existing_edits_touched", jUInt(existingTouched));
	put(out, "overwrote_existing_edits", jBool(options.overwriteExistingEdits && existingTouched > 0 && writes));
	put(out, "writes_performed", jBool(writes));
	put(out, "note", jStr("Only the project's edits/ sprites and, when captured or declared, palette/palette.pal are written; original/ stays untouched."));
	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = std::string(result.dryRun ? "dry run: " : "imported ") +
		std::to_string(result.edited) + " edited, " + std::to_string(result.reverted) + " reverted, " +
		std::to_string(result.unchanged) + " unchanged sprites";
	return toolResult;
}

ToolResult bundleInspect(const JsonValue& args, ToolContext&)
{
	const std::string bundlePath = needString(args, "bundle_path");
	BundleInspectResult result;
	std::string error;
	if (!inspectBundle(bundlePath, optString(args, "format"), result, &error))
		throw ToolFailure("bundle_inspect: " + error);

	JsonValue entries = jArr();
	for (const BundleEntrySummary& entry : result.entries)
	{
		JsonValue item = jObj();
		put(item, "path", jStr(entry.path));
		put(item, "kind", jStr(entry.kind));
		put(item, "size", jUInt(entry.size));
		put(item, "sha256", jStr(entry.sha256));
		put(item, "id", jInt(entry.id));
		put(item, "width", jInt(entry.width));
		put(item, "height", jInt(entry.height));
		put(item, "manifest_hash_matches", jBool(entry.manifestHashMatches));
		push(entries, item);
	}
	JsonValue warnings = jArr();
	for (const std::string& warning : result.warnings)
		push(warnings, jStr(warning));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(result.path)));
	put(out, "format", jStr(result.format));
	put(out, "manifest", manifestJson(result.manifest));
	put(out, "file_count", jUInt(result.fileCount));
	put(out, "png_count", jUInt(result.pngCount));
	put(out, "total_bytes", jUInt(result.totalBytes));
	put(out, "palette_included", jBool(result.paletteIncluded));
	put(out, "modified_since_export", jBool(result.modifiedSinceExport));
	put(out, "entries", entries);
	put(out, "warnings", warnings);
	put(out, "writes_performed", jBool(false));
	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = "inspected " + result.format + " bundle for " + result.manifest.characterId + ": " +
		std::to_string(result.pngCount) + " PNGs" +
		(result.modifiedSinceExport ? " (PNGs changed since export)" : "");
	return toolResult;
}

ToolResult bundleValidate(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string bundlePath = needString(args, "bundle_path");
	const Project project = loadChecked(dir, "bundle_validate");
	BundleValidationResult result;
	std::string error;
	if (!validateBundle(project, bundlePath, optString(args, "format"), optBool(args, "accept_rgba", false),
		result, &error))
		throw ToolFailure("bundle_validate: " + error);

	JsonValue sprites = jArr();
	for (const BundleSpriteValidation& sprite : result.sprites)
		push(sprites, bundleSpriteValidationJson(sprite));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "valid", jBool(result.valid));
	put(out, "project_dir", jStr(project.root));
	put(out, "bundle_path", jStr(result.path));
	put(out, "format", jStr(result.format));
	put(out, "character_id", jStr(result.characterId));
	put(out, "project_character_id", jStr(result.projectCharacterId));
	put(out, "accept_rgba", jBool(result.acceptRgba));
	put(out, "error_count", jUInt(result.errorCount));
	put(out, "warning_count", jUInt(result.warningCount));
	put(out, "sprite_count", jUInt(result.spriteCount));
	put(out, "valid_sprite_count", jUInt(result.validSpriteCount));
	put(out, "invalid_sprite_count", jUInt(result.invalidSpriteCount));
	put(out, "issues", bundleIssuesJson(result.issues));
	put(out, "sprites", sprites);
	put(out, "writes_performed", jBool(false));
	put(out, "note", jStr("Read-only validation against the project's .cg: reports every bundle, manifest, palette and per-sprite issue without writing edits or files."));
	ToolResult toolResult;
	toolResult.structured = out;
	if (result.valid)
	{
		toolResult.text = "bundle is valid for " + project.characterId + ": " +
			std::to_string(result.spriteCount) + " sprite(s), " +
			std::to_string(result.warningCount) + " warning(s)";
	}
	else
	{
		toolResult.text = "bundle is invalid: " + std::to_string(result.errorCount) + " error(s), " +
			std::to_string(result.warningCount) + " warning(s), " +
			std::to_string(result.invalidSpriteCount) + "/" + std::to_string(result.spriteCount) +
			" sprite(s) invalid";
	}
	return toolResult;
}

ToolResult gameListCharacters(const JsonValue& args, ToolContext&)
{
	const std::string gameRoot = needString(args, "game_root");
	const bool includeHashes = optBool(args, "include_hashes", false);
	GameScanResult result;
	std::string error;
	if (!scanGameInstall(gameRoot, result, includeHashes, &error))
		throw ToolFailure("game_list_characters: " + error);

	JsonValue characters = jArr();
	for (const GameCharacterInfo& character : result.characters)
	{
		JsonValue item = jObj();
		put(item, "character_id", jStr(character.characterId));
		put(item, "number", jInt(character.number));
		put(item, "name", jStr(character.characterName));
		put(item, "folder", jStr(character.characterFolder));
		JsonValue candidates = jArr();
		for (const GameCharacterCandidate& candidate : character.candidates)
			push(candidates, candidateJson(candidate, includeHashes));
		put(item, "candidates", candidates);
		push(characters, item);
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "game_root", jStr(result.gameRoot));
	put(out, "found_count", jUInt(result.characters.size()));
	put(out, "candidate_count", jUInt(result.candidateCount));
	put(out, "characters", characters);
	put(out, "include_hashes", jBool(includeHashes));
	put(out, "writes_performed", jBool(false));
	put(out, "note", jStr("Read-only scan of chrNNN folders under <game_root>, data/ and UNI2-IM/Packs; only folders containing chrNNN.cg are reported."));
	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = "found " + std::to_string(result.characters.size()) + " character(s) across " +
		std::to_string(result.candidateCount) + " folder(s)";
	return toolResult;
}

ToolResult gameImportCharacter(const JsonValue& args, ToolContext&)
{
	const std::string gameRoot = needString(args, "game_root");
	const std::string characterId = needString(args, "character_id");
	const std::string projectDir = needString(args, "project_dir");
	forbidGameOrOriginalWrite(projectDir, "", "game_import_character");

	GameImportOptions options;
	options.gameRoot = gameRoot;
	options.characterId = characterId;
	options.projectDir = projectDir;
	options.source = optString(args, "source");
	options.name = optString(args, "name");
	options.palettePath = optString(args, "palette_path");
	options.extract = optBool(args, "extract", true);

	GameImportResult result;
	std::string error;
	if (!importGameCharacter(options, result, &error))
		throw ToolFailure("game_import_character: " + error);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(result.projectDir));
	put(out, "project_name", jStr(result.projectName));
	put(out, "character_id", jStr(result.characterId));
	put(out, "character_name", jStr(result.characterName));
	put(out, "character_folder", jStr(result.characterFolder));
	put(out, "source", candidateJson(result.source, false));
	put(out, "sprites", jUInt(result.sprites));
	put(out, "extracted", jUInt(result.extracted));
	put(out, "already_present", jUInt(result.alreadyPresent));
	put(out, "skipped_unsupported", jUInt(result.skippedUnsupported));
	put(out, "game_data_modified", jBool(false));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Original game files are only read and copied into the project's immutable original/ folder. Never writes to the game directory."));
	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = "created project " + result.projectDir + " for " + result.characterName + " (" +
		result.characterId + ") from " + result.source.source;
	return toolResult;
}

bool pathIsNonEmptyDirectory(const std::string& path)
{
	if (!fs::isDirectory(path))
		return false;
	std::vector<std::string> files;
	std::vector<std::string> dirs;
	std::string detail;
	if (!fs::listDirectory(path, files, &detail) || !fs::listSubdirectories(path, dirs, &detail))
		return false;
	return !files.empty() || !dirs.empty();
}

ToolResult diagnosticsExport(const JsonValue& args, ToolContext&)
{
	const std::string projectDir = optString(args, "project_dir");
	const std::string packageDir = optString(args, "package_dir");
	if (projectDir.empty() == packageDir.empty())
		throw ToolFailure("diagnostics_export: provide exactly one of project_dir or package_dir");
	const std::string outputDir = needString(args, "output_dir");
	if (looksLikeGameDataPath(outputDir))
		throw ToolFailure("diagnostics_export: output_dir must not be inside a game data/chrNNN path: " + outputDir);

	DiagnosticsOptions options;
	options.outputDir = outputDir;
	options.label = optString(args, "label");
	options.language = optString(args, "language", "en");
	options.paletteMode = optString(args, "palette_mode", "original");
	options.paletteFile = optString(args, "palette_file");
	options.spriteSource = optString(args, "source", "working");
	options.createZip = optBool(args, "create_zip", false);
	options.zipPath = optString(args, "zip_path");
	if (!options.zipPath.empty() && !options.createZip)
		throw ToolFailure("diagnostics_export: zip_path requires create_zip=true");
	if (!options.zipPath.empty() && looksLikeGameDataPath(options.zipPath))
		throw ToolFailure("diagnostics_export: zip_path must not be inside a game data/chrNNN path: " + options.zipPath);
	if (!options.paletteFile.empty() && options.paletteMode != "custom")
		throw ToolFailure("diagnostics_export: palette_file requires palette_mode='custom'");

	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirmOverwrite = optBool(args, "confirm_overwrite", false);
	const bool existingOutput = pathIsNonEmptyDirectory(outputDir);
	const std::string zipPath = options.createZip
		? (options.zipPath.empty() ? fs::trimTrailingSeparators(fs::absolute(outputDir)) + ".zip"
			: fs::trimTrailingSeparators(fs::absolute(options.zipPath)))
		: std::string();
	const bool existingZip = options.createZip && fs::exists(zipPath);
	if ((existingOutput || existingZip) && !(overwrite && confirmOverwrite))
	{
		throw ToolFailure("diagnostics_export: output already exists (" +
			(existingOutput ? absoluteNormalized(outputDir) : absoluteNormalized(zipPath)) +
			"); pass overwrite=true and confirm_overwrite=true to replace it");
	}
	options.overwrite = overwrite && confirmOverwrite;

	DiagnosticsResult result;
	std::string error;
	bool ok = false;
	if (!projectDir.empty())
	{
		const Project project = loadChecked(projectDir, "diagnostics_export");
		forbidGameOrOriginalWrite(options.outputDir, project.root, "diagnostics_export");
		if (!options.zipPath.empty())
			forbidGameOrOriginalWrite(options.zipPath, project.root, "diagnostics_export");
		ok = exportProjectDiagnostics(project, options, result, &error);
	}
	else
	{
		ok = exportPackageDiagnostics(packageDir, options, result, &error);
	}
	if (!ok)
		throw ToolFailure("diagnostics_export: " + error);

	JsonValue files = jArr();
	for (const DiagnosticsFileInfo& info : result.files)
	{
		JsonValue item = jObj();
		put(item, "path", jStr(info.path));
		put(item, "bytes", jUInt(info.bytes));
		put(item, "sha256", jStr(info.sha256));
		push(files, item);
	}
	JsonValue maskFiles = jArr();
	for (const std::string& file : result.maskFiles)
		push(maskFiles, jStr(file));
	JsonValue usedList = jArr();
	for (int idx : result.usedIndexList)
		push(usedList, jInt(idx));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "output_dir", jStr(absoluteNormalized(result.outputDir)));
	put(out, "label", jStr(result.label));
	put(out, "language", jStr(result.language));
	put(out, "source_kind", jStr(result.sourceKind));
	put(out, "source_name", jStr(result.sourceName));
	put(out, "character_id", jStr(result.characterId));
	put(out, "character_name", jStr(result.characterName));
	put(out, "sprite_source", jStr(result.spriteSource));
	put(out, "palette_mode", jStr(result.paletteMode));
	put(out, "palette_file", jStr(result.paletteFile));
	put(out, "palette_sha256", jStr(result.paletteSha256));
	put(out, "palette_rows", jInt(result.paletteRows));
	put(out, "palette_used_row", jInt(result.paletteUsedRow));
	put(out, "palette_description", jStr(result.paletteDescription));
	put(out, "diagnostic_palette", jStr(result.diagnosticPalette));
	put(out, "chart", jStr(result.chart));
	put(out, "overview", jStr(result.overview));
	put(out, "index_counts_csv", jStr(result.indexCountsCsv));
	put(out, "layout", jStr(result.layout));
	put(out, "readme", jStr(result.readme));
	put(out, "manifest", jStr(result.manifest));
	put(out, "manifest_sha256", jStr(result.manifestSha256));
	put(out, "manifest_bytes", jUInt(result.manifestBytes));
	put(out, "sprite_count", jUInt(result.spriteCount));
	put(out, "total_pixels", jUInt(result.totalPixels));
	put(out, "opaque_pixels", jUInt(result.opaquePixels));
	put(out, "transparent_pixels", jUInt(result.transparentPixels));
	put(out, "used_index_count", jUInt(result.usedIndexList.size()));
	put(out, "used_index_list", usedList);
	put(out, "mask_count", jUInt(result.maskCount));
	put(out, "mask_sheet_width", jInt(result.maskSheetWidth));
	put(out, "mask_sheet_height", jInt(result.maskSheetHeight));
	put(out, "overview_width", jInt(result.overviewWidth));
	put(out, "overview_height", jInt(result.overviewHeight));
	put(out, "mask_files", maskFiles);
	put(out, "files", files);
	put(out, "total_bytes", jUInt(result.totalBytes));
	put(out, "zip_path", jStr(result.zipPath));
	put(out, "zip_bytes", jUInt(result.zipBytes));
	put(out, "zip_sha256", jStr(result.zipSha256));
	put(out, "overwrote_existing", jBool(options.overwrite && (existingOutput || existingZip)));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Writes AI-oriented palette-index diagnostics (valid .pal, used-index chart, sprite overview, per-index 1-bit masks, CSV, layout, manifest, README) to output_dir; never modifies project, package or game files."));

	ToolResult toolResult;
	toolResult.structured = out;
	toolResult.text = "exported diagnostics for " + result.characterName + " (" + result.characterId + "): " +
		std::to_string(result.spriteCount) + " sprites, " + std::to_string(result.usedIndexList.size()) +
		" used indices, " + std::to_string(result.maskCount) + " masks" +
		(result.zipPath.empty() ? std::string() : " + zip");
	return toolResult;
}

} // namespace

void registerBundleTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "bundle_export";
		tool.title = "Export editable sprite bundle";
		tool.domain = "bundles";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes a directory, .zip, .tar, .tar.gz or .tgz sprite bundle to output_path (never game data/chrNNN); existing output needs overwrite+confirm_overwrite";
		tool.description =
			"Export editable sprites of a project as a portable bundle (directory, zip, tar, tar.gz/tgz) with "
			"raw indexed PNGs, manifest.json and optional custom palette. Sprites can be edited in any external "
			"image editor and re-imported with bundle_import. Never writes inside game data/chrNNN paths. "
			"Existing files or non-empty directories require overwrite=true and confirm_overwrite=true; directory "
			"bundles only replace empty folders or previous sprite bundles.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "output_path": {"type": "string", "minLength": 1, "description": "Destination file (.zip/.tar/.tar.gz/.tgz) or directory outside game data paths"},
    "format": {"type": "string", "enum": ["directory", "zip", "tar", "tar.gz", "tgz"], "description": "Bundle format; inferred from output_path when omitted"},
    "sprite_ids": {"type": "array", "maxItems": 10000, "items": {"type": "integer", "minimum": 0}, "description": "Optional subset of editable sprite ids (default: all editable sprites)"},
    "only_modified": {"type": "boolean", "description": "Export only sprites with saved edits (default false)"},
    "include_palette": {"type": "boolean", "description": "Include the project custom palette when present (default true)"},
    "overwrite": {"type": "boolean", "description": "Allow replacing an existing bundle/output (default false)"},
    "confirm_overwrite": {"type": "boolean", "description": "Must also be true with overwrite to replace existing output"}
  },
  "required": ["project_dir", "output_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "path": {"type": "string"},
    "format": {"type": "string"}, "manifest_sha256": {"type": "string"},
    "sprite_count": {"type": "integer"}, "modified_count": {"type": "integer"},
    "png_entries": {"type": "integer"}, "archive_bytes": {"type": "integer"},
    "palette_included": {"type": "boolean"}, "sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "overwrote_existing": {"type": "boolean"}, "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "project_dir", "path", "format", "manifest_sha256", "sprite_count", "modified_count", "png_entries", "archive_bytes", "palette_included", "sprite_ids", "overwrote_existing", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = bundleExport;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "bundle_import";
		tool.title = "Import sprite bundle into project";
		tool.domain = "bundles";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.destructive = true;
		tool.writes = "Writes <project_dir>/edits/sprites/NNNN.png, edits/index.json and palette/palette.pal after validating every bundle entry; never writes original/ or game files";
		tool.description =
			"Validate and import a sprite bundle (directory, zip, tar, tar.gz/tgz) into a project's edits. "
			"Every entry is checked before any write (manifest, safe paths, PNG/index dimensions and editability); "
			"indexed PNG palettes must be consistent across sprites or match a declared palette/palette.pal; "
			"a declared or captured indexed palette switches the project to that custom palette before edits are normalized. "
			"Modified or RGBA PNGs (accept_rgba=true) are re-encoded as indexed PNGs. Existing edits that would change "
			"require allow_overwrite=true and confirm_overwrite=true. dry_run=true validates and reports the plan "
			"without writing. Bundle must match the project's character id.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "bundle_path": {"type": "string", "minLength": 1},
    "format": {"type": "string", "enum": ["directory", "zip", "tar", "tar.gz", "tgz"], "description": "Bundle format; inferred from bundle_path when omitted"},
    "accept_rgba": {"type": "boolean", "description": "Allow RGBA PNGs whose colors map losslessly back to palette indices (default false)"},
    "dry_run": {"type": "boolean", "description": "Validate and classify without writing edits (default false)"},
    "allow_overwrite": {"type": "boolean", "description": "Allow replacing existing project edits when the bundle differs (default false)"},
    "confirm_overwrite": {"type": "boolean", "description": "Must also be true with allow_overwrite to replace existing edits"}
  },
  "required": ["project_dir", "bundle_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "bundle_path": {"type": "string"},
    "format": {"type": "string"}, "character_id": {"type": "string"},
    "entries": {"type": "integer"}, "edited": {"type": "integer"}, "reverted": {"type": "integer"},
    "unchanged": {"type": "integer"}, "changed_pixels": {"type": "integer"}, "dry_run": {"type": "boolean"},
    "palette_present": {"type": "boolean"}, "palette_applied": {"type": "boolean"},
    "edited_ids": {"type": "array", "items": {"type": "integer"}},
    "reverted_ids": {"type": "array", "items": {"type": "integer"}},
    "unchanged_ids": {"type": "array", "items": {"type": "integer"}},
    "existing_edits_touched": {"type": "integer"}, "overwrote_existing_edits": {"type": "boolean"},
    "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "project_dir", "bundle_path", "format", "character_id", "entries", "edited", "reverted", "unchanged", "changed_pixels", "dry_run", "palette_present", "palette_applied", "edited_ids", "reverted_ids", "unchanged_ids", "existing_edits_touched", "overwrote_existing_edits", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = bundleImport;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "bundle_inspect";
		tool.title = "Inspect a sprite bundle";
		tool.domain = "bundles";
		tool.description =
			"Read and validate a sprite bundle (directory, zip, tar, tar.gz/tgz) without touching a project: parse "
			"manifest.json, verify paths and PNGs, report the manifest sprite table, file hashes, palette presence, "
			"whether PNGs were modified since export and non-fatal warnings. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "bundle_path": {"type": "string", "minLength": 1},
    "format": {"type": "string", "enum": ["directory", "zip", "tar", "tar.gz", "tgz"], "description": "Bundle format; inferred from bundle_path when omitted"}
  },
  "required": ["bundle_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "format": {"type": "string"},
    "manifest": {"type": "object"}, "file_count": {"type": "integer"}, "png_count": {"type": "integer"},
    "total_bytes": {"type": "integer"}, "palette_included": {"type": "boolean"},
    "modified_since_export": {"type": "boolean"}, "entries": {"type": "array", "items": {"type": "object"}},
    "warnings": {"type": "array", "items": {"type": "string"}}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "path", "format", "manifest", "file_count", "png_count", "total_bytes", "palette_included", "modified_since_export", "entries", "warnings", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = bundleInspect;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "bundle_validate";
		tool.title = "Validate a sprite bundle against a project";
		tool.domain = "bundles";
		tool.description =
			"Read-only validation of a sprite bundle (directory, zip, tar, tar.gz/tgz) against a project and "
			"its .cg before importing. Reports every issue instead of stopping at the first: archive/container "
			"safety, manifest schema and character id, palette declaration/files, unexpected or missing entries, "
			"per-sprite id range/editability/dimensions, manifest size/hash mismatches (warnings), PNG header/decode "
			"and 8-bit palette-indexed requirement, detailed RGBA diagnostics (semi-transparent pixels, colours "
			"missing from the active palette or matching multiple indices with samples), non-zero pixels outside "
			"the stored alignment spans with coordinates, an exact writeImage probe on a copy of the .cg and "
			"changed_pixels versus the original. Returns structured valid=false with all issues when the bundle "
			"is invalid; never writes project edits or bundle files.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "bundle_path": {"type": "string", "minLength": 1},
    "format": {"type": "string", "enum": ["directory", "zip", "tar", "tar.gz", "tgz"], "description": "Bundle format; inferred from bundle_path when omitted"},
    "accept_rgba": {"type": "boolean", "description": "Treat RGBA PNGs as acceptable when they map exactly and unambiguously to active palette indices (default false)"}
  },
  "required": ["project_dir", "bundle_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "valid": {"type": "boolean"}, "project_dir": {"type": "string"},
    "bundle_path": {"type": "string"}, "format": {"type": "string"},
    "character_id": {"type": "string"}, "project_character_id": {"type": "string"},
    "accept_rgba": {"type": "boolean"}, "error_count": {"type": "integer"},
    "warning_count": {"type": "integer"}, "sprite_count": {"type": "integer"},
    "valid_sprite_count": {"type": "integer"}, "invalid_sprite_count": {"type": "integer"},
    "issues": {"type": "array", "items": {"type": "object"}},
    "sprites": {"type": "array", "items": {"type": "object"}},
    "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "valid", "project_dir", "bundle_path", "format", "character_id", "project_character_id", "accept_rgba", "error_count", "warning_count", "sprite_count", "valid_sprite_count", "invalid_sprite_count", "issues", "sprites", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = bundleValidate;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "game_list_characters";
		tool.title = "List characters in a game installation";
		tool.domain = "bundles";
		tool.description =
			"Scan a UNI2 game installation or data folder for character files without modifying anything: checks "
			"<game_root>/chrNNN, <game_root>/data/chrNNN and "
			"<game_root>/UNI2-IM/Packs/*/data/chrNNN (also accepts UNI2-IM or Packs/data folders directly). "
			"Reports every candidate folder containing chrNNN.cg with sizes and optional SHA-256. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "game_root": {"type": "string", "minLength": 1, "description": "Game installation folder (or UNI2-IM/data folder) to scan read-only"},
    "include_hashes": {"type": "boolean", "description": "Compute SHA-256 of each candidate .cg (default false; slow)"}
  },
  "required": ["game_root"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "game_root": {"type": "string"}, "found_count": {"type": "integer"},
    "candidate_count": {"type": "integer"}, "characters": {"type": "array", "items": {"type": "object"}},
    "include_hashes": {"type": "boolean"}, "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "game_root", "found_count", "candidate_count", "characters", "include_hashes", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = gameListCharacters;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "game_import_character";
		tool.title = "Import character from game installation";
		tool.domain = "bundles";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Creates a new project directory with project.json, original/ copies and extracted/ sprites; reads game files without modifying them";
		tool.description =
			"Create a sprite editing project directly from a character found in the game installation (see "
			"game_list_characters). Copies the original .cg and optional .pal/.pat/.ha6 into the project's immutable "
			"original/ folder and optionally extracts all editable sprites. Use source to choose a specific candidate "
			"(source label, relative directory or absolute folder). The project_dir must be new or empty and must not "
			"be inside the game folder, data/chrNNN or UNI2-IM. Game files are never modified.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "game_root": {"type": "string", "minLength": 1, "description": "Game installation folder (or UNI2-IM/data folder) to read from"},
    "character_id": {"type": "string", "minLength": 6, "maxLength": 6, "description": "Character id such as chr007"},
    "project_dir": {"type": "string", "minLength": 1, "description": "New or empty project directory outside the game folder"},
    "source": {"type": "string", "description": "Optional candidate selection: source label (e.g. data or pack:sample), relative folder or absolute directory"},
    "name": {"type": "string", "maxLength": 120, "description": "Optional project display name"},
    "palette_path": {"type": "string", "description": "Optional custom UNI2-IM .pal to apply as the project palette"},
    "extract": {"type": "boolean", "description": "Extract all supported sprites immediately (default true)"}
  },
  "required": ["game_root", "character_id", "project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "project_name": {"type": "string"},
    "character_id": {"type": "string"}, "character_name": {"type": "string"}, "character_folder": {"type": "string"},
    "source": {"type": "object"}, "sprites": {"type": "integer"}, "extracted": {"type": "integer"},
    "already_present": {"type": "integer"}, "skipped_unsupported": {"type": "integer"},
    "game_data_modified": {"type": "boolean"}, "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "project_dir", "project_name", "character_id", "character_name", "character_folder", "source", "sprites", "extracted", "already_present", "skipped_unsupported", "game_data_modified", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = gameImportCharacter;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "diagnostics_export";
		tool.title = "Export AI-oriented palette-index diagnostics";
		tool.domain = "bundles";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes diagnostic artifacts (valid .pal, used-index chart, sprite overview, per-index 1-bit masks, CSV, layout.json, manifest.json, README.txt and optional zip) to output_dir; never modifies project, package or game files";
		tool.description =
			"Export generic palette-index diagnostics for any character from a project or a validated Type B "
			"variation package: a valid UNI2-IM counted .pal with distinct artificial colours per used index "
			"(unused dark, index 0 black), a 16x16 used-index chart PNG, a 2048px sprite overview PNG, per-index "
			"1-bit mask sheets (4096px wide, shared crop layout), an index counts CSV with original palette row 0 "
			"colours, layout.json, manifest.json (file hashes, totals, used indices) and a localized README "
			"(language en, pt-BR or es). Palette mode original uses the stock/original row 0, active uses the "
			"project custom palette when set (or package palette.pal when present), embedded uses the .cg "
			"embedded palette, custom requires palette_file. Outputs are written outside the source folder; an "
			"existing non-empty output_dir or zip requires overwrite=true and confirm_overwrite=true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1, "description": "Editable project directory (provide exactly one of project_dir or package_dir)"},
    "package_dir": {"type": "string", "minLength": 1, "description": "Validated Type B variation package directory (provide exactly one of project_dir or package_dir)"},
    "output_dir": {"type": "string", "minLength": 1, "description": "Destination folder for diagnostic artifacts, created outside the project/package"},
    "source": {"type": "string", "enum": ["working", "original"], "description": "Project sprite source: working edits or original .cg (default working)"},
    "palette_mode": {"type": "string", "enum": ["original", "active", "embedded", "custom"], "description": "Palette row 0 used for original colour columns (default original)"},
    "palette_file": {"type": "string", "description": "Custom .pal file; only valid when palette_mode is custom"},
    "label": {"type": "string", "maxLength": 80, "description": "Artifact filename prefix (default: sanitized character name)"},
    "language": {"type": "string", "enum": ["en", "pt-BR", "es"], "description": "Language for README.txt (default en)"},
    "create_zip": {"type": "boolean", "description": "Also archive the output folder as a zip (default false)"},
    "zip_path": {"type": "string", "description": "Optional zip output path; requires create_zip=true and defaults to <output_dir>.zip"},
    "overwrite": {"type": "boolean", "description": "Allow replacing existing diagnostic output/zip (default false)"},
    "confirm_overwrite": {"type": "boolean", "description": "Must also be true with overwrite to replace existing output/zip"}
  },
  "required": ["output_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "output_dir": {"type": "string"}, "label": {"type": "string"},
    "language": {"type": "string"}, "source_kind": {"type": "string"}, "source_name": {"type": "string"},
    "character_id": {"type": "string"}, "character_name": {"type": "string"},
    "sprite_source": {"type": "string"}, "palette_mode": {"type": "string"},
    "palette_file": {"type": "string"}, "palette_sha256": {"type": "string"},
    "palette_rows": {"type": "integer"}, "palette_used_row": {"type": "integer"},
    "palette_description": {"type": "string"}, "diagnostic_palette": {"type": "string"},
    "chart": {"type": "string"}, "overview": {"type": "string"},
    "index_counts_csv": {"type": "string"}, "layout": {"type": "string"},
    "readme": {"type": "string"}, "manifest": {"type": "string"},
    "manifest_sha256": {"type": "string"}, "manifest_bytes": {"type": "integer"},
    "sprite_count": {"type": "integer"}, "total_pixels": {"type": "integer"},
    "opaque_pixels": {"type": "integer"}, "transparent_pixels": {"type": "integer"},
    "used_index_count": {"type": "integer"}, "used_index_list": {"type": "array", "items": {"type": "integer"}},
    "mask_count": {"type": "integer"}, "mask_sheet_width": {"type": "integer"},
    "mask_sheet_height": {"type": "integer"}, "overview_width": {"type": "integer"},
    "overview_height": {"type": "integer"}, "mask_files": {"type": "array", "items": {"type": "string"}},
    "files": {"type": "array", "items": {"type": "object"}}, "total_bytes": {"type": "integer"},
    "zip_path": {"type": "string"}, "zip_bytes": {"type": "integer"}, "zip_sha256": {"type": "string"},
    "overwrote_existing": {"type": "boolean"}, "writes_performed": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "output_dir", "label", "language", "source_kind", "source_name", "character_id", "character_name", "sprite_source", "palette_mode", "palette_file", "palette_sha256", "palette_rows", "palette_used_row", "diagnostic_palette", "chart", "overview", "index_counts_csv", "layout", "readme", "manifest", "manifest_sha256", "manifest_bytes", "sprite_count", "total_pixels", "opaque_pixels", "transparent_pixels", "used_index_count", "used_index_list", "mask_count", "mask_sheet_width", "mask_sheet_height", "overview_width", "overview_height", "mask_files", "files", "total_bytes", "zip_path", "zip_bytes", "zip_sha256", "overwrote_existing", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = diagnosticsExport;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
