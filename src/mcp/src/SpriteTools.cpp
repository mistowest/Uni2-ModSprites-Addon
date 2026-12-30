#include "McpInternal.h"

#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Project.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <utility>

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

Project loadProjectChecked(const std::string& dir, const std::string& tool)
{
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure(tool + ": " + error);
	return project;
}

const SpriteEntry& spriteEntry(const Project& project, int64_t id, const char* tool)
{
	if (id < 0 || static_cast<size_t>(id) >= project.catalog.sprites.size())
		throw ToolFailure(std::string(tool) + ": sprite_id " + std::to_string(id) + " is out of range 0.." +
			std::to_string(project.catalog.sprites.empty() ? 0 : project.catalog.sprites.size() - 1));
	return project.catalog.sprites[static_cast<size_t>(id)];
}

std::string lower(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

std::string sequenceName(const Project& project, uint32_t id)
{
	for (const SequenceSummary& seq : project.catalog.sequences)
		if (seq.id == id)
			return seq.name.empty() ? asciiPreview(seq.rawName) : seq.name;
	return std::string();
}

JsonValue usageSummary(const Project& project, const SpriteEntry& entry, bool includeUsages)
{
	std::set<uint32_t> sequences;
	std::set<std::pair<uint32_t, int>> frames;
	for (const SpriteUsage& usage : entry.usages)
	{
		sequences.insert(usage.sequenceId);
		frames.insert(std::make_pair(usage.sequenceId, usage.frameIndex));
	}
	JsonValue out = jObj();
	put(out, "reference_count", jUInt(entry.referenceCount));
	put(out, "animation_count", jUInt(sequences.size()));
	put(out, "frame_count", jUInt(frames.size()));
	put(out, "usage_count", jUInt(entry.usages.size()));
	if (includeUsages)
	{
		JsonValue seqArray = jArr();
		for (uint32_t seqId : sequences)
		{
			JsonValue item = jObj();
			put(item, "id", jUInt(seqId));
			put(item, "name", jStr(sequenceName(project, seqId)));
			push(seqArray, item);
		}
		put(out, "animations", seqArray);
		const size_t limit = std::min<size_t>(entry.usages.size(), 50);
		JsonValue usageArray = jArr();
		for (size_t i = 0; i < limit; ++i)
		{
			const SpriteUsage& u = entry.usages[i];
			JsonValue item = jObj();
			put(item, "sequence_id", jUInt(u.sequenceId));
			put(item, "frame_index", jInt(u.frameIndex));
			put(item, "layer_index", jInt(u.layerIndex));
			put(item, "slot", jInt(u.slot));
			put(item, "offset_x", jInt(u.offsetX));
			put(item, "offset_y", jInt(u.offsetY));
			push(usageArray, item);
		}
		put(out, "usages", usageArray);
		put(out, "usages_truncated", jBool(entry.usages.size() > limit));
	}
	return out;
}

RgbaImage composeOnBackground(const RgbaImage& image, const std::string& background)
{
	if (background == "transparent")
		return image;
	if (background == "dark")
		return compositeOnColour(image, 22, 22, 27);
	if (background == "light")
		return compositeOnColour(image, 236, 236, 240);
	if (background == "checker")
		return compositeOnChecker(image, 8);
	throw ToolFailure("background must be one of: checker, transparent, dark, light");
}

RgbaImage renderIndexedSprite(const Project& project, int id, bool original, int scale, const std::string& background)
{
	IndexedImage sprite;
	bool modified = false;
	std::string error;
	const bool ok = original ? loadOriginalSprite(project, id, sprite, &error)
		: loadWorkingSprite(project, id, sprite, modified, &error);
	if (!ok)
		throw ToolFailure("cannot load sprite " + std::to_string(id) + ": " + error);
	sprite.palette = workingPngPalette(project);
	const std::array<uint8_t, 1024> palette = activePalette(project);
	const RgbaImage rgba = indexedToRgba(sprite, palette.data(), false);
	return scaleNearest(composeOnBackground(rgba, background), scale);
}

struct RenderResult
{
	RgbaImage image;
	std::vector<uint8_t> png;
};

RenderResult renderSprite(const Project& project, int id, const std::string& which, int scale,
	const std::string& background, bool compare)
{
	RenderResult out;
	if (compare)
	{
		const RgbaImage left = renderIndexedSprite(project, id, true, scale, background);
		const RgbaImage right = renderIndexedSprite(project, id, false, scale, background);
		out.image = sideBySide(left, right, std::max(4, scale * 2));
	}
	else if (which == "original")
	{
		out.image = renderIndexedSprite(project, id, true, scale, background);
	}
	else if (which == "working")
	{
		out.image = renderIndexedSprite(project, id, false, scale, background);
	}
	else
	{
		throw ToolFailure("which must be 'working' or 'original'");
	}
	std::string error;
	if (!encodePngRgba(out.image, out.png, &error))
		throw ToolFailure("cannot encode rendered PNG: " + error);
	return out;
}

std::string backgroundArg(const JsonValue& args)
{
	const std::string bg = optString(args, "background", "checker");
	if (bg != "checker" && bg != "transparent" && bg != "dark" && bg != "light")
		throw ToolFailure("background must be one of: checker, transparent, dark, light");
	return bg;
}

int scaleArg(const JsonValue& args)
{
	const int64_t scale = optInt(args, "scale", 2);
	if (scale < 1 || scale > 16)
		throw ToolFailure("scale must be between 1 and 16");
	return static_cast<int>(scale);
}

ToolResult spriteList(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string filter = lower(optString(args, "filter"));
	const bool onlyModified = optBool(args, "only_modified", false);
	const bool editableOnly = optBool(args, "editable_only", false);
	const int64_t rawLimit = optInt(args, "limit", 100);
	const int64_t rawOffset = optInt(args, "offset", 0);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(1000, rawLimit)));
	const size_t offset = static_cast<size_t>(std::max<int64_t>(0, rawOffset));
	const Project project = loadProjectChecked(dir, "sprite_list");

	JsonValue sprites = jArr();
	size_t matched = 0;
	for (const SpriteEntry& entry : project.catalog.sprites)
	{
		if (filter.empty() == false)
		{
			const std::string haystack = lower(std::to_string(entry.id) + " " + entry.name);
			if (haystack.find(filter) == std::string::npos)
				continue;
		}
		if (onlyModified && !isModified(project, entry.id))
			continue;
		if (editableOnly && !entry.editable)
			continue;
		if (matched < offset || sprites.array.size() >= limit)
		{
			++matched;
			continue;
		}
		++matched;
		JsonValue item = jObj();
		put(item, "id", jInt(entry.id));
		put(item, "name", jStr(entry.name));
		put(item, "width", jInt(entry.width));
		put(item, "height", jInt(entry.height));
		put(item, "bpp", jInt(entry.bpp));
		put(item, "type_id", jInt(entry.typeId));
		put(item, "editable", jBool(entry.editable));
		put(item, "unused", jBool(entry.unused));
		put(item, "referenced", jBool(entry.referenced));
		put(item, "modified", jBool(isModified(project, entry.id)));
		put(item, "reference_count", jUInt(entry.referenceCount));
		std::set<uint32_t> sequences;
		std::set<std::pair<uint32_t, int>> frames;
		for (const SpriteUsage& usage : entry.usages)
		{
			sequences.insert(usage.sequenceId);
			frames.insert(std::make_pair(usage.sequenceId, usage.frameIndex));
		}
		put(item, "animation_count", jUInt(sequences.size()));
		put(item, "frame_count", jUInt(frames.size()));
		put(item, "issue", jStr(entry.issue));
		push(sprites, item);
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "total_sprites", jUInt(project.catalog.sprites.size()));
	put(out, "matched", jUInt(matched));
	put(out, "offset", jUInt(offset));
	put(out, "limit", jUInt(limit));
	put(out, "returned", jUInt(sprites.array.size()));
	put(out, "truncated", jBool(offset + sprites.array.size() < matched));
	put(out, "sprites", sprites);
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteInfo(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const bool includeUsages = optBool(args, "include_usages", true);
	const Project project = loadProjectChecked(dir, "sprite_info");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_info");
	const bool modified = isModified(project, entry.id);

	JsonValue sprite = jObj();
	put(sprite, "id", jInt(entry.id));
	put(sprite, "name", jStr(entry.name));
	put(sprite, "width", jInt(entry.width));
	put(sprite, "height", jInt(entry.height));
	put(sprite, "bounds_x1", jInt(entry.boundsX1));
	put(sprite, "bounds_y1", jInt(entry.boundsY1));
	put(sprite, "bounds_x2", jInt(entry.boundsX2));
	put(sprite, "bounds_y2", jInt(entry.boundsY2));
	put(sprite, "type_id", jInt(entry.typeId));
	put(sprite, "bpp", jInt(entry.bpp));
	put(sprite, "editable", jBool(entry.editable));
	put(sprite, "unused", jBool(entry.unused));
	put(sprite, "referenced", jBool(entry.referenced));
	put(sprite, "modified", jBool(modified));
	put(sprite, "issue", jStr(entry.issue));
	put(sprite, "usage", usageSummary(project, entry, includeUsages));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "sprite", sprite);
	put(out, "extracted_png_path", jStr(extractedSpritePath(project, entry.id)));
	put(out, "extracted_metadata_path", jStr(extractedMetadataPath(project, entry.id)));
	put(out, "edit_png_path", jStr(modified ? editedSpritePath(project, entry.id) : std::string()));
	put(out, "palette_mode", jStr(project.hasCustomPalette ? "custom" : "stock"));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteCompare(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const int64_t rawSamples = optInt(args, "max_samples", 20);
	const size_t maxSamples = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(200, rawSamples)));
	const Project project = loadProjectChecked(dir, "sprite_compare");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_compare");
	if (!entry.editable || entry.width <= 0 || entry.height <= 0)
		throw ToolFailure("sprite_compare: sprite " + std::to_string(id) + " is not an editable bitmap");

	IndexedImage original, working;
	bool modified = false;
	std::string error;
	if (!loadOriginalSprite(project, entry.id, original, &error))
		throw ToolFailure("sprite_compare: " + error);
	if (!loadWorkingSprite(project, entry.id, working, modified, &error))
		throw ToolFailure("sprite_compare: " + error);
	if (original.width != working.width || original.height != working.height)
		throw ToolFailure("sprite_compare: working image dimensions differ from the original");

	size_t changed = 0;
	int minX = working.width, minY = working.height, maxX = -1, maxY = -1;
	JsonValue samples = jArr();
	for (int y = 0; y < original.height; ++y)
	{
		for (int x = 0; x < original.width; ++x)
		{
			const size_t index = static_cast<size_t>(y) * static_cast<size_t>(original.width) + static_cast<size_t>(x);
			const uint8_t before = original.indices[index];
			const uint8_t after = working.indices[index];
			if (before == after)
				continue;
			++changed;
			minX = std::min(minX, x);
			minY = std::min(minY, y);
			maxX = std::max(maxX, x);
			maxY = std::max(maxY, y);
			if (samples.array.size() < maxSamples)
			{
				JsonValue item = jObj();
				put(item, "x", jInt(x));
				put(item, "y", jInt(y));
				put(item, "original_index", jInt(before));
				put(item, "working_index", jInt(after));
				push(samples, item);
			}
		}
	}

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "sprite_id", jInt(entry.id));
	put(out, "modified", jBool(modified));
	put(out, "width", jInt(working.width));
	put(out, "height", jInt(working.height));
	put(out, "changed_pixels", jUInt(changed));
	put(out, "total_pixels", jUInt(static_cast<uint64_t>(working.width) * static_cast<uint64_t>(working.height)));
	if (changed > 0)
	{
		JsonValue bbox = jObj();
		put(bbox, "x1", jInt(minX));
		put(bbox, "y1", jInt(minY));
		put(bbox, "x2", jInt(maxX));
		put(bbox, "y2", jInt(maxY));
		put(out, "changed_bbox", bbox);
	}
	else
	{
		put(out, "changed_bbox", jNull());
	}
	put(out, "samples", samples);
	put(out, "samples_truncated", jBool(changed > samples.array.size()));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteRender(const JsonValue& args, ToolContext& ctx)
{
	(void)ctx;
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const std::string which = optString(args, "which", "working");
	const bool compare = optBool(args, "compare", false);
	const int scale = scaleArg(args);
	const std::string background = backgroundArg(args);
	const Project project = loadProjectChecked(dir, "sprite_render");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_render");
	if (!entry.editable || entry.width <= 0 || entry.height <= 0)
		throw ToolFailure("sprite_render: sprite " + std::to_string(id) + " is not an editable bitmap");
	RenderResult render = renderSprite(project, entry.id, which, scale, background, compare);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "sprite_id", jInt(entry.id));
	put(out, "sprite_name", jStr(entry.name));
	put(out, "which", jStr(compare ? "compare" : which));
	put(out, "compare", jBool(compare));
	put(out, "scale", jInt(scale));
	put(out, "background", jStr(background));
	put(out, "width", jInt(render.image.width));
	put(out, "height", jInt(render.image.height));
	put(out, "png_bytes", jUInt(render.png.size()));
	put(out, "png_sha256", jStr(sha256Hex(render.png)));
	put(out, "png_base64", jStr(base64Encode(render.png)));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteExportPng(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const std::string outputPath = needString(args, "output_path");
	const std::string which = optString(args, "which", "working");
	const bool compare = optBool(args, "compare", false);
	const bool indexed = optBool(args, "indexed", false);
	const int64_t rawScale = optInt(args, "scale", indexed ? 1 : 2);
	if (rawScale < 1 || rawScale > 16)
		throw ToolFailure("scale must be between 1 and 16");
	const int scale = static_cast<int>(rawScale);
	const std::string background = backgroundArg(args);
	const bool allowOverwrite = optBool(args, "allow_overwrite", false);
	const bool overwriteConfirmed = optBool(args, "confirm_overwrite", false);
	const Project project = loadProjectChecked(dir, "sprite_export_png");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_export_png");
	if (!entry.editable || entry.width <= 0 || entry.height <= 0)
		throw ToolFailure("sprite_export_png: sprite " + std::to_string(id) + " is not an editable bitmap");
	if (looksLikeGameDataPath(outputPath))
		throw ToolFailure("sprite_export_png: refusing to write inside a game data/chrNNN path: " + outputPath);
	if (fs::isDirectory(outputPath))
		throw ToolFailure("sprite_export_png: output_path is a directory: " + outputPath);
	if (fs::exists(outputPath) && !(allowOverwrite && overwriteConfirmed))
	{
		throw ToolFailure("sprite_export_png: output_path already exists (" + outputPath +
			"); pass allow_overwrite=true and confirm_overwrite=true to replace it");
	}
	std::string error;
	if (!fs::createDirectories(fs::parent(fs::absolute(outputPath)), &error))
		throw ToolFailure("sprite_export_png: " + error);

	JsonValue out = jObj();
	if (indexed)
	{
		// Raw 8-bit palette-indexed PNG for external editing and re-import.
		if (compare)
			throw ToolFailure("sprite_export_png: indexed cannot be combined with compare=true");
		if (scale != 1 || args.find("background") != nullptr)
			throw ToolFailure("sprite_export_png: indexed writes the raw indexed PNG and cannot scale or add a background");
		IndexedImage image;
		bool modified = false;
		const bool ok = which == "original" ? loadOriginalSprite(project, entry.id, image, &error)
			: loadWorkingSprite(project, entry.id, image, modified, &error);
		if (!ok)
			throw ToolFailure("sprite_export_png: " + error);
		image.palette = workingPngPalette(project);
		if (!savePngIndexed(outputPath, image, &error))
			throw ToolFailure("sprite_export_png: " + error);
		std::vector<uint8_t> pngBytes;
		if (!fs::readFile(outputPath, pngBytes, &error))
			throw ToolFailure("sprite_export_png: " + error);
		put(out, "ok", jBool(true));
		put(out, "output_path", jStr(absoluteNormalized(outputPath)));
		put(out, "sprite_id", jInt(entry.id));
		put(out, "which", jStr(which));
		put(out, "indexed", jBool(true));
		put(out, "scale", jInt(1));
		put(out, "background", jStr("transparent"));
		put(out, "width", jInt(image.width));
		put(out, "height", jInt(image.height));
		put(out, "bytes", jUInt(pngBytes.size()));
		put(out, "sha256", jStr(sha256Hex(pngBytes)));
		ToolResult result;
		result.structured = out;
		return result;
	}

	RenderResult render = renderSprite(project, entry.id, which, scale, background, compare);
	if (!fs::writeFile(outputPath, render.png, &error))
		throw ToolFailure("sprite_export_png: " + error);
	put(out, "ok", jBool(true));
	put(out, "output_path", jStr(absoluteNormalized(outputPath)));
	put(out, "sprite_id", jInt(entry.id));
	put(out, "which", jStr(compare ? "compare" : which));
	put(out, "indexed", jBool(false));
	put(out, "scale", jInt(scale));
	put(out, "background", jStr(background));
	put(out, "width", jInt(render.image.width));
	put(out, "height", jInt(render.image.height));
	put(out, "bytes", jUInt(render.png.size()));
	put(out, "sha256", jStr(sha256Hex(render.png)));
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteEditPixels(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const JsonValue& changes = needArray(args, "changes");
	if (changes.array.empty())
		throw ToolFailure("sprite_edit_pixels: changes must contain at least one {x,y,index} entry");
	if (changes.array.size() > 100000)
		throw ToolFailure("sprite_edit_pixels: at most 100000 pixel changes per call are allowed");
	const Project project = loadProjectChecked(dir, "sprite_edit_pixels");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_edit_pixels");
	if (!entry.editable || entry.width <= 0 || entry.height <= 0)
		throw ToolFailure("sprite_edit_pixels: sprite " + std::to_string(id) + " is not editable: " + entry.issue);

	IndexedImage working;
	bool alreadyModified = false;
	std::string error;
	if (!loadWorkingSprite(project, entry.id, working, alreadyModified, &error))
		throw ToolFailure("sprite_edit_pixels: " + error);

	for (size_t i = 0; i < changes.array.size(); ++i)
	{
		const JsonValue& change = changes.array[i];
		const std::string prefix = "changes[" + std::to_string(i) + "]";
		if (!change.isObject())
			throw ToolFailure(prefix + " must be an object {x,y,index}");
		const JsonValue* const xv = change.find("x");
		const JsonValue* const yv = change.find("y");
		const JsonValue* const iv = change.find("index");
		if (xv == nullptr || yv == nullptr || iv == nullptr || !xv->isNumber() || !yv->isNumber() || !iv->isNumber())
			throw ToolFailure(prefix + " requires numeric x, y and index");
		const int64_t x = static_cast<int64_t>(xv->number);
		const int64_t y = static_cast<int64_t>(yv->number);
		const int64_t index = static_cast<int64_t>(iv->number);
		if (x != xv->number || y != yv->number || index != iv->number)
			throw ToolFailure(prefix + " coordinates and index must be integers");
		if (x < 0 || x >= working.width || y < 0 || y >= working.height)
			throw ToolFailure(prefix + " (" + std::to_string(x) + "," + std::to_string(y) +
				") is outside sprite bounds " + std::to_string(working.width) + "x" + std::to_string(working.height));
		if (index < 0 || index > 255)
			throw ToolFailure(prefix + " index must be 0..255");
		working.indices[static_cast<size_t>(y) * static_cast<size_t>(working.width) + static_cast<size_t>(x)] =
			static_cast<uint8_t>(index);
	}

	// Re-open the project as non-const state for the mutating core call.
	Project mutableProject = loadProjectChecked(dir, "sprite_edit_pixels");
	ImportResult import;
	if (!importSpriteImage(mutableProject, entry.id, working, import, &error))
		throw ToolFailure("sprite_edit_pixels: " + error);

	const std::vector<int> edited = modifiedSpriteIds(mutableProject);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(mutableProject.root));
	put(out, "sprite_id", jInt(entry.id));
	put(out, "changed", jBool(import.changed));
	put(out, "changed_pixels", jUInt(import.changedPixels));
	put(out, "previously_modified", jBool(alreadyModified));
	put(out, "modified", jBool(isModified(mutableProject, entry.id)));
	put(out, "edit_png_path", jStr(isModified(mutableProject, entry.id) ? editedSpritePath(mutableProject, entry.id) : std::string()));
	put(out, "edited_sprite_count", jUInt(edited.size()));
	JsonValue ids = jArr();
	for (int editedId : edited)
		push(ids, jInt(editedId));
	put(out, "edited_sprite_ids", ids);
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteImportPng(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t id = optInt(args, "sprite_id", -1);
	const std::string pngPath = needString(args, "png_path");
	const bool acceptRgba = optBool(args, "accept_rgba", false);
	Project project = loadProjectChecked(dir, "sprite_import_png");
	const SpriteEntry& entry = spriteEntry(project, id, "sprite_import_png");
	if (!entry.editable)
		throw ToolFailure("sprite_import_png: sprite " + std::to_string(id) + " is not editable: " + entry.issue);
	if (!fs::exists(pngPath))
		throw ToolFailure("sprite_import_png: png_path does not exist: " + pngPath);
	ImportResult import;
	std::string error;
	if (!importSpriteFile(project, entry.id, pngPath, acceptRgba, import, &error))
		throw ToolFailure("sprite_import_png: " + error);

	const std::vector<int> edited = modifiedSpriteIds(project);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "sprite_id", jInt(entry.id));
	put(out, "changed", jBool(import.changed));
	put(out, "changed_pixels", jUInt(import.changedPixels));
	put(out, "accept_rgba", jBool(acceptRgba));
	put(out, "modified", jBool(isModified(project, entry.id)));
	put(out, "edit_png_path", jStr(isModified(project, entry.id) ? editedSpritePath(project, entry.id) : std::string()));
	put(out, "edited_sprite_count", jUInt(edited.size()));
	JsonValue ids = jArr();
	for (int editedId : edited)
		push(ids, jInt(editedId));
	put(out, "edited_sprite_ids", ids);
	ToolResult result;
	result.structured = out;
	return result;
}

ToolResult spriteRevert(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const bool all = optBool(args, "all", false);
	const int64_t id = optInt(args, "sprite_id", -1);
	Project project = loadProjectChecked(dir, "sprite_revert");
	std::string error;
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "all", jBool(all));
	if (all)
	{
		const size_t reverted = revertAllSprites(project, &error);
		if (!error.empty())
			throw ToolFailure("sprite_revert: " + error);
		put(out, "reverted_count", jUInt(reverted));
		put(out, "reverted", jBool(reverted > 0));
	}
	else
	{
		const SpriteEntry& entry = spriteEntry(project, id, "sprite_revert");
		bool reverted = false;
		if (!revertSprite(project, entry.id, reverted, &error))
			throw ToolFailure("sprite_revert: " + error);
		put(out, "sprite_id", jInt(entry.id));
		put(out, "reverted_count", jUInt(reverted ? 1 : 0));
		put(out, "reverted", jBool(reverted));
	}
	const std::vector<int> edited = modifiedSpriteIds(project);
	JsonValue ids = jArr();
	for (int editedId : edited)
		push(ids, jInt(editedId));
	put(out, "modified_sprite_ids", ids);
	put(out, "edited_sprite_count", jUInt(edited.size()));
	ToolResult result;
	result.structured = out;
	return result;
}

} // namespace

void registerSpriteTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "sprite_list";
		tool.title = "List project sprites";
		tool.domain = "sprites";
		tool.description =
			"List catalogued .cg sprites of a project with dimensions, editability, reference counts, animation/"
			"frame usage and modified status. Supports substring filtering, offset and limit pagination.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "filter": {"type": "string", "description": "Case-insensitive substring matched against sprite id and name"},
    "only_modified": {"type": "boolean", "description": "Only sprites with a saved edit (default false)"},
    "editable_only": {"type": "boolean", "description": "Only editable sprites (default false)"},
    "limit": {"type": "integer", "minimum": 1, "maximum": 1000, "description": "Page size (default 100)"},
    "offset": {"type": "integer", "minimum": 0, "description": "Skip this many matching sprites (default 0)"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "total_sprites": {"type": "integer"},
    "matched": {"type": "integer"}, "offset": {"type": "integer"}, "limit": {"type": "integer"},
    "returned": {"type": "integer"}, "truncated": {"type": "boolean"},
    "sprites": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "project_dir", "total_sprites", "matched", "offset", "limit", "returned", "truncated", "sprites"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteList;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_info";
		tool.title = "Inspect one project sprite";
		tool.domain = "sprites";
		tool.description =
			"Return full metadata for one sprite: bounds, format, editability, modified status, files and "
			"its .ha6 animation/frame uses.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "include_usages": {"type": "boolean", "description": "Include bounded usage list and animation names (default true)"}
  },
  "required": ["project_dir", "sprite_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "sprite": {"type": "object"},
    "extracted_png_path": {"type": "string"}, "extracted_metadata_path": {"type": "string"},
    "edit_png_path": {"type": "string"}, "palette_mode": {"type": "string", "enum": ["stock", "custom"]}
  },
  "required": ["ok", "project_dir", "sprite", "extracted_png_path", "extracted_metadata_path", "edit_png_path", "palette_mode"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteInfo;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_compare";
		tool.title = "Compare original and edited sprite";
		tool.domain = "sprites";
		tool.description =
			"Compare the immutable original bitmap of a sprite with its current working bitmap (saved edit or "
			"original). Reports changed pixel count, bounding box and optional changed samples.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "max_samples": {"type": "integer", "minimum": 0, "maximum": 200, "description": "Maximum changed pixel samples (default 20)"}
  },
  "required": ["project_dir", "sprite_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "sprite_id": {"type": "integer"},
    "modified": {"type": "boolean"}, "width": {"type": "integer"}, "height": {"type": "integer"},
    "changed_pixels": {"type": "integer"}, "total_pixels": {"type": "integer"},
    "changed_bbox": {"type": ["object", "null"]},
    "samples": {"type": "array", "items": {"type": "object"}}, "samples_truncated": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "sprite_id", "modified", "width", "height", "changed_pixels", "total_pixels", "samples"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteCompare;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_render";
		tool.title = "Render sprite preview PNG";
		tool.domain = "sprites";
		tool.description =
			"Render a sprite (original, working, or side-by-side comparison) with palette preview, selected "
			"background and nearest-neighbour zoom. Returns PNG bytes as base64 plus dimensions and SHA-256.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "which": {"type": "string", "enum": ["working", "original"], "description": "Image to render when compare is false (default working)"},
    "compare": {"type": "boolean", "description": "Render original and working side by side (default false)"},
    "scale": {"type": "integer", "minimum": 1, "maximum": 16, "description": "Nearest-neighbour zoom factor (default 2)"},
    "background": {"type": "string", "enum": ["checker", "transparent", "dark", "light"], "description": "Preview background (default checker)"}
  },
  "required": ["project_dir", "sprite_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "sprite_id": {"type": "integer"},
    "sprite_name": {"type": "string"}, "which": {"type": "string"}, "compare": {"type": "boolean"},
    "scale": {"type": "integer"}, "background": {"type": "string"}, "width": {"type": "integer"},
    "height": {"type": "integer"}, "png_bytes": {"type": "integer"}, "png_sha256": {"type": "string"},
    "png_base64": {"type": "string"}
  },
  "required": ["ok", "sprite_id", "which", "scale", "background", "width", "height", "png_bytes", "png_sha256", "png_base64"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteRender;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_export_png";
		tool.title = "Export sprite preview PNG";
		tool.domain = "sprites";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes one rendered PNG to the explicit output_path (never overwrites without allow_overwrite+confirm_overwrite; never game data paths)";
		tool.description =
			"Export a sprite PNG to an explicit output path: by default a rendered RGBA preview (original, "
			"working/edited, or comparison); with indexed=true the raw 8-bit palette-indexed PNG suitable for "
			"external editing and sprite_import_png (scale 1, no background/compare). Existing files require "
			"both allow_overwrite=true and confirm_overwrite=true.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "output_path": {"type": "string", "minLength": 1},
    "which": {"type": "string", "enum": ["working", "original"]},
    "compare": {"type": "boolean"},
    "scale": {"type": "integer", "minimum": 1, "maximum": 16},
    "background": {"type": "string", "enum": ["checker", "transparent", "dark", "light"]},
    "indexed": {"type": "boolean", "description": "Write the raw 8-bit palette-indexed PNG (for external editing / re-import) instead of a rendered preview (default false)"},
    "allow_overwrite": {"type": "boolean", "description": "Permit replacing an existing output file (default false)"},
    "confirm_overwrite": {"type": "boolean", "description": "Second explicit confirmation required together with allow_overwrite"}
  },
  "required": ["project_dir", "sprite_id", "output_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "output_path": {"type": "string"}, "sprite_id": {"type": "integer"},
    "which": {"type": "string"}, "indexed": {"type": "boolean"},
    "scale": {"type": "integer"}, "background": {"type": "string"},
    "width": {"type": "integer"}, "height": {"type": "integer"}, "bytes": {"type": "integer"}, "sha256": {"type": "string"}
  },
  "required": ["ok", "output_path", "sprite_id", "which", "indexed", "scale", "background", "width", "height", "bytes", "sha256"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteExportPng;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_edit_pixels";
		tool.title = "Paint sprite palette indices";
		tool.domain = "sprites";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)";
		tool.description =
			"Edit the real sprite bitmap by setting palette indices at pixel coordinates. Applies changes on top "
			"of the current working image, preserves dimensions, rejects out-of-bounds coordinates/indices, and "
			"saves a validated indexed PNG edit in the project. Index 0 is transparent; never quantises colours.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "changes": {
      "type": "array", "minItems": 1, "maxItems": 100000,
      "description": "Pixel changes in paint order; later entries override earlier ones at the same coordinate",
      "items": {
        "type": "object",
        "properties": {
          "x": {"type": "integer", "minimum": 0},
          "y": {"type": "integer", "minimum": 0},
          "index": {"type": "integer", "minimum": 0, "maximum": 255}
        },
        "required": ["x", "y", "index"],
        "additionalProperties": false
      }
    }
  },
  "required": ["project_dir", "sprite_id", "changes"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "sprite_id": {"type": "integer"},
    "changed": {"type": "boolean"}, "changed_pixels": {"type": "integer"},
    "previously_modified": {"type": "boolean"}, "modified": {"type": "boolean"},
    "edit_png_path": {"type": "string"}, "edited_sprite_count": {"type": "integer"},
    "edited_sprite_ids": {"type": "array", "items": {"type": "integer"}}
  },
  "required": ["ok", "project_dir", "sprite_id", "changed", "changed_pixels", "modified", "edited_sprite_count", "edited_sprite_ids"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteEditPixels;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_import_png";
		tool.title = "Import sprite PNG edit";
		tool.domain = "sprites";
		tool.readOnly = false;
		tool.idempotent = false;
		tool.writes = "Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)";
		tool.description =
			"Import an edited PNG over one sprite. An 8-bit palette-indexed PNG is required by default, "
			"preserving exact palette indices; set accept_rgba=true only for RGBA PNGs whose opaque colours map "
			"unambiguously onto the active palette. Dimensions must match; importing the original removes the edit.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "png_path": {"type": "string", "minLength": 1},
    "accept_rgba": {"type": "boolean", "description": "Also accept RGBA PNGs with exact unambiguous palette mapping (default false)"}
  },
  "required": ["project_dir", "sprite_id", "png_path"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "sprite_id": {"type": "integer"},
    "changed": {"type": "boolean"}, "changed_pixels": {"type": "integer"},
    "accept_rgba": {"type": "boolean"}, "modified": {"type": "boolean"},
    "edit_png_path": {"type": "string"}, "edited_sprite_count": {"type": "integer"},
    "edited_sprite_ids": {"type": "array", "items": {"type": "integer"}}
  },
  "required": ["ok", "project_dir", "sprite_id", "changed", "changed_pixels", "accept_rgba", "modified", "edited_sprite_count", "edited_sprite_ids"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteImportPng;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "sprite_revert";
		tool.title = "Revert sprite edits";
		tool.domain = "sprites";
		tool.readOnly = false;
		tool.idempotent = true;
		tool.writes = "Removes one or all files under edits/sprites/ and updates edits/edits.json (recovery to original)";
		tool.description =
			"Revert one sprite (sprite_id) or every edited sprite (all=true) to the original .cg bitmap by "
			"deleting its saved edit and updating edits/edits.json.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sprite_id": {"type": "integer", "minimum": 0},
    "all": {"type": "boolean", "description": "Revert every edited sprite (default false)"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "all": {"type": "boolean"},
    "sprite_id": {"type": "integer"}, "reverted": {"type": "boolean"}, "reverted_count": {"type": "integer"},
    "modified_sprite_ids": {"type": "array", "items": {"type": "integer"}},
    "edited_sprite_count": {"type": "integer"}
  },
  "required": ["ok", "project_dir", "all", "reverted", "reverted_count", "modified_sprite_ids", "edited_sprite_count"],
  "additionalProperties": true
}
)JSON");
		tool.handler = spriteRevert;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
