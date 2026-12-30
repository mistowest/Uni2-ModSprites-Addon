#include "McpInternal.h"

#include "sprite/Fs.h"
#include "sprite/PalFile.h"
#include "sprite/Project.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <array>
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

JsonValue colorArray(const std::array<uint8_t, 1024>& palette, int maxColors)
{
	JsonValue colors = jArr();
	const int count = std::max(0, std::min(256, maxColors));
	for (int i = 0; i < count; ++i)
	{
		JsonValue color = jObj();
		put(color, "index", jInt(i));
		put(color, "r", jInt(palette[static_cast<size_t>(i) * 4 + 0]));
		put(color, "g", jInt(palette[static_cast<size_t>(i) * 4 + 1]));
		put(color, "b", jInt(palette[static_cast<size_t>(i) * 4 + 2]));
		put(color, "a", jInt(palette[static_cast<size_t>(i) * 4 + 3]));
		push(colors, color);
	}
	return colors;
}

size_t uniqueColors(const std::array<uint8_t, 1024>& palette, bool skipIndexZero)
{
	std::set<std::array<uint8_t, 4>> unique;
	for (int i = skipIndexZero ? 1 : 0; i < 256; ++i)
	{
		const size_t o = static_cast<size_t>(i) * 4;
		unique.insert({ palette[o], palette[o + 1], palette[o + 2], palette[o + 3] });
	}
	return unique.size();
}

ToolResult paletteProjectInfo(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t rawColors = optInt(args, "max_colors", 32);
	const int maxColors = static_cast<int>(std::max<int64_t>(0, std::min<int64_t>(256, rawColors)));
	const Project project = loadChecked(dir, "palette_project_info");
	const std::array<uint8_t, 1024> palette = activePalette(project);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	put(out, "mode", jStr(project.hasCustomPalette ? "custom" : "stock_or_embedded"));
	put(out, "custom_palette", jBool(project.hasCustomPalette));
	put(out, "preview_from_stock", jBool(project.catalog.previewPaletteFromStock));
	put(out, "stock_rows", jInt(project.catalog.stockPaletteRows));
	put(out, "name", jStr(project.hasCustomPalette ? project.customPaletteInfo.name : std::string()));
	put(out, "creator", jStr(project.hasCustomPalette ? project.customPaletteInfo.creator : std::string()));
	put(out, "description", jStr(project.hasCustomPalette ? project.customPaletteInfo.description : std::string()));
	put(out, "custom_palette_path", jStr(project.hasCustomPalette ? fs::join(project.root, "palette/palette.pal") : std::string()));
	put(out, "unique_opaque_colors_1_to_255", jUInt(uniqueColors(palette, true)));
	put(out, "colors", colorArray(palette, maxColors));
	put(out, "colors_truncated", jBool(maxColors < 256));
	put(out, "note", jStr("Index 0 is always transparent when sprites are rendered. Active palette precedence: project custom .pal, stock .pal row 0, embedded .cg palette."));
	ToolResult result;
	result.structured = out;
	result.text = std::string("palette mode: ") + (project.hasCustomPalette ? "custom" : "stock/embedded");
	return result;
}

ToolResult paletteSetProject(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string palPath = needString(args, "pal_path");
	if (!fs::exists(palPath) || fs::isDirectory(palPath))
		throw ToolFailure("palette_set_project: pal_path does not exist or is a directory: " + palPath);
	Project project = loadChecked(dir, "palette_set_project");
	std::string error;
	if (!setProjectPalette(project, palPath, &error))
		throw ToolFailure("palette_set_project: " + error);
	const std::array<uint8_t, 1024> palette = activePalette(project);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "mode", jStr("custom"));
	put(out, "custom_palette", jBool(true));
	put(out, "name", jStr(project.customPaletteInfo.name));
	put(out, "creator", jStr(project.customPaletteInfo.creator));
	put(out, "description", jStr(project.customPaletteInfo.description));
	put(out, "palette_path", jStr(fs::join(project.root, "palette/palette.pal")));
	put(out, "sha256", jStr(sha256Hex(project.customPaletteBytes)));
	put(out, "unique_opaque_colors_1_to_255", jUInt(uniqueColors(palette, true)));
	put(out, "writes_performed", jBool(true));
	put(out, "note", jStr("Saved palette/palette.pal and updated project.json. Sprites are stored as indices, so existing edits are preserved; variations built from the project will include this palette."));
	ToolResult result;
	result.structured = out;
	result.text = "applied custom palette '" + project.customPaletteInfo.name + "' to project";
	return result;
}

ToolResult paletteClearProject(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	Project project = loadChecked(dir, "palette_clear_project");
	const bool had = project.hasCustomPalette;
	std::string error;
	if (!clearProjectPalette(project, &error))
		throw ToolFailure("palette_clear_project: " + error);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "mode", jStr("stock_or_embedded"));
	put(out, "custom_palette", jBool(false));
	put(out, "preview_from_stock", jBool(project.catalog.previewPaletteFromStock));
	put(out, "stock_rows", jInt(project.catalog.stockPaletteRows));
	put(out, "had_custom_palette", jBool(had));
	put(out, "writes_performed", jBool(had));
	JsonValue outNote = jStr("Project reverted to stock .pal row 0 (or embedded .cg palette when no stock row exists).");
	put(out, "note", outNote);
	ToolResult result;
	result.structured = out;
	result.text = had ? "cleared custom palette; project uses stock/embedded palette" : "project had no custom palette";
	return result;
}

ToolResult paletteWriteCustom(const JsonValue& args, ToolContext&)
{
	const std::string outputPath = needString(args, "output_path");
	const std::string basePal = needString(args, "base_pal_path");
	const JsonValue& updates = needArray(args, "colors");
	if (updates.array.empty())
		throw ToolFailure("palette_write_custom: colors must contain at least one {index,r,g,b} entry");
	if (updates.array.size() > 255)
		throw ToolFailure("palette_write_custom: at most 255 colour updates are allowed");
	const bool overwrite = optBool(args, "overwrite", false);
	const bool confirmOverwrite = optBool(args, "confirm_overwrite", false);

	if (looksLikeGameDataPath(outputPath))
		throw ToolFailure("palette_write_custom: refusing to write inside a game data/chrNNN path: " + outputPath);
	if (fs::extension(outputPath) != ".pal")
		throw ToolFailure("palette_write_custom: output_path must end with .pal");
	if (fs::isDirectory(outputPath))
		throw ToolFailure("palette_write_custom: output_path is a directory: " + outputPath);
	if (fs::exists(outputPath) && !(overwrite && confirmOverwrite))
		throw ToolFailure("palette_write_custom: output_path already exists (" + absoluteNormalized(outputPath) +
			"); pass overwrite=true and confirm_overwrite=true to replace it");
	if (!fs::exists(basePal) || fs::isDirectory(basePal))
		throw ToolFailure("palette_write_custom: base_pal_path does not exist or is a directory: " + basePal);

	std::vector<uint8_t> baseBytes;
	std::string error;
	if (!fs::readFile(basePal, baseBytes, &error))
		throw ToolFailure("palette_write_custom: " + error);
	PaletteRow row;
	PaletteInfo info;
	PaletteSet stock;
	std::string stockError, customError;
	if (pal::loadStock(baseBytes, stock, &stockError) && !stock.rows.empty() &&
		baseBytes.size() == 16 + stock.count() * 1024u)
	{
		row = stock.rows[0];
		info.name = optString(args, "name", fs::stem(outputPath));
	}
	else if (pal::parseFile(baseBytes, row, &info, &customError))
	{
		if (hasKey(args, "name")) info.name = optString(args, "name");
	}
	else
	{
		throw ToolFailure("palette_write_custom: base_pal_path is neither a stock .pal nor a UNI2-IM custom .pal (" +
			stockError + "; " + customError + ")");
	}
	if (hasKey(args, "creator")) info.creator = optString(args, "creator");
	if (hasKey(args, "description")) info.description = optString(args, "description");
	if (info.name.empty()) info.name = fs::stem(outputPath);

	int changed = 0;
	for (size_t i = 0; i < updates.array.size(); ++i)
	{
		const JsonValue& u = updates.array[i];
		const std::string prefix = "colors[" + std::to_string(i) + "]";
		if (!u.isObject())
			throw ToolFailure(prefix + " must be an object {index,r,g,b}");
		const JsonValue* const iv = u.find("index");
		const JsonValue* const rv = u.find("r");
		const JsonValue* const gv = u.find("g");
		const JsonValue* const bv = u.find("b");
		if (iv == nullptr || rv == nullptr || gv == nullptr || bv == nullptr ||
			!iv->isNumber() || !rv->isNumber() || !gv->isNumber() || !bv->isNumber())
			throw ToolFailure(prefix + " requires numeric index, r, g and b");
		const int64_t index = static_cast<int64_t>(iv->number);
		const int64_t r = static_cast<int64_t>(rv->number);
		const int64_t g = static_cast<int64_t>(gv->number);
		const int64_t b = static_cast<int64_t>(bv->number);
		if (index != iv->number || r != rv->number || g != gv->number || b != bv->number)
			throw ToolFailure(prefix + " index/r/g/b must be integers");
		if (index < 1 || index > 255)
			throw ToolFailure(prefix + " index must be 1..255 (index 0 is always transparent)");
		if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
			throw ToolFailure(prefix + " r/g/b must be 0..255");
		const size_t o = static_cast<size_t>(index) * 4;
		if (row.bytes[o] != static_cast<uint8_t>(r) || row.bytes[o + 1] != static_cast<uint8_t>(g) ||
			row.bytes[o + 2] != static_cast<uint8_t>(b))
			++changed;
		row.bytes[o] = static_cast<uint8_t>(r);
		row.bytes[o + 1] = static_cast<uint8_t>(g);
		row.bytes[o + 2] = static_cast<uint8_t>(b);
		row.bytes[o + 3] = 255;
	}

	const std::vector<uint8_t> serialized = pal::serializeFile(row, info);
	if (!fs::createDirectories(fs::parent(fs::absolute(outputPath)), &error))
		throw ToolFailure("palette_write_custom: " + error);
	if (!fs::writeFile(outputPath, serialized, &error))
		throw ToolFailure("palette_write_custom: " + error);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "output_path", jStr(absoluteNormalized(outputPath)));
	put(out, "base_pal_path", jStr(absoluteNormalized(basePal)));
	put(out, "name", jStr(info.name));
	put(out, "creator", jStr(info.creator));
	put(out, "description", jStr(info.description));
	put(out, "bytes", jUInt(serialized.size()));
	put(out, "sha256", jStr(sha256Hex(serialized)));
	put(out, "changed_indices", jInt(changed));
	put(out, "unique_opaque_colors_1_to_255", jUInt(uniqueColors(row.bytes, true)));
	put(out, "overwrote_existing", jBool(overwrite && fs::exists(outputPath)));
	put(out, "writes_performed", jBool(true));
	ToolResult result;
	result.structured = out;
	result.text = "wrote custom palette '" + info.name + "' (" + std::to_string(serialized.size()) + " bytes) to " + absoluteNormalized(outputPath);
	return result;
}

} // namespace

void registerPaletteTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "palette_project_info";
		tool.title = "Inspect project palette";
		tool.domain = "palettes";
		tool.description =
			"Describe the active palette of a project: custom .pal vs stock/embedded mode, metadata, stock "
			"row count, unique colour count and a bounded sample of colour entries. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "max_colors": {"type": "integer", "minimum": 0, "maximum": 256, "description": "Number of colour entries to return (default 32)"}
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
    "mode": {"type": "string"}, "custom_palette": {"type": "boolean"}, "preview_from_stock": {"type": "boolean"},
    "stock_rows": {"type": "integer"}, "name": {"type": "string"},
    "unique_opaque_colors_1_to_255": {"type": "integer"},
    "colors": {"type": "array", "items": {"type": "object"}}, "colors_truncated": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "mode", "custom_palette", "stock_rows", "colors"],
  "additionalProperties": true
}
)JSON");
		tool.handler = paletteProjectInfo;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "palette_write_custom";
		tool.title = "Create UNI2-IM custom .pal";
		tool.domain = "palettes";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes one UNI2-IM custom .pal file to output_path (never game data/chrNNN); existing files need overwrite+confirm_overwrite";
		tool.description =
			"Create a UNI2-IM custom palette file from a stock .pal (row 0) or existing custom .pal plus RGB "
			"overrides for indices 1..255 (index 0 stays transparent). Writes only to an explicit non-game "
			"output path; existing files require overwrite=true and confirm_overwrite=true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "output_path": {"type": "string", "minLength": 1, "description": "Destination .pal file outside game data paths"},
    "base_pal_path": {"type": "string", "minLength": 1, "description": "Stock .pal (uses row 0) or existing custom .pal"},
    "colors": {
      "type": "array", "minItems": 1, "maxItems": 255,
      "items": {
        "type": "object",
        "properties": {
          "index": {"type": "integer", "minimum": 1, "maximum": 255},
          "r": {"type": "integer", "minimum": 0, "maximum": 255},
          "g": {"type": "integer", "minimum": 0, "maximum": 255},
          "b": {"type": "integer", "minimum": 0, "maximum": 255}
        },
        "required": ["index", "r", "g", "b"],
        "additionalProperties": false
      }
    },
    "name": {"type": "string"}, "creator": {"type": "string"}, "description": {"type": "string"},
    "overwrite": {"type": "boolean"}, "confirm_overwrite": {"type": "boolean"}
  },
  "required": ["output_path", "base_pal_path", "colors"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "output_path": {"type": "string"}, "base_pal_path": {"type": "string"},
    "name": {"type": "string"}, "creator": {"type": "string"}, "description": {"type": "string"},
    "bytes": {"type": "integer"}, "sha256": {"type": "string"}, "changed_indices": {"type": "integer"},
    "unique_opaque_colors_1_to_255": {"type": "integer"}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "output_path", "bytes", "sha256", "changed_indices", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = paletteWriteCustom;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "palette_set_project";
		tool.title = "Apply custom palette to project";
		tool.domain = "palettes";
		tool.readOnly = false;
		tool.idempotent = true;
		tool.writes = "Writes <project_dir>/palette/palette.pal and updates project.json; never modifies original/";
		tool.description =
			"Apply a UNI2-IM custom .pal file as the project's active palette (saved in palette/palette.pal and "
			"referenced by project.json). Sprites are stored as palette indices, so saved edits are preserved; "
			"previews and future variation packages use the new palette. Read-only on the source .pal.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "pal_path": {"type": "string", "minLength": 1, "description": "Custom .pal file to apply"}
  },
  "required": ["project_dir", "pal_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "mode": {"type": "string"},
    "custom_palette": {"type": "boolean"}, "name": {"type": "string"}, "creator": {"type": "string"},
    "palette_path": {"type": "string"}, "sha256": {"type": "string"},
    "unique_opaque_colors_1_to_255": {"type": "integer"}, "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "mode", "custom_palette", "palette_path", "sha256", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = paletteSetProject;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "palette_clear_project";
		tool.title = "Revert project to stock palette";
		tool.domain = "palettes";
		tool.readOnly = false;
		tool.idempotent = true;
		tool.writes = "Removes <project_dir>/palette/palette.pal when present and updates project.json; never modifies original/";
		tool.description =
			"Remove the project's custom palette and fall back to the stock .pal row 0 (or the embedded .cg "
			"palette if no stock row exists). Saved sprite edits are unaffected.";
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
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "mode": {"type": "string"},
    "custom_palette": {"type": "boolean"}, "preview_from_stock": {"type": "boolean"},
    "stock_rows": {"type": "integer"}, "had_custom_palette": {"type": "boolean"},
    "writes_performed": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "mode", "custom_palette", "stock_rows", "had_custom_palette", "writes_performed"],
  "additionalProperties": true
}
)JSON");
		tool.handler = paletteClearProject;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
