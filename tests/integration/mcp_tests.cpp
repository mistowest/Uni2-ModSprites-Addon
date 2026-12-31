// Integration tests for the MCP servers. They drive the real JSON-RPC stdio
// loop in-process over synthetic fixtures, validating protocol behaviour,
// tool schemas, read/write tools, safety refusals, audit logging and
// variation install/backup/restore. No proprietary files are used.

#include "McpInternal.h"
#include "McpServer.h"

#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/PalFile.h"
#include "sprite/Project.h"
#include "sprite/Sha256.h"
#include "sprite/Version.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#ifndef UNI2_SPRITE_FIXTURE_DIR
#define UNI2_SPRITE_FIXTURE_DIR "tests/fixtures/synthetic"
#endif

using namespace uni2;
using namespace uni2::mcp;

namespace {

int g_failures = 0;
int g_checks = 0;

#define MT_CHECK(expr) do { \
	++g_checks; \
	if (!(expr)) { ++g_failures; std::cerr << "  FAIL line " << __LINE__ << ": " #expr "\n"; } \
} while (0)

#define MT_REQUIRE(expr) do { \
	++g_checks; \
	if (!(expr)) { ++g_failures; std::cerr << "  REQUIRE line " << __LINE__ << ": " #expr "\n"; return 1; } \
} while (0)

std::string fixture(const std::string& name)
{
	return fs::join(UNI2_SPRITE_FIXTURE_DIR, name);
}

std::string tempRoot(const std::string& label)
{
	const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
	const std::filesystem::path base = std::filesystem::temp_directory_path();
	const std::string path = (base / ("uni2-sprite-mcp-" + label + "-" +
		std::to_string(static_cast<long long>(now)))).string();
	std::string error;
	if (!fs::createDirectories(path, &error))
	{
		std::cerr << "cannot create temp root: " << error << "\n";
		return {};
	}
	return path;
}

std::string trimLine(std::string line)
{
	while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
		line.pop_back();
	return line;
}

bool hasIssueCode(const JsonValue& issues, const std::string& code)
{
	if (!issues.isArray())
		return false;
	for (const JsonValue& item : issues.array)
		if (item.stringOr("code") == code)
			return true;
	return false;
}

class Client
{
public:
	explicit Client(const std::string& auditPath = std::string(), const std::string& domain = std::string())
		: m_auditPath(auditPath)
	{
		m_registry = ToolRegistry::build(domain);
		m_options.serverName = domain.empty() ? "uni2-mcp" : "uni2-mcp-" + domain;
		m_options.domain = domain.empty() ? "all" : domain;
		m_options.auditLogPath = m_auditPath;
	}

	JsonValue raw(const std::string& payload, bool* framedOut = nullptr)
	{
		std::istringstream in(payload);
		std::ostringstream out;
		std::ostringstream log;
		runMcpServer(m_options, m_registry, in, out, log);
		std::string line = out.str();
		if (line.empty())
			return JsonValue{};
		if (line.compare(0, 15, "Content-Length:") == 0)
		{
			const size_t blank = line.find("\r\n\r\n");
			if (blank == std::string::npos)
				return JsonValue{};
			if (framedOut != nullptr)
				*framedOut = true;
			line = line.substr(blank + 4);
		}
		JsonValue parsed;
		std::string error;
		if (!JsonValue::parse(trimLine(line), parsed, &error))
			return JsonValue{};
		return parsed;
	}

	JsonValue rpc(const std::string& method, const JsonValue& params, int id = 1, bool withId = true)
	{
		JsonValue request = jObj();
		put(request, "jsonrpc", jStr("2.0"));
		if (withId)
			put(request, "id", jInt(id));
		put(request, "method", jStr(method));
		if (!params.isNull())
			put(request, "params", params);
		return raw(stringifyJson(request) + "\n");
	}

	// Returns the tool result object ({content, structuredContent?, isError}).
	JsonValue call(const std::string& name, const JsonValue& args, bool expectSuccess = true)
	{
		JsonValue params = jObj();
		put(params, "name", jStr(name));
		put(params, "arguments", args);
		const JsonValue response = rpc("tools/call", params, ++m_nextId);
		const JsonValue* const error = response.find("error");
		if (error != nullptr)
		{
			if (expectSuccess)
			{
				++g_failures;
				std::cerr << "  FAIL protocol error calling " << name << ": " << stringifyJson(*error) << "\n";
			}
			return response;
		}
		const JsonValue* const result = response.find("result");
		if (result == nullptr)
		{
			++g_failures;
			std::cerr << "  FAIL missing result calling " << name << "\n";
			return JsonValue{};
		}
		const bool isError = result->boolOr("isError", false);
		if (expectSuccess && isError)
		{
			++g_failures;
			std::cerr << "  FAIL tool " << name << " errored: " << stringifyJson(*result) << "\n";
		}
		if (!expectSuccess && !isError)
		{
			++g_failures;
			std::cerr << "  FAIL tool " << name << " was expected to fail\n";
		}
		return *result;
	}

	const JsonValue& structured(const JsonValue& result) const
	{
		static const JsonValue empty;
		const JsonValue* const value = result.find("structuredContent");
		return value != nullptr && value->isObject() ? *value : empty;
	}

	bool callOk(const std::string& name, const JsonValue& args, JsonValue& structuredOut)
	{
		const JsonValue result = call(name, args, true);
		if (result.isNull())
			return false;
		const JsonValue& sc = structured(result);
		if (!sc.isObject() || !sc.boolOr("ok", false))
			return false;
		structuredOut = sc;
		return true;
	}

	std::string callError(const std::string& name, const JsonValue& args)
	{
		const JsonValue result = call(name, args, false);
		if (!result.isObject())
			return std::string();
		const JsonValue* const content = result.find("content");
		if (content == nullptr || !content->isArray() || content->array.empty())
			return std::string();
		return content->array[0].stringOr("text");
	}

private:
	std::string m_auditPath;
	ToolRegistry m_registry;
	McpServerOptions m_options;
	int m_nextId = 100;
};

JsonValue object(std::initializer_list<std::pair<const char*, JsonValue>> items)
{
	JsonValue out = jObj();
	for (const auto& item : items)
		put(out, item.first, item.second);
	return out;
}

} // namespace

int main()
{
	std::cout << "Uni2-ModSprites-Addon MCP tests\n";
	const std::string root = tempRoot("workflow");
	MT_REQUIRE(!root.empty());
	const std::string auditPath = fs::join(root, "audit.jsonl");
	const std::string assetsDir = fs::join(root, "assets");
	const std::string projectDir = fs::join(root, "project");
	const std::string outputRoot = fs::join(root, "packages");
	std::string diagnosticPackageDir;
	const std::string uniRoot = fs::join(root, "UNI2-IM");
	const std::string knowledgeRoot = fs::join(root, "knowledge");
	std::string error;
	MT_REQUIRE(fs::createDirectories(assetsDir, &error));
	// Use the same data/chrNNN/ layout as the real game data directory.
	const std::string charDir = fs::join(assetsDir, "chr000");
	MT_REQUIRE(fs::createDirectories(charDir, &error));
	MT_REQUIRE(fs::createDirectories(uniRoot, &error));
	MT_REQUIRE(fs::createDirectories(knowledgeRoot, &error));
	for (const char* ext : { "cg", "pal", "pat", "ha6" })
		MT_REQUIRE(fs::copyFile(fixture(std::string("chr000.") + ext), fs::join(charDir, std::string("chr000.") + ext), &error));
	const std::string originalCgSha = sha256FileHex(fs::join(charDir, "chr000.cg"));
	const std::string originalPalSha = sha256FileHex(fs::join(charDir, "chr000.pal"));

	// ---------------------------------------------------------------- registry
	{
		ToolRegistry all = ToolRegistry::build("");
		const std::vector<const ToolSpec*> tools = all.all();
		MT_CHECK(tools.size() == 51);
		std::set<std::string> names;
		std::map<std::string, int> domainCounts;
		for (const ToolSpec* const tool : tools)
		{
			MT_CHECK(names.insert(tool->name).second);
			MT_CHECK(!tool->title.empty());
			MT_CHECK(!tool->description.empty());
			MT_CHECK(tool->inputSchema.isObject() && tool->inputSchema.stringOr("type") == "object");
			MT_CHECK(tool->outputSchema.isObject() && tool->outputSchema.stringOr("type") == "object");
			MT_CHECK(static_cast<bool>(tool->handler));
			if (!tool->readOnly)
				MT_CHECK(!tool->writes.empty());
			domainCounts[tool->domain]++;
		}
		MT_CHECK(domainCounts["projects"] == 5);
		MT_CHECK(domainCounts["formats"] == 5);
		MT_CHECK(domainCounts["sprites"] == 8);
		MT_CHECK(domainCounts["animations"] == 4);
		MT_CHECK(domainCounts["palettes"] == 4);
		MT_CHECK(domainCounts["reconstruction"] == 3);
		MT_CHECK(domainCounts["characters"] == 4);
		MT_CHECK(domainCounts["variations"] == 5);
		MT_CHECK(domainCounts["bundles"] == 7);
		MT_CHECK(domainCounts["scripts"] == 2);
		MT_CHECK(domainCounts["knowledge"] == 4);
		MT_CHECK(all.forDomain("sprites").size() == 8);
		MT_CHECK(all.forDomain("bundles").size() == 7);
		MT_CHECK(all.forDomain("knowledge").size() == 4);
		MT_CHECK(ToolRegistry::build("sprites").all().size() == 8);
		MT_CHECK(ToolRegistry::build("characters").all().size() == 4);
		MT_CHECK(ToolRegistry::build("bundles").all().size() == 7);
		bool threw = false;
		try { ToolRegistry::build("no-such-domain"); } catch (const ToolFailure&) { threw = true; }
		MT_CHECK(threw);
		// Read-only tools declare no writes; every tool documents itself with a
		// substantive description and a domain classification.
		for (const ToolSpec* const tool : tools)
		{
			MT_CHECK(tool->description.size() >= 20);
			MT_CHECK(!tool->domain.empty());
			if (tool->readOnly)
				MT_CHECK(tool->writes.empty());
			else
				MT_CHECK(!tool->writes.empty());
		}
	}

	// ---------------------------------------------------------------- protocol
	{
		Client client(auditPath);
		const JsonValue init = client.rpc("initialize", object({
			{ "protocolVersion", jStr("2025-03-26") },
			{ "capabilities", jObj() },
			{ "clientInfo", object({ { "name", jStr("mcp-test") }, { "version", jStr("1.0") } }) }
		}), 1);
		const JsonValue* const result = init.find("result");
		MT_REQUIRE(result != nullptr && result->isObject());
		MT_CHECK(result->stringOr("protocolVersion") == "2025-03-26");
		MT_CHECK(result->find("capabilities") != nullptr);
		const JsonValue* const info = result->find("serverInfo");
		MT_REQUIRE(info != nullptr);
		MT_CHECK(info->stringOr("name") == "uni2-mcp");
		MT_CHECK(info->stringOr("version") == kVersion);
		MT_CHECK(!result->stringOr("instructions").empty());

		// Notification (no id) must not produce a response.
		const JsonValue notification = client.rpc("notifications/initialized", JsonValue{}, 0, false);
		MT_CHECK(notification.isNull());

		const JsonValue list = client.rpc("tools/list", JsonValue{}, 2);
		const JsonValue* const tools = list.find("result") != nullptr ? list.find("result")->find("tools") : nullptr;
		MT_REQUIRE(tools != nullptr && tools->isArray());
		MT_CHECK(tools->array.size() == 51);
		for (const JsonValue& tool : tools->array)
		{
			MT_CHECK(tool.isString() || tool.stringOr("name").size() > 0);
			const JsonValue* const annotations = tool.find("annotations");
			MT_REQUIRE(annotations != nullptr);
			MT_CHECK(annotations->find("readOnlyHint") != nullptr);
			MT_CHECK(annotations->find("destructiveHint") != nullptr);
			const JsonValue* const meta = tool.find("_meta");
			MT_REQUIRE(meta != nullptr);
			MT_CHECK(!meta->stringOr("uni2/domain").empty());
		}

		const JsonValue ping = client.rpc("ping", JsonValue{}, 3);
		MT_CHECK(ping.find("result") != nullptr);
		const JsonValue unknownMethod = client.rpc("does/not/exist", JsonValue{}, 4);
		MT_CHECK(unknownMethod.find("error") != nullptr &&
			unknownMethod.find("error")->intOr("code") == -32601);
		const JsonValue unknownTool = client.rpc("tools/call", object({
			{ "name", jStr("no_such_tool") }, { "arguments", jObj() }
		}), 5);
		MT_CHECK(unknownTool.find("error") != nullptr &&
			unknownTool.find("error")->intOr("code") == -32602);

		const JsonValue parseError = client.raw("{not json}\n");
		MT_CHECK(parseError.find("error") != nullptr &&
			parseError.find("error")->intOr("code") == -32700);

		// Domain server exposes only its domain and identifies itself.
		Client domainClient(auditPath, "sprites");
		const JsonValue domainInit = domainClient.rpc("initialize", object({
			{ "protocolVersion", jStr("2025-06-18") }
		}), 1);
		MT_REQUIRE(domainInit.find("result") != nullptr);
		MT_CHECK(domainInit.find("result")->stringOr("protocolVersion") == "2025-06-18");
		MT_CHECK(domainInit.find("result")->find("serverInfo")->stringOr("name") == "uni2-mcp-sprites");
		const JsonValue domainList = domainClient.rpc("tools/list", JsonValue{}, 2);
		MT_CHECK(domainList.find("result")->find("tools")->array.size() == 8);

		// Content-Length framing: request framed -> response framed.
		const std::string body = stringifyJson(object({
			{ "jsonrpc", jStr("2.0") }, { "id", jInt(9) }, { "method", jStr("ping") }
		}));
		bool framed = false;
		const JsonValue framedResponse = client.raw("Content-Length: " + std::to_string(body.size()) +
			"\r\n\r\n" + body, &framed);
		MT_CHECK(framed);
		MT_CHECK(framedResponse.find("result") != nullptr);

		// Batch request returns an array.
		const JsonValue batch = client.raw("[{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"ping\"},"
			"{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"},"
			"{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"ping\"}]\n");
		MT_CHECK(batch.isArray() && batch.array.size() == 2);

		// Invalid arguments (schema) returns an isError tool result, not a crash.
		Client small(auditPath);
		JsonValue wrong = jObj();
		put(wrong, "limit", jStr("five"));
		const std::string message = small.callError("sprite_list", wrong);
		MT_CHECK(message.find("invalid arguments") != std::string::npos);
		MT_CHECK(small.callError("sprite_list", jObj()).find("project_dir") != std::string::npos);
	}

	// -------------------------------------------------------------- characters
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("character_list", jObj(), out));
		MT_CHECK(out.intOr("count") == 28);
		MT_CHECK(out.find("characters") != nullptr && out.find("characters")->array.size() == 28);
		MT_REQUIRE(client.callOk("character_discover", object({
			{ "assets_root", jStr(assetsDir) }, { "include_hashes", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("found_count") == 1);
		MT_CHECK(out.find("characters")->array[0].stringOr("character_id") == "chr000");
		MT_REQUIRE(client.callOk("character_inspect", object({
			{ "character_id", jStr("chr000") }, { "character_dir", jStr(charDir) }, { "include_hashes", jBool(true) }
		}), out));
		MT_CHECK(out.stringOr("character_id") == "chr000");
		MT_CHECK(out.stringOr("name") == "Hyde");
		MT_CHECK(out.find("cg")->boolOr("in_place_safe", false));
		MT_CHECK(out.find("cg")->intOr("image_count") == 3);
		MT_CHECK(out.find("ha6")->intOr("sequence_count") == 1);
		MT_CHECK(out.find("files")->find("cg")->stringOr("sha256") == originalCgSha);
		MT_CHECK(out.find("sprite_summary")->intOr("editable") == 3);
		MT_CHECK(client.callError("character_inspect", object({
			{ "character_id", jStr("chr999") }, { "character_dir", jStr(charDir) }
		})).size() > 0);
	}

	// ----------------------------------------------------------------- formats
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("format_inspect_cg", object({
			{ "path", jStr(fs::join(charDir, "chr000.cg")) }, { "max_images", jInt(2) }
		}), out));
		MT_CHECK(out.intOr("image_count") == 3);
		MT_CHECK(out.boolOr("in_place_safe", false));
		MT_REQUIRE(client.callOk("format_inspect_cg_image", object({
			{ "path", jStr(fs::join(charDir, "chr000.cg")) }, { "image_id", jInt(0) }
		}), out));
		MT_CHECK(out.boolOr("decoded", false));
		MT_CHECK(out.intOr("pixel_count") > 0);
		MT_CHECK(out.find("alignments")->array.size() > 0);
		MT_REQUIRE(client.callOk("format_inspect_palette", object({
			{ "path", jStr(fs::join(charDir, "chr000.pal")) }
		}), out));
		MT_CHECK(out.stringOr("kind") == "stock");
		MT_CHECK(out.intOr("row_count") == 2);
		MT_REQUIRE(client.callOk("format_inspect_pat", object({
			{ "path", jStr(fs::join(charDir, "chr000.pat")) }
		}), out));
		MT_CHECK(out.boolOr("read_only", false));
		MT_REQUIRE(client.callOk("format_inspect_ha6", object({
			{ "path", jStr(fs::join(charDir, "chr000.ha6")) }
		}), out));
		MT_CHECK(out.intOr("sequence_count") == 1);
		MT_CHECK(out.intOr("layer_count") > 0);
	}

	// ------------------------------------------------------------------ project
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("project_create", object({
			{ "name", jStr("MCP Test Project") },
			{ "project_dir", jStr(projectDir) },
			{ "cg_path", jStr(fs::join(charDir, "chr000.cg")) },
			{ "csel_path", jStr(fs::join(charDir, "chr000.cg")) },
			{ "ava_path", jStr(fs::join(charDir, "chr000.cg")) },
			{ "extract", jBool(true) }
		}), out));
		MT_CHECK(out.find("project")->stringOr("character_id") == "chr000");
		MT_CHECK(out.find("project")->find("source")->find("csel")->boolOr("present", false));
		MT_CHECK(out.find("project")->find("source")->find("ava")->boolOr("present", false));
		MT_CHECK(out.find("project")->find("catalog")->intOr("sprites") == 3);
		MT_CHECK(out.find("extraction")->intOr("extracted") == 3);

		MT_REQUIRE(client.callOk("project_info", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.boolOr("integrity_ok", false));
		MT_CHECK(out.find("project")->intOr("edited_sprite_count") == 0);
		MT_REQUIRE(client.callOk("project_integrity", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.boolOr("integrity_ok", false));
		MT_REQUIRE(client.callOk("project_extract", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.intOr("already_present") == 3);

		// Refuses to create a project inside a game data/chrNNN path.
		MT_CHECK(client.callError("project_create", object({
			{ "name", jStr("Bad") },
			{ "project_dir", jStr(fs::join(root, "data/chr000/bad")) },
			{ "cg_path", jStr(fs::join(charDir, "chr000.cg")) }
		})).find("data/chr") != std::string::npos);
		// Existing non-empty project folder must fail cleanly.
		MT_CHECK(!client.callError("project_create", object({
			{ "name", jStr("Again") },
			{ "project_dir", jStr(projectDir) },
			{ "cg_path", jStr(fs::join(charDir, "chr000.cg")) }
		})).empty());
	}

	// ------------------------------------------------------------------ sprites
	int editedSprite = -1;
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("sprite_list", object({
			{ "project_dir", jStr(projectDir) }, { "limit", jInt(2) }, { "editable_only", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("total_sprites") == 3);
		MT_CHECK(out.intOr("returned") == 2);
		MT_CHECK(out.boolOr("truncated", false));
		const JsonValue* const sprites = out.find("sprites");
		MT_REQUIRE(sprites != nullptr && sprites->array.size() == 2);
		editedSprite = static_cast<int>(sprites->array[0].intOr("id", -1));
		MT_CHECK(editedSprite == 0);

		MT_REQUIRE(client.callOk("sprite_info", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) }, { "include_usages", jBool(true) }
		}), out));
		MT_CHECK(out.find("sprite")->intOr("width") > 0);
		MT_CHECK(out.find("sprite")->find("usage") != nullptr &&
			out.find("sprite")->find("usage")->find("reference_count") != nullptr &&
			out.find("sprite")->find("usage")->find("usages") != nullptr);
		MT_CHECK(!out.stringOr("extracted_png_path").empty());

		MT_REQUIRE(client.callOk("sprite_render", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "which", jStr("working") }, { "scale", jInt(1) }, { "background", jStr("checker") }
		}), out));
		MT_CHECK(out.intOr("png_bytes") > 0);
		MT_CHECK(!out.stringOr("png_base64").empty());
		// Content must include both a text block and an MCP image block.
		const JsonValue rendered = client.call("sprite_render", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "scale", jInt(1) }
		}));
		const JsonValue* const content = rendered.find("content");
		MT_REQUIRE(content != nullptr && content->array.size() == 2);
		MT_CHECK(content->array[0].stringOr("type") == "text");
		MT_CHECK(content->array[1].stringOr("type") == "image");
		MT_CHECK(content->array[1].stringOr("mimeType") == "image/png");

		// Out-of-bounds pixel edit is rejected and leaves the project untouched.
		MT_CHECK(client.callError("sprite_edit_pixels", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "changes", jArr() }
		})).size() > 0);
		JsonValue badChange = jObj();
		put(badChange, "x", jInt(0));
		put(badChange, "y", jInt(99999));
		put(badChange, "index", jInt(1));
		JsonValue badChanges = jArr();
		push(badChanges, badChange);
		MT_CHECK(client.callError("sprite_edit_pixels", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "changes", badChanges }
		})).find("outside sprite bounds") != std::string::npos);
		// Schema-level rejection (negative x violates minimum 0).
		JsonValue negativeChange = jObj();
		put(negativeChange, "x", jInt(-1));
		put(negativeChange, "y", jInt(0));
		put(negativeChange, "index", jInt(1));
		JsonValue negativeChanges = jArr();
		push(negativeChanges, negativeChange);
		MT_CHECK(client.callError("sprite_edit_pixels", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "changes", negativeChanges }
		})).find("invalid arguments") != std::string::npos);

		JsonValue changes = jArr();
		for (int i = 0; i < 2; ++i)
		{
			JsonValue change = jObj();
			put(change, "x", jInt(i));
			put(change, "y", jInt(0));
			put(change, "index", jInt(7 + i));
			push(changes, change);
		}
		MT_REQUIRE(client.callOk("sprite_edit_pixels", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "changes", changes }
		}), out));
		MT_CHECK(out.boolOr("modified", false));
		MT_CHECK(out.intOr("edited_sprite_count") == 1);
		MT_CHECK(out.intOr("changed_pixels") >= 1);

		MT_REQUIRE(client.callOk("sprite_compare", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) }, { "max_samples", jInt(5) }
		}), out));
		MT_CHECK(out.boolOr("modified", false));
		MT_CHECK(out.intOr("changed_pixels") >= 1);
		MT_CHECK(out.find("samples") != nullptr && out.find("samples")->array.size() >= 1);

		// Rendered preview export (RGBA) and raw indexed PNG export/import path.
		const std::string previewPng = fs::join(root, "preview.png");
		MT_REQUIRE(client.callOk("sprite_export_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) }, { "output_path", jStr(previewPng) }
		}), out));
		MT_CHECK(fs::exists(previewPng));
		MT_CHECK(!out.boolOr("indexed", true));
		MT_CHECK(client.callError("sprite_import_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) }, { "png_path", jStr(previewPng) }
		})).find("palette-indexed") != std::string::npos);
		const std::string indexedPng = fs::join(root, "indexed.png");
		MT_REQUIRE(client.callOk("sprite_export_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) },
			{ "output_path", jStr(indexedPng) }, { "indexed", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("indexed", false));
		MT_CHECK(client.callError("sprite_export_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) },
			{ "output_path", jStr(fs::join(root, "indexed2.png")) }, { "indexed", jBool(true) }, { "scale", jInt(2) }
		})).find("indexed") != std::string::npos);
		MT_CHECK(client.callError("sprite_export_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) },
			{ "output_path", jStr(fs::join(root, "data/chr000/evil.png")) }
		})).find("data/chr") != std::string::npos);
		MT_REQUIRE(client.callOk("sprite_import_png", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(1) }, { "png_path", jStr(indexedPng) }
		}), out));
		MT_CHECK(!out.boolOr("modified", true)); // identical indexed PNG imported onto extraction -> no edit

		MT_REQUIRE(client.callOk("sprite_revert", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) }
		}), out));
		MT_CHECK(out.boolOr("reverted", false));
		MT_CHECK(out.intOr("edited_sprite_count", 1) == 0);
		// Re-apply the edit for later reconstruction/variation steps.
		MT_REQUIRE(client.callOk("sprite_edit_pixels", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) },
			{ "changes", changes }
		}), out));
		MT_CHECK(out.boolOr("modified", false));
	}

	// -------------------------------------------------------------- animations
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("animation_list", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.intOr("total_sequences") == 1);
		MT_CHECK(out.find("sequences")->array.size() == 1);
		const uint32_t seqId = static_cast<uint32_t>(out.find("sequences")->array[0].intOr("id"));
		MT_REQUIRE(client.callOk("animation_info", object({
			{ "project_dir", jStr(projectDir) }, { "sequence_id", jUInt(seqId) }, { "max_frames", jInt(10) }
		}), out));
		MT_CHECK(out.intOr("cg_layers") >= 1);
		MT_CHECK(out.find("sprites")->array.size() >= 1);
		MT_REQUIRE(client.callOk("animation_sprites", object({
			{ "project_dir", jStr(projectDir) }, { "sequence_id", jUInt(seqId) }
		}), out));
		MT_CHECK(out.stringOr("query") == "sequence");
		MT_CHECK(out.intOr("sprite_count") >= 1);
		MT_REQUIRE(client.callOk("animation_sprites", object({
			{ "project_dir", jStr(projectDir) }, { "sprite_id", jInt(editedSprite) }
		}), out));
		MT_CHECK(out.stringOr("query") == "sprite");
		MT_CHECK(out.find("animation_count") != nullptr);
		MT_REQUIRE(client.callOk("animation_check", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.boolOr("checks_are_heuristic", false));
		MT_CHECK(out.intOr("invalid_cg_references") == 0);
		MT_CHECK(out.intOr("edited_sprite_count") == 1);
		MT_CHECK(client.callError("animation_sprites", object({
			{ "project_dir", jStr(projectDir) }
		})).find("exactly one") != std::string::npos);
	}

	// --------------------------------------------------------------- palettes
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("palette_project_info", object({
			{ "project_dir", jStr(projectDir) }, { "max_colors", jInt(4) }
		}), out));
		MT_CHECK(out.stringOr("mode") == "stock_or_embedded");
		MT_CHECK(out.boolOr("custom_palette", true) == false);
		MT_CHECK(out.find("colors")->array.size() == 4);

		const std::string customPal = fs::join(root, "custom.pal");
		JsonValue updates = jArr();
		for (int i = 0; i < 3; ++i)
		{
			JsonValue c = jObj();
			put(c, "index", jInt(i + 1));
			put(c, "r", jInt(10 + i));
			put(c, "g", jInt(20 + i));
			put(c, "b", jInt(30 + i));
			push(updates, c);
		}
		MT_REQUIRE(client.callOk("palette_write_custom", object({
			{ "output_path", jStr(customPal) },
			{ "base_pal_path", jStr(fs::join(charDir, "chr000.pal")) },
			{ "colors", updates },
			{ "name", jStr("MCP Custom") },
			{ "creator", jStr("tests") },
			{ "description", jStr("synthetic palette") }
		}), out));
		MT_CHECK(out.intOr("changed_indices") == 3);
		MT_CHECK(fs::exists(customPal));
		MT_CHECK(client.callError("palette_write_custom", object({
			{ "output_path", jStr(customPal) },
			{ "base_pal_path", jStr(fs::join(charDir, "chr000.pal")) },
			{ "colors", updates }
		})).find("already exists") != std::string::npos);
		MT_CHECK(client.callError("palette_write_custom", object({
			{ "output_path", jStr(fs::join(root, "data/chr000/x.pal")) },
			{ "base_pal_path", jStr(fs::join(charDir, "chr000.pal")) },
			{ "colors", updates }
		})).find("data/chr") != std::string::npos);

		std::vector<uint8_t> palBytes;
		MT_REQUIRE(fs::readFile(customPal, palBytes, &error));
		PaletteRow row;
		PaletteInfo info;
		std::string detail;
		MT_REQUIRE(pal::parseFile(palBytes, row, &info, &detail));
		MT_CHECK(info.name == "MCP Custom");
		MT_CHECK(row.bytes[4] == 10 && row.bytes[5] == 20 && row.bytes[6] == 30);
		MT_CHECK(row.bytes[0] == 0 && row.bytes[3] == 0);

		MT_REQUIRE(client.callOk("palette_set_project", object({
			{ "project_dir", jStr(projectDir) }, { "pal_path", jStr(customPal) }
		}), out));
		MT_CHECK(out.boolOr("custom_palette", false));
		MT_REQUIRE(client.callOk("palette_project_info", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.stringOr("mode") == "custom");
		MT_CHECK(out.stringOr("name") == "MCP Custom");
		// Saved sprite edits are preserved across palette changes.
		MT_CHECK(client.callOk("sprite_list", object({
			{ "project_dir", jStr(projectDir) }, { "only_modified", jBool(true) }
		}), out) && out.intOr("matched") == 1);
		MT_REQUIRE(client.callOk("palette_clear_project", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.boolOr("had_custom_palette", false));
		MT_CHECK(!out.boolOr("custom_palette", true));
		// Keep the custom palette applied for variation packaging.
		MT_REQUIRE(client.callOk("palette_set_project", object({
			{ "project_dir", jStr(projectDir) }, { "pal_path", jStr(customPal) }
		}), out));
	}

	// ----------------------------------------------------------- reconstruction
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("reconstruct_validate", object({
			{ "project_dir", jStr(projectDir) }
		}), out));
		MT_CHECK(out.boolOr("ready", false));
		MT_CHECK(out.intOr("edit_count") == 1);
		MT_CHECK(!out.boolOr("writes_performed", true));
		MT_REQUIRE(client.callOk("reconstruct_verify", object({
			{ "project_dir", jStr(projectDir) }, { "max_ranges", jInt(4) }
		}), out));
		MT_CHECK(out.boolOr("byte_identical_outside_edits", false));
		MT_CHECK(out.boolOr("roundtrip_verified", false));
		MT_CHECK(out.intOr("changed_bytes") >= 1);
		MT_CHECK(out.intOr("changed_bytes") <= 8);
		MT_CHECK(!out.boolOr("writes_performed", true));
		MT_CHECK(out.find("changed_ranges")->array.size() >= 1);

		const std::string outCg = fs::join(root, "rebuilt/chr000.cg");
		MT_REQUIRE(client.callOk("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) }, { "output_cg_path", jStr(outCg) }
		}), out));
		MT_CHECK(fs::exists(outCg));
		MT_CHECK(out.intOr("bytes") > 0);
		MT_CHECK(!out.boolOr("overwrote_existing", true));
		// Refuse overwrite without the second confirmation.
		MT_CHECK(client.callError("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) }, { "output_cg_path", jStr(outCg) }
		})).find("already exists") != std::string::npos);
		MT_CHECK(client.callError("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) }, { "output_cg_path", jStr(outCg) },
			{ "overwrite", jBool(true) }
		})).find("already exists") != std::string::npos);
		MT_REQUIRE(client.callOk("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) }, { "output_cg_path", jStr(outCg) },
			{ "overwrite", jBool(true) }, { "confirm_overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("overwrote_existing", false));
		// Game paths and .ha6/.pat are always refused.
		MT_CHECK(client.callError("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_cg_path", jStr(fs::join(root, "data/chr000/chr000.cg")) }
		})).find("data/chr") != std::string::npos);
		MT_CHECK(client.callError("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_cg_path", jStr(fs::join(root, "x.ha6")) }
		})).find("must end with .cg") != std::string::npos);
		MT_CHECK(client.callError("reconstruct_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_cg_path", jStr(fs::join(projectDir, "original/chr000.cg")) }
		})).find("original") != std::string::npos);
		// Originals are untouched.
		MT_CHECK(sha256FileHex(fs::join(projectDir, "original/chr000.cg")) == originalCgSha);
	}

	// ------------------------------------------------------------- variations
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("variation_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_root", jStr(outputRoot) },
			{ "name", jStr("Test Variant") },
			{ "id", jStr("test-variant") },
			{ "version", jStr("1.2.3") },
			{ "author", jStr("tests") }
		}), out));
		MT_CHECK(out.stringOr("character_id") == "chr000");
		MT_CHECK(out.stringOr("character_folder") == "Hyde");
		MT_CHECK(out.stringOr("variant_name") == "Test Variant");
		MT_CHECK(out.boolOr("palette_included", false));
		MT_CHECK(out.intOr("manifest_format") == 2);
		MT_CHECK(out.intOr("sprite_count") == 1);
		const std::string packageDir = out.stringOr("package_dir");
		diagnosticPackageDir = packageDir;
		MT_CHECK(fs::exists(fs::join(packageDir, "manifest.json")));
		MT_CHECK(fs::exists(fs::join(packageDir, "sprites/chr000.cg")));
		MT_CHECK(fs::exists(fs::join(packageDir, "sprites/csel_chr000.cg")));
		MT_CHECK(fs::exists(fs::join(packageDir, "sprites/ava_chr000.cg")));
		MT_CHECK(out.intOr("target_paths_count", 0) == 0 || out.find("target_paths")->array.size() == 3);
		MT_CHECK(out.find("assets") != nullptr && out.find("assets")->array.size() == 3);
		MT_CHECK(!fs::exists(fs::join(packageDir, "sprites/0000.png")));
		MT_CHECK(fs::exists(fs::join(packageDir, "palette.pal")));

		MT_REQUIRE(client.callOk("variation_validate", object({
			{ "package_dir", jStr(packageDir) }
		}), out));
		MT_CHECK(out.boolOr("valid", false));
		MT_CHECK(out.stringOr("version") == "1.2.3");
		MT_CHECK(out.intOr("manifest_format") == 2);
		MT_CHECK(out.intOr("sprite_count") == 1);
		MT_CHECK(client.callError("variation_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_root", jStr(fs::join(root, "data/chr000")) },
			{ "name", jStr("Bad") }
		})).find("data/chr") != std::string::npos);
		MT_CHECK(client.callError("variation_build", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_root", jStr(outputRoot) },
			{ "name", jStr("Test Variant") },
			{ "id", jStr("test-variant") }
		})).find("already exists") != std::string::npos);

		// Install requires explicit confirmation.
		MT_CHECK(client.callError("variation_install", object({
			{ "package_dir", jStr(packageDir) }, { "uni2_im_root", jStr(uniRoot) }, { "confirm", jBool(false) }
		})).find("confirm=true") != std::string::npos);
		MT_REQUIRE(client.callOk("variation_install", object({
			{ "package_dir", jStr(packageDir) }, { "uni2_im_root", jStr(uniRoot) }, { "confirm", jBool(true) }
		}), out));
		const std::string installed = out.stringOr("installed_path");
		MT_CHECK(fs::exists(fs::join(installed, "manifest.json")));
		MT_CHECK(!out.boolOr("game_data_modified", true));
		MT_CHECK(!out.boolOr("replaced_existing", true));
		MT_CHECK(!fs::exists(fs::join(root, "data/chr000/chr000.cg")));

		MT_REQUIRE(client.callOk("variation_list", object({
			{ "uni2_im_root", jStr(uniRoot) }
		}), out));
		MT_CHECK(out.intOr("installed_count") == 1);
		MT_CHECK(out.intOr("valid_installed_count") == 1);

		// Overwrite requires overwrite=true, creates a backup, and restore works.
		MT_CHECK(client.callError("variation_install", object({
			{ "package_dir", jStr(packageDir) }, { "uni2_im_root", jStr(uniRoot) }, { "confirm", jBool(true) }
		})).find("overwrite=true") != std::string::npos);
		MT_REQUIRE(client.callOk("variation_install", object({
			{ "package_dir", jStr(packageDir) }, { "uni2_im_root", jStr(uniRoot) },
			{ "confirm", jBool(true) }, { "overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("replaced_existing", false));
		const std::string backupPath = out.stringOr("backup_path");
		MT_CHECK(!backupPath.empty() && fs::isDirectory(backupPath));
		MT_REQUIRE(client.callOk("variation_list", object({
			{ "uni2_im_root", jStr(uniRoot) }, { "include_backups", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("backups_count") >= 1);

		MT_CHECK(client.callError("variation_restore_backup", object({
			{ "backup_dir", jStr(backupPath) }, { "uni2_im_root", jStr(uniRoot) }, { "confirm", jBool(false) }
		})).find("confirm=true") != std::string::npos);
		MT_REQUIRE(client.callOk("variation_restore_backup", object({
			{ "backup_dir", jStr(backupPath) }, { "uni2_im_root", jStr(uniRoot) },
			{ "confirm", jBool(true) }, { "overwrite", jBool(true) }
		}), out));
		// The destination already held the overwritten variant, so restoring
		// over it must back the current installation up first.
		MT_CHECK(out.boolOr("replaced_existing", false));
		MT_CHECK(!out.stringOr("backup_of_replaced").empty() &&
			fs::isDirectory(out.stringOr("backup_of_replaced")));
		MT_CHECK(!out.boolOr("game_data_modified", true));
		MT_CHECK(fs::exists(fs::join(installed, "manifest.json")));
	}

	// ----------------------------------------------------------------- bundles
	{
		Client client(auditPath);
		JsonValue out;

		// Build a fake game installation with data/ and a UNI2-IM Pack character.
		const std::string gameRoot = fs::join(root, "fake-game");
		const std::string gameCharDir = fs::join(gameRoot, "data/chr000");
		const std::string packCharDir = fs::join(gameRoot, "UNI2-IM/Packs/sample/data/chr000");
		MT_REQUIRE(fs::createDirectories(gameCharDir, &error));
		MT_REQUIRE(fs::createDirectories(packCharDir, &error));
		for (const char* ext : { "cg", "pal", "pat", "ha6" })
			MT_REQUIRE(fs::copyFile(fixture(std::string("chr000.") + ext),
				fs::join(gameCharDir, std::string("chr000.") + ext), &error));
		for (const char* ext : { "cg", "pat" })
			MT_REQUIRE(fs::copyFile(fixture(std::string("chr000.") + ext),
				fs::join(packCharDir, std::string("chr000.") + ext), &error));

		MT_REQUIRE(client.callOk("game_list_characters", object({
			{ "game_root", jStr(gameRoot) }, { "include_hashes", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("found_count") == 1);
		MT_CHECK(out.intOr("candidate_count") == 2);
		MT_CHECK(!out.boolOr("writes_performed", true));
		const JsonValue* const characters = out.find("characters");
		MT_REQUIRE(characters != nullptr && characters->array.size() == 1);
		MT_CHECK(characters->array[0].stringOr("character_id") == "chr000");
		MT_CHECK(characters->array[0].stringOr("name") == "Hyde");
		const JsonValue* const candidates = characters->array[0].find("candidates");
		MT_REQUIRE(candidates != nullptr && candidates->array.size() == 2);
		MT_CHECK(candidates->array[0].stringOr("source") == "data");
		MT_CHECK(candidates->array[0].boolOr("has_pal", false));
		MT_CHECK(candidates->array[0].stringOr("cg_sha256") == originalCgSha);
		MT_CHECK(candidates->array[1].stringOr("source") == "pack:sample");
		MT_CHECK(!candidates->array[1].boolOr("has_pal", true));
		MT_CHECK(client.callError("game_list_characters", object({
			{ "game_root", jStr(fs::join(root, "missing-game")) }
		})).find("does not exist") != std::string::npos);

		// Game import safety refusals and success paths.
		MT_CHECK(client.callError("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr000") },
			{ "project_dir", jStr(fs::join(gameRoot, "inside-project")) }
		})).find("game directory") != std::string::npos);
		MT_CHECK(client.callError("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr000") },
			{ "project_dir", jStr(fs::join(root, "data/chr000/inside-project")) }
		})).find("data/chr") != std::string::npos);
		MT_CHECK(client.callError("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr001") },
			{ "project_dir", jStr(fs::join(root, "missing-character-project")) }
		})).find("not found") != std::string::npos);

		const std::string importedProject = fs::join(root, "game-project");
		MT_REQUIRE(client.callOk("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr000") },
			{ "project_dir", jStr(importedProject) }, { "name", jStr("Imported Project") }
		}), out));
		MT_CHECK(out.stringOr("character_id") == "chr000");
		MT_CHECK(out.stringOr("character_name") == "Hyde");
		MT_CHECK(out.stringOr("project_name") == "Imported Project");
		MT_CHECK(out.intOr("sprites") == 3);
		MT_CHECK(out.intOr("extracted") == 3);
		MT_CHECK(out.find("source") != nullptr && out.find("source")->stringOr("source") == "data");
		MT_CHECK(out.find("source") != nullptr && out.find("source")->boolOr("has_pal", false));
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(!out.boolOr("game_data_modified", true));
		MT_CHECK(fs::exists(fs::join(importedProject, "project.json")));
		MT_CHECK(sha256FileHex(fs::join(gameCharDir, "chr000.cg")) == originalCgSha);

		const std::string packProject = fs::join(root, "game-project-pack");
		MT_REQUIRE(client.callOk("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr000") },
			{ "project_dir", jStr(packProject) }, { "source", jStr("pack:sample") },
			{ "extract", jBool(false) }
		}), out));
		MT_CHECK(out.find("source")->stringOr("source") == "pack:sample");
		MT_CHECK(out.intOr("sprites") == 3);
		MT_CHECK(out.intOr("extracted") == 0);
		MT_CHECK(client.callError("game_import_character", object({
			{ "game_root", jStr(gameRoot) }, { "character_id", jStr("chr000") },
			{ "project_dir", jStr(fs::join(root, "bad-source-project")) },
			{ "source", jStr("does-not-exist") }
		})).find("available") != std::string::npos);

		// Export bundles: zip, directory and modified-only subset.
		const std::string bundleRoot = fs::join(root, "bundles");
		MT_REQUIRE(fs::createDirectories(bundleRoot, &error));
		const std::string zipPath = fs::join(bundleRoot, "full.zip");
		MT_REQUIRE(client.callOk("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(zipPath) }
		}), out));
		MT_CHECK(out.stringOr("format") == "zip");
		MT_CHECK(out.intOr("sprite_count") == 3);
		MT_CHECK(out.intOr("modified_count") == 1);
		MT_CHECK(out.intOr("png_entries") == 3);
		MT_CHECK(out.intOr("archive_bytes") > 0);
		MT_CHECK(out.boolOr("palette_included", false));
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(!out.boolOr("overwrote_existing", true));
		MT_CHECK(fs::exists(zipPath));

		// Overwrite requires both flags; game/original paths are refused.
		MT_CHECK(client.callError("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(zipPath) }
		})).find("overwrite=true") != std::string::npos);
		MT_CHECK(client.callError("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(zipPath) },
			{ "overwrite", jBool(true) }
		})).find("overwrite=true") != std::string::npos);
		MT_REQUIRE(client.callOk("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(zipPath) },
			{ "overwrite", jBool(true) }, { "confirm_overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("overwrote_existing", false));
		MT_CHECK(client.callError("bundle_export", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_path", jStr(fs::join(root, "data/chr000/export.zip")) }
		})).find("data/chr") != std::string::npos);
		MT_CHECK(client.callError("bundle_export", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_path", jStr(fs::join(projectDir, "original/export.zip")) }
		})).find("original") != std::string::npos);

		const std::string dirPath = fs::join(bundleRoot, "directory-bundle");
		MT_REQUIRE(client.callOk("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(dirPath) },
			{ "format", jStr("directory") }, { "include_palette", jBool(false) }
		}), out));
		MT_CHECK(out.stringOr("format") == "directory");
		MT_CHECK(out.intOr("sprite_count") == 3);
		MT_CHECK(!out.boolOr("palette_included", true));
		MT_CHECK(fs::exists(fs::join(dirPath, "manifest.json")));
		MT_CHECK(fs::exists(fs::join(dirPath, "sprites/0000.png")));

		const std::string modifiedOnlyPath = fs::join(bundleRoot, "modified.zip");
		MT_REQUIRE(client.callOk("bundle_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_path", jStr(modifiedOnlyPath) },
			{ "format", jStr("zip") }, { "only_modified", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("sprite_count") == 1);
		MT_CHECK(out.intOr("modified_count") == 1);
		const JsonValue* const exportedIds = out.find("sprite_ids");
		MT_REQUIRE(exportedIds != nullptr && exportedIds->array.size() == 1);
		MT_CHECK(exportedIds->array[0].isNumber() && exportedIds->array[0].number == 0);

		// Inspect intact archive and modified directory bundle.
		MT_REQUIRE(client.callOk("bundle_inspect", object({
			{ "bundle_path", jStr(zipPath) }
		}), out));
		MT_CHECK(out.stringOr("format") == "zip");
		MT_CHECK(out.boolOr("palette_included", false));
		MT_CHECK(out.intOr("png_count") == 3);
		MT_CHECK(out.intOr("file_count") == 5);
		MT_CHECK(!out.boolOr("modified_since_export", true));
		MT_CHECK(out.find("warnings")->array.empty());
		MT_CHECK(!out.boolOr("writes_performed", true));
		MT_CHECK(out.find("manifest")->stringOr("character_id") == "chr000");

		const std::string exportedPng = fs::join(dirPath, "sprites/0000.png");
		IndexedImage pngImage;
		MT_REQUIRE(loadPngIndexed(exportedPng, pngImage, &error));
		const uint8_t newIndex = pngImage.indices[0] == 9 ? static_cast<uint8_t>(10) : static_cast<uint8_t>(9);
		pngImage.indices[0] = newIndex;
		MT_REQUIRE(savePngIndexed(exportedPng, pngImage, &error));
		MT_REQUIRE(client.callOk("bundle_inspect", object({
			{ "bundle_path", jStr(dirPath) }
		}), out));
		MT_CHECK(out.boolOr("modified_since_export", false));
		MT_CHECK(!out.find("warnings")->array.empty());
		MT_CHECK(!out.boolOr("palette_included", true));

		// Read-only validation of intact archives and edited directory bundles.
		{
			JsonValue vout;
			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(zipPath) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && vout.boolOr("valid", false));
			MT_CHECK(vout.stringOr("format") == "zip");
			MT_CHECK(vout.stringOr("character_id") == "chr000");
			MT_CHECK(vout.stringOr("project_character_id") == "chr000");
			MT_CHECK(!vout.boolOr("accept_rgba", true));
			MT_CHECK(vout.intOr("error_count", -1) == 0);
			MT_CHECK(vout.intOr("sprite_count", -1) == 3);
			MT_CHECK(vout.intOr("valid_sprite_count", -1) == 3);
			MT_CHECK(vout.intOr("invalid_sprite_count", -1) == 0);
			MT_CHECK(!vout.boolOr("writes_performed", true));
			MT_CHECK(vout.find("issues") != nullptr && vout.find("issues")->array.empty());
			const JsonValue* const sprites = vout.find("sprites");
			MT_REQUIRE(sprites != nullptr && sprites->array.size() == 3);
			MT_CHECK(sprites->array[0].intOr("id", -1) == 0);
			MT_CHECK(sprites->array[0].boolOr("present", false));
			MT_CHECK(sprites->array[0].boolOr("indexed", false));
			MT_CHECK(sprites->array[0].boolOr("valid", false));
			MT_CHECK(sprites->array[0].boolOr("representable", false));
			MT_CHECK(sprites->array[0].stringOr("file") == "sprites/0000.png");

			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(dirPath) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && vout.boolOr("valid", false));
			MT_CHECK(vout.stringOr("format") == "directory");
			MT_CHECK(vout.intOr("error_count", -1) == 0);
			MT_CHECK(vout.intOr("warning_count", 0) >= 1);
			MT_CHECK(vout.intOr("invalid_sprite_count", 0) == 0);
			MT_REQUIRE(vout.find("sprites") != nullptr && vout.find("sprites")->array.size() == 3);
			const JsonValue& edited = vout.find("sprites")->array[0];
			MT_CHECK(!edited.boolOr("hash_matches", true));
			MT_CHECK(edited.boolOr("valid", false));
			MT_CHECK(edited.boolOr("representable", false));
			MT_CHECK(edited.intOr("changed_pixels", -1) >= 1);
			const JsonValue* const editedIssues = edited.find("issues");
			MT_REQUIRE(editedIssues != nullptr && !editedIssues->array.empty());
			MT_CHECK(hasIssueCode(*editedIssues, "manifest_hash_mismatch"));
		}

		// RGBA PNGs are rejected by default and accepted only when every
		// colour maps unambiguously to the project palette.
		{
			const std::string rgbaDir = fs::join(bundleRoot, "rgba-dir");
			MT_REQUIRE(fs::copyDirectory(dirPath, rgbaDir, &error));
			Project loaded;
			MT_REQUIRE(loadProject(projectDir, loaded, &error));
			const std::string pngPath = fs::join(rgbaDir, "sprites/0001.png");
			IndexedImage indexed;
			MT_REQUIRE(loadPngIndexed(pngPath, indexed, &error));
			RgbaImage rgba = indexedToRgba(indexed, workingPngPalette(loaded).data(), false);
			MT_REQUIRE(savePngRgba(pngPath, rgba, &error));

			JsonValue vout;
			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(rgbaDir) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && !vout.boolOr("valid", true));
			MT_CHECK(vout.intOr("error_count", 0) >= 1);
			MT_CHECK(vout.intOr("invalid_sprite_count", 0) == 1);
			MT_REQUIRE(vout.find("sprites") != nullptr && vout.find("sprites")->array.size() == 3);
			const JsonValue& rejected = vout.find("sprites")->array[1];
			MT_CHECK(!rejected.boolOr("indexed", true));
			MT_CHECK(!rejected.boolOr("valid", true));
			MT_CHECK(!rejected.boolOr("mapped_from_rgba", true));
			MT_CHECK(rejected.find("issues") != nullptr && !rejected.find("issues")->array.empty());
			MT_CHECK(hasIssueCode(*rejected.find("issues"), "not_indexed"));

			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(rgbaDir) },
				{ "accept_rgba", jBool(true) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && vout.boolOr("valid", false));
			MT_CHECK(vout.boolOr("accept_rgba", false));
			MT_CHECK(vout.intOr("error_count", -1) == 0);
			MT_CHECK(vout.intOr("invalid_sprite_count", 0) == 0);
			MT_REQUIRE(vout.find("sprites") != nullptr && vout.find("sprites")->array.size() == 3);
			const JsonValue& accepted = vout.find("sprites")->array[1];
			MT_CHECK(accepted.boolOr("valid", false));
			MT_CHECK(accepted.boolOr("mapped_from_rgba", false));
			MT_CHECK(accepted.boolOr("representable", false));
		}

		// Extra non-bundle files are reported without stopping per-sprite checks.
		{
			const std::string extraDir = fs::join(bundleRoot, "extra-dir");
			MT_REQUIRE(fs::copyDirectory(dirPath, extraDir, &error));
			MT_REQUIRE(fs::writeFile(fs::join(extraDir, "EDIT_REPORT.md"), "extra", &error));
			JsonValue vout;
			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(extraDir) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && !vout.boolOr("valid", true));
			MT_CHECK(vout.intOr("error_count", 0) == 1);
			MT_CHECK(vout.intOr("valid_sprite_count", -1) == 3);
			const JsonValue* const issues = vout.find("issues");
			MT_REQUIRE(issues != nullptr && issues->array.size() == 1);
			MT_CHECK(issues->array[0].stringOr("code") == "unexpected_entry");
			MT_CHECK(issues->array[0].stringOr("file") == "EDIT_REPORT.md");
		}

		// Malformed/invalid bundles fail cleanly.
		const std::string garbagePath = fs::join(bundleRoot, "garbage.zip");
		MT_REQUIRE(fs::writeFile(garbagePath, "not a zip archive", &error));
		MT_CHECK(client.callError("bundle_inspect", object({
			{ "bundle_path", jStr(garbagePath) }
		})).find("zip") != std::string::npos);
		MT_CHECK(client.callError("bundle_inspect", object({
			{ "bundle_path", jStr(fs::join(bundleRoot, "missing.zip")) }
		})).find("does not exist") != std::string::npos);
		// bundle_validate reports archive corruption as structured invalid
		// output (ok=true, valid=false) and keeps operational errors as tool
		// failures.
		{
			JsonValue vout;
			MT_REQUIRE(client.callOk("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(garbagePath) }
			}), vout));
			MT_CHECK(vout.boolOr("ok", false) && !vout.boolOr("valid", true));
			MT_CHECK(vout.stringOr("format") == "zip");
			MT_CHECK(vout.intOr("error_count", 0) == 1);
			MT_CHECK(vout.intOr("warning_count", -1) == 0);
			MT_CHECK(vout.intOr("sprite_count", -1) == 0);
			MT_CHECK(!vout.boolOr("writes_performed", true));
			const JsonValue* const issues = vout.find("issues");
			MT_REQUIRE(issues != nullptr && issues->array.size() == 1);
			MT_CHECK(issues->array[0].stringOr("code") == "archive_invalid");
			MT_CHECK(client.callError("bundle_validate", object({
				{ "project_dir", jStr(projectDir) },
				{ "bundle_path", jStr(fs::join(bundleRoot, "missing.zip")) }
			})).find("does not exist") != std::string::npos);
			MT_CHECK(client.callError("bundle_validate", object({
				{ "project_dir", jStr(projectDir) }, { "bundle_path", jStr(zipPath) },
				{ "format", jStr("rar") }
			})).find("format") != std::string::npos);
		}

		// Import modified directory bundle into the fresh game-imported project.
		MT_REQUIRE(client.callOk("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(dirPath) },
			{ "dry_run", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("dry_run", false));
		MT_CHECK(out.intOr("edited") == 1);
		MT_CHECK(out.intOr("unchanged") == 2);
		MT_CHECK(!out.boolOr("writes_performed", true));
		MT_CHECK(!out.boolOr("palette_present", true));
		MT_CHECK(out.boolOr("palette_applied", false));
		MT_CHECK(out.find("edited_ids")->array.size() == 1 &&
			out.find("edited_ids")->array[0].isNumber() && out.find("edited_ids")->array[0].number == 0);
		MT_CHECK(!fs::exists(fs::join(importedProject, "edits/sprites/0000.png")));
		// Dry-run must not switch the project palette either.
		MT_REQUIRE(client.callOk("palette_project_info", object({
			{ "project_dir", jStr(importedProject) }
		}), out));
		MT_CHECK(out.stringOr("mode") == "stock_or_embedded");

		MT_REQUIRE(client.callOk("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(dirPath) }
		}), out));
		MT_CHECK(out.intOr("edited") == 1);
		MT_CHECK(out.intOr("unchanged") == 2);
		MT_CHECK(out.intOr("existing_edits_touched") == 0);
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(!out.boolOr("overwrote_existing_edits", true));
		MT_CHECK(!out.boolOr("palette_present", true));
		MT_CHECK(out.boolOr("palette_applied", false));
		MT_CHECK(fs::exists(fs::join(importedProject, "edits/sprites/0000.png")));
		// The palette captured from the indexed PNGs becomes the project palette.
		MT_REQUIRE(client.callOk("palette_project_info", object({
			{ "project_dir", jStr(importedProject) }, { "max_colors", jInt(2) }
		}), out));
		MT_CHECK(out.stringOr("mode") == "custom");
		MT_REQUIRE(out.find("colors") != nullptr && out.find("colors")->array.size() >= 2);
		MT_CHECK(out.find("colors")->array[1].intOr("r", -1) == 10 &&
			out.find("colors")->array[1].intOr("g", -1) == 20 &&
			out.find("colors")->array[1].intOr("b", -1) == 30);

		// Re-importing the same bundle is a no-op.
		MT_REQUIRE(client.callOk("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(dirPath) }
		}), out));
		MT_CHECK(out.intOr("edited") == 0);
		MT_CHECK(out.intOr("unchanged") == 3);
		MT_CHECK(!out.boolOr("writes_performed", true));
		MT_CHECK(!out.boolOr("palette_applied", true));

		// Importing a different bundle over an existing edit needs confirmation.
		MT_CHECK(client.callError("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(zipPath) }
		})).find("overwrite") != std::string::npos);
		MT_CHECK(client.callError("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(zipPath) },
			{ "allow_overwrite", jBool(true) }
		})).find("overwrite") != std::string::npos);
		MT_REQUIRE(client.callOk("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(zipPath) },
			{ "allow_overwrite", jBool(true) }, { "confirm_overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("edited") == 1);
		MT_CHECK(out.intOr("existing_edits_touched") == 1);
		MT_CHECK(out.boolOr("overwrote_existing_edits", false));
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(out.boolOr("palette_present", false));
		MT_CHECK(out.boolOr("palette_applied", false));
		// The declared palette replaces the partial palette captured from the
		// PNGs (unused indices included) and becomes the project palette.
		MT_REQUIRE(client.callOk("palette_project_info", object({
			{ "project_dir", jStr(importedProject) }
		}), out));
		MT_CHECK(out.stringOr("mode") == "custom");
		MT_CHECK(out.stringOr("name") == "MCP Custom");

		// Importing an untouched original bundle reverts a saved edit (with
		// the same overwrite confirmation). Give the bundle the same custom
		// palette the project uses so its indexed PNGs stay consistent.
		MT_REQUIRE(client.callOk("palette_set_project", object({
			{ "project_dir", jStr(packProject) },
			{ "pal_path", jStr(fs::join(projectDir, "palette/palette.pal")) }
		}), out));
		const std::string cleanDir = fs::join(bundleRoot, "clean-dir");
		JsonValue cleanIds = jArr();
		push(cleanIds, jInt(0));
		MT_REQUIRE(client.callOk("bundle_export", object({
			{ "project_dir", jStr(packProject) }, { "output_path", jStr(cleanDir) },
			{ "format", jStr("directory") }, { "sprite_ids", cleanIds }
		}), out));
		MT_CHECK(out.intOr("sprite_count") == 1);
		MT_CHECK(client.callError("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(cleanDir) }
		})).find("overwrite") != std::string::npos);
		MT_REQUIRE(client.callOk("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(cleanDir) },
			{ "allow_overwrite", jBool(true) }, { "confirm_overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.intOr("reverted") == 1);
		MT_CHECK(out.intOr("edited") == 0);
		MT_CHECK(out.intOr("entries") == 1);
		MT_CHECK(out.find("reverted_ids")->array.size() == 1 &&
			out.find("reverted_ids")->array[0].isNumber() && out.find("reverted_ids")->array[0].number == 0);
		MT_CHECK(!fs::exists(fs::join(importedProject, "edits/sprites/0000.png")));

		// Malformed archive is refused on import without touching the project.
		MT_CHECK(client.callError("bundle_import", object({
			{ "project_dir", jStr(importedProject) }, { "bundle_path", jStr(garbagePath) }
		})).find("zip") != std::string::npos);
	}


	// ------------------------------------------------------------ diagnostics
	{
		Client client(auditPath);
		JsonValue out;
		const std::string diagDir = fs::join(root, "diagnostics-project");
		MT_REQUIRE(client.callOk("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(diagDir) },
			{ "label", jStr("Hyde Test") }, { "language", jStr("pt-BR") }
		}), out));
		MT_CHECK(out.boolOr("ok", false));
		MT_CHECK(out.stringOr("source_kind") == "project");
		MT_CHECK(out.stringOr("character_id") == "chr000");
		MT_CHECK(out.stringOr("character_name") == "Hyde");
		MT_CHECK(out.stringOr("label") == "Hyde_Test");
		MT_CHECK(out.stringOr("language") == "pt-BR");
		MT_CHECK(out.stringOr("sprite_source") == "working");
		MT_CHECK(out.stringOr("palette_mode") == "original");
		MT_CHECK(out.intOr("sprite_count") == 3);
		MT_CHECK(out.intOr("total_pixels") > 0);
		MT_CHECK(out.intOr("used_index_count") >= 1);
		MT_CHECK(out.intOr("mask_count") == out.intOr("used_index_count"));
		MT_CHECK(out.intOr("mask_sheet_width") == 4096);
		MT_CHECK(out.intOr("overview_width") == 2048);
		MT_CHECK(out.intOr("total_bytes") > 0);
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(!out.boolOr("overwrote_existing", true));
		MT_CHECK(out.stringOr("diagnostic_palette") == "Hyde_Test_Diagnostic.pal");
		MT_CHECK(out.stringOr("chart") == "Hyde_Test_UsedIndices.png");
		MT_CHECK(out.stringOr("overview") == "Hyde_Test_DiagnosticSprites.png");
		MT_CHECK(out.stringOr("index_counts_csv") == "Hyde_Test_IndexCounts.csv");
		MT_CHECK(out.stringOr("manifest") == "manifest.json");
		MT_CHECK(out.stringOr("manifest_sha256").size() == 64);
		MT_CHECK(out.intOr("manifest_bytes") > 0);
		MT_CHECK(fs::exists(fs::join(diagDir, "manifest.json")));
		MT_CHECK(fs::exists(fs::join(diagDir, "layout.json")));
		MT_CHECK(fs::exists(fs::join(diagDir, "README.txt")));
		MT_CHECK(fs::exists(fs::join(diagDir, out.stringOr("diagnostic_palette"))));
		MT_CHECK(fs::exists(fs::join(diagDir, out.stringOr("index_counts_csv"))));
		const JsonValue* const diagFiles = out.find("files");
		MT_REQUIRE(diagFiles != nullptr && !diagFiles->array.empty());
		MT_CHECK(!out.find("used_index_list")->array.empty());
		const JsonValue* const diagMasks = out.find("mask_files");
		MT_REQUIRE(diagMasks != nullptr &&
			diagMasks->array.size() == static_cast<size_t>(out.intOr("mask_count", -1)));
		for (const JsonValue& item : diagFiles->array)
			MT_CHECK(item.intOr("bytes", 0) > 0 && item.stringOr("sha256").size() == 64 &&
				fs::exists(fs::join(diagDir, item.stringOr("path"))));
		for (const JsonValue& item : diagMasks->array)
			MT_CHECK(item.isString() && fs::exists(fs::join(diagDir, item.string)));

		// Existing output requires overwrite=true and confirm_overwrite=true.
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(diagDir) }
		})).find("overwrite=true") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(diagDir) },
			{ "overwrite", jBool(true) }
		})).find("overwrite=true") != std::string::npos);
		MT_REQUIRE(client.callOk("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(diagDir) },
			{ "label", jStr("Hyde Test") }, { "language", jStr("pt-BR") },
			{ "overwrite", jBool(true) }, { "confirm_overwrite", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("overwrote_existing", false));

		// Source selection, palette mode, zip creation and original sprite source.
		const std::string zipOutDir = fs::join(root, "diagnostics-zip");
		const std::string zipOutPath = fs::join(root, "diagnostics-zip.zip");
		MT_REQUIRE(client.callOk("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(zipOutDir) },
			{ "source", jStr("original") }, { "palette_mode", jStr("embedded") },
			{ "language", jStr("es") }, { "create_zip", jBool(true) },
			{ "zip_path", jStr(zipOutPath) }
		}), out));
		MT_CHECK(out.stringOr("source_kind") == "project");
		MT_CHECK(out.stringOr("sprite_source") == "original");
		MT_CHECK(out.stringOr("palette_mode") == "embedded");
		MT_CHECK(out.stringOr("language") == "es");
		MT_CHECK(fs::exists(zipOutPath));
		MT_CHECK(out.intOr("zip_bytes") > 0);
		MT_CHECK(out.stringOr("zip_sha256").size() == 64);
		MT_CHECK(sha256FileHex(zipOutPath) == out.stringOr("zip_sha256"));
		MT_CHECK(!out.stringOr("zip_path").empty());

		// Custom palette mode requires palette_file and vice versa.
		const std::string customPalPath = fs::join(projectDir, "palette/palette.pal");
		MT_REQUIRE(fs::exists(customPalPath));
		MT_REQUIRE(client.callOk("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(fs::join(root, "diagnostics-custom")) },
			{ "palette_mode", jStr("custom") }, { "palette_file", jStr(customPalPath) }
		}), out));
		MT_CHECK(out.stringOr("palette_mode") == "custom");
		MT_CHECK(out.stringOr("palette_file") == "palette.pal");

		// Guard refusals and argument validation.
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "output_dir", jStr(fs::join(root, "diagnostics-none")) }
		})).find("exactly one") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "package_dir", jStr(diagnosticPackageDir) },
			{ "output_dir", jStr(fs::join(root, "diagnostics-both")) }
		})).find("exactly one") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_dir", jStr(fs::join(projectDir, "diagnostics-inside")) }
		})).find("source project/package") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) },
			{ "output_dir", jStr(fs::join(root, "data/chr000/diagnostics")) }
		})).find("game data") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(fs::join(root, "diagnostics-bad-zip")) },
			{ "zip_path", jStr(fs::join(root, "diagnostics-bad-zip.zip")) }
		})).find("create_zip=true") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(fs::join(root, "diagnostics-bad-pal")) },
			{ "palette_file", jStr(customPalPath) }
		})).find("palette_mode='custom'") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(fs::join(root, "diagnostics-no-pal")) },
			{ "palette_mode", jStr("custom") }
		})).find("palette") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "project_dir", jStr(projectDir) }, { "output_dir", jStr(fs::join(root, "diagnostics-bad-lang")) },
			{ "language", jStr("fr") }
		})).size() > 0);

		// Export from a validated Type B variation package (includes all .cg images).
		MT_REQUIRE(!diagnosticPackageDir.empty());
		const std::string diagPkgDir = fs::join(root, "diagnostics-package");
		MT_REQUIRE(client.callOk("diagnostics_export", object({
			{ "package_dir", jStr(diagnosticPackageDir) }, { "output_dir", jStr(diagPkgDir) },
			{ "palette_mode", jStr("active") }, { "create_zip", jBool(true) }
		}), out));
		MT_CHECK(out.boolOr("ok", false));
		MT_CHECK(out.stringOr("source_kind") == "package");
		MT_CHECK(out.stringOr("source_name") == "Test Variant");
		MT_CHECK(out.stringOr("character_id") == "chr000");
		MT_CHECK(out.intOr("sprite_count") == 3);
		MT_CHECK(out.stringOr("palette_mode") == "active");
		MT_CHECK(out.boolOr("writes_performed", false));
		MT_CHECK(fs::exists(fs::join(root, "diagnostics-package.zip")));
		MT_CHECK(fs::exists(fs::join(diagPkgDir, "manifest.json")));
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "package_dir", jStr(diagnosticPackageDir) },
			{ "output_dir", jStr(fs::join(diagnosticPackageDir, "diagnostics-inside")) }
		})).find("source project/package") != std::string::npos);
		MT_CHECK(client.callError("diagnostics_export", object({
			{ "package_dir", jStr(fs::join(root, "missing-package")) },
			{ "output_dir", jStr(fs::join(root, "diagnostics-missing")) }
		})).size() > 0);
	}

	// ---------------------------------------------------------------- scripts
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("script_lua_capabilities", jObj(), out));
		MT_CHECK(out.stringOr("language").find("Lua") != std::string::npos);
		MT_CHECK(out.find("globals")->array.size() >= 6);
		MT_CHECK(out.find("blocked_globals")->array.size() >= 5);
		MT_CHECK(!out.stringOr("example_script").empty());

		MT_REQUIRE(client.callOk("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr(
				"local p = app.project()\n"
				"log(p.character_id .. ' ' .. p.sprite_count)\n"
				"local edited = app.edited()\n"
				"assert(#edited == 1)\n"
				"local s = app.sprite_stats(edited[1])\n"
				"log('edited', edited[1], s.width, s.height, s.opaque)\n") }
		}), out));
		MT_CHECK(out.boolOr("passed", false));
		MT_CHECK(out.intOr("exit_code") == 0);
		MT_CHECK(out.find("logs")->array.size() == 2);
		MT_CHECK(out.boolOr("read_only", false));

		// fail() records a failure without crashing.
		MT_REQUIRE(client.callOk("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr("fail('expected failure')\n") }
		}), out));
		MT_CHECK(!out.boolOr("passed", true));
		MT_CHECK(out.intOr("exit_code") == 1);
		MT_CHECK(out.find("failures")->array.size() == 1);

		// Sandbox: os/io are unavailable. Runtime errors are reported as a
		// structured script failure (isError=false, ok=false, passed=false).
		const JsonValue osResult = client.call("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr("os.execute('echo pwned')\n") }
		}));
		const JsonValue& osSc = client.structured(osResult);
		MT_CHECK(!osSc.boolOr("ok", true));
		MT_CHECK(!osSc.boolOr("passed", true));
		MT_CHECK(!osSc.stringOr("error").empty());
		const JsonValue ioResult = client.call("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr("local f = io.open('/etc/passwd')\n") }
		}));
		const JsonValue& ioSc = client.structured(ioResult);
		MT_CHECK(!ioSc.boolOr("ok", true));
		MT_CHECK(!ioSc.boolOr("passed", true));
		MT_CHECK(!ioSc.stringOr("error").empty());

		// Instruction budget stops infinite loops.
		const JsonValue loopResult = client.call("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr("while true do end\n") },
			{ "instruction_budget", jInt(100010) }
		}));
		const std::string loopError = client.structured(loopResult).stringOr("error");
		MT_CHECK(loopError.find("instruction") != std::string::npos || loopError.find("budget") != std::string::npos);

		// script_path file execution.
		const std::string scriptPath = fs::join(root, "check.lua");
		MT_REQUIRE(fs::writeFile(scriptPath, "log(app.project().character_name)\n", &error));
		MT_REQUIRE(client.callOk("script_lua_run", object({
			{ "project_dir", jStr(projectDir) }, { "script_path", jStr(scriptPath) }
		}), out));
		MT_CHECK(out.find("logs")->array.size() == 1);
		MT_CHECK(client.callError("script_lua_run", object({
			{ "project_dir", jStr(projectDir) },
			{ "script_text", jStr("log('x')") }, { "script_path", jStr(scriptPath) }
		})).find("exactly one") != std::string::npos);
	}

	// -------------------------------------------------------------- knowledge
	{
		const std::string index =
			"{\n"
			"  \"format\": 1,\n"
			"  \"facts\": [\n"
			"    {\"id\": \"format-cg\", \"category\": \"format\", \"title\": \"CG archive\", \"summary\": \"8bpp indexed sprites\", \"body\": \"The .cg archive stores indexed 8bpp sprites with sparse alignment spans.\", \"source\": \"src/formats/src/CgFile.cpp\", \"classification\": \"confirmed_by_code\", \"tags\": [\"cg\", \"sprite\"]},\n"
			"    {\"id\": \"limit-chr000\", \"category\": \"limitation\", \"title\": \"chr000 padding\", \"summary\": \"Sparse spans leave transparent gaps\", \"body\": \"Pixels outside alignment spans must keep index 0.\", \"source\": \"tests/integration/mcp_tests.cpp\", \"classification\": \"confirmed_by_test\", \"characters\": [\"chr000\"], \"tags\": [\"limitation\", \"chr000\"]},\n"
			"    {\"id\": \"char-chr000\", \"category\": \"character\", \"title\": \"Hyde\", \"summary\": \"chr000 Hyde\", \"body\": \"chr000 uses a synthetic 3-sprite fixture in tests.\", \"source\": \"tests/fixtures/make_fixtures.py\", \"classification\": \"confirmed_by_test\", \"characters\": [\"chr000\"], \"tags\": [\"chr000\"]}\n"
			"  ]\n"
			"}\n";
		MT_REQUIRE(fs::writeFile(fs::join(knowledgeRoot, "index.json"), index, &error));
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("knowledge_search", object({
			{ "query", jStr("indexed 8bpp") }, { "knowledge_root", jStr(knowledgeRoot) }
		}), out));
		MT_CHECK(out.intOr("matched") == 1);
		MT_CHECK(out.find("results")->array[0].stringOr("id") == "format-cg");
		MT_REQUIRE(client.callOk("knowledge_get_format", object({
			{ "format", jStr("cg") }, { "knowledge_root", jStr(knowledgeRoot) }
		}), out));
		MT_CHECK(out.intOr("count") == 1);
		MT_REQUIRE(client.callOk("knowledge_get_limitations", object({
			{ "character_id", jStr("chr000") }, { "knowledge_root", jStr(knowledgeRoot) }
		}), out));
		MT_CHECK(out.intOr("matched") == 1);
		MT_REQUIRE(client.callOk("knowledge_get_character", object({
			{ "character_id", jStr("chr000") }, { "knowledge_root", jStr(knowledgeRoot) }
		}), out));
		MT_CHECK(out.intOr("count") == 2);
		MT_CHECK(client.callError("knowledge_search", object({
			{ "query", jStr("x") }, { "knowledge_root", jStr(fs::join(root, "missing")) }
		})).size() > 0);
	}

	// ------------------------------------------------------------------- audit
	{
		Client client(auditPath);
		JsonValue out;
		MT_REQUIRE(client.callOk("audit_tail", object({ { "limit", jInt(5) } }), out));
		MT_CHECK(out.boolOr("exists", false));
		MT_CHECK(out.intOr("total_entries") > 10);
		MT_CHECK(out.find("entries")->array.size() == 5);
		std::vector<uint8_t> logBytes;
		MT_REQUIRE(fs::readFile(auditPath, logBytes, &error));
		const std::string logText(logBytes.begin(), logBytes.end());
		MT_CHECK(logText.find("\"tool\":\"variation_install\"") != std::string::npos);
		MT_CHECK(logText.find("\"tool\":\"script_lua_run\"") != std::string::npos);
		MT_CHECK(logText.find("\"redacted\":true") != std::string::npos);
		MT_CHECK(logText.find("os.execute('echo pwned')") == std::string::npos);
		MT_CHECK(logText.find("\"success\":false") != std::string::npos);
	}

	// ---------------------------------------------------------- final integrity
	{
		Project project;
		MT_REQUIRE(loadProject(projectDir, project, &error));
		MT_CHECK(integrityCheck(project, &error));
		MT_CHECK(sha256FileHex(fs::join(projectDir, "original/chr000.cg")) == originalCgSha);
		MT_CHECK(sha256FileHex(fs::join(projectDir, "original/chr000.pal")) == originalPalSha);
		MT_CHECK(sha256FileHex(fs::join(charDir, "chr000.cg")) == originalCgSha);
		std::string ignored;
		fs::removeDirectoryRecursive(root, &ignored);
	}

	std::cout << g_checks << " checks, " << g_failures << " failure(s)\n";
	return g_failures == 0 ? 0 : 1;
}
