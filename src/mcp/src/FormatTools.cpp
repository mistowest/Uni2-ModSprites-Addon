#include "McpInternal.h"

#include "sprite/CgFile.h"
#include "sprite/Fs.h"
#include "sprite/Ha6File.h"
#include "sprite/PalFile.h"
#include "sprite/PatFile.h"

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

JsonValue cgImageBrief(const CgFile& cg, size_t index)
{
	const CgImageInfo& info = cg.image(index);
	JsonValue image = jObj();
	put(image, "id", jUInt(index));
	put(image, "name", jStr(info.name));
	put(image, "type_id", jInt(info.typeId));
	put(image, "bpp", jInt(info.bpp));
	put(image, "width", jInt(info.width()));
	put(image, "height", jInt(info.height()));
	put(image, "bounds_x1", jInt(info.boundsX1));
	put(image, "bounds_y1", jInt(info.boundsY1));
	put(image, "bounds_x2", jInt(info.boundsX2));
	put(image, "bounds_y2", jInt(info.boundsY2));
	put(image, "editable", jBool(info.supported));
	put(image, "unused", jBool(info.unused));
	put(image, "pixel_offset", jUInt(info.pixelOffset));
	put(image, "alignment_count", jUInt(cg.imageAlignments(index).size()));
	put(image, "issue", jStr(info.issue));
	return image;
}

std::vector<uint8_t> readBinary(const std::string& path, const std::string& what)
{
	std::vector<uint8_t> bytes;
	std::string error;
	if (!fs::readFile(path, bytes, &error))
		throw ToolFailure(what + ": " + error);
	return bytes;
}

ToolResult inspectCg(const JsonValue& args, ToolContext&)
{
	const std::string path = needString(args, "path");
	const bool includeImages = optBool(args, "include_images", false);
	const int64_t maxImages = std::max<int64_t>(0, std::min<int64_t>(500, optInt(args, "max_images", 25)));
	const std::vector<uint8_t> bytes = readBinary(path, "format_inspect_cg");

	CgFile cg;
	std::string error;
	if (!cg.parse(bytes, &error))
		throw ToolFailure("format_inspect_cg: cannot parse .cg: " + error);
	const CgFormatStats& stats = cg.stats();
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(path)));
	put(out, "file_bytes", jUInt(stats.fileBytes));
	put(out, "image_count", jUInt(stats.imageCount));
	put(out, "pages", jUInt(stats.pages));
	put(out, "unused_images", jUInt(stats.unusedImages));
	put(out, "unsupported_images", jUInt(stats.unsupportedImages));
	put(out, "pixel_bytes", jUInt(stats.pixelBytes));
	put(out, "alignment_count", jUInt(stats.alignCount));
	put(out, "overlapping_spans", jUInt(stats.overlappingSpans));
	put(out, "out_of_bounds_spans", jUInt(stats.outOfBoundsSpans));
	put(out, "in_place_safe", jBool(stats.inPlaceSafe));
	put(out, "table_unknown", jUInt(stats.tableUnknown));

	if (includeImages)
	{
		JsonValue images = jArr();
		const size_t limit = std::min<size_t>(cg.imageCount(), static_cast<size_t>(maxImages));
		for (size_t i = 0; i < limit; ++i)
			push(images, cgImageBrief(cg, i));
		put(out, "images", images);
		put(out, "images_truncated", jBool(cg.imageCount() > limit));
	}
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult inspectCgImage(const JsonValue& args, ToolContext&)
{
	const std::string path = needString(args, "path");
	const int64_t imageId = optInt(args, "image_id", -1);
	const bool includeHistogram = optBool(args, "include_histogram", true);
	const std::vector<uint8_t> bytes = readBinary(path, "format_inspect_cg_image");

	CgFile cg;
	std::string error;
	if (!cg.parse(bytes, &error))
		throw ToolFailure("format_inspect_cg_image: cannot parse .cg: " + error);
	if (imageId < 0 || static_cast<size_t>(imageId) >= cg.imageCount())
		throw ToolFailure("image_id " + std::to_string(imageId) + " is out of range 0.." +
			std::to_string(cg.imageCount() == 0 ? 0 : cg.imageCount() - 1));

	const size_t index = static_cast<size_t>(imageId);
	const CgImageInfo& info = cg.image(index);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(path)));
	put(out, "image", cgImageBrief(cg, index));

	JsonValue alignments = jArr();
	for (const CgAlignmentInfo& a : cg.imageAlignments(index))
	{
		JsonValue item = jObj();
		put(item, "x", jInt(a.x));
		put(item, "y", jInt(a.y));
		put(item, "width", jInt(a.width));
		put(item, "height", jInt(a.height));
		put(item, "source_x", jInt(a.sourceX));
		put(item, "source_y", jInt(a.sourceY));
		put(item, "source_image", jInt(a.sourceImage));
		put(item, "copy_flag", jInt(a.copyFlag));
		put(item, "data_offset", jUInt(a.dataOffset));
		push(alignments, item);
	}
	put(out, "alignments", alignments);

	JsonValue spans = jArr();
	for (const auto& span : cg.imageSpans(index))
	{
		JsonValue item = jObj();
		put(item, "begin", jUInt(span.first));
		put(item, "end", jUInt(span.second));
		push(spans, item);
	}
	put(out, "spans", spans);

	if (!info.supported)
	{
		put(out, "decoded", jBool(false));
		put(out, "reason", jStr(info.issue.empty() ? "image is not editable" : info.issue));
	}
	else
	{
		CgBitmap bitmap;
		if (!cg.readImage(index, bitmap, &error))
			throw ToolFailure("format_inspect_cg_image: cannot decode image: " + error);
		put(out, "decoded", jBool(true));
		std::array<uint32_t, 256> histogram = {};
		size_t transparent = 0;
		for (uint8_t pixel : bitmap.pixels)
		{
			++histogram[pixel];
			if (pixel == 0)
				++transparent;
		}
		put(out, "pixel_count", jUInt(bitmap.pixels.size()));
		put(out, "transparent_pixels", jUInt(transparent));
		put(out, "nonzero_pixels", jUInt(bitmap.pixels.size() - transparent));
		if (includeHistogram)
		{
			JsonValue hist = jArr();
			for (int i = 0; i < 256; ++i)
			{
				if (histogram[static_cast<size_t>(i)] == 0)
					continue;
				JsonValue entry = jObj();
				put(entry, "index", jInt(i));
				put(entry, "count", jUInt(histogram[static_cast<size_t>(i)]));
				push(hist, entry);
			}
			put(out, "histogram", hist);
		}
	}
	ToolResult result;
	result.structured = out;
	return result;
}

JsonValue paletteSamples(const PaletteRow& row, int count)
{
	JsonValue colors = jArr();
	for (int i = 0; i < count; ++i)
	{
		JsonValue color = jObj();
		put(color, "index", jInt(i));
		put(color, "r", jInt(row.red(i)));
		put(color, "g", jInt(row.green(i)));
		put(color, "b", jInt(row.blue(i)));
		put(color, "a", jInt(row.alpha(i)));
		push(colors, color);
	}
	return colors;
}

ToolResult inspectPalette(const JsonValue& args, ToolContext&)
{
	const std::string path = needString(args, "path");
	const int64_t rawColors = optInt(args, "max_colors", 16);
	const int maxColors = static_cast<int>(std::max<int64_t>(0, std::min<int64_t>(256, rawColors)));
	const std::vector<uint8_t> bytes = readBinary(path, "format_inspect_palette");

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(path)));
	put(out, "file_bytes", jUInt(bytes.size()));

	PaletteSet stock;
	std::string stockError;
	const bool stockOk = pal::loadStock(bytes, stock, &stockError);
	PaletteRow custom;
	PaletteInfo info;
	std::string customError;
	const bool customOk = pal::parseFile(bytes, custom, &info, &customError);

	// Stock files have a 16-byte header and count*1024 payload. Prefer that
	// interpretation when the structural check passes and the size matches.
	if (stockOk && bytes.size() == 16 + stock.count() * 1024u)
	{
		put(out, "kind", jStr("stock"));
		put(out, "row_count", jUInt(stock.count()));
		if (!stock.rows.empty())
			put(out, "row0_sample", paletteSamples(stock.rows[0], maxColors));
	}
	else if (customOk)
	{
		put(out, "kind", jStr("custom"));
		put(out, "name", jStr(info.name));
		put(out, "creator", jStr(info.creator));
		put(out, "description", jStr(info.description));
		std::set<std::array<uint8_t, 4>> unique;
		for (int i = 1; i < 256; ++i)
			unique.insert({ custom.red(i), custom.green(i), custom.blue(i), custom.alpha(i) });
		put(out, "unique_opaque_colors_1_to_255", jUInt(unique.size()));
		put(out, "row0_sample", paletteSamples(custom, maxColors));
	}
	else
	{
		throw ToolFailure("format_inspect_palette: file is neither a stock .pal (" + stockError +
			") nor a UNI2-IM custom .pal (" + customError + ")");
	}
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult inspectPat(const JsonValue& args, ToolContext&)
{
	const std::string path = needString(args, "path");
	const int64_t rawLimit = optInt(args, "max_items", 10);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(100, rawLimit)));
	const std::vector<uint8_t> bytes = readBinary(path, "format_inspect_pat");

	PatDocument pat;
	std::string error;
	if (!parsePat(bytes, pat, &error))
		throw ToolFailure("format_inspect_pat: cannot parse .pat: " + error);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(path)));
	put(out, "file_bytes", jUInt(bytes.size()));
	put(out, "complete", jBool(pat.complete));
	put(out, "end_offset", jUInt(pat.endOffset));
	put(out, "shape_count", jUInt(pat.shapeCount));
	put(out, "pattern_count", jUInt(pat.patterns.size()));
	put(out, "part_count", jUInt(pat.parts.size()));
	put(out, "atlas_count", jUInt(pat.atlases.size()));
	put(out, "read_only", jBool(true));
	put(out, "note", jStr("PAniDataFile metadata only; texture payloads (DXT5/atlas) are located but not decoded and .pat is never written"));

	JsonValue atlases = jArr();
	size_t n = 0;
	for (const PatAtlas& atlas : pat.atlases)
	{
		if (n++ >= limit) break;
		JsonValue item = jObj();
		put(item, "id", jInt(atlas.id));
		put(item, "name", jStr(atlas.name));
		put(item, "width", jInt(atlas.width));
		put(item, "height", jInt(atlas.height));
		put(item, "format", jStr(atlas.format));
		put(item, "data_offset", jUInt(atlas.dataOffset));
		put(item, "data_size", jUInt(atlas.dataSize));
		push(atlases, item);
	}
	put(out, "atlases", atlases);
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult inspectHa6(const JsonValue& args, ToolContext&)
{
	const std::string path = needString(args, "path");
	const int64_t rawLimit = optInt(args, "max_sequences", 8);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(100, rawLimit)));
	const bool includeLayers = optBool(args, "include_layers", false);
	const std::vector<uint8_t> bytes = readBinary(path, "format_inspect_ha6");

	Ha6Document doc;
	std::string error;
	if (!parseHa6(bytes, doc, &error))
		throw ToolFailure("format_inspect_ha6: cannot parse .ha6: " + error);
	size_t frames = 0, layers = 0, cgLayers = 0, patLayers = 0;
	for (const Ha6Sequence& seq : doc.sequences)
	{
		frames += seq.frames.size();
		for (const Ha6Frame& frame : seq.frames)
		{
			layers += frame.layers.size();
			for (const Ha6Layer& layer : frame.layers)
			{
				if (layer.kind == 0) ++cgLayers; else ++patLayers;
			}
		}
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "path", jStr(absoluteNormalized(path)));
	put(out, "file_bytes", jUInt(bytes.size()));
	put(out, "complete", jBool(doc.complete));
	put(out, "end_offset", jUInt(doc.endOffset));
	put(out, "sequence_count", jUInt(doc.sequences.size()));
	put(out, "frame_count", jUInt(frames));
	put(out, "layer_count", jUInt(layers));
	put(out, "cg_layer_count", jUInt(cgLayers));
	put(out, "pat_layer_count", jUInt(patLayers));
	put(out, "read_only", jBool(true));
	put(out, "note", jStr("Hantei6DataFile is read-only; gameplay tables are skipped and .ha6 is never written"));

	JsonValue sequences = jArr();
	const size_t show = std::min(limit, doc.sequences.size());
	for (size_t i = 0; i < show; ++i)
	{
		const Ha6Sequence& seq = doc.sequences[i];
		JsonValue item = jObj();
		put(item, "id", jUInt(seq.id));
		put(item, "code", jStr(seq.code));
		put(item, "name", jStr(asciiPreview(seq.name)));
		put(item, "frame_count", jUInt(seq.frames.size()));
		size_t sequenceLayers = 0;
		int totalDuration = 0;
		for (const Ha6Frame& frame : seq.frames)
		{
			sequenceLayers += frame.layers.size();
			totalDuration += frame.duration;
		}
		put(item, "layer_count", jUInt(sequenceLayers));
		put(item, "total_duration", jInt(totalDuration));
		if (includeLayers)
		{
			JsonValue frameArray = jArr();
			for (const Ha6Frame& frame : seq.frames)
			{
				JsonValue f = jObj();
				put(f, "duration", jInt(frame.duration));
				put(f, "hitbox_count", jInt(frame.hitboxCount));
				put(f, "attackbox_count", jInt(frame.attackboxCount));
				JsonValue layerArray = jArr();
				for (const Ha6Layer& layer : frame.layers)
				{
					JsonValue l = jObj();
					put(l, "slot", jInt(layer.slot));
					put(l, "kind", jInt(layer.kind));
					put(l, "sprite", jInt(layer.sprite));
					put(l, "offset_x", jInt(layer.offsetX));
					put(l, "offset_y", jInt(layer.offsetY));
					push(layerArray, l);
				}
				put(f, "layers", layerArray);
				push(frameArray, f);
			}
			put(item, "frames", frameArray);
		}
		push(sequences, item);
	}
	put(out, "sequences", sequences);
	put(out, "sequences_truncated", jBool(doc.sequences.size() > show));
	ToolResult result;
	result.structured = out;
	return result;
}

} // namespace

void registerFormatTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "format_inspect_cg";
		tool.title = "Inspect .cg archive";
		tool.domain = "formats";
		tool.description =
			"Parse a BMP Cutter3 (.cg) archive read-only and report image counts, pixel bytes, page count, "
			"in-place safety flags and (optionally) a bounded list of image headers.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "path": {"type": "string", "minLength": 1},
    "include_images": {"type": "boolean", "description": "Include up to max_images image headers (default false)"},
    "max_images": {"type": "integer", "minimum": 0, "maximum": 500, "description": "Maximum image headers to include (default 25)"}
  },
  "required": ["path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "file_bytes": {"type": "integer"},
    "image_count": {"type": "integer"}, "pages": {"type": "integer"}, "unused_images": {"type": "integer"},
    "unsupported_images": {"type": "integer"}, "pixel_bytes": {"type": "integer"},
    "alignment_count": {"type": "integer"}, "overlapping_spans": {"type": "integer"},
    "out_of_bounds_spans": {"type": "integer"}, "in_place_safe": {"type": "boolean"},
    "table_unknown": {"type": "integer"}, "images": {"type": "array", "items": {"type": "object"}},
    "images_truncated": {"type": "boolean"}
  },
  "required": ["ok", "path", "file_bytes", "image_count", "pages", "in_place_safe"],
  "additionalProperties": true
}
)JSON");
		tool.handler = inspectCg;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "format_inspect_cg_image";
		tool.title = "Inspect one .cg image";
		tool.domain = "formats";
		tool.description =
			"Read one image header from a .cg archive, list its alignment rectangles and byte spans, and "
			"decode its indexed pixels read-only (with an index histogram).";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "path": {"type": "string", "minLength": 1},
    "image_id": {"type": "integer", "minimum": 0},
    "include_histogram": {"type": "boolean", "description": "Include nonzero index histogram entries (default true)"}
  },
  "required": ["path", "image_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "image": {"type": "object"},
    "alignments": {"type": "array", "items": {"type": "object"}},
    "spans": {"type": "array", "items": {"type": "object"}},
    "decoded": {"type": "boolean"}, "reason": {"type": "string"},
    "pixel_count": {"type": "integer"}, "transparent_pixels": {"type": "integer"},
    "nonzero_pixels": {"type": "integer"}, "histogram": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "path", "image", "alignments", "spans", "decoded"],
  "additionalProperties": true
}
)JSON");
		tool.handler = inspectCgImage;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "format_inspect_palette";
		tool.title = "Inspect .pal file";
		tool.domain = "formats";
		tool.description =
			"Identify a stock character .pal (multiple rows after a 16-byte header) or a UNI2-IM custom .pal "
			"(raw row, UIPL/UI2E container) and return metadata plus a bounded sample of row colours.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "path": {"type": "string", "minLength": 1},
    "max_colors": {"type": "integer", "minimum": 0, "maximum": 256, "description": "How many colour entries of row 0 to sample (default 16)"}
  },
  "required": ["path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "file_bytes": {"type": "integer"},
    "kind": {"type": "string", "enum": ["stock", "custom"]}, "row_count": {"type": "integer"},
    "name": {"type": "string"}, "creator": {"type": "string"}, "description": {"type": "string"},
    "unique_opaque_colors_1_to_255": {"type": "integer"},
    "row0_sample": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "path", "file_bytes", "kind", "row0_sample"],
  "additionalProperties": true
}
)JSON");
		tool.handler = inspectPalette;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "format_inspect_pat";
		tool.title = "Inspect .pat archive";
		tool.domain = "formats";
		tool.description =
			"Parse PAniDataFile (.pat) metadata read-only: counts of patterns, parts, atlases and bounded atlas "
			"headers. Texture payloads are not decoded and .pat is never written.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "path": {"type": "string", "minLength": 1},
    "max_items": {"type": "integer", "minimum": 0, "maximum": 100, "description": "Atlas entries to include (default 10)"}
  },
  "required": ["path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "file_bytes": {"type": "integer"},
    "complete": {"type": "boolean"}, "end_offset": {"type": "integer"}, "shape_count": {"type": "integer"},
    "pattern_count": {"type": "integer"}, "part_count": {"type": "integer"}, "atlas_count": {"type": "integer"},
    "read_only": {"type": "boolean"}, "note": {"type": "string"},
    "atlases": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "path", "complete", "pattern_count", "part_count", "atlas_count", "atlases"],
  "additionalProperties": true
}
)JSON");
		tool.handler = inspectPat;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "format_inspect_ha6";
		tool.title = "Inspect .ha6 animation data";
		tool.domain = "formats";
		tool.description =
			"Parse Hantei6DataFile (.ha6) read-only and report sequences, frames and layer counts. Optionally "
			"include layer details for the first sequences. Gameplay tables are skipped and .ha6 is never written.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "path": {"type": "string", "minLength": 1},
    "max_sequences": {"type": "integer", "minimum": 1, "maximum": 100, "description": "Sequences to include (default 8)"},
    "include_layers": {"type": "boolean", "description": "Include frame/layer details for included sequences (default false)"}
  },
  "required": ["path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "path": {"type": "string"}, "file_bytes": {"type": "integer"},
    "complete": {"type": "boolean"}, "end_offset": {"type": "integer"},
    "sequence_count": {"type": "integer"}, "frame_count": {"type": "integer"},
    "layer_count": {"type": "integer"}, "cg_layer_count": {"type": "integer"},
    "pat_layer_count": {"type": "integer"}, "read_only": {"type": "boolean"}, "note": {"type": "string"},
    "sequences": {"type": "array", "items": {"type": "object"}}, "sequences_truncated": {"type": "boolean"}
  },
  "required": ["ok", "path", "complete", "sequence_count", "frame_count", "layer_count", "sequences"],
  "additionalProperties": true
}
)JSON");
		tool.handler = inspectHa6;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
