#include "McpInternal.h"

#include "sprite/Fs.h"
#ifdef UNI2_SPRITE_HAVE_LUA
#include "sprite/LuaAutomation.h"
#endif
#include "sprite/Project.h"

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

ToolResult luaRun(const JsonValue& args, ToolContext&)
{
#ifndef UNI2_SPRITE_HAVE_LUA
	(void)args;
	throw ToolFailure("script_lua_run: this build was compiled without Lua support (UNI2_SPRITE_ENABLE_LUA=OFF)");
#else
	const std::string dir = needString(args, "project_dir");
	const std::string scriptText = optString(args, "script_text");
	const std::string scriptPath = optString(args, "script_path");
	if (scriptText.empty() == scriptPath.empty())
		throw ToolFailure("script_lua_run requires exactly one of script_text or script_path");
	if (scriptText.size() > 256u * 1024u)
		throw ToolFailure("script_lua_run: script_text is larger than 256 KiB");
	if (!scriptPath.empty())
	{
		if (!fs::exists(scriptPath) || fs::isDirectory(scriptPath))
			throw ToolFailure("script_lua_run: script_path does not exist or is a directory: " + scriptPath);
		if (fs::fileSize(scriptPath) > 1024u * 1024u)
			throw ToolFailure("script_lua_run: script file is larger than 1 MiB: " + scriptPath);
	}

	const int64_t memoryMb = std::max<int64_t>(1, std::min<int64_t>(64, optInt(args, "memory_mb", 16)));
	const int64_t budget = std::max<int64_t>(1000, std::min<int64_t>(200000000, optInt(args, "instruction_budget", 20000000)));

	Project project;
	std::string error;
	if (!loadProject(dir, project, &error))
		throw ToolFailure("script_lua_run: " + error);

	LuaSandboxLimits limits;
	limits.memoryBytes = static_cast<size_t>(memoryMb) * 1024u * 1024u;
	limits.instructionBudget = static_cast<uint64_t>(budget);

	LuaRunResult run;
	if (!scriptPath.empty())
		runLuaScriptFile(scriptPath, &project, limits, run);
	else
		runLuaScriptText(scriptText, "mcp-script.lua", &project, limits, run);

	JsonValue logs = jArr();
	for (const std::string& line : run.logs)
		push(logs, jStr(line));
	JsonValue failures = jArr();
	for (const std::string& line : run.failures)
		push(failures, jStr(line));

	JsonValue out = jObj();
	put(out, "ok", jBool(run.error.empty()));
	put(out, "passed", jBool(run.ok));
	put(out, "exit_code", jInt(run.exitCode));
	put(out, "logs", logs);
	put(out, "failures", failures);
	put(out, "error", jStr(run.error));
	put(out, "memory_peak_bytes", jUInt(run.memoryPeak));
	put(out, "memory_limit_bytes", jUInt(limits.memoryBytes));
	put(out, "instructions", jUInt(run.instructions));
	put(out, "instruction_budget", jUInt(limits.instructionBudget));
	put(out, "project_dir", jStr(project.root));
	put(out, "source", jStr(scriptPath.empty() ? "inline" : absoluteNormalized(scriptPath)));
	put(out, "read_only", jBool(true));
	put(out, "note", jStr("Lua scripts run in a sandbox with a read-only view of the project; they cannot write files, access os/io/package/debug or reach the network."));
	ToolResult result;
	result.structured = out;
	result.text = run.error.empty()
		? (run.ok ? "script completed without failures" : "script recorded " + std::to_string(run.failures.size()) + " failure(s)")
		: ("script error: " + run.error);
	return result;
#endif
}

ToolResult luaCapabilities(const JsonValue&, ToolContext&)
{
	static const char* const kExample =
		"-- Check that edited sprites exist and print a short summary.\n"
		"local p = app.project()\n"
		"log(string.format('%s %s: %d sprites, %d edited', p.character_id, p.character_name, p.sprite_count, p.edited_count))\n"
		"local edited = app.edited()\n"
		"for _, id in ipairs(edited) do\n"
		"  local stats = app.sprite_stats(id)\n"
		"  if stats then\n"
		"    log(string.format('sprite %d: %dx%d opaque=%d unique_colors=%d', id, stats.width, stats.height, stats.opaque, stats.unique_colors))\n"
		"    if stats.opaque == 0 then fail('sprite ' .. id .. ' is fully transparent') end\n"
		"  end\n"
		"end\n";

	JsonValue globals = jArr();
	auto addGlobal = [&globals](const char* name, const char* kind, const char* signature, const char* description)
	{
		JsonValue g = jObj();
		put(g, "name", jStr(name));
		put(g, "kind", jStr(kind));
		put(g, "signature", jStr(signature));
		put(g, "description", jStr(description));
		push(globals, g);
	};
	addGlobal("log", "function", "log(value, ...)", "Append a tab-separated line to the run log (returned in the logs array).");
	addGlobal("fail", "function", "fail(message, ...)", "Record a failed check. Sets passed=false and exit_code=1 when the script finishes; does not abort execution.");
	addGlobal("app.project", "function", "app.project()", "Table with name, character_id, character_name, character_folder, sprite_count, editable_count, edited_count, custom_palette, palette_name, palette_from_stock.");
	addGlobal("app.sprites", "function", "app.sprites()", "Array of {id, name, width, height, editable, unused, references, issue, saved} for every catalogued sprite.");
	addGlobal("app.edited", "function", "app.edited()", "Sorted array of sprite ids that currently have a saved edit.");
	addGlobal("app.palette", "function", "app.palette()", "Table with custom, name, from_stock, stock_rows describing the active palette.");
	addGlobal("app.sprite_stats", "function", "app.sprite_stats(id)", "Return {id, width, height, pixels, transparent, opaque, saved, colors (index->count), unique_colors} for the working sprite, or nil plus an error string on failure.");

	JsonValue available = jArr();
	for (const char* lib : { "base (restricted)", "math", "string", "table", "utf8" })
		push(available, jStr(lib));
	JsonValue blocked = jArr();
	for (const char* name : { "os", "io", "package", "debug", "coroutine", "require", "dofile", "loadfile", "load", "print", "collectgarbage", "warn" })
		push(blocked, jStr(name));

	JsonValue limits = jObj();
	put(limits, "default_memory_mb", jInt(16));
	put(limits, "maximum_memory_mb", jInt(64));
	put(limits, "default_instruction_budget", jInt(20000000));
	put(limits, "maximum_instruction_budget", jInt(200000000));

	JsonValue out = jObj();
	put(out, "ok", jBool(true));
	put(out, "language", jStr("Lua 5.4 (vendored, sandboxed)"));
	put(out, "globals", globals);
	put(out, "available_libraries", available);
	put(out, "blocked_globals", blocked);
	put(out, "limits", limits);
	put(out, "example_script", jStr(kExample));
	put(out, "read_only", jBool(true));
	put(out, "note", jStr("Scripts cannot modify project files, run shell commands or access the network. Use MCP sprite/reconstruction/variation tools for writes."));
	ToolResult result;
	result.structured = out;
	return result;
}

} // namespace

void registerScriptTools(ToolRegistry& registry)
{
	{
		ToolSpec tool;
		tool.name = "script_lua_run";
		tool.title = "Run sandboxed Lua inspection script";
		tool.domain = "scripts";
		tool.description =
			"Run a bounded, sandboxed Lua 5.4 script against a loaded project. Scripts get read-only helpers "
			"(log, fail, app.project/sprites/edited/palette/sprite_stats) and no os/io/package/debug or "
			"filesystem access. Provide exactly one of script_text or script_path. Returns logs, failures, "
			"exit_code, memory peak and instruction count; never modifies the project.";
		tool.inputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "project_dir": {"type": "string", "minLength": 1, "description": "Project directory containing project.json"},
    "script_text": {"type": "string", "minLength": 1, "maxLength": 262144, "description": "Inline Lua source (mutually exclusive with script_path)"},
    "script_path": {"type": "string", "description": "Path to a .lua file (mutually exclusive with script_text)"},
    "memory_mb": {"type": "integer", "minimum": 1, "maximum": 64, "description": "Lua memory limit in MiB (default 16)"},
    "instruction_budget": {"type": "integer", "minimum": 1000, "maximum": 200000000, "description": "Approximate VM instruction budget (default 20000000)"}
  },
  "required": ["project_dir"],
  "additionalProperties": false
}
)JSON");
		tool.outputSchema = parseSchema(R"JSON(
{
  "type": "object",
  "properties": {
    "ok": {"type": "boolean"}, "passed": {"type": "boolean"}, "exit_code": {"type": "integer"},
    "logs": {"type": "array", "items": {"type": "string"}},
    "failures": {"type": "array", "items": {"type": "string"}},
    "error": {"type": "string"}, "memory_peak_bytes": {"type": "integer"},
    "memory_limit_bytes": {"type": "integer"}, "instructions": {"type": "integer"},
    "instruction_budget": {"type": "integer"}, "project_dir": {"type": "string"},
    "source": {"type": "string"}, "read_only": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "passed", "exit_code", "logs", "failures", "error", "memory_peak_bytes", "instructions", "read_only"],
  "additionalProperties": true
}
)JSON");
		tool.handler = luaRun;
		registry.add(std::move(tool));
	}
	{
		ToolSpec tool;
		tool.name = "script_lua_capabilities";
		tool.title = "Describe Lua sandbox API";
		tool.domain = "scripts";
		tool.description =
			"Return the exact Lua sandbox globals, available and blocked libraries, configurable limits and a "
			"working example script. Read-only; intended for agents before calling script_lua_run.";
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
    "ok": {"type": "boolean"}, "language": {"type": "string"},
    "globals": {"type": "array", "items": {"type": "object"}},
    "available_libraries": {"type": "array", "items": {"type": "string"}},
    "blocked_globals": {"type": "array", "items": {"type": "string"}},
    "limits": {"type": "object"}, "example_script": {"type": "string"},
    "read_only": {"type": "boolean"}, "note": {"type": "string"}
  },
  "required": ["ok", "language", "globals", "available_libraries", "blocked_globals", "limits", "example_script", "read_only"],
  "additionalProperties": true
}
)JSON");
		tool.handler = luaCapabilities;
		registry.add(std::move(tool));
	}
}

} // namespace mcp
} // namespace uni2
