#include "sprite/LuaAutomation.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Project.h"

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace uni2 {

namespace {

constexpr int kHookCount = 50'000;

struct AllocState
{
	size_t used = 0;
	size_t limit = 0;
	size_t peak = 0;
	uint64_t steps = 0;
	uint64_t budget = 0;
	LuaRunResult* result = nullptr;
	const Project* project = nullptr;
};

AllocState* stateOf(lua_State* L)
{
	void* user = nullptr;
	lua_getallocf(L, &user);
	return static_cast<AllocState*>(user);
}

void* sandboxAlloc(void* user, void* pointer, size_t oldSize, size_t newSize)
{
	AllocState* const state = static_cast<AllocState*>(user);
	if (newSize == 0)
	{
		if (pointer != nullptr)
		{
			state->used -= std::min(oldSize, state->used);
			std::free(pointer);
		}
		return nullptr;
	}

	const size_t accountedOld = pointer != nullptr ? oldSize : 0;
	if (newSize > accountedOld)
	{
		const size_t growth = newSize - accountedOld;
		if (state->used > state->limit || growth > state->limit - state->used)
			return nullptr;
	}

	void* const resized = std::realloc(pointer, newSize);
	if (resized == nullptr)
		return nullptr;

	state->used = state->used - accountedOld + newSize;
	state->peak = std::max(state->peak, state->used);
	return resized;
}

void instructionHook(lua_State* L, lua_Debug*)
{
	AllocState* const state = stateOf(L);
	if (state == nullptr)
		return;
	state->steps += static_cast<uint64_t>(kHookCount);
	if (state->steps > state->budget)
		luaL_error(L, "instruction budget exceeded");
}

void removeGlobal(lua_State* L, const char* name)
{
	lua_pushnil(L);
	lua_setglobal(L, name);
}

std::string valueToString(lua_State* L, int index)
{
	size_t length = 0;
	const char* const text = luaL_tolstring(L, index, &length);
	std::string out = text != nullptr ? std::string(text, length) : std::string();
	lua_pop(L, 1);
	return out;
}

int luaLog(lua_State* L)
{
	AllocState* const state = stateOf(L);
	if (state == nullptr || state->result == nullptr)
		return 0;
	const int count = lua_gettop(L);
	std::string line;
	for (int i = 1; i <= count; ++i)
	{
		if (i > 1)
			line += "\t";
		line += valueToString(L, i);
	}
	state->result->logs.push_back(line);
	return 0;
}

int luaFail(lua_State* L)
{
	AllocState* const state = stateOf(L);
	if (state == nullptr || state->result == nullptr)
		return 0;
	const int count = lua_gettop(L);
	std::string line;
	for (int i = 1; i <= count; ++i)
	{
		if (i > 1)
			line += "\t";
		line += valueToString(L, i);
	}
	state->result->failures.push_back(line);
	return 0;
}

const Project* checkedProject(lua_State* L)
{
	AllocState* const state = stateOf(L);
	if (state == nullptr || state->project == nullptr)
	{
		lua_pushnil(L);
		lua_pushstring(L, "no project is loaded");
		return nullptr;
	}
	return state->project;
}

void setField(lua_State* L, const char* key, const std::string& value)
{
	lua_pushlstring(L, value.data(), value.size());
	lua_setfield(L, -2, key);
}

void setField(lua_State* L, const char* key, lua_Integer value)
{
	lua_pushinteger(L, value);
	lua_setfield(L, -2, key);
}

void setBoolField(lua_State* L, const char* key, bool value)
{
	lua_pushboolean(L, value ? 1 : 0);
	lua_setfield(L, -2, key);
}

int luaProject(lua_State* L)
{
	const Project* const project = checkedProject(L);
	if (project == nullptr)
		return 2;

	size_t editable = 0;
	for (const SpriteEntry& s : project->catalog.sprites)
		if (s.editable)
			++editable;

	lua_createtable(L, 0, 12);
	setField(L, "name", project->name);
	setField(L, "character_id", project->characterId);
	setField(L, "character_name", project->characterName);
	setField(L, "character_folder", project->characterFolder);
	setField(L, "sprite_count", static_cast<lua_Integer>(project->catalog.sprites.size()));
	setField(L, "editable_count", static_cast<lua_Integer>(editable));
	setField(L, "edited_count", static_cast<lua_Integer>(modifiedSpriteIds(*project).size()));
	setBoolField(L, "custom_palette", project->hasCustomPalette);
	setField(L, "palette_name", project->hasCustomPalette ? project->customPaletteInfo.name : std::string());
	setBoolField(L, "palette_from_stock", project->catalog.previewPaletteFromStock);
	return 1;
}

int luaSprites(lua_State* L)
{
	const Project* const project = checkedProject(L);
	if (project == nullptr)
		return 2;
	const std::vector<int> edited = modifiedSpriteIds(*project);
	lua_createtable(L, static_cast<int>(project->catalog.sprites.size()), 0);
	int n = 0;
	for (const SpriteEntry& s : project->catalog.sprites)
	{
		lua_createtable(L, 0, 11);
		setField(L, "id", s.id);
		setField(L, "name", s.name);
		setField(L, "width", s.width);
		setField(L, "height", s.height);
		setBoolField(L, "editable", s.editable);
		setBoolField(L, "unused", s.unused);
		setField(L, "references", static_cast<lua_Integer>(s.referenceCount));
		setField(L, "issue", s.issue);
		setBoolField(L, "saved", std::binary_search(edited.begin(), edited.end(), s.id));
		lua_rawseti(L, -2, ++n);
	}
	return 1;
}

int luaEdited(lua_State* L)
{
	const Project* const project = checkedProject(L);
	if (project == nullptr)
		return 2;
	const std::vector<int> edited = modifiedSpriteIds(*project);
	lua_createtable(L, static_cast<int>(edited.size()), 0);
	int n = 0;
	for (int id : edited)
	{
		lua_pushinteger(L, id);
		lua_rawseti(L, -2, ++n);
	}
	return 1;
}

int luaPalette(lua_State* L)
{
	const Project* const project = checkedProject(L);
	if (project == nullptr)
		return 2;
	lua_createtable(L, 0, 5);
	setBoolField(L, "custom", project->hasCustomPalette);
	setField(L, "name", project->hasCustomPalette ? project->customPaletteInfo.name : std::string());
	setBoolField(L, "from_stock", project->catalog.previewPaletteFromStock);
	setField(L, "stock_rows", project->catalog.stockPaletteRows);
	return 1;
}

int luaSpriteStats(lua_State* L)
{
	const Project* const project = checkedProject(L);
	if (project == nullptr)
		return 2;
	if (!lua_isinteger(L, 1))
	{
		lua_pushnil(L);
		lua_pushstring(L, "sprite_stats(id): id must be an integer");
		return 2;
	}
	const lua_Integer id = lua_tointeger(L, 1);
	if (id < 0 || static_cast<size_t>(id) >= project->catalog.sprites.size())
	{
		lua_pushnil(L);
		lua_pushstring(L, "sprite_stats(id): id is out of range");
		return 2;
	}
	IndexedImage image;
	bool modified = false;
	std::string detail;
	if (!loadWorkingSprite(*project, static_cast<int>(id), image, modified, &detail))
	{
		lua_pushnil(L);
		lua_pushlstring(L, detail.data(), detail.size());
		return 2;
	}

	std::array<uint32_t, 256> histogram = {};
	for (uint8_t index : image.indices)
		++histogram[index];

	lua_createtable(L, 0, 8);
	setField(L, "id", static_cast<int>(id));
	setField(L, "width", image.width);
	setField(L, "height", image.height);
	setField(L, "pixels", static_cast<lua_Integer>(image.indices.size()));
	setField(L, "transparent", static_cast<lua_Integer>(histogram[0]));
	setField(L, "opaque", static_cast<lua_Integer>(image.indices.size() - histogram[0]));
	setBoolField(L, "saved", modified);

	lua_createtable(L, 256, 0);
	int unique = 0;
	for (int i = 0; i < 256; ++i)
	{
		if (histogram[static_cast<size_t>(i)] == 0)
			continue;
		lua_pushinteger(L, histogram[static_cast<size_t>(i)]);
		lua_rawseti(L, -2, i);
		++unique;
	}
	lua_setfield(L, -2, "colors");
	setField(L, "unique_colors", unique);
	return 1;
}

void registerApi(lua_State* L)
{
	lua_pushcfunction(L, luaLog);
	lua_setglobal(L, "log");
	lua_pushcfunction(L, luaFail);
	lua_setglobal(L, "fail");

	lua_createtable(L, 0, 4);
	lua_pushcfunction(L, luaProject);
	lua_setfield(L, -2, "project");
	lua_pushcfunction(L, luaSprites);
	lua_setfield(L, -2, "sprites");
	lua_pushcfunction(L, luaEdited);
	lua_setfield(L, -2, "edited");
	lua_pushcfunction(L, luaPalette);
	lua_setfield(L, -2, "palette");
	lua_pushcfunction(L, luaSpriteStats);
	lua_setfield(L, -2, "sprite_stats");
	lua_setglobal(L, "app");
}

} // namespace

bool runLuaScriptText(const std::string& script, const std::string& chunkName, const Project* project,
	const LuaSandboxLimits& limits, LuaRunResult& result)
{
	result = LuaRunResult{};

	AllocState alloc;
	alloc.limit = limits.memoryBytes;
	alloc.budget = limits.instructionBudget;
	alloc.result = &result;
	alloc.project = project;

	lua_State* const L = lua_newstate(&sandboxAlloc, &alloc);
	if (L == nullptr)
	{
		result.error = "cannot create the Lua state within the configured memory budget";
		return false;
	}

	luaL_requiref(L, "_G", luaopen_base, 1);
	lua_pop(L, 1);
	luaL_requiref(L, "math", luaopen_math, 1);
	lua_pop(L, 1);
	luaL_requiref(L, "string", luaopen_string, 1);
	lua_pop(L, 1);
	luaL_requiref(L, "table", luaopen_table, 1);
	lua_pop(L, 1);
	luaL_requiref(L, "utf8", luaopen_utf8, 1);
	lua_pop(L, 1);

	static const char* const kBlocked[] = {
		"dofile", "loadfile", "load", "collectgarbage", "require", "print", "warn",
		"os", "io", "package", "debug", "coroutine", "newproxy",
	};
	for (const char* name : kBlocked)
		removeGlobal(L, name);

	registerApi(L);
	lua_sethook(L, &instructionHook, LUA_MASKCOUNT, kHookCount);
	lua_settop(L, 0);

	const int loaded = luaL_loadbufferx(L, script.data(), script.size(), chunkName.c_str(), "t");
	if (loaded != LUA_OK)
	{
		const char* const message = lua_tostring(L, -1);
		result.error = chunkName + ": " + (message != nullptr ? message : "syntax error");
		alloc.result = nullptr;
		lua_close(L);
		result.memoryPeak = alloc.peak;
		result.instructions = alloc.steps;
		return false;
	}

	const int called = lua_pcall(L, 0, 0, 0);
	if (called != LUA_OK)
	{
		const char* const message = lua_tostring(L, -1);
		result.error = chunkName + ": " + (message != nullptr ? message : "runtime error");
		alloc.result = nullptr;
		lua_close(L);
		result.memoryPeak = alloc.peak;
		result.instructions = alloc.steps;
		return false;
	}

	alloc.result = nullptr;
	lua_close(L);
	result.memoryPeak = alloc.peak;
	result.instructions = alloc.steps;
	result.exitCode = result.failures.empty() ? 0 : 1;
	result.ok = result.failures.empty();
	return true;
}

bool runLuaScriptFile(const std::string& scriptPath, const Project* project,
	const LuaSandboxLimits& limits, LuaRunResult& result)
{
	result = LuaRunResult{};
	std::vector<uint8_t> bytes;
	std::string detail;
	if (!fs::readFile(scriptPath, bytes, &detail))
	{
		result.error = detail;
		return false;
	}
	std::string script(reinterpret_cast<const char*>(bytes.data()), bytes.size());
	std::string chunk = fs::fileName(scriptPath);
	return runLuaScriptText(script, chunk.empty() ? "script.lua" : chunk, project, limits, result);
}

} // namespace uni2
