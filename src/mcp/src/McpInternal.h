#pragma once

#include "sprite/Json.h"
#include "sprite/JsonRead.h"

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace uni2 {
namespace mcp {

// Error thrown by tool handlers for expected validation/operation failures.
// The server turns it into an MCP tool result with isError=true and a clear
// message; it never crashes the server loop.
class ToolFailure : public std::runtime_error
{
public:
	explicit ToolFailure(const std::string& message) : std::runtime_error(message) {}
};

struct ToolResult
{
	bool ok = true;
	JsonValue structured;
	std::string text;
	std::string error;
};

struct ToolContext
{
	std::string serverName;
	std::string domain;
	std::string auditLogPath;

	// Appends one JSON object line to the MCP audit log. Used by every
	// non-read-only tool after it completes (success or handled failure) so a
	// user can audit and recover from every file change made through MCP.
	void audit(const std::string& tool, const JsonValue& arguments, bool success, const std::string& summary);
};

struct ToolSpec
{
	std::string name;
	std::string title;
	std::string domain;
	std::string description;
	JsonValue inputSchema;
	JsonValue outputSchema;
	bool readOnly = true;
	bool destructive = false;
	bool idempotent = true;
	// Short human-readable description of what files the tool writes; empty
	// for read-only tools. Also used in the generated MCP reference.
	std::string writes;
	std::function<ToolResult(const JsonValue& args, ToolContext& ctx)> handler;
};

// ---------------------------------------------------------------- JSON helpers
JsonValue jNull();
JsonValue jBool(bool value);
JsonValue jInt(int64_t value);
JsonValue jUInt(uint64_t value);
JsonValue jNum(double value);
JsonValue jStr(const std::string& value);
JsonValue jArr();
JsonValue jObj();
void push(JsonValue& array, JsonValue value);
void put(JsonValue& object, const std::string& key, JsonValue value);

std::string stringifyJson(const JsonValue& value, int indent = -1);
std::string base64Encode(const std::vector<uint8_t>& data);
std::string base64Encode(const std::string& data);

// Argument helpers: throw ToolFailure with a useful message when missing or
// of the wrong type. Schema validation normally catches these earlier.
std::string needString(const JsonValue& args, const std::string& key);
std::string optString(const JsonValue& args, const std::string& key, const std::string& fallback = std::string());
bool optBool(const JsonValue& args, const std::string& key, bool fallback = false);
int64_t optInt(const JsonValue& args, const std::string& key, int64_t fallback = 0);
double optNumber(const JsonValue& args, const std::string& key, double fallback = 0.0);
bool hasKey(const JsonValue& args, const std::string& key);
const JsonValue& needArray(const JsonValue& args, const char* key);
const JsonValue& needObject(const JsonValue& args, const char* key);

// Schema validation for the JSON Schema subset used by tool schemas:
// type, properties, required, additionalProperties, enum, minimum, maximum,
// minLength, maxLength, minItems, maxItems, items, pattern is not supported.
bool validateSchema(const JsonValue& value, const JsonValue& schema, const std::string& path, std::string& error);

std::string absoluteNormalized(const std::string& path);
std::string absLower(const std::string& path);
std::string stateDirectory();
std::string makeBackupPath(const std::string& characterFolder, const std::string& variantName);
std::string timestampUtc();

// True for paths shaped like a game archive path (data/chrNNN/...). Write
// tools refuse these so MCP can never silently overwrite the game files.
bool looksLikeGameDataPath(const std::string& path);
// Refuses writes whose resolved path is inside the project's original folder
// or ends in .ha6/.pat.
bool forbidGameOrOriginalWrite(const std::string& path, const std::string& projectDir, const std::string& what);

// ------------------------------------------------------------------ registry
class ToolRegistry
{
public:
	void add(ToolSpec spec);
	const ToolSpec* find(const std::string& name) const;
	std::vector<const ToolSpec*> all() const;
	std::vector<const ToolSpec*> forDomain(const std::string& domain) const;

	static ToolRegistry build(const std::string& domainFilter);

private:
	std::vector<ToolSpec> m_tools;
};

// Domain registration functions.
void registerProjectTools(ToolRegistry& registry);
void registerFormatTools(ToolRegistry& registry);
void registerSpriteTools(ToolRegistry& registry);
void registerReconstructionTools(ToolRegistry& registry);
void registerCharacterTools(ToolRegistry& registry);
void registerVariationTools(ToolRegistry& registry);
void registerBundleTools(ToolRegistry& registry);
void registerScriptTools(ToolRegistry& registry);
void registerAnimationTools(ToolRegistry& registry);
void registerPaletteTools(ToolRegistry& registry);
void registerKnowledgeTools(ToolRegistry& registry);

const std::vector<std::string>& allDomains();

} // namespace mcp
} // namespace uni2
