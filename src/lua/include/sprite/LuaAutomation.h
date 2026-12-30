#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct lua_State;
struct lua_Debug;

namespace uni2 {

struct Project;

struct LuaSandboxLimits
{
	size_t memoryBytes = 16u * 1024u * 1024u;
	uint64_t instructionBudget = 20'000'000u;
};

struct LuaRunResult
{
	bool ok = false;
	int exitCode = 0;
	std::vector<std::string> logs;
	std::vector<std::string> failures;
	std::string error;
	size_t memoryPeak = 0;
	uint64_t instructions = 0;
};

// Optional automation layer: a bounded Lua 5.4 sandbox with a read-only view
// of the open sprite project. No Lua file, os, io, package, debug or network
// facility is exposed, and the editor never requires Lua to operate.
//
// Globals available to scripts:
//   log(value...)                append a line to the run log
//   fail(message)                record a failed check (exit code 1)
//   app.project()                table with project name/character/counts
//   app.sprites()                array of sprite metadata tables
//   app.edited()                 array of saved edited sprite ids
//   app.palette()                table describing the active palette
//   app.sprite_stats(id)         table of index histogram + pixel counts
bool runLuaScriptText(const std::string& script, const std::string& chunkName, const Project* project,
	const LuaSandboxLimits& limits, LuaRunResult& result);
bool runLuaScriptFile(const std::string& scriptPath, const Project* project,
	const LuaSandboxLimits& limits, LuaRunResult& result);

} // namespace uni2
