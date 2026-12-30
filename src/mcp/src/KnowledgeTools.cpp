#include "McpInternal.h"

#include "sprite/Fs.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace uni2 {
namespace mcp {

namespace {

std::string executableDirectory()
{
#ifdef _WIN32
	char buffer[4096];
	const DWORD length = GetModuleFileNameA(nullptr, buffer, static_cast<DWORD>(sizeof(buffer)));
	if (length > 0 && length < sizeof(buffer))
		return fs::parent(std::string(buffer, length));
#else
	char buffer[4096];
	const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
	if (length > 0)
	{
		buffer[length] = '\0';
		return fs::parent(std::string(buffer));
	}
#endif
	return std::string();
}

JsonValue parseSchema(const char* text)
{
	JsonValue value;
	std::string error;
	if (!JsonValue::parse(text, value, &error))
		throw ToolFailure(std::string("internal schema parse error: ") + error);
	return value;
}

std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

std::string resolveKnowledgeRoot(const JsonValue& args)
{
	std::string root = optString(args, "knowledge_root");
	if (root.empty())
	{
		if (const char* const env = std::getenv("UNI2_SPRITE_KNOWLEDGE_ROOT"))
			if (env[0] != '\0')
				root = env;
	}
	if (root.empty())
	{
		if (fs::exists(fs::join("knowledge", "index.json")))
			root = "knowledge";
		else if (fs::exists("index.json") && fs::fileName(fs::absolute(".")) == "knowledge")
			root = ".";
	}
	if (root.empty())
	{
		std::string dir = fs::absolute(".");
		for (int i = 0; i < 4 && root.empty(); ++i)
		{
			const std::string candidate = fs::join(dir, "knowledge");
			if (fs::exists(fs::join(candidate, "index.json")))
				root = candidate;
			const std::string parent = fs::parent(dir);
			if (parent == dir)
				break;
			dir = parent;
		}
	}
	if (root.empty())
	{
		const std::string exeDir = executableDirectory();
		if (!exeDir.empty())
		{
			const std::string candidates[] = {
				fs::join(exeDir, "knowledge"),
				fs::join(fs::parent(exeDir), "knowledge"),
				fs::join(fs::parent(exeDir), "share", "doc/uni2-modsprites-addon/knowledge")
			};
			for (const std::string& candidate : candidates)
			{
				if (fs::exists(fs::join(candidate, "index.json")))
				{
					root = candidate;
					break;
				}
			}
		}
	}
	if (root.empty())
		throw ToolFailure("knowledge index not found: pass knowledge_root (folder containing index.json), "
			"set UNI2_SPRITE_KNOWLEDGE_ROOT, or run from the repository root");
	if (!fs::exists(fs::join(root, "index.json"))
		&& fs::exists(fs::join(root, "knowledge", "index.json")))
		root = fs::join(root, "knowledge");
	if (!fs::isDirectory(root))
		throw ToolFailure("knowledge_root is not a directory: " + root);
	return fs::absolute(root);
}

struct KnowledgeIndex
{
	std::string root;
	std::string indexPath;
	std::vector<JsonValue> facts;
};

KnowledgeIndex loadIndex(const JsonValue& args)
{
	KnowledgeIndex index;
	index.root = resolveKnowledgeRoot(args);
	index.indexPath = fs::join(index.root, "index.json");
	JsonValue doc;
	std::string error;
	if (!JsonValue::parseFile(index.indexPath, doc, &error))
		throw ToolFailure("cannot load knowledge index '" + index.indexPath + "': " + error);
	if (!doc.isObject())
		throw ToolFailure("knowledge index root must be a JSON object");
	const JsonValue* const facts = doc.find("facts");
	if (facts == nullptr || !facts->isArray())
		throw ToolFailure("knowledge index is missing the 'facts' array");
	for (const JsonValue& fact : facts->array)
		if (fact.isObject())
			index.facts.push_back(fact);
	return index;
}

std::string factText(const JsonValue& fact)
{
	std::string text = fact.stringOr("id") + "\n" + fact.stringOr("category") + "\n" +
		fact.stringOr("title") + "\n" + fact.stringOr("summary") + "\n" + fact.stringOr("body") + "\n" +
		fact.stringOr("source") + "\n" + fact.stringOr("classification") + "\n";
	if (const JsonValue* const tags = fact.find("tags"); tags != nullptr && tags->isArray())
		for (const JsonValue& tag : tags->array)
			if (tag.isString())
				text += tag.string + "\n";
	if (const JsonValue* const chars = fact.find("characters"); chars != nullptr && chars->isArray())
		for (const JsonValue& c : chars->array)
			if (c.isString())
				text += c.string + "\n";
	return text;
}

JsonValue factBrief(const JsonValue& fact, const std::string& query)
{
	JsonValue item = jObj();
	put(item, "id", jStr(fact.stringOr("id")));
	put(item, "category", jStr(fact.stringOr("category")));
	put(item, "title", jStr(fact.stringOr("title")));
	put(item, "summary", jStr(fact.stringOr("summary")));
	put(item, "source", jStr(fact.stringOr("source")));
	put(item, "classification", jStr(fact.stringOr("classification")));
	if (const JsonValue* const tags = fact.find("tags"); tags != nullptr && tags->isArray())
	{
		JsonValue arr = jArr();
		for (const JsonValue& t : tags->array)
			if (t.isString())
				push(arr, jStr(t.string));
		put(item, "tags", arr);
	}
	const std::string body = fact.stringOr("body");
	std::string lowered = lowerCopy(body);
	const std::string needle = lowerCopy(query);
	const size_t pos = needle.empty() ? std::string::npos : lowered.find(needle);
	if (pos == std::string::npos || pos < 200)
	{
		put(item, "snippet", jStr(body.size() > 500 ? body.substr(0, 500) + "..." : body));
	}
	else
	{
		const size_t start = pos > 120 ? pos - 120 : 0;
		put(item, "snippet", jStr((start > 0 ? std::string("...") : std::string()) +
			body.substr(start, 500) + (start + 500 < body.size() ? "..." : "")));
	}
	return item;
}

bool factMatchesCharacter(const JsonValue& fact, const std::string& characterId)
{
	const std::string wanted = lowerCopy(characterId);
	if (const JsonValue* const chars = fact.find("characters"); chars != nullptr && chars->isArray())
	{
		for (const JsonValue& c : chars->array)
			if (c.isString() && lowerCopy(c.string) == wanted)
				return true;
	}
	if (const JsonValue* const tags = fact.find("tags"); tags != nullptr && tags->isArray())
	{
		for (const JsonValue& t : tags->array)
			if (t.isString() && lowerCopy(t.string) == wanted)
				return true;
	}
	return false;
}

ToolResult knowledgeSearch(const JsonValue& args, ToolContext&)
{
	const std::string query = needString(args, "query");
	if (query.empty())
		throw ToolFailure("knowledge_search: query must not be empty");
	const std::string category = optString(args, "category");
	const std::string characterId = optString(args, "character_id");
	const int64_t rawLimit = optInt(args, "limit", 10);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(50, rawLimit)));
	const KnowledgeIndex index = loadIndex(args);

	std::vector<std::string> terms;
	size_t start = 0;
	while (start < query.size())
	{
		size_t space = query.find(' ', start);
		if (space == std::string::npos)
			space = query.size();
		if (space > start)
			terms.push_back(lowerCopy(query.substr(start, space - start)));
		start = space + 1;
	}

	JsonValue results = jArr();
	size_t matched = 0;
	for (const JsonValue& fact : index.facts)
	{
		if (!category.empty() && lowerCopy(fact.stringOr("category")) != lowerCopy(category))
			continue;
		if (!characterId.empty() && !factMatchesCharacter(fact, characterId))
			continue;
		const std::string text = lowerCopy(factText(fact));
		bool all = true;
		for (const std::string& term : terms)
			if (text.find(term) == std::string::npos)
			{
				all = false;
				break;
			}
		if (!all)
			continue;
		++matched;
		if (results.array.size() < limit)
			push(results, factBrief(fact, query));
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "knowledge_root", jStr(index.root));
	put(out, "index_path", jStr(index.indexPath));
	put(out, "query", jStr(query));
	put(out, "total_facts", jUInt(index.facts.size()));
	put(out, "matched", jUInt(matched));
	put(out, "returned", jUInt(results.array.size()));
	put(out, "truncated", jBool(matched > results.array.size()));
	put(out, "results", results);
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(matched) + " knowledge fact(s) matched '" + query + "'";
	return result;
}

ToolResult knowledgeGetFormat(const JsonValue& args, ToolContext&)
{
	const std::string formatName = lowerCopy(needString(args, "format"));
	if (formatName.empty())
		throw ToolFailure("knowledge_get_format: format must not be empty");
	const KnowledgeIndex index = loadIndex(args);
	JsonValue facts = jArr();
	for (const JsonValue& fact : index.facts)
	{
		if (lowerCopy(fact.stringOr("category")) != "format")
			continue;
		bool match = lowerCopy(fact.stringOr("id")) == ("format-" + formatName) ||
			lowerCopy(fact.stringOr("id")) == ("format-" + formatName + "-file");
		if (const JsonValue* const tags = fact.find("tags"); tags != nullptr && tags->isArray())
		{
			for (const JsonValue& t : tags->array)
				if (t.isString() && lowerCopy(t.string) == formatName)
					match = true;
		}
		if (!match)
			continue;
		JsonValue full = fact;
		push(facts, full);
	}
	if (facts.array.empty())
		throw ToolFailure("knowledge_get_format: no format fact found for '" + formatName + "' (try cg, pal, pat, ha6)");
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "knowledge_root", jStr(index.root));
	put(out, "format", jStr(formatName));
	put(out, "count", jUInt(facts.array.size()));
	put(out, "facts", facts);
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(facts.array.size()) + " format fact(s) for " + formatName;
	return result;
}

ToolResult knowledgeGetLimitations(const JsonValue& args, ToolContext&)
{
	const std::string characterId = optString(args, "character_id");
	const int64_t rawLimit = optInt(args, "limit", 50);
	const size_t limit = static_cast<size_t>(std::max<int64_t>(1, std::min<int64_t>(200, rawLimit)));
	const KnowledgeIndex index = loadIndex(args);
	JsonValue facts = jArr();
	size_t matched = 0;
	for (const JsonValue& fact : index.facts)
	{
		const std::string category = lowerCopy(fact.stringOr("category"));
		bool isLimitation = category == "limitation" || category == "limitations";
		if (!isLimitation)
		{
			if (const JsonValue* const tags = fact.find("tags"); tags != nullptr && tags->isArray())
				for (const JsonValue& t : tags->array)
					if (t.isString() && lowerCopy(t.string) == "limitation")
						isLimitation = true;
		}
		if (!isLimitation)
			continue;
		if (!characterId.empty() && !factMatchesCharacter(fact, characterId))
			continue;
		++matched;
		if (facts.array.size() < limit)
			push(facts, fact);
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "knowledge_root", jStr(index.root));
	put(out, "character_id", jStr(characterId));
	put(out, "matched", jUInt(matched));
	put(out, "returned", jUInt(facts.array.size()));
	put(out, "truncated", jBool(matched > facts.array.size()));
	put(out, "limitations", facts);
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(matched) + " limitation fact(s)";
	return result;
}

ToolResult knowledgeGetCharacter(const JsonValue& args, ToolContext&)
{
	const std::string characterId = needString(args, "character_id");
	if (characterId.empty())
		throw ToolFailure("knowledge_get_character: character_id must not be empty");
	const KnowledgeIndex index = loadIndex(args);
	JsonValue facts = jArr();
	for (const JsonValue& fact : index.facts)
	{
		if (!factMatchesCharacter(fact, characterId))
			continue;
		push(facts, fact);
	}
	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "knowledge_root", jStr(index.root));
	put(out, "character_id", jStr(characterId));
	put(out, "count", jUInt(facts.array.size()));
	put(out, "facts", facts);
	put(out, "note", jStr("Only facts present in knowledge/index.json are returned; absence of facts does not prove a character is unsupported."));
	ToolResult result;
	result.structured = out;
	result.text = std::to_string(facts.array.size()) + " knowledge fact(s) for " + characterId;
	return result;
}

} // namespace

void registerKnowledgeTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "knowledge_search";
		tool.title = "Search technical knowledge base";
		tool.domain = "knowledge";
		tool.description =
			"Full-text search (all whitespace-separated terms must match, case-insensitive) over the shared "
			"knowledge/index.json facts about formats, characters and limitations. Optional category and "
			"character_id filters. Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "query": {"type": "string", "minLength": 1},
    "category": {"type": "string", "description": "Optional exact category filter (format, limitation, character, workflow, ...)"},
    "character_id": {"type": "string", "description": "Optional character filter such as chr007"},
    "limit": {"type": "integer", "minimum": 1, "maximum": 50, "description": "Maximum results (default 10)"},
    "knowledge_root": {"type": "string", "description": "Folder containing index.json (default: env UNI2_SPRITE_KNOWLEDGE_ROOT, ./knowledge, or nearest ancestor knowledge/)"}
  },
  "required": ["query"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "knowledge_root": {"type": "string"}, "index_path": {"type": "string"},
    "query": {"type": "string"}, "total_facts": {"type": "integer"}, "matched": {"type": "integer"},
    "returned": {"type": "integer"}, "truncated": {"type": "boolean"},
    "results": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "knowledge_root", "query", "total_facts", "matched", "returned", "results"],
  "additionalProperties": true
}
)JSON");
		tool.handler = knowledgeSearch;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "knowledge_get_format";
		tool.title = "Read format facts";
		tool.domain = "knowledge";
		tool.description =
			"Return the full knowledge facts documented for a game file format (tags/id matching e.g. cg, "
			"pal, pat, ha6). Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "format": {"type": "string", "minLength": 2, "description": "Format name: cg, pal, pat or ha6"},
    "knowledge_root": {"type": "string"}
  },
  "required": ["format"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "knowledge_root": {"type": "string"}, "format": {"type": "string"},
    "count": {"type": "integer"}, "facts": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "knowledge_root", "format", "count", "facts"],
  "additionalProperties": true
}
)JSON");
		tool.handler = knowledgeGetFormat;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "knowledge_get_limitations";
		tool.title = "Read known limitations";
		tool.domain = "knowledge";
		tool.description =
			"Return known technical limitations from the knowledge base, optionally filtered to a character "
			"(facts tagged with that character_id). Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "character_id": {"type": "string", "description": "Optional character filter such as chr007"},
    "limit": {"type": "integer", "minimum": 1, "maximum": 200, "description": "Maximum facts (default 50)"},
    "knowledge_root": {"type": "string"}
  },
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "knowledge_root": {"type": "string"}, "character_id": {"type": "string"},
    "matched": {"type": "integer"}, "returned": {"type": "integer"}, "truncated": {"type": "boolean"},
    "limitations": {"type": "array", "items": {"type": "object"}}
  },
  "required": ["ok", "knowledge_root", "matched", "returned", "limitations"],
  "additionalProperties": true
}
)JSON");
		tool.handler = knowledgeGetLimitations;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "knowledge_get_character";
		tool.title = "Read character knowledge facts";
		tool.domain = "knowledge";
		tool.description =
			"Return knowledge-base facts tagged with a character id (structural findings, limitations, "
			"validation evidence). Read-only.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "character_id": {"type": "string", "minLength": 6, "maxLength": 6, "description": "Character id such as chr007"},
    "knowledge_root": {"type": "string"}
  },
  "required": ["character_id"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "knowledge_root": {"type": "string"}, "character_id": {"type": "string"},
    "count": {"type": "integer"}, "facts": {"type": "array", "items": {"type": "object"}},
    "note": {"type": "string"}
  },
  "required": ["ok", "knowledge_root", "character_id", "count", "facts"],
  "additionalProperties": true
}
)JSON");
		tool.handler = knowledgeGetCharacter;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
