#include "McpInternal.h"

#include "sprite/CgFile.h"
#include "sprite/Fs.h"
#include "sprite/Project.h"
#include "sprite/Reconstructor.h"
#include "sprite/Sha256.h"

#include <algorithm>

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

Project loadCheckedProject(const std::string& dir, const std::string& tool)
{
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure(tool + ": " + error);
	return project;
}

void requireIntegrity(const Project& project, const std::string& tool)
{
	std::string error;
	if (!integrityCheck(project, &error))
		throw ToolFailure(tool + ": project integrity check failed: " + error);
}

std::vector<SpriteEdit> collectEdits(const Project& project, const std::string& tool)
{
	std::vector<SpriteEdit> edits;
	std::string error;
	if (!collectSpriteEdits(project, edits, &error))
		throw ToolFailure(tool + ": " + error);
	return edits;
}

JsonValue idsArray(const std::vector<int>& ids)
{
	JsonValue array = jArr();
	for (int id : ids)
		push(array, jInt(id));
	return array;
}

ToolResult reconstructValidate(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const Project project = loadCheckedProject(dir, "reconstruct_validate");
	requireIntegrity(project, "reconstruct_validate");
	const std::vector<SpriteEdit> edits = collectEdits(project, "reconstruct_validate");
	if (!project.cgFile.inPlaceSafe())
		throw ToolFailure("reconstruct_validate: .cg archive is not in-place safe: overlapping/out-of-bounds spans exist");

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "ready", jBool(true));
	put(out, "character_id", jStr(project.characterId));
	put(out, "total_sprites", jUInt(project.catalog.sprites.size()));
	put(out, "edit_count", jUInt(edits.size()));
	put(out, "edited_sprite_ids", idsArray(modifiedSpriteIds(project)));
	put(out, "in_place_safe", jBool(project.cgFile.inPlaceSafe()));
	put(out, "project_changed", jBool(false));
	put(out, "writes_performed", jBool(false));
	put(out, "message", jStr(edits.empty()
		? "project is consistent; no sprite edits are saved, reconstruction would be byte-identical to the original"
		: "project is consistent; saved edits can be reconstructed in place"));
	ToolResult result;
	result.structured = out;
	result.text = "validated " + std::to_string(edits.size()) + " edit(s) for " + project.characterId;
	return result;
}

ToolResult reconstructVerify(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t rawRanges = optInt(args, "max_ranges", 20);
	const size_t maxRanges = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(200, rawRanges)));
	const Project project = loadCheckedProject(dir, "reconstruct_verify");
	requireIntegrity(project, "reconstruct_verify");
	const std::vector<SpriteEdit> edits = collectEdits(project, "reconstruct_verify");

	std::vector<uint8_t> rebuilt;
	ReconstructReport report;
	std::string error;
	if (!reconstructProjectCg(project, rebuilt, report, &error))
		throw ToolFailure("reconstruct_verify: reconstruction failed: " + error);
	error.clear();
	if (!validateRebuiltCg(project.cgFile, edits, rebuilt, &error))
		throw ToolFailure("reconstruct_verify: rebuilt archive failed validation: " + error);
	error.clear();
	if (!verifyRoundTrip(project.cgFile, edits, &error))
		throw ToolFailure("reconstruct_verify: round-trip verification failed: " + error);
	error.clear();
	const bool projectRoundTrip = verifyProjectRoundTrip(project, &error);
	if (!projectRoundTrip)
		throw ToolFailure("reconstruct_verify: project round-trip failed: " + error);

	JsonValue ranges = jArr();
	const size_t shown = std::min(maxRanges, report.changedRanges.size());
	for (size_t i = 0; i < shown; ++i)
	{
		JsonValue range = jObj();
		put(range, "begin", jUInt(report.changedRanges[i].first));
		put(range, "end", jUInt(report.changedRanges[i].second));
		put(range, "bytes", jUInt(report.changedRanges[i].second - report.changedRanges[i].first));
		push(ranges, range);
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	put(out, "total_sprites", jUInt(report.totalSprites));
	put(out, "edited_sprite_ids", idsArray(report.editedSpriteIds));
	put(out, "original_bytes", jUInt(report.originalBytes));
	put(out, "rebuilt_bytes", jUInt(report.rebuiltBytes));
	put(out, "changed_bytes", jUInt(report.changedBytes));
	put(out, "edited_pixel_bytes", jUInt(report.editedPixelBytes));
	put(out, "original_sha256", jStr(sha256Hex(project.cgFile.bytes())));
	put(out, "rebuilt_sha256", jStr(report.rebuiltSha256));
	put(out, "byte_identical_outside_edits", jBool(report.validationPassed));
	put(out, "unedited_roundtrip_identical", jBool(report.unmodifiedByteIdentical));
	put(out, "roundtrip_verified", jBool(true));
	put(out, "changed_ranges", ranges);
	put(out, "changed_ranges_truncated", jBool(report.changedRanges.size() > shown));
	put(out, "writes_performed", jBool(false));
	ToolResult result;
	result.structured = out;
	result.text = "verified reconstruction without writing: " + std::to_string(report.changedBytes) + " changed byte(s)";
	return result;
}

ToolResult reconstructBuild(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string outputPath = needString(args, "output_cg_path");
	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirmOverwrite = optBool(args, "confirm_overwrite", false);
	const bool verify = optBool(args, "verify", true);

	if (fs::extension(outputPath) != ".cg")
		throw ToolFailure("reconstruct_build: output_cg_path must end with .cg");
	forbidGameOrOriginalWrite(outputPath, dir, "reconstruct_build");
	if (fs::isDirectory(outputPath))
		throw ToolFailure("reconstruct_build: output_cg_path is a directory: " + outputPath);
	if (fs::exists(outputPath) && !(overwrite && confirmOverwrite))
		throw ToolFailure("reconstruct_build: output_cg_path already exists (" + absoluteNormalized(outputPath) +
			"); pass overwrite=true and confirm_overwrite=true to replace it");

	const bool existedBefore = fs::exists(outputPath);
	const Project project = loadCheckedProject(dir, "reconstruct_build");
	requireIntegrity(project, "reconstruct_build");
	if (!project.cgFile.inPlaceSafe())
		throw ToolFailure("reconstruct_build: .cg archive is not in-place safe");
	const std::vector<SpriteEdit> edits = collectEdits(project, "reconstruct_build");

	std::vector<uint8_t> rebuilt;
	ReconstructReport report;
	std::string error;
	if (!reconstructProjectCg(project, rebuilt, report, &error))
		throw ToolFailure("reconstruct_build: reconstruction failed: " + error);
	if (verify)
	{
		error.clear();
		if (!validateRebuiltCg(project.cgFile, edits, rebuilt, &error))
			throw ToolFailure("reconstruct_build: validation failed, nothing was written: " + error);
		error.clear();
		if (!verifyRoundTrip(project.cgFile, edits, &error))
			throw ToolFailure("reconstruct_build: round-trip failed, nothing was written: " + error);
	}

	error.clear();
	const std::string parent = fs::parent(fs::absolute(outputPath));
	if (!parent.empty() && !fs::createDirectories(parent, &error))
		throw ToolFailure("reconstruct_build: cannot create output directory: " + error);
	error.clear();
	if (!fs::writeFile(outputPath, rebuilt, &error))
		throw ToolFailure("reconstruct_build: cannot write output: " + error);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "output_cg_path", jStr(absoluteNormalized(outputPath)));
	put(out, "character_id", jStr(project.characterId));
	put(out, "bytes", jUInt(rebuilt.size()));
	put(out, "sha256", jStr(report.rebuiltSha256));
	put(out, "original_sha256", jStr(sha256Hex(project.cgFile.bytes())));
	put(out, "edited_sprite_ids", idsArray(report.editedSpriteIds));
	put(out, "changed_bytes", jUInt(report.changedBytes));
	put(out, "total_sprites", jUInt(report.totalSprites));
	put(out, "verified", jBool(verify));
	put(out, "overwrote_existing", jBool(existedBefore && overwrite));
	put(out, "writes_performed", jBool(true));
	ToolResult result;
	result.structured = out;
	result.text = "wrote rebuilt .cg (" + std::to_string(rebuilt.size()) + " bytes, " +
		std::to_string(report.changedBytes) + " changed) to " + absoluteNormalized(outputPath);
	return result;
}

} // namespace

void registerReconstructionTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "reconstruct_validate";
		tool.title = "Validate project for reconstruction";
		tool.domain = "reconstruction";
		tool.description =
			"Validate that a project's originals match project.json hashes, its saved sprite edits are "
			"dimensionally consistent, and its .cg archive is in-place safe. Read-only: performs no "
			"reconstruction and writes nothing.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1, "description": "Project directory containing project.json"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "ready": {"type": "boolean"},
    "character_id": {"type": "string"}, "total_sprites": {"type": "integer"},
    "edit_count": {"type": "integer"}, "edited_sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "in_place_safe": {"type": "boolean"}, "project_changed": {"type": "boolean"},
    "writes_performed": {"type": "boolean"}, "message": {"type": "string"}
  },
  "required": ["ok", "project_dir", "ready", "character_id", "total_sprites", "edit_count", "edited_sprite_ids", "in_place_safe", "writes_performed", "message"],
  "additionalProperties": true
}
)JSON");
		tool.handler = reconstructValidate;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "reconstruct_verify";
		tool.title = "Verify reconstruction in memory";
		tool.domain = "reconstruction";
		tool.description =
			"Rebuild the .cg archive in memory from the immutable original plus saved sprite edits and verify "
			"it end-to-end (independent validation, round-trip, project round-trip, byte identity outside "
			"edited pixel spans). Reports hashes, changed bytes and bounded changed ranges without writing.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "max_ranges": {"type": "integer", "minimum": 0, "maximum": 200, "description": "Changed byte ranges to include (default 20)"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "character_id": {"type": "string"},
    "total_sprites": {"type": "integer"}, "edited_sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "original_bytes": {"type": "integer"}, "rebuilt_bytes": {"type": "integer"},
    "changed_bytes": {"type": "integer"}, "edited_pixel_bytes": {"type": "integer"},
    "original_sha256": {"type": "string"}, "rebuilt_sha256": {"type": "string"},
    "byte_identical_outside_edits": {"type": "boolean"}, "unedited_roundtrip_identical": {"type": "boolean"},
    "roundtrip_verified": {"type": "boolean"}, "changed_ranges": {"type": "array", "items": {"type": "object"}},
    "changed_ranges_truncated": {"type": "boolean"}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "character_id", "total_sprites", "edited_sprite_ids", "original_bytes", "rebuilt_bytes", "changed_bytes", "original_sha256", "rebuilt_sha256", "byte_identical_outside_edits", "roundtrip_verified", "changed_ranges", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = reconstructVerify;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "reconstruct_build";
		tool.title = "Rebuild and write .cg archive";
		tool.domain = "reconstruction";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.destructive = true;
		tool.writes = "Writes one rebuilt .cg file to output_cg_path (never game data/chrNNN, never .ha6/.pat, never project original/); existing files need overwrite+confirm_overwrite";
		tool.description =
			"Reconstruct the real .cg archive from the original and saved indexed sprite edits, validate and "
			"round-trip verify it, then write it to an explicit output_cg_path. Refuses game data/chrNNN "
			"paths, project original/ and .ha6/.pat targets; overwrites only with overwrite=true and "
			"confirm_overwrite=true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "output_cg_path": {"type": "string", "minLength": 1, "description": "Destination .cg file outside game data paths"},
    "overwrite": {"type": "boolean", "description": "Allow replacing an existing output file (default false)"},
    "confirm_overwrite": {"type": "boolean", "description": "Second explicit confirmation for overwrite"},
    "verify": {"type": "boolean", "description": "Validate and round-trip before writing (default true)"}
  },
  "required": ["project_dir", "output_cg_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "output_cg_path": {"type": "string"},
    "character_id": {"type": "string"}, "bytes": {"type": "integer"}, "sha256": {"type": "string"},
    "original_sha256": {"type": "string"}, "edited_sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "changed_bytes": {"type": "integer"}, "total_sprites": {"type": "integer"},
    "verified": {"type": "boolean"}, "overwrote_existing": {"type": "boolean"}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "output_cg_path", "character_id", "bytes", "sha256", "original_sha256", "edited_sprite_ids", "changed_bytes", "total_sprites", "verified", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = reconstructBuild;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
