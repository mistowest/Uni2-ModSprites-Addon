#include "McpInternal.h"

#include "sprite/Fs.h"
#include "sprite/Project.h"
#include "sprite/Version.h"

#include <fstream>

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

JsonValue originalJson(const Project&, const OriginalFile& file)
{
	JsonValue out = jObj();
	put(out, "present", jBool(!file.file.empty()));
	put(out, "file", jStr(file.file));
	put(out, "size", jUInt(file.size));
	put(out, "sha256", jStr(file.sha256));
	return out;
}

JsonValue projectSummary(const Project& project)
{
	JsonValue out = jObj();
	put(out, "name", jStr(project.name));
	put(out, "root", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	put(out, "character_number", jInt(project.characterNumber));
	put(out, "character_name", jStr(project.characterName));
	put(out, "character_folder", jStr(project.characterFolder));

	JsonValue source = jObj();
	put(source, "cg", originalJson(project, project.cg));
	put(source, "pal", originalJson(project, project.pal));
	put(source, "pat", originalJson(project, project.pat));
	put(source, "ha6", originalJson(project, project.ha6));
	put(source, "csel", originalJson(project, project.csel));
	put(source, "ava", originalJson(project, project.ava));
	put(out, "source", source);

	JsonValue palette = jObj();
	put(palette, "mode", jStr(project.hasCustomPalette ? "custom" : "stock"));
	put(palette, "custom_palette", jBool(project.hasCustomPalette));
	put(palette, "name", jStr(project.hasCustomPalette ? project.customPaletteInfo.name : std::string("Stock")));
	put(palette, "creator", jStr(project.hasCustomPalette ? project.customPaletteInfo.creator : std::string()));
	put(out, "palette", palette);

	size_t editable = 0, unsupported = 0, referenced = 0, unused = 0;
	for (const SpriteEntry& sprite : project.catalog.sprites)
	{
		if (sprite.editable) ++editable; else ++unsupported;
		if (sprite.referenced) ++referenced;
		if (sprite.unused) ++unused;
	}
	JsonValue catalog = jObj();
	put(catalog, "sprites", jUInt(project.catalog.sprites.size()));
	put(catalog, "editable", jUInt(editable));
	put(catalog, "unsupported", jUInt(unsupported));
	put(catalog, "referenced", jUInt(referenced));
	put(catalog, "unused", jUInt(unused));
	put(catalog, "sequences", jUInt(project.catalog.sequences.size()));
	put(catalog, "cg_pages", jUInt(project.catalog.cgStats.pages));
	put(catalog, "cg_pixel_bytes", jUInt(project.catalog.cgStats.pixelBytes));
	put(catalog, "cg_in_place_safe", jBool(project.catalog.cgStats.inPlaceSafe));
	put(catalog, "pat_layer_uses", jUInt(project.catalog.patLayerUses));
	put(catalog, "invalid_cg_references", jUInt(project.catalog.invalidCgReferences));
	put(out, "catalog", catalog);

	const std::vector<int> edited = modifiedSpriteIds(project);
	JsonValue edits = jArr();
	for (int id : edited)
		push(edits, jInt(id));
	put(out, "edited_sprite_ids", edits);
	put(out, "edited_sprite_count", jUInt(edited.size()));
	return out;
}

ToolResult projectCreate(const JsonValue& args, ToolContext&)
{
	CreateProjectOptions options;
	options.name = needString(args, "name");
	options.projectDir = needString(args, "project_dir");
	options.cgPath = needString(args, "cg_path");
	options.palPath = optString(args, "pal_path");
	options.patPath = optString(args, "pat_path");
	options.ha6Path = optString(args, "ha6_path");
	options.cselCgPath = optString(args, "csel_path");
	options.avaCgPath = optString(args, "ava_path");
	options.palettePath = optString(args, "palette_path");
	const bool extract = optBool(args, "extract", true);

	if (!fs::exists(options.cgPath))
		throw ToolFailure("cg_path does not exist: " + options.cgPath);
	if (looksLikeGameDataPath(options.projectDir))
		throw ToolFailure("project_dir must not be inside a game data/chrNNN folder: " + options.projectDir);

	Project project;
	std::string error;
	if (!createProject(options, project, &error))
		throw ToolFailure("project_create failed: " + error);

	ExtractionReport report;
	bool extracted = false;
	if (extract)
	{
		if (!extractAll(project, false, report, &error))
			throw ToolFailure("project was created at " + project.root + " but sprite extraction failed: " + error);
		extracted = true;
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project", projectSummary(project));
	JsonValue ex = jObj();
	put(ex, "requested", jBool(extract));
	put(ex, "performed", jBool(extracted));
	put(ex, "total", jUInt(report.total));
	put(ex, "extracted", jUInt(report.extracted));
	put(ex, "already_present", jUInt(report.alreadyPresent));
	put(ex, "skipped_unsupported", jUInt(report.skippedUnsupported));
	put(out, "extraction", ex);
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult projectInfo(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure("project_info: " + error);
	std::string integrityError;
	const bool integrity = integrityCheck(project, &integrityError);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project", projectSummary(project));
	put(out, "integrity_ok", jBool(integrity));
	put(out, "integrity_error", jStr(integrityError));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult projectExtract(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const bool force = optBool(args, "force", false);
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure("project_extract: " + error);
	ExtractionReport report;
	if (!extractAll(project, force, report, &error))
		throw ToolFailure("project_extract failed: " + error);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "force", jBool(force));
	put(out, "total", jUInt(report.total));
	put(out, "extracted", jUInt(report.extracted));
	put(out, "already_present", jUInt(report.alreadyPresent));
	put(out, "skipped_unsupported", jUInt(report.skippedUnsupported));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult projectIntegrity(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure("project_integrity: " + error);
	std::string detail;
	const bool ok = integrityCheck(project, &detail);
	if (!ok)
		throw ToolFailure("project integrity check failed: " + detail);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "integrity_ok", jBool(true));
	put(out, "message", jStr("original files match project.json sizes and SHA-256 hashes"));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult auditTail(const JsonValue& args, ToolContext& ctx)
{
	const int64_t rawLimit = optInt(args, "limit", 50);
	const int64_t limit = rawLimit < 1 ? 1 : (rawLimit > 500 ? 500 : rawLimit);
	std::vector<std::string> lines;
	{
		std::ifstream in(ctx.auditLogPath.c_str(), std::ios::binary);
		if (in)
		{
			std::string line;
			while (std::getline(in, line))
			{
				if (!line.empty())
					lines.push_back(line);
			}
		}
	}
	const size_t start = lines.size() > static_cast<size_t>(limit) ? lines.size() - static_cast<size_t>(limit) : 0;
	JsonValue entries = jArr();
	for (size_t i = start; i < lines.size(); ++i)
	{
		JsonValue entry;
		std::string parseError;
		if (JsonValue::parse(lines[i], entry, &parseError) && entry.isObject())
			push(entries, entry);
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "log_path", jStr(ctx.auditLogPath));
	put(out, "exists", jBool(fs::exists(ctx.auditLogPath)));
	put(out, "total_entries", jUInt(lines.size()));
	put(out, "entries", entries);
	ToolResult result;
	result.structured = out;
	return result;
}



} // namespace

void registerProjectTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "project_create";
		tool.title = "Create sprite project";
		tool.domain = "projects";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Creates project.json, copies originals (including optional csel/ava templates) into <project_dir>/original/, and optionally extracts PNGs/metadata into <project_dir>/extracted/";
		tool.description =
			"Create a UNI2 sprite editing project from original .cg/.pal/.pat/.ha6 files and optional original "
			"csel/ava .cg templates (data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg). The "
			"project folder must be empty or absent. Originals are copied and hashed; extraction is performed "
			"immediately by default. Read-only with respect to the supplied source files.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "name": {"type": "string", "minLength": 1, "maxLength": 120, "description": "Display name of the project"},
    "project_dir": {"type": "string", "minLength": 1, "description": "New or empty directory that will hold project.json and all project data"},
    "cg_path": {"type": "string", "minLength": 1, "description": "Path to the character's original .cg file"},
    "pal_path": {"type": "string", "description": "Optional stock .pal path; inferred from the .cg sibling when omitted"},
    "pat_path": {"type": "string", "description": "Optional .pat path; inferred from the .cg sibling when omitted"},
    "ha6_path": {"type": "string", "description": "Optional .ha6 path; inferred from the .cg sibling when omitted"},
    "csel_path": {"type": "string", "description": "Optional original data/_csel/csel_chrNNN.cg template; inferred when the game folder layout is present"},
    "ava_path": {"type": "string", "description": "Optional original grpdat/Network/new/avater/ava_chrNNN.cg template; inferred when the game folder layout is present"},
    "palette_path": {"type": "string", "description": "Optional custom UNI2-IM .pal to use as the project palette"},
    "extract": {"type": "boolean", "description": "Extract all supported sprites immediately (default true)"}
  },
  "required": ["name", "project_dir", "cg_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"},
    "project": {"type": "object"},
    "extraction": {
      "type": "object",
      "properties": {
        "requested": {"type": "boolean"}, "performed": {"type": "boolean"},
        "total": {"type": "integer"}, "extracted": {"type": "integer"},
        "already_present": {"type": "integer"}, "skipped_unsupported": {"type": "integer"}
      },
      "required": ["requested", "performed", "total", "extracted", "already_present", "skipped_unsupported"],
      "additionalProperties": true
    }
  },
  "required": ["ok", "project", "extraction"],
  "additionalProperties": true
}
)JSON");
		tool.handler = projectCreate;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "project_info";
		tool.title = "Inspect sprite project";
		tool.domain = "projects";
		tool.description =
			"Load an existing project, verify its original files against project.json hashes, and report catalog, "
			"palette, extraction and edit status without changing any file.";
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
    "ok": {"type": "boolean"},
    "project": {"type": "object"},
    "integrity_ok": {"type": "boolean"},
    "integrity_error": {"type": "string"}
  },
  "required": ["ok", "project", "integrity_ok", "integrity_error"],
  "additionalProperties": true
}
)JSON");
		tool.handler = projectInfo;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "project_extract";
		tool.title = "Extract project sprites";
		tool.domain = "projects";
		tool.readOnly = false;
		tool.writes = "Writes indexed PNGs and metadata JSON files under <project_dir>/extracted/ (never touches original/)";
		tool.description =
			"Extract (or force re-extract) every supported .cg image as an 8-bit indexed PNG plus metadata under "
			"the project's extracted/ folder. Existing extracted files are kept unless force is true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "force": {"type": "boolean", "description": "Overwrite already extracted PNG/metadata files (default false)"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"},
    "project_dir": {"type": "string"},
    "force": {"type": "boolean"},
    "total": {"type": "integer"},
    "extracted": {"type": "integer"},
    "already_present": {"type": "integer"},
    "skipped_unsupported": {"type": "integer"}
  },
  "required": ["ok", "project_dir", "force", "total", "extracted", "already_present", "skipped_unsupported"],
  "additionalProperties": true
}
)JSON");
		tool.handler = projectExtract;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "project_integrity";
		tool.title = "Verify project originals";
		tool.domain = "projects";
		tool.description =
			"Check that the project's original/ files still match the sizes and SHA-256 hashes recorded in "
			"project.json. Returns an error result if any original was modified or is missing.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"},
    "project_dir": {"type": "string"},
    "integrity_ok": {"type": "boolean"},
    "message": {"type": "string"}
  },
  "required": ["ok", "project_dir", "integrity_ok", "message"],
  "additionalProperties": true
}
)JSON");
		tool.handler = projectIntegrity;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "audit_tail";
		tool.title = "Read MCP audit log";
		tool.domain = "projects";
		tool.description =
			"Return the most recent entries of the local MCP write audit log (JSON Lines). Every non-read-only "
			"tool call is recorded with timestamp, server, arguments and result summary.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "limit": {"type": "integer", "minimum": 1, "maximum": 500, "description": "Number of newest entries to return (default 50)"}
  },
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"},
    "log_path": {"type": "string"},
    "exists": {"type": "boolean"},
    "total_entries": {"type": "integer"},
    "entries": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "log_path", "exists", "total_entries", "entries"],
  "additionalProperties": true
}
)JSON");
		tool.handler = auditTail;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
