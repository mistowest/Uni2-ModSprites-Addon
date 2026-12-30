#include "McpInternal.h"

#include "sprite/Catalog.h"
#include "sprite/Fs.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <cctype>
#include <map>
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

bool isCharacterDirName(const std::string& name)
{
	if (name.size() != 6 || name.compare(0, 3, "chr") != 0)
		return false;
	for (size_t i = 3; i < 6; ++i)
		if (!std::isdigit(static_cast<unsigned char>(name[i])))
			return false;
	return true;
}

JsonValue fileInfo(const std::string& path, bool includeHash)
{
	JsonValue info = jObj();
	const bool present = fs::exists(path) && !fs::isDirectory(path);
	put(info, "present", jBool(present));
	put(info, "path", jStr(present ? absoluteNormalized(path) : std::string()));
	put(info, "size", jUInt(present ? fs::fileSize(path) : 0));
	if (present && includeHash)
	{
		std::vector<uint8_t> bytes;
		std::string error;
		if (fs::readFile(path, bytes, &error))
			put(info, "sha256", jStr(sha256Hex(bytes)));
		else
			put(info, "sha256", jStr(std::string()));
	}
	else if (includeHash)
	{
		put(info, "sha256", jStr(std::string()));
	}
	return info;
}

struct CharacterFiles
{
	std::string dir;
	std::string cg;
	std::string pal;
	std::string pat;
	std::string ha6;
};

CharacterFiles locateFiles(const std::string& dir, const std::string& id)
{
	CharacterFiles files;
	files.dir = dir;
	files.cg = fs::join(dir, id + ".cg");
	files.pal = fs::join(dir, id + ".pal");
	files.pat = fs::join(dir, id + ".pat");
	files.ha6 = fs::join(dir, id + ".ha6");
	return files;
}

ToolResult characterList(const JsonValue&, ToolContext&)
{
	const std::vector<std::string>& names = characterNames();
	JsonValue characters = jArr();
	for (size_t i = 0; i < names.size(); ++i)
	{
		const std::string id = characterIdForNumber(static_cast<int>(i));
		JsonValue item = jObj();
		put(item, "id", jStr(id));
		put(item, "number", jInt(static_cast<int64_t>(i)));
		put(item, "name", jStr(names[i]));
		std::string folder = names[i];
		for (char& c : folder)
			if (c == ' ')
				c = '_';
		put(item, "folder", jStr(folder));
		put(item, "catalogued", jBool(true));
		push(characters, item);
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "count", jUInt(names.size()));
	put(out, "characters", characters);
	put(out, "note", jStr("Catalog of playable character ids/names known to the core; it does not imply compatibility or in-game validation."));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult characterDiscover(const JsonValue& args, ToolContext&)
{
	const std::string root = needString(args, "assets_root");
	const bool includeHashes = optBool(args, "include_hashes", false);
	if (!fs::isDirectory(root))
		throw ToolFailure("character_discover: assets_root is not a directory: " + root);

	struct Candidate
	{
		std::string id;
		std::string dir;
	};
	std::map<std::string, Candidate> found;
	std::vector<std::string> roots;
	roots.push_back(root);
	const std::string dataDir = fs::join(root, "data");
	if (fs::isDirectory(dataDir))
		roots.push_back(dataDir);

	for (const std::string& scanRoot : roots)
	{
		std::vector<std::string> subdirs;
		std::string error;
		if (!fs::listSubdirectories(scanRoot, subdirs, &error))
			continue;
		for (const std::string& name : subdirs)
		{
			if (!isCharacterDirName(name))
				continue;
			if (found.count(name) == 0)
				found[name] = Candidate{name, fs::join(scanRoot, name)};
		}
	}

	JsonValue characters = jArr();
	std::set<std::string> seen;
	for (const auto& entry : found)
	{
		const Candidate& candidate = entry.second;
		CharacterFiles files = locateFiles(candidate.dir, candidate.id);
		if (!fs::exists(files.cg) && !fs::exists(files.pal) && !fs::exists(files.pat) && !fs::exists(files.ha6))
			continue;
		seen.insert(candidate.id);
		int number = -1;
		std::string name;
		std::string detail;
		describeCharacterId(candidate.id, number, name, &detail);
		JsonValue item = jObj();
		put(item, "character_id", jStr(candidate.id));
		put(item, "number", jInt(number));
		put(item, "name", jStr(name));
		put(item, "dir", jStr(absoluteNormalized(candidate.dir)));
		JsonValue fileArray = jArr();
		const char* const exts[] = { "cg", "pal", "pat", "ha6" };
		const std::string paths[] = { files.cg, files.pal, files.pat, files.ha6 };
		bool complete = true;
		for (int i = 0; i < 4; ++i)
		{
			JsonValue file = fileInfo(paths[i], includeHashes);
			put(file, "extension", jStr(exts[i]));
			push(fileArray, file);
			if (!file.boolOr("present", false))
				complete = false;
		}
		put(item, "files", fileArray);
		put(item, "complete", jBool(complete));
		push(characters, item);
	}

	std::vector<std::string> missing;
	for (size_t i = 0; i < characterNames().size(); ++i)
	{
		const std::string id = characterIdForNumber(static_cast<int>(i));
		if (seen.count(id) == 0)
			missing.push_back(id);
	}
	JsonValue missingArray = jArr();
	for (const std::string& id : missing)
		push(missingArray, jStr(id));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "assets_root", jStr(absoluteNormalized(root)));
	put(out, "found_count", jUInt(characters.array.size()));
	put(out, "characters", characters);
	put(out, "missing_known_ids", missingArray);
	put(out, "include_hashes", jBool(includeHashes));
	put(out, "note", jStr("Discovery only checks which original files exist on disk; use character_inspect and the audit report for compatibility evidence."));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult characterInspect(const JsonValue& args, ToolContext&)
{
	const std::string id = needString(args, "character_id");
	int number = -1;
	std::string displayName;
	std::string error;
	if (!describeCharacterId(id, number, displayName, &error))
		throw ToolFailure("character_inspect: " + error);
	const std::string canonical = characterIdForNumber(number);

	std::string dir = optString(args, "character_dir");
	if (dir.empty())
	{
		const std::string assetsRoot = needString(args, "assets_root");
		std::vector<std::string> candidates = {
			fs::join(assetsRoot, canonical),
			fs::join(fs::join(assetsRoot, "data"), canonical),
			fs::join(fs::join(assetsRoot, "data"), displayName),
			fs::join(assetsRoot, displayName)
		};
		for (const std::string& candidate : candidates)
		{
			if (fs::isDirectory(candidate))
			{
				dir = candidate;
				break;
			}
		}
		if (dir.empty())
			throw ToolFailure("character_inspect: cannot find a folder for " + canonical +
				" under assets_root (checked <assets_root>/" + canonical + " and <assets_root>/data/" + canonical + ")");
	}
	if (!fs::isDirectory(dir))
		throw ToolFailure("character_inspect: character_dir is not a directory: " + dir);

	CharacterFiles files = locateFiles(dir, canonical);
	if (!fs::exists(files.cg))
		throw ToolFailure("character_inspect: missing " + canonical + ".cg in " + dir);
	const bool includeHashes = optBool(args, "include_hashes", false);
	const int64_t rawSequences = optInt(args, "max_sequences", 10);
	const size_t maxSequences = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(100, rawSequences)));

	const bool hasPal = fs::exists(files.pal);
	const bool hasPat = fs::exists(files.pat);
	const bool hasHa6 = fs::exists(files.ha6);

	CharacterCatalog catalog;
	error.clear();
	if (!buildCatalog(files.cg, hasPal ? files.pal : std::string(), hasPat ? files.pat : std::string(),
		hasHa6 ? files.ha6 : std::string(), catalog, &error))
		throw ToolFailure("character_inspect: " + error);

	size_t editable = 0, unsupported = 0, unused = 0, referenced = 0, referencedEditable = 0, animated = 0;
	for (const SpriteEntry& sprite : catalog.sprites)
	{
		if (sprite.editable) ++editable; else ++unsupported;
		if (sprite.unused) ++unused;
		if (sprite.referenced)
		{
			++referenced;
			if (sprite.editable) ++referencedEditable;
			if (!sprite.usages.empty()) ++animated;
		}
	}

	JsonValue filesJson = jObj();
	put(filesJson, "cg", fileInfo(files.cg, includeHashes));
	put(filesJson, "pal", fileInfo(files.pal, includeHashes));
	put(filesJson, "pat", fileInfo(files.pat, includeHashes));
	put(filesJson, "ha6", fileInfo(files.ha6, includeHashes));

	JsonValue cg = jObj();
	put(cg, "file_bytes", jUInt(catalog.cgStats.fileBytes));
	put(cg, "image_count", jUInt(catalog.cgStats.imageCount));
	put(cg, "pages", jUInt(catalog.cgStats.pages));
	put(cg, "unused_images", jUInt(catalog.cgStats.unusedImages));
	put(cg, "unsupported_images", jUInt(catalog.cgStats.unsupportedImages));
	put(cg, "pixel_bytes", jUInt(catalog.cgStats.pixelBytes));
	put(cg, "alignment_count", jUInt(catalog.cgStats.alignCount));
	put(cg, "overlapping_spans", jUInt(catalog.cgStats.overlappingSpans));
	put(cg, "out_of_bounds_spans", jUInt(catalog.cgStats.outOfBoundsSpans));
	put(cg, "in_place_safe", jBool(catalog.cgStats.inPlaceSafe));
	put(cg, "table_unknown", jUInt(catalog.cgStats.tableUnknown));

	JsonValue sequences = jArr();
	const size_t shown = std::min(maxSequences, catalog.sequences.size());
	for (size_t i = 0; i < shown; ++i)
	{
		const SequenceSummary& seq = catalog.sequences[i];
		JsonValue item = jObj();
		put(item, "id", jUInt(seq.id));
		put(item, "code", jStr(asciiPreview(seq.rawName)));
		put(item, "name", jStr(seq.name.empty() ? asciiPreview(seq.rawName) : seq.name));
		put(item, "frame_count", jInt(seq.frameCount));
		put(item, "cg_layer_count", jInt(seq.cgLayerCount));
		put(item, "pat_layer_count", jInt(seq.patLayerCount));
		put(item, "total_duration", jInt(seq.totalDuration));
		put(item, "unique_sprites", jUInt(seq.spriteIds.size()));
		push(sequences, item);
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "character_id", jStr(catalog.characterId));
	put(out, "number", jInt(number));
	put(out, "name", jStr(catalog.characterName));
	put(out, "folder", jStr(catalog.characterFolder));
	put(out, "dir", jStr(absoluteNormalized(dir)));
	put(out, "files", filesJson);
	put(out, "cg", cg);
	JsonValue extra = jObj();
	put(extra, "editable", jUInt(editable));
	put(extra, "unsupported", jUInt(unsupported));
	put(extra, "unused", jUInt(unused));
	put(extra, "referenced", jUInt(referenced));
	put(extra, "referenced_editable", jUInt(referencedEditable));
	put(extra, "animated", jUInt(animated));
	put(out, "sprite_summary", extra);

	JsonValue palette = jObj();
	put(palette, "stock_rows", jInt(catalog.stockPaletteRows));
	put(palette, "preview_from_stock", jBool(catalog.previewPaletteFromStock));
	put(out, "palette", palette);

	JsonValue pat = jObj();
	put(pat, "patterns", jUInt(catalog.patPatterns));
	put(pat, "parts", jUInt(catalog.patParts));
	put(pat, "atlases", jUInt(catalog.patAtlases));
	put(pat, "layer_uses", jUInt(catalog.patLayerUses));
	put(pat, "read_only", jBool(true));
	put(out, "pat", pat);

	JsonValue ha6 = jObj();
	put(ha6, "sequence_count", jUInt(catalog.sequences.size()));
	put(ha6, "shown_sequences", jUInt(shown));
	put(ha6, "sequences_truncated", jBool(catalog.sequences.size() > shown));
	put(ha6, "invalid_cg_references", jUInt(catalog.invalidCgReferences));
	put(ha6, "read_only", jBool(true));
	put(ha6, "sequences", sequences);
	put(out, "ha6", ha6);
	put(out, "requires_in_game_validation", jBool(true));
	put(out, "note", jStr("Structural evidence only. In-game behavior (selection, animations, transparency) is not verified by this tool."));
	ToolResult result;
	result.structured = out;
	result.text = canonical + " " + catalog.characterName + ": " + std::to_string(catalog.sprites.size()) +
		" sprites, " + std::to_string(catalog.sequences.size()) + " sequences, in_place_safe=" +
		(catalog.cgStats.inPlaceSafe ? "true" : "false");
	return result;
}

std::string statusCountKey(const std::string& status)
{
	std::string key;
	for (const char c : status)
	{
		const unsigned char u = static_cast<unsigned char>(c);
		if (std::isalnum(u))
			key.push_back(static_cast<char>(std::tolower(u)));
		else if (!key.empty() && key.back() != '_')
			key.push_back('_');
	}
	return key;
}

ToolResult characterAuditReport(const JsonValue& args, ToolContext&)
{
	const std::string reportPath = needString(args, "report_path");
	const std::string filterStatus = optString(args, "status");
	JsonValue report;
	std::string error;
	if (!JsonValue::parseFile(reportPath, report, &error))
		throw ToolFailure("character_audit_report: " + error);
	if (!report.isObject())
		throw ToolFailure("character_audit_report: report root must be a JSON object");
	const JsonValue* const characters = report.find("characters");
	if (characters == nullptr || !characters->isArray())
		throw ToolFailure("character_audit_report: report is missing the 'characters' array (expected output of uni2-sprite-audit)");

	std::map<std::string, size_t> byStatus;
	JsonValue entries = jArr();
	for (const JsonValue& c : characters->array)
	{
		if (!c.isObject())
			continue;
		const std::string status = c.stringOr("status", "desconhecido");
		++byStatus[status];
		if (!filterStatus.empty() && status != filterStatus)
			continue;
		JsonValue item = jObj();
		put(item, "character_id", jStr(c.stringOr("character")));
		put(item, "name", jStr(c.stringOr("name")));
		put(item, "folder", jStr(c.stringOr("folder")));
		put(item, "status", jStr(status));
		put(item, "pipeline_ok", jBool(c.boolOr("pipeline_ok", false)));
		put(item, "package_ok", jBool(c.boolOr("package_ok", false)));
		put(item, "edit_ok", jBool(c.boolOr("edit_ok", false)));
		put(item, "error", jStr(c.stringOr("error")));
		put(item, "error_stage", jStr(c.stringOr("error_stage")));
		if (const JsonValue* const catalog = c.find("catalog"); catalog != nullptr && catalog->isObject())
		{
			put(item, "images", jUInt(static_cast<uint64_t>(std::max<int64_t>(0, catalog->intOr("images", 0)))));
			put(item, "sequences", jUInt(static_cast<uint64_t>(std::max<int64_t>(0, catalog->intOr("sequences", 0)))));
		}
		if (const JsonValue* const pipeline = c.find("pipeline"); pipeline != nullptr && pipeline->isObject())
		{
			put(item, "no_edit_byte_identical", jBool(pipeline->boolOr("no_edit_byte_identical", false)));
			put(item, "changed_bytes", jUInt(static_cast<uint64_t>(std::max<int64_t>(0, pipeline->intOr("changed_bytes", 0)))));
			put(item, "package_valid", jBool(pipeline->boolOr("package_valid", false)));
		}
		push(entries, item);
	}

	JsonValue byStatusJson = jObj();
	for (const auto& entry : byStatus)
		put(byStatusJson, statusCountKey(entry.first), jUInt(entry.second));
	JsonValue summary = jObj();
	put(summary, "total", jUInt(characters->array.size()));
	put(summary, "returned", jUInt(entries.array.size()));
	put(summary, "by_status", byStatusJson);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "report_path", jStr(absoluteNormalized(reportPath)));
	put(out, "tool", jStr(report.stringOr("tool")));
	put(out, "generator", jStr(report.stringOr("generator")));
	put(out, "filter_status", jStr(filterStatus));
	put(out, "summary", summary);
	put(out, "characters", entries);
	put(out, "note", jStr("Statuses come from the supplied audit report; only 'suportado' means the full offline pipeline and package validation passed. In-game validation is tracked separately."));
	ToolResult result;
	result.structured = out;
	result.text = "audit report: " + std::to_string(characters->array.size()) + " characters";
	return result;
}

} // namespace

void registerCharacterTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "character_list";
		tool.title = "List catalogued playable characters";
		tool.domain = "characters";
		tool.description =
			"Return the static catalog of playable character ids (chr000..chr027), names and folder "
			"names known to the core. Read-only; does not scan disk and does not imply compatibility.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {},
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "count": {"type": "integer"},
    "characters": {"type": "array", "items": {"type": "object"}}, "note": {"type": "string"}
  },
  "required": ["ok", "count", "characters"],
  "additionalProperties": true
}
)JSON");
		tool.handler = characterList;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "character_discover";
		tool.title = "Discover character files on disk";
		tool.domain = "characters";
		tool.description =
			"Scan an assets folder for chrNNN directories (directly or under data/) and report which original "
			".cg/.pal/.pat/.ha6 files exist with sizes and optional SHA-256 hashes. Read-only; never modifies files.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "assets_root": {"type": "string", "minLength": 1, "description": "Folder containing chrNNN/ directories, or a data/ folder containing chrNNN/"},
    "include_hashes": {"type": "boolean", "description": "Compute SHA-256 for each present file (default false; slow on large archives)"}
  },
  "required": ["assets_root"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "assets_root": {"type": "string"}, "found_count": {"type": "integer"},
    "characters": {"type": "array", "items": {"type": "object"}},
    "missing_known_ids": {"type": "array", "items": {"type": "string"}},
    "include_hashes": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "assets_root", "found_count", "characters", "missing_known_ids"],
  "additionalProperties": true
}
)JSON");
		tool.handler = characterDiscover;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "character_inspect";
		tool.title = "Inspect one character's original files";
		tool.domain = "characters";
		tool.description =
			"Locate one character's original files (by assets_root + character_id or explicit character_dir) and "
			"build the full read-only catalog: .cg image/editability/safety stats, sprite-to-animation usage "
			"from .ha6, .pat metadata counts and stock palette rows. Fails with a clear message when a file "
			"cannot be parsed. Does not imply in-game validation.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "character_id": {"type": "string", "minLength": 6, "maxLength": 6, "description": "Character id such as chr007"},
    "assets_root": {"type": "string", "description": "Assets root containing chrNNN/ or data/chrNNN/; required unless character_dir is given"},
    "character_dir": {"type": "string", "description": "Direct path to the folder containing chrNNN.cg/.pal/.pat/.ha6 (overrides assets_root lookup)"},
    "include_hashes": {"type": "boolean", "description": "Include SHA-256 of original files (default false)"},
    "max_sequences": {"type": "integer", "minimum": 0, "maximum": 100, "description": "Sequences to include (default 10)"}
  },
  "required": ["character_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "character_id": {"type": "string"}, "number": {"type": "integer"},
    "name": {"type": "string"}, "folder": {"type": "string"}, "dir": {"type": "string"},
    "files": {"type": "object"}, "cg": {"type": "object"},
    "sprite_summary": {"type": "object"}, "palette": {"type": "object"}, "pat": {"type": "object"},
    "ha6": {"type": "object"}, "requires_in_game_validation": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "character_id", "name", "files", "cg", "sprite_summary", "palette", "pat", "ha6"],
  "additionalProperties": true
}
)JSON");
		tool.handler = characterInspect;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "character_audit_report";
		tool.title = "Summarize compatibility audit report";
		tool.domain = "characters";
		tool.description =
			"Read a JSON report produced by uni2-sprite-audit and return the per-character compatibility "
			"matrix rows, optional status filter, and status counts. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "report_path": {"type": "string", "minLength": 1, "description": "Path to the report.json written by uni2-sprite-audit"},
    "status": {"type": "string", "description": "Optional exact status filter (e.g. 'suportado', 'parcialmente suportado', 'em investigacao')"}
  },
  "required": ["report_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "report_path": {"type": "string"}, "tool": {"type": "string"},
    "generator": {"type": "string"}, "filter_status": {"type": "string"},
    "summary": {"type": "object"}, "characters": {"type": "array", "items": {"type": "object"}},
    "note": {"type": "string"}
  },
  "required": ["ok", "report_path", "summary", "characters"],
  "additionalProperties": true
}
)JSON");
		tool.handler = characterAuditReport;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
