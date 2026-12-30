#include "McpInternal.h"

#include "sprite/Catalog.h"
#include "sprite/Fs.h"
#include "sprite/Ha6File.h"
#include "sprite/Project.h"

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

Project loadChecked(const std::string& dir, const std::string& tool)
{
	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure(tool + ": " + error);
	return project;
}

const SequenceSummary* findSequence(const Project& project, uint32_t id)
{
	for (const SequenceSummary& seq : project.catalog.sequences)
		if (seq.id == id)
			return &seq;
	return nullptr;
}

JsonValue sequenceBrief(const SequenceSummary& seq)
{
	JsonValue item = jObj();
	put(item, "id", jUInt(seq.id));
	put(item, "code", jStr(asciiPreview(seq.rawName)));
	put(item, "name", jStr(seq.name.empty() ? asciiPreview(seq.rawName) : seq.name));
	put(item, "frame_count", jInt(seq.frameCount));
	put(item, "cg_layer_count", jInt(seq.cgLayerCount));
	put(item, "pat_layer_count", jInt(seq.patLayerCount));
	put(item, "total_duration", jInt(seq.totalDuration));
	put(item, "unique_sprites", jUInt(seq.spriteIds.size()));
	return item;
}

ToolResult animationList(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const std::string filter = optString(args, "filter");
	std::string loweredFilter;
	for (const char c : filter)
		loweredFilter.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
	const int64_t rawLimit = optInt(args, "limit", 100);
	const int64_t rawOffset = optInt(args, "offset", 0);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(1000, rawLimit)));
	const size_t offset = static_cast<size_t>(std::max<int64_t>(0, rawOffset));
	const Project project = loadChecked(dir, "animation_list");

	JsonValue sequences = jArr();
	size_t matched = 0;
	for (const SequenceSummary& seq : project.catalog.sequences)
	{
		if (!loweredFilter.empty())
		{
			std::string haystack = std::to_string(seq.id) + " " + seq.rawName + " " + seq.name;
			for (char& c : haystack)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (haystack.find(loweredFilter) == std::string::npos)
				continue;
		}
		if (matched >= offset && sequences.array.size() < limit)
			push(sequences, sequenceBrief(seq));
		++matched;
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	put(out, "ha6_present", jBool(!project.ha6.file.empty()));
	put(out, "total_sequences", jUInt(project.catalog.sequences.size()));
	put(out, "matched", jUInt(matched));
	put(out, "offset", jUInt(offset));
	put(out, "limit", jUInt(limit));
	put(out, "returned", jUInt(sequences.array.size()));
	put(out, "truncated", jBool(offset + sequences.array.size() < matched));
	put(out, "sequences", sequences);
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(matched) + " sequence(s) matched";
	return result;
}

ToolResult animationInfo(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t rawId = optInt(args, "sequence_id", -1);
	if (rawId < 0 || rawId > 0xffffffffLL)
		throw ToolFailure("animation_info: sequence_id must be a non-negative integer");
	const uint32_t id = static_cast<uint32_t>(rawId);
	const int64_t rawLimit = optInt(args, "max_frames", 50);
	const size_t maxFrames = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(500, rawLimit)));
	const Project project = loadChecked(dir, "animation_info");

	const std::string ha6Path = project.ha6.file.empty() ? std::string() : fs::join(project.root, project.ha6.file);
	if (ha6Path.empty() || !fs::exists(ha6Path))
		throw ToolFailure("animation_info: project has no .ha6 animation file; frame/layer data is unavailable");
	std::vector<uint8_t> bytes;
	std::string error;
	if (!fs::readFile(ha6Path, bytes, &error))
		throw ToolFailure("animation_info: cannot read .ha6: " + error);
	Ha6Document doc;
	if (!parseHa6(bytes, doc, &error))
		throw ToolFailure("animation_info: cannot parse .ha6: " + error);

	const Ha6Sequence* sequence = nullptr;
	for (const Ha6Sequence& candidate : doc.sequences)
		if (candidate.id == id)
		{
			sequence = &candidate;
			break;
		}
	if (sequence == nullptr)
		throw ToolFailure("animation_info: sequence id " + std::to_string(id) + " was not found in " + project.ha6.file);

	const SequenceSummary* summary = findSequence(project, id);
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	JsonValue seqJson = jObj();
	put(seqJson, "id", jUInt(sequence->id));
	put(seqJson, "code", jStr(sequence->code.empty() ? sequence->name : sequence->code));
	put(seqJson, "raw_name", jStr(asciiPreview(sequence->name)));
	put(seqJson, "display_name", jStr(summary != nullptr ? summary->name : asciiPreview(sequence->name)));
	put(seqJson, "frame_count", jUInt(sequence->frames.size()));
	put(seqJson, "total_duration", jInt(summary != nullptr ? summary->totalDuration : 0));
	put(out, "sequence", seqJson);

	std::set<int> spriteIds;
	size_t totalLayers = 0, cgLayers = 0, patLayers = 0;
	JsonValue frames = jArr();
	const size_t shown = std::min(maxFrames, sequence->frames.size());
	for (size_t fi = 0; fi < sequence->frames.size(); ++fi)
	{
		const Ha6Frame& frame = sequence->frames[fi];
		totalLayers += frame.layers.size();
		JsonValue frameJson = jObj();
		if (fi < shown)
		{
			put(frameJson, "index", jUInt(fi));
			put(frameJson, "duration", jInt(frame.duration));
			put(frameJson, "hitbox_count", jInt(frame.hitboxCount));
			put(frameJson, "attackbox_count", jInt(frame.attackboxCount));
			JsonValue layers = jArr();
			for (size_t li = 0; li < frame.layers.size(); ++li)
			{
				const Ha6Layer& layer = frame.layers[li];
				JsonValue l = jObj();
				put(l, "layer_index", jUInt(li));
				put(l, "slot", jInt(layer.slot));
				put(l, "kind", jInt(layer.kind));
				put(l, "sprite", jInt(layer.sprite));
				put(l, "offset_x", jInt(layer.offsetX));
				put(l, "offset_y", jInt(layer.offsetY));
				if (layer.kind == 0)
				{
					const bool valid = layer.sprite >= 0 && static_cast<size_t>(layer.sprite) < project.catalog.sprites.size();
					put(l, "sprite_valid", jBool(valid));
					if (valid)
					{
						const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(layer.sprite)];
						put(l, "sprite_name", jStr(entry.name));
						put(l, "sprite_editable", jBool(entry.editable));
						put(l, "sprite_modified", jBool(isModified(project, entry.id)));
						spriteIds.insert(entry.id);
					}
				}
				push(layers, l);
			}
			put(frameJson, "layers", layers);
			push(frames, frameJson);
		}
		for (const Ha6Layer& layer : frame.layers)
		{
			if (layer.kind == 0) ++cgLayers; else ++patLayers;
		}
	}
	put(out, "frames", frames);
	put(out, "frames_truncated", jBool(sequence->frames.size() > shown));
	put(out, "total_layers", jUInt(totalLayers));
	put(out, "cg_layers", jUInt(cgLayers));
	put(out, "pat_layers", jUInt(patLayers));

	JsonValue sprites = jArr();
	for (int spriteId : spriteIds)
	{
		const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(spriteId)];
		JsonValue s = jObj();
		put(s, "id", jInt(entry.id));
		put(s, "name", jStr(entry.name));
		put(s, "width", jInt(entry.width));
		put(s, "height", jInt(entry.height));
		put(s, "editable", jBool(entry.editable));
		put(s, "modified", jBool(isModified(project, entry.id)));
		push(sprites, s);
	}
	put(out, "sprites", sprites);
	put(out, "unique_sprite_count", jUInt(spriteIds.size()));
	ToolResult result;
	result.structured = out;
	result.text = "sequence " + std::to_string(id) + ": " + std::to_string(sequence->frames.size()) +
		" frame(s), " + std::to_string(spriteIds.size()) + " unique .cg sprite(s)";
	return result;
}

ToolResult animationSprites(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const bool hasSequence = hasKey(args, "sequence_id");
	const bool hasSprite = hasKey(args, "sprite_id");
	if (hasSequence == hasSprite)
		throw ToolFailure("animation_sprites requires exactly one of sequence_id or sprite_id");
	const Project project = loadChecked(dir, "animation_sprites");

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));

	if (hasSequence)
	{
		const int64_t rawId = optInt(args, "sequence_id", -1);
		if (rawId < 0 || rawId > 0xffffffffLL)
			throw ToolFailure("animation_sprites: sequence_id must be a non-negative integer");
		const uint32_t id = static_cast<uint32_t>(rawId);
		const SequenceSummary* summary = findSequence(project, id);
		if (summary == nullptr)
			throw ToolFailure("animation_sprites: sequence id " + std::to_string(id) + " is out of range/not found");
		put(out, "query", jStr("sequence"));
		put(out, "sequence", sequenceBrief(*summary));
		JsonValue sprites = jArr();
		for (int spriteId : summary->spriteIds)
		{
			if (spriteId < 0 || static_cast<size_t>(spriteId) >= project.catalog.sprites.size())
				continue;
			const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(spriteId)];
			JsonValue s = jObj();
			put(s, "id", jInt(entry.id));
			put(s, "name", jStr(entry.name));
			put(s, "width", jInt(entry.width));
			put(s, "height", jInt(entry.height));
			put(s, "editable", jBool(entry.editable));
			put(s, "referenced", jBool(entry.referenced));
			put(s, "modified", jBool(isModified(project, entry.id)));
			push(sprites, s);
		}
		put(out, "sprites", sprites);
		put(out, "sprite_count", jUInt(sprites.array.size()));
		ToolResult result;
		result.structured = out;
		result.text = "sequence " + std::to_string(id) + " uses " + std::to_string(sprites.array.size()) + " sprite(s)";
		return result;
	}

	const int64_t rawSprite = optInt(args, "sprite_id", -1);
	if (rawSprite < 0 || static_cast<size_t>(rawSprite) >= project.catalog.sprites.size())
		throw ToolFailure("animation_sprites: sprite_id is out of range 0.." +
			std::to_string(project.catalog.sprites.empty() ? 0 : project.catalog.sprites.size() - 1));
	const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(rawSprite)];
	const int64_t rawMax = optInt(args, "max_usages", 50);
	const size_t maxUsages = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(500, rawMax)));

	put(out, "query", jStr("sprite"));
	JsonValue sprite = jObj();
	put(sprite, "id", jInt(entry.id));
	put(sprite, "name", jStr(entry.name));
	put(sprite, "width", jInt(entry.width));
	put(sprite, "height", jInt(entry.height));
	put(sprite, "editable", jBool(entry.editable));
	put(sprite, "modified", jBool(isModified(project, entry.id)));
	put(sprite, "reference_count", jUInt(entry.referenceCount));
	put(out, "sprite", sprite);

	std::map<uint32_t, std::pair<size_t, std::pair<size_t, int>>> perSequence; // seq -> (layers, (maxFrameIndex, firstFrame))
	for (const SpriteUsage& usage : entry.usages)
	{
		auto& slot = perSequence[usage.sequenceId];
		slot.first += 1;
		if (slot.second.first < static_cast<size_t>(usage.frameIndex + 1))
			slot.second.first = static_cast<size_t>(usage.frameIndex + 1);
	}
	JsonValue animations = jArr();
	for (const auto& item : perSequence)
	{
		const uint32_t seqId = item.first;
		JsonValue a = jObj();
		put(a, "sequence_id", jUInt(seqId));
		const SequenceSummary* summary = findSequence(project, seqId);
		put(a, "code", jStr(summary != nullptr ? asciiPreview(summary->rawName) : std::string()));
		put(a, "name", jStr(summary != nullptr ? (summary->name.empty() ? asciiPreview(summary->rawName) : summary->name) : std::string()));
		put(a, "layer_uses", jUInt(item.second.first));
		put(a, "sequence_frame_count", jInt(summary != nullptr ? summary->frameCount : 0));
		push(animations, a);
	}
	put(out, "animations", animations);
	put(out, "animation_count", jUInt(animations.array.size()));

	JsonValue usages = jArr();
	const size_t shown = std::min(maxUsages, entry.usages.size());
	for (size_t i = 0; i < shown; ++i)
	{
		const SpriteUsage& usage = entry.usages[i];
		JsonValue u = jObj();
		put(u, "sequence_id", jUInt(usage.sequenceId));
		put(u, "frame_index", jInt(usage.frameIndex));
		put(u, "layer_index", jInt(usage.layerIndex));
		put(u, "slot", jInt(usage.slot));
		put(u, "offset_x", jInt(usage.offsetX));
		put(u, "offset_y", jInt(usage.offsetY));
		push(usages, u);
	}
	put(out, "usages", usages);
	put(out, "usages_truncated", jBool(entry.usages.size() > shown));
	ToolResult result;
	result.structured = out;
	result.text = "sprite " + std::to_string(entry.id) + " is used in " + std::to_string(animations.array.size()) + " animation(s)";
	return result;
}

ToolResult animationCheck(const JsonValue& args, ToolContext&)
{
	const std::string dir = needString(args, "project_dir");
	const int64_t rawMax = optInt(args, "max_issues", 50);
	const size_t maxIssues = static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(200, rawMax)));
	const Project project = loadChecked(dir, "animation_check");

	JsonValue issues = jArr();
	auto addIssue = [&issues](const char* severity, const char* code, const std::string& message,
		int spriteId, int64_t sequenceId)
	{
		JsonValue issue = jObj();
		put(issue, "severity", jStr(severity));
		put(issue, "code", jStr(code));
		put(issue, "message", jStr(message));
		if (spriteId >= 0)
			put(issue, "sprite_id", jInt(spriteId));
		if (sequenceId >= 0)
			put(issue, "sequence_id", jInt(sequenceId));
		push(issues, issue);
	};

	if (project.catalog.invalidCgReferences > 0)
		addIssue("error", "invalid_cg_references",
			std::to_string(project.catalog.invalidCgReferences) + " .ha6 layer(s) reference .cg sprite ids outside the catalog",
			-1, -1);

	const std::vector<int> edited = modifiedSpriteIds(project);
	JsonValue impact = jArr();
	for (int id : edited)
	{
		const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(id)];
		IndexedImage working;
		bool modified = false;
		std::string error;
		JsonValue item = jObj();
		put(item, "sprite_id", jInt(id));
		put(item, "name", jStr(entry.name));
		put(item, "width", jInt(entry.width));
		put(item, "height", jInt(entry.height));
		put(item, "reference_count", jUInt(entry.referenceCount));
		put(item, "animation_count", jUInt(0));
		if (!loadWorkingSprite(project, id, working, modified, &error))
		{
			addIssue("warning", "sprite_load_failed", "cannot load working sprite " + std::to_string(id) + ": " + error, id, -1);
			push(impact, item);
			continue;
		}
		size_t transparent = 0;
		bool touchesBorder = false;
		for (int y = 0; y < working.height; ++y)
		{
			for (int x = 0; x < working.width; ++x)
			{
				const uint8_t index = working.indices[static_cast<size_t>(y) * static_cast<size_t>(working.width) + static_cast<size_t>(x)];
				if (index == 0)
				{
					++transparent;
					continue;
				}
				if (x == 0 || y == 0 || x == working.width - 1 || y == working.height - 1)
					touchesBorder = true;
			}
		}
		const size_t totalPixels = working.indices.size();
		std::set<uint32_t> sequences;
		std::set<std::pair<uint32_t, int>> frames;
		for (const SpriteUsage& usage : entry.usages)
		{
			sequences.insert(usage.sequenceId);
			frames.insert(std::make_pair(usage.sequenceId, usage.frameIndex));
		}
		JsonValue seqArray = jArr();
		for (uint32_t seqId : sequences)
			push(seqArray, jUInt(seqId));
		put(item, "animation_ids", seqArray);
		put(item, "animation_count", jUInt(sequences.size()));
		put(item, "frame_count", jUInt(frames.size()));
		put(item, "transparent_pixels", jUInt(transparent));
		put(item, "opaque_pixels", jUInt(totalPixels - transparent));
		put(item, "touches_border", jBool(touchesBorder));
		push(impact, item);

		if (entry.referenceCount == 0)
			addIssue("info", "edited_sprite_unreferenced",
				"sprite " + std::to_string(id) + " is edited but no .ha6 animation references it", id, -1);
		if (totalPixels > 0 && transparent == totalPixels)
			addIssue("warning", "edited_sprite_fully_transparent",
				"sprite " + std::to_string(id) + " is fully transparent after editing; its animations will show a gap", id, -1);
		if (touchesBorder)
			addIssue("info", "edited_sprite_touches_border",
				"sprite " + std::to_string(id) + " has opaque pixels on its bitmap border; check alignment/clipping against neighbour frames (heuristic)", id, -1);
	}

	// Aggregate animation counts and sequences with zero .cg layers or sprite-less frames.
	size_t totalFrames = 0, totalLayers = 0, cgLayers = 0, patLayers = 0;
	for (const SequenceSummary& seq : project.catalog.sequences)
	{
		totalFrames += static_cast<size_t>(std::max(0, seq.frameCount));
		totalLayers += static_cast<size_t>(std::max(0, seq.cgLayerCount + seq.patLayerCount));
		cgLayers += static_cast<size_t>(std::max(0, seq.cgLayerCount));
		patLayers += static_cast<size_t>(std::max(0, seq.patLayerCount));
		if (seq.cgLayerCount == 0 && seq.patLayerCount == 0)
			addIssue("info", "sequence_without_visual_layers",
				"sequence " + std::to_string(seq.id) + " (" + asciiPreview(seq.rawName) + ") has no visual layers", -1, seq.id);
	}

	const bool truncated = issues.array.size() > maxIssues;
	if (truncated)
		issues.array.resize(maxIssues);

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "project_dir", jStr(project.root));
	put(out, "character_id", jStr(project.characterId));
	put(out, "ha6_present", jBool(!project.ha6.file.empty()));
	put(out, "sequence_count", jUInt(project.catalog.sequences.size()));
	put(out, "frame_count", jUInt(totalFrames));
	put(out, "layer_count", jUInt(totalLayers));
	put(out, "cg_layer_count", jUInt(cgLayers));
	put(out, "pat_layer_count", jUInt(patLayers));
	put(out, "invalid_cg_references", jUInt(project.catalog.invalidCgReferences));
	put(out, "edited_sprite_count", jUInt(edited.size()));
	put(out, "edited_sprite_impact", impact);
	put(out, "issue_count", jUInt(issues.array.size()));
	put(out, "issues", issues);
	put(out, "issues_truncated", jBool(truncated));
	put(out, "checks_are_heuristic", jBool(true));
	put(out, "note", jStr("Core guarantees preserved dimensions and untouched .ha6/.pat; border/transparency checks are heuristics to guide visual review, not proof of in-game alignment."));
	ToolResult result;
	result.structured = out;
	result.text = "checked consistency: " + std::to_string(edited.size()) + " edited sprite(s), " +
		std::to_string(issues.array.size()) + " issue(s)";
	return result;
}

} // namespace

void registerAnimationTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "animation_list";
		tool.title = "List animations/sequences";
		tool.domain = "animations";
		tool.description =
			"List .ha6 animation sequences mapped by the catalog with frame/layer/duration counts and unique "
			".cg sprite counts. Supports case-insensitive substring filtering and pagination. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "filter": {"type": "string", "description": "Case-insensitive substring over sequence id, code and name"},
    "limit": {"type": "integer", "minimum": 1, "maximum": 1000, "description": "Page size (default 100)"},
    "offset": {"type": "integer", "minimum": 0, "description": "Skip this many matches (default 0)"}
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
    "ha6_present": {"type": "boolean"}, "total_sequences": {"type": "integer"}, "matched": {"type": "integer"},
    "offset": {"type": "integer"}, "limit": {"type": "integer"}, "returned": {"type": "integer"},
    "truncated": {"type": "boolean"}, "sequences": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "project_dir", "character_id", "ha6_present", "total_sequences", "matched", "returned", "truncated", "sequences"],
  "additionalProperties": true
}
)JSON");
		tool.handler = animationList;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "animation_info";
		tool.title = "Inspect one animation sequence";
		tool.domain = "animations";
		tool.description =
			"Read one .ha6 sequence from the project's original animation file and return its frames (duration, "
			"hitbox/attackbox counters) and visual layers (slot, kind, sprite, offsets, sprite validity and "
			"modified status), bounded by max_frames. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sequence_id": {"type": "integer", "minimum": 0},
    "max_frames": {"type": "integer", "minimum": 1, "maximum": 500, "description": "Frames with layer details to include (default 50)"}
  },
  "required": ["project_dir", "sequence_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "project_dir": {"type": "string"}, "character_id": {"type": "string"},
    "sequence": {"type": "object"}, "frames": {"type": "array", "items": {"type": "object"}},
    "frames_truncated": {"type": "boolean"}, "total_layers": {"type": "integer"},
    "cg_layers": {"type": "integer"}, "pat_layers": {"type": "integer"},
    "sprites": {"type": "array", "items": {"type": "object"}}, "unique_sprite_count": {"type": "integer"}
  },
  "required": ["ok", "project_dir", "character_id", "sequence", "frames", "total_layers", "cg_layers", "pat_layers", "sprites", "unique_sprite_count"],
  "additionalProperties": true
}
)JSON");
		tool.handler = animationInfo;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "animation_sprites";
		tool.title = "Map sequence and sprite usage";
		tool.domain = "animations";
		tool.description =
			"Mapping query: with sequence_id, list every .cg sprite used by that sequence; with sprite_id, list "
			"every animation that uses the sprite plus bounded frame/layer/offset usages. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "sequence_id": {"type": "integer", "minimum": 0, "description": "Sequence to list sprites for (mutually exclusive with sprite_id)"},
    "sprite_id": {"type": "integer", "minimum": 0, "description": "Sprite to list animations/usages for (mutually exclusive with sequence_id)"},
    "max_usages": {"type": "integer", "minimum": 0, "maximum": 500, "description": "Maximum usage entries when querying a sprite (default 50)"}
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
    "query": {"type": "string", "enum": ["sequence", "sprite"]},
    "sequence": {"type": "object"}, "sprites": {"type": "array", "items": {"type": "object"}},
    "sprite_count": {"type": "integer"}, "sprite": {"type": "object"},
    "animations": {"type": "array", "items": {"type": "object"}}, "animation_count": {"type": "integer"},
    "usages": {"type": "array", "items": {"type": "object"}}, "usages_truncated": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "character_id", "query"],
  "additionalProperties": true
}
)JSON");
		tool.handler = animationSprites;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "animation_check";
		tool.title = "Check animation consistency heuristics";
		tool.domain = "animations";
		tool.description =
			"Check the project's animation/sprite consistency after edits: invalid .cg references, which "
			"animations are affected by each edited sprite, fully transparent edited sprites, opaque pixels "
			"touching the bitmap border (alignment/clipping heuristic) and sequences without visual layers. "
			"Heuristic checks complement, but do not replace, in-game visual review. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1},
    "max_issues": {"type": "integer", "minimum": 0, "maximum": 200, "description": "Maximum issues returned (default 50)"}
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
    "ha6_present": {"type": "boolean"}, "sequence_count": {"type": "integer"}, "frame_count": {"type": "integer"},
    "layer_count": {"type": "integer"}, "cg_layer_count": {"type": "integer"}, "pat_layer_count": {"type": "integer"},
    "invalid_cg_references": {"type": "integer"}, "edited_sprite_count": {"type": "integer"},
    "edited_sprite_impact": {"type": "array", "items": {"type": "object"}},
    "issue_count": {"type": "integer"}, "issues": {"type": "array", "items": {"type": "object"}},
    "issues_truncated": {"type": "boolean"}, "checks_are_heuristic": {"type": "boolean"}
  },
  "required": ["ok", "project_dir", "character_id", "ha6_present", "sequence_count", "frame_count", "layer_count", "invalid_cg_references", "edited_sprite_count", "edited_sprite_impact", "issue_count", "issues", "checks_are_heuristic"],
  "additionalProperties": true
}
)JSON");
		tool.handler = animationCheck;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
