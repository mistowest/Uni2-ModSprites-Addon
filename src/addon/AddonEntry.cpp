// Uni2-ModSprites-Addon native UNI2-IM add-on entry point (API v7).
//
// The native DLL owns the local sprite/palette bridge:
//   * scans UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ for validated
//     sprite variation packages and generates a selectable single-row palette
//     at UNI2-IM/Palettes/<Character>/<VariationFolder>.pal for each one;
//   * watches the local in-game palette selection (Apply hook + gameplay state
//     + Palettes.ini fallback) and materialises only the matching variation .cg
//     into UNI2-IM/Mods/data/<chrNNN>/<chrNNN>.cg;
//   * suppresses online publication of generated variation palettes (palette
//     share packets and lobby avatar publication) so other players keep seeing
//     the character's original palette when they do not own the variation;
//   * keeps status.json and catalog.json up to date for the bundled
//     status/diagnostics menu.lua.
//
// Gameplay data, .ha6/.pat files and pre-existing Mods files are never
// modified. Files previously managed by the add-on are verified by SHA-256
// before being replaced or removed. Diagnostics exports run on a low-priority
// worker thread so the game loop never waits for image encoding.

#include "AddonApi.h"
#include "ModSpritesAddon.h"

#include "sprite/Catalog.h"
#include "sprite/Fs.h"
#include "sprite/Json.h"
#include "sprite/Version.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr const char* kSettingsSection = "Addon.uni2-modsprites-addon";
constexpr const char* kSettingEnabled = "Enabled";
constexpr const char* kToastTitle = "Uni2-ModSprites-Addon";

// ---------------------------------------------------------------------------
// Signature patterns (wildcards are '?'). They match the installed UNI2-IM
// 1.1.4 dinput8.dll uniquely; when the game/IM build changes, a pattern that is
// not found uniquely disables only the affected hook and is reported in
// status.json.
// ---------------------------------------------------------------------------
constexpr const char* kApplyPattern =
	"53 8b dc 83 ec 08 83 e4 f8 83 c4 04 55 8b 6b 04 89 6c 24 04 8b ec 6a ff "
	"68 ? ? ? ? 64 a1 00 00 00 00 50 53 81 ec e8 0c 00 00 a1 ? ? ? ? 33 c5 89 45 ec";
constexpr const char* kRememberPattern =
	"55 8b ec 83 e4 f8 51 53 56 8b da 8b f1 89 74 24 08 57 8b 7d 08 85 db 78 2a";
constexpr const char* kForgetPattern =
	"55 8b ec 83 e4 f8 56 8b f2 57 8b f9 85 f6 78 25 83 fe 1c 7d 09";
// ColourSlotMemory::Remember(side, chara, file): called by the in-game
// colour picker as soon as a palette is confirmed (offline), including with
// an empty/stock selection. Hooking it lets the add-on install or remove the
// selected .cg while the game is still in character select instead of waiting
// for PaletteChoice::Apply during battle loading.
constexpr const char* kSlotRememberPattern =
	"53 8b dc 83 ec 08 83 e4 f8 83 c4 04 55 8b 6b 04 89 6c 24 04 8b ec 6a ff 68 ? ? ? ? "
	"64 a1 00 00 00 00 50 53 81 ec 88 00 00 00 a1 ? ? ? ? 33 c5 89 45 ec 56 57 50 "
	"8d 45 f4 64 a3 00 00 00 00 8b fa 8b c1 89 45 9c 8b 53 08 83 f8 01 0f 87";
constexpr const char* kBuildLocalPattern =
	"55 8b ec 81 ec 6c 0c 00 00 a1 ? ? ? ? 33 c5 89 45 fc 53 56 57 8b d9 8b fa "
	"89 bd cc fb ff ff 83 fb 01 77";
constexpr const char* kPublishPattern =
	"55 8b ec b8 9c 11 00 00 e8 ? ? ? ? a1 ? ? ? ? 33 c5 89 45 fc 53 56 57 68 73 06 00 00 "
	"8d 85 80 f9 ff ff 6a 00 50 e8 ? ? ? ? 83 c4 0c 8d 85 68 f1 ff ff 68 11 08 00 00 6a 00 "
	"50 e8 ? ? ? ? 83 c4 0c 80 3d";

// Player palette runtime state (PaletteChoice::g_players in UNI2-IM).
constexpr size_t kPlayerStride = 0x68;
constexpr size_t kPlayerCharaOffset = 0x00;
constexpr size_t kPlayerWornOffset = 0x13;
constexpr size_t kPlayerWornBytes = 0x28; // includes the terminator byte used by strncpy_s

// LobbyAvatar::g_local layout in UNI2-IM.
constexpr size_t kLocalPickCharaOffset = 0;
constexpr size_t kLocalPickFileOffset = 8;
constexpr size_t kLocalFileOffset = 188;
constexpr size_t kLocalSharedOffset = 317;
constexpr size_t kLocalColoursOffset = 318;
constexpr size_t kLocalNameBytes = 128;

// PaletteShare::PacketV3 packed layout.
constexpr size_t kPacketCharaOffset = 8;
constexpr size_t kPacketNameOffset = 13;
constexpr size_t kPacketNameBytes = 32;
constexpr size_t kPacketColoursOffset = 45;
constexpr size_t kPacketColoursBytes = 1024;

struct HookStatus
{
	bool attempted = false;
	bool installed = false;
	std::string detail = "not initialized";
};

// Small inline hook used for functions that live inside UNI2-IM's own
// dinput8.dll module. The host hook manager refuses to hook addresses in the
// mod module unless they are already gated, so the add-on installs its own
// short absolute-jump trampolines (the patched prologues contain only
// position-independent instructions). Hooks are restored on shutdown.
struct InlineHook
{
	void* target = nullptr;
	void* detour = nullptr;
	void* trampoline = nullptr;
	std::vector<uint8_t> original;
	bool installed = false;
};

struct PendingApply
{
	bool valid = false;
	int chara = -1;
	char file[128] = {};
};

// Latest confirmed palette-picker selection for one side/character. An empty
// `file` is an explicit stock pick (it must override stale LastP1/LastP2/
// [PaletteChoice] values until the player picks again).
struct PendingPick
{
	bool valid = false;
	uint64_t sequence = 0;
	char file[128] = {};
};

struct IniSlotSnapshot
{
	bool ready = false;
	std::string values[2][28];
};

struct Runtime
{
	const Uni2AddonHost* host = nullptr;
	std::string addonDir;
	bool lastEnabled = true;
	std::map<std::string, std::string> lastSelection;
	DWORD lastPollMs = 0;

	// Native bridge state.
	uintptr_t moduleBase = 0;
	size_t moduleSize = 0;
	uintptr_t gPlayersAddress = 0;
	uintptr_t gLocalAddress = 0;
	uintptr_t gLocalSharedAddress = 0;
	void* applyTarget = nullptr;
	void* rememberTarget = nullptr;
	void* forgetTarget = nullptr;
	void* slotRememberTarget = nullptr;
	void* buildLocalTarget = nullptr;
	void* publishTarget = nullptr;
	InlineHook applyInlineHook;
	InlineHook rememberInlineHook;
	InlineHook forgetInlineHook;
	InlineHook slotRememberInlineHook;
	InlineHook buildLocalInlineHook;
	InlineHook publishInlineHook;
	HookStatus applyHook;
	HookStatus rememberHook;
	HookStatus forgetHook;
	HookStatus slotRememberHook;
	HookStatus buildLocalHook;
	HookStatus publishHook;
	volatile LONG applySignal = 0;
	volatile LONG applyHookCalls = 0;
	volatile LONG rememberHookCalls = 0;
	volatile LONG forgetHookCalls = 0;
	volatile LONG slotRememberHookCalls = 0;
	volatile LONG suppressedPackets = 0;
	volatile LONG suppressedLobbyPublishes = 0;

	CRITICAL_SECTION applyEventLock = {};
	PendingApply applyEvents[2] = {};
	PendingPick pickEvents[2][28] = {};
	uint64_t pickSequence = 0;
	IniSlotSnapshot iniSlots;

	CRITICAL_SECTION hookLock = {};
	std::vector<uni2::addon::GeneratedPaletteInfo> hookPalettes;

	uni2::addon::ApplyReport lastReport;
	bool lastApplyOk = true;
	std::string lastError;
	bool lastCatalogOk = true;

	CRITICAL_SECTION diagnosticsLock = {};
	HANDLE diagnosticsThread = nullptr;
	bool diagnosticsRunning = false;
	bool diagnosticsCompleted = false;
	bool diagnosticsOk = false;
	std::string diagnosticsSelector;
	std::string diagnosticsError;
	uni2::addon::DiagnosticsExportReport diagnosticsReport;
};

struct DiagnosticsWorkerJob
{
	Runtime* runtime = nullptr;
	std::string modRoot;
	std::string selector;
	std::string language;
};

Runtime* g_runtime = nullptr;

// Original function pointers reached through the inline trampolines. The
// UNI2-IM palette functions use ecx/edx for their first two arguments and
// leave the stack argument for the caller to clean (plain `ret`), so the
// detours stay as small naked thunks with the matching `ret`.
using ApplyFn = bool(__fastcall*)(int player, int chara, const char* file);
using RememberFn = void(__fastcall*)(int player, int chara, const char* file);
using ForgetFn = void(__fastcall*)(int player, int chara);
using BuildLocalFn = bool(__fastcall*)(int local, void* packet);
using PublishFn = void(__cdecl*)();

extern "C" {
ApplyFn g_applyOriginal = nullptr;
RememberFn g_rememberOriginal = nullptr;
ForgetFn g_forgetOriginal = nullptr;
RememberFn g_slotRememberOriginal = nullptr;
BuildLocalFn g_buildLocalOriginal = nullptr;
PublishFn g_publishOriginal = nullptr;
void OnApplyReturned(int player, int chara, const char* file, int ok);
void OnRememberRemembered(int player, int chara, const char* file);
void OnSelectionForgotten(int player, int chara);
void OnSlotRemembered(int side, int chara, const char* file);
}

std::string trim(const std::string& text)
{
	size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
		++begin;
	size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
		--end;
	return text.substr(begin, end - begin);
}

std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

bool endsWithNoCase(const std::string& text, const std::string& tail)
{
	if (text.size() < tail.size())
		return false;
	return lowerCopy(text.substr(text.size() - tail.size())) == lowerCopy(tail);
}

std::string stripPalSuffix(const std::string& name)
{
	if (endsWithNoCase(name, ".pal"))
		return name.substr(0, name.size() - 4);
	return name;
}

void HostLog(uni2::addon::LogLevel level, const std::string& message)
{
	if (g_runtime == nullptr || g_runtime->host == nullptr || g_runtime->host->log == nullptr)
		return;
	const std::string line = std::string("Uni2-ModSprites-Addon: ") + message;
	g_runtime->host->log(static_cast<int>(level), line.c_str());
}

void HostToast(int kind, const std::string& title, const std::string& text)
{
	if (g_runtime == nullptr || g_runtime->host == nullptr || g_runtime->host->showToast == nullptr)
		return;
	g_runtime->host->showToast(kind, title.c_str(), text.c_str());
}

std::string readConfigString(const Runtime& runtime, const char* key, const char* fallback)
{
	const char* const supplied = fallback != nullptr ? fallback : "";
	if (runtime.host == nullptr || runtime.host->configGetString == nullptr)
		return supplied;

	char buffer[1024] = {};
	if (!runtime.host->configGetString(kSettingsSection, key, supplied, buffer, sizeof(buffer)))
		return supplied;
	buffer[sizeof(buffer) - 1] = '\0';
	return trim(buffer);
}

bool readEnabled(const Runtime& runtime)
{
	const std::string raw = lowerCopy(readConfigString(runtime, kSettingEnabled, "true"));
	return !(raw == "0" || raw == "false" || raw == "off" || raw == "no");
}

std::string joinPath(const std::string& folder, const char* leaf)
{
	if (folder.empty())
		return std::string(leaf);
	const char last = folder.back();
	if (last == '\\' || last == '/')
		return folder + leaf;
	return folder + "\\" + leaf;
}

void refreshCatalog(Runtime& runtime)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
		return;
	std::string detail;
	runtime.lastCatalogOk =
		uni2::addon::writeVariationCatalog(runtime.host->modRootDir, runtime.addonDir, &HostLog, &detail);
	if (!runtime.lastCatalogOk)
		HostLog(uni2::addon::LogLevel::Error, "catalog refresh failed: " + detail);
}

// ---------------------------------------------------------------------------
// Minimal INI reader for the local selection fallback. UNI2-IM routes
// [PaletteChoice]/[PaletteSlots] to Data/Palettes.ini and [Palette] to
// Config/Palettes.ini; reading those files directly avoids the 500 ms host
// config cache and lets us distinguish "missing key" from "explicitly empty".
// ---------------------------------------------------------------------------
struct IniEntry
{
	std::string section;
	std::string key;
	std::string value;
};

void parseIniText(const std::string& text, std::vector<IniEntry>& out)
{
	size_t start = 0;
	if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xef &&
		static_cast<unsigned char>(text[1]) == 0xbb && static_cast<unsigned char>(text[2]) == 0xbf)
		start = 3;
	std::string section;
	while (start <= text.size())
	{
		const size_t end = text.find('\n', start);
		std::string line = end == std::string::npos ? text.substr(start) : text.substr(start, end - start);
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		line = trim(line);
		if (!line.empty() && line[0] != ';' && line[0] != '#')
		{
			if (line.front() == '[' && line.back() == ']')
			{
				section = lowerCopy(trim(line.substr(1, line.size() - 2)));
			}
			else if (!section.empty())
			{
				const size_t equals = line.find('=');
				if (equals != std::string::npos)
				{
					IniEntry entry;
					entry.section = section;
					entry.key = lowerCopy(trim(line.substr(0, equals)));
					std::string value = trim(line.substr(equals + 1));
					if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
						value = value.substr(1, value.size() - 2);
					entry.value = value;
					out.push_back(std::move(entry));
				}
			}
		}
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
}

bool readIniFile(const std::string& path, std::vector<IniEntry>& out)
{
	out.clear();
	std::vector<uint8_t> bytes;
	std::string detail;
	if (!uni2::fs::readFile(path, bytes, &detail))
		return false;
	const std::string text(bytes.begin(), bytes.end());
	parseIniText(text, out);
	return true;
}

const IniEntry* findIniEntry(const std::vector<IniEntry>& entries, const std::string& section,
	const std::string& key)
{
	const std::string s = lowerCopy(section);
	const std::string k = lowerCopy(key);
	for (const IniEntry& entry : entries)
	{
		if (entry.section == s && entry.key == k)
			return &entry;
	}
	return nullptr;
}

std::string characterDisplayName(int number)
{
	const std::vector<std::string>& names = uni2::characterNames();
	if (number >= 0 && number < static_cast<int>(names.size()))
		return names[static_cast<size_t>(number)];
	return std::string();
}

bool isDigits(const std::string& text)
{
	if (text.empty())
		return false;
	for (const char c : text)
	{
		if (c < '0' || c > '9')
			return false;
	}
	return true;
}

// ---------------------------------------------------------------------------
// Selection reconciliation
// ---------------------------------------------------------------------------
struct LivePlayer
{
	int chara = -1;
	std::string worn;
};

bool readLivePlayer(const Runtime& runtime, int player, LivePlayer& out)
{
	out = LivePlayer{};
	if (runtime.gPlayersAddress == 0 || player < 0 || player > 1)
		return false;
	uint8_t bytes[kPlayerStride] = {};
	const uintptr_t address = runtime.gPlayersAddress + static_cast<uintptr_t>(player) * kPlayerStride;
	if (runtime.host == nullptr || runtime.host->readMemory == nullptr)
		return false;
	if (!runtime.host->readMemory(bytes, address, sizeof(bytes)))
		return false;
	int chara = -1;
	std::memcpy(&chara, bytes + kPlayerCharaOffset, sizeof(chara));
	out.chara = chara;
	char worn[kPlayerWornBytes + 1] = {};
	std::memcpy(worn, bytes + kPlayerWornOffset, kPlayerWornBytes);
	worn[kPlayerWornBytes] = '\0';
	out.worn = worn;
	return true;
}

// Parses the legacy [Palette] Chosen value ("14=Name;7=Other") and returns the
// entry for one character number, if present.
std::string legacyChosenFor(const std::vector<IniEntry>& configIni, int chara)
{
	const IniEntry* const chosen = findIniEntry(configIni, "palette", "chosen");
	if (chosen == nullptr || chosen->value.empty())
		return std::string();
	const std::string wanted = std::to_string(chara);
	size_t start = 0;
	while (start <= chosen->value.size())
	{
		const size_t end = chosen->value.find(';', start);
		const std::string item =
			end == std::string::npos ? chosen->value.substr(start) : chosen->value.substr(start, end - start);
		const size_t equals = item.find('=');
		if (equals != std::string::npos && trim(item.substr(0, equals)) == wanted)
			return trim(item.substr(equals + 1));
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return std::string();
}

PendingApply readPendingApply(Runtime& runtime, int player)
{
	PendingApply out;
	if (player < 0 || player > 1)
		return out;
	EnterCriticalSection(&runtime.applyEventLock);
	out = runtime.applyEvents[player];
	LeaveCriticalSection(&runtime.applyEventLock);
	return out;
}

bool hostIsOnline(const Runtime& runtime)
{
	return runtime.host != nullptr && runtime.host->isOnline != nullptr && runtime.host->isOnline();
}

void recordPickEvent(Runtime* runtime, int side, int chara, const char* file);

// Effective per-character pick override gathered from all local sides.
// A non-empty pick wins over a stock pick from the other side of a local
// versus match (the .cg is shared by both sides for the same character), and
// the latest non-empty pick wins between sides. A single side's newer stock
// pick replaces its own earlier palette pick.
std::map<std::string, std::string> effectivePickOverrides(Runtime& runtime)
{
	char chosen[28][128] = {};
	bool present[28] = {};
	EnterCriticalSection(&runtime.applyEventLock);
	for (int chara = 0; chara < 28; ++chara)
	{
		bool any = false;
		bool haveNonEmpty = false;
		uint64_t bestSequence = 0;
		char bestFile[128] = {};
		for (int side = 0; side < 2; ++side)
		{
			const PendingPick& pick = runtime.pickEvents[side][chara];
			if (!pick.valid)
				continue;
			any = true;
			if (pick.file[0] != '\0' && (!haveNonEmpty || pick.sequence > bestSequence))
			{
				haveNonEmpty = true;
				bestSequence = pick.sequence;
				std::memcpy(bestFile, pick.file, sizeof(bestFile));
			}
		}
		if (!any)
			continue;
		present[chara] = true;
		std::memcpy(chosen[chara], bestFile, sizeof(bestFile));
	}
	LeaveCriticalSection(&runtime.applyEventLock);

	std::map<std::string, std::string> out;
	for (int chara = 0; chara < 28; ++chara)
	{
		if (!present[chara])
			continue;
		const std::string id = uni2::characterIdForNumber(chara);
		if (id.empty())
			continue;
		out[id] = std::string(chosen[chara]);
	}
	return out;
}

std::map<std::string, std::string> computeSelection(Runtime& runtime)
{
	std::map<std::string, std::string> out;

	// 1. Live PaletteChoice slots for the locally controlled player(s). The
	// worn file is empty when the game colour is used / TakeOff cleared it,
	// or simply because the slot has not been applied yet in character
	// select. Only a non-empty worn file is authoritative here; an empty one
	// must not hide the remembered slot selection (LastP1/LastP2) or a
	// pending pick, otherwise the matching .cg is installed too late when
	// Apply finally runs during battle loading. The Apply hook's
	// (player, chara, file) event carries the authoritative character while
	// the worn filename still matches.
	auto collectPlayer = [&](int player)
	{
		LivePlayer live;
		const bool liveOk = readLivePlayer(runtime, player, live);
		const PendingApply applied = readPendingApply(runtime, player);

		int chara = -1;
		std::string worn;
		if (liveOk)
		{
			worn = trim(live.worn);
			if (applied.valid && applied.file[0] != '\0' && worn == applied.file)
				chara = applied.chara;
			else if (live.chara >= 0 && live.chara < 28)
				chara = live.chara;
			else if (applied.valid && worn.empty())
				chara = applied.chara;
		}
		else if (applied.valid)
		{
			chara = applied.chara;
			worn = applied.file;
		}

		if (chara < 0 || chara >= 28 || worn.empty())
			return;
		const std::string id = uni2::characterIdForNumber(chara);
		if (id.empty())
			return;
		out[id] = worn;
	};

	const bool online = hostIsOnline(runtime);
	if (online)
	{
		int localSide = -1;
		if (runtime.host != nullptr && runtime.host->getLocalSide != nullptr)
			localSide = runtime.host->getLocalSide();
		// Online, only the local seat's current character can pair with a
		// generated palette. Never preload a variation .cg from another
		// character's stored preference: an opponent choosing that character
		// must stay on the original sprite archive. When the local seat is
		// unknown (for example while spectating), keep every character on its
		// original sprite archive rather than guessing.
		if (localSide == 0 || localSide == 1)
			collectPlayer(localSide);
		return out;
	}

	collectPlayer(0);
	collectPlayer(1);

	// 2. Persistent selections for characters not currently loaded (offline
	// preload / before character select has populated the live slots).
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr)
		return out;

	std::vector<IniEntry> dataIni;
	readIniFile(joinPath(joinPath(runtime.host->modRootDir, "Data"), "Palettes.ini"), dataIni);
	std::vector<IniEntry> configIni;
	readIniFile(joinPath(joinPath(runtime.host->modRootDir, "Config"), "Palettes.ini"), configIni);

	for (int chara = 0; chara < 28; ++chara)
	{
		const std::string id = uni2::characterIdForNumber(chara);
		if (id.empty() || out.find(id) != out.end())
			continue;
		const std::string display = characterDisplayName(chara);
		if (display.empty())
			continue;

		// [PaletteSlots] LastP1.<Char> / LastP2.<Char>: this is what
		// ColourSlotMemory::Recall feeds to PaletteChoice::SlotFile when the
		// next match starts. An empty/missing key means the side plays the
		// picked game colour (stock); it must not fall through to a stale
		// [PaletteChoice] value, so only non-empty entries are considered.
		const IniEntry* const last1 = findIniEntry(dataIni, "paletteslots", "lastp1." + display);
		if (last1 != nullptr && !trim(last1->value).empty())
		{
			out[id] = trim(last1->value);
			continue;
		}
		const IniEntry* const last2 = findIniEntry(dataIni, "paletteslots", "lastp2." + display);
		if (last2 != nullptr && !trim(last2->value).empty())
		{
			out[id] = trim(last2->value);
			continue;
		}

		// [PaletteSlots] <DisplayName>.<colour> — only usable when every
		// populated slot for this character points to the same file; otherwise
		// the active game colour is unknown until Apply reports it.
		std::string slotValue;
		bool slotAmbiguous = false;
		const std::string slotPrefix = lowerCopy(display) + ".";
		for (const IniEntry& entry : dataIni)
		{
			if (entry.section != "paletteslots" || entry.value.empty())
				continue;
			if (entry.key.compare(0, slotPrefix.size(), slotPrefix) != 0)
				continue;
			const std::string suffix = entry.key.substr(slotPrefix.size());
			if (!isDigits(suffix))
				continue;
			if (slotValue.empty())
				slotValue = entry.value;
			else if (lowerCopy(slotValue) != lowerCopy(entry.value))
				slotAmbiguous = true;
		}
		if (!slotAmbiguous && !slotValue.empty())
		{
			out[id] = slotValue;
			continue;
		}

		// [PaletteChoice] <DisplayName> — non-empty remembered palette used
		// only when no colour-slot selection exists. Empty entries are stock
		// and deliberately ignored instead of hiding the slot keys above.
		const IniEntry* const remembered = findIniEntry(dataIni, "palettechoice", display);
		if (remembered != nullptr && !trim(remembered->value).empty())
		{
			out[id] = trim(remembered->value);
			continue;
		}

		// Legacy [Palette] Chosen stores the palette trailer display name.
		const std::string legacy = legacyChosenFor(configIni, chara);
		if (!legacy.empty())
			out[id] = legacy;
	}

	// 3. Pending picks recorded by the colour picker hook (or by a LastP1/
	// LastP2 INI change since startup). They win over both stale live `worn`
	// values and persistent INI preferences, including explicit stock picks
	// (empty string) that must remove a previously installed .cg.
	const std::map<std::string, std::string> picks = effectivePickOverrides(runtime);
	for (const auto& pair : picks)
		out[pair.first] = pair.second;

	return out;
}

// ---------------------------------------------------------------------------
// Generated palette snapshot used by the online-suppression hooks.
// ---------------------------------------------------------------------------
void updateHookPalettes(Runtime& runtime)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
		return;
	std::vector<uni2::addon::GeneratedPaletteInfo> list;
	std::string detail;
	if (!uni2::addon::listGeneratedPalettes(runtime.host->modRootDir, runtime.addonDir, list, &HostLog,
			&detail))
		return;
	EnterCriticalSection(&runtime.hookLock);
	for (uni2::addon::GeneratedPaletteInfo& info : list)
	{
		auto existing = std::find_if(runtime.hookPalettes.begin(), runtime.hookPalettes.end(),
			[&](const uni2::addon::GeneratedPaletteInfo& item)
			{
				return item.target == info.target && item.sha256 == info.sha256;
			});
		if (existing == runtime.hookPalettes.end())
			runtime.hookPalettes.push_back(std::move(info));
	}
	LeaveCriticalSection(&runtime.hookLock);
}

bool paletteMatchesFileName(const uni2::addon::GeneratedPaletteInfo& info, const std::string& name)
{
	if (name.empty())
		return false;
	const std::string lower = lowerCopy(trim(name));
	const std::string stem = lowerCopy(stripPalSuffix(lower));
	if (lower == lowerCopy(info.fileName) || lower == lowerCopy(info.variation))
		return true;
	if (stem == lowerCopy(info.stem) || stem == lowerCopy(info.variation))
		return true;
	return false;
}

bool paletteMatchesColours(const uni2::addon::GeneratedPaletteInfo& info, const uint8_t* colours)
{
	return colours != nullptr && info.colors.size() == kPacketColoursBytes &&
		std::memcmp(colours, info.colors.data(), kPacketColoursBytes) == 0;
}

bool shouldSuppressPacket(Runtime& runtime, const void* rawPacket)
{
	if (rawPacket == nullptr)
		return false;
	const uint8_t* const packet = static_cast<const uint8_t*>(rawPacket);
	int chara = -1;
	std::memcpy(&chara, packet + kPacketCharaOffset, sizeof(chara));
	char nameBuffer[kPacketNameBytes + 1] = {};
	std::memcpy(nameBuffer, packet + kPacketNameOffset, kPacketNameBytes);
	nameBuffer[kPacketNameBytes] = '\0';
	const std::string name(nameBuffer);
	const uint8_t* const colours = packet + kPacketColoursOffset;

	EnterCriticalSection(&runtime.hookLock);
	bool matched = false;
	for (const uni2::addon::GeneratedPaletteInfo& info : runtime.hookPalettes)
	{
		if (info.characterNumber >= 0 && chara >= 0 && chara < 28 &&
			info.characterNumber != chara)
			continue;
		if (paletteMatchesFileName(info, name) || paletteMatchesColours(info, colours))
		{
			matched = true;
			break;
		}
	}
	LeaveCriticalSection(&runtime.hookLock);
	return matched;
}

std::string readMemoryString(const uint8_t* address, size_t maxBytes)
{
	size_t length = 0;
	while (length < maxBytes && address[length] != '\0')
		++length;
	return std::string(reinterpret_cast<const char*>(address), length);
}

bool shouldSuppressLobby(Runtime& runtime)
{
	if (runtime.gLocalAddress == 0)
		return false;
	const uint8_t* const local = reinterpret_cast<const uint8_t*>(runtime.gLocalAddress);
	int chara = -1;
	std::memcpy(&chara, local + kLocalPickCharaOffset, sizeof(chara));
	const std::string pickFile = readMemoryString(local + kLocalPickFileOffset, kLocalNameBytes);
	const std::string outerFile = readMemoryString(local + kLocalFileOffset, kLocalNameBytes);
	const uint8_t* const colours = local + kLocalColoursOffset;

	EnterCriticalSection(&runtime.hookLock);
	bool matched = false;
	for (const uni2::addon::GeneratedPaletteInfo& info : runtime.hookPalettes)
	{
		if (info.characterNumber >= 0 && chara >= 0 && chara < 28 &&
			info.characterNumber != chara)
			continue;
		if (paletteMatchesFileName(info, pickFile) || paletteMatchesFileName(info, outerFile) ||
			paletteMatchesColours(info, colours))
		{
			matched = true;
			break;
		}
	}
	LeaveCriticalSection(&runtime.hookLock);
	return matched;
}

// ---------------------------------------------------------------------------
// Status JSON for menu.lua (hooks + last selection/apply).
// ---------------------------------------------------------------------------
std::string statusHookText(const HookStatus& hook)
{
	if (!hook.attempted)
		return "not attempted";
	return hook.installed ? "ok" : "unavailable: " + hook.detail;
}

void writeStatus(Runtime& runtime)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
		return;
	uni2::JsonWriter writer;
	writer.beginObject();
	writer.field("format", 1);
	writer.field("enabled", runtime.lastEnabled);
	writer.field("ok", runtime.lastApplyOk);
	writer.field("error", runtime.lastError);
	writer.field("catalogOk", runtime.lastCatalogOk);

	writer.key("hooks");
	writer.beginObject();
	writer.field("apply", statusHookText(runtime.applyHook));
	writer.field("remember", statusHookText(runtime.rememberHook));
	writer.field("forget", statusHookText(runtime.forgetHook));
	writer.field("slotRemember", statusHookText(runtime.slotRememberHook));
	writer.field("buildLocal", statusHookText(runtime.buildLocalHook));
	writer.field("publish", statusHookText(runtime.publishHook));
	writer.field("applyCalls", static_cast<int>(runtime.applyHookCalls));
	writer.field("rememberCalls", static_cast<int>(runtime.rememberHookCalls));
	writer.field("forgetCalls", static_cast<int>(runtime.forgetHookCalls));
	writer.field("slotRememberCalls", static_cast<int>(runtime.slotRememberHookCalls));
	writer.field("suppressedPackets", static_cast<int>(runtime.suppressedPackets));
	writer.field("suppressedLobbyPublishes", static_cast<int>(runtime.suppressedLobbyPublishes));
	writer.endObject();

	writer.key("selection");
	writer.beginArray();
	for (const auto& pair : runtime.lastSelection)
	{
		int number = -1;
		std::string display;
		uni2::describeCharacterId(pair.first, number, display, nullptr);
		writer.beginObject();
		writer.field("characterId", pair.first);
		writer.field("character", display);
		writer.field("palette", pair.second);
		writer.endObject();
	}
	writer.endArray();

	writer.key("activeVariations");
	writer.beginArray();
	for (const std::string& label : runtime.lastReport.activeVariations)
		writer.value(label);
	writer.endArray();

	writer.key("generatedPalettes");
	writer.beginArray();
	for (const std::string& target : runtime.lastReport.generatedPalettes)
		writer.value(target);
	writer.endArray();

	writer.key("paletteCollisions");
	writer.beginArray();
	for (const std::string& collision : runtime.lastReport.paletteCollisions)
		writer.value(collision);
	writer.endArray();

	writer.key("report");
	writer.beginObject();
	writer.field("installed", static_cast<int>(runtime.lastReport.installed));
	writer.field("alreadyCurrent", static_cast<int>(runtime.lastReport.alreadyCurrent));
	writer.field("removed", static_cast<int>(runtime.lastReport.removed));
	writer.field("skipped", static_cast<int>(runtime.lastReport.skipped));
	writer.field("touchedMods", runtime.lastReport.touchedMods);
	writer.field("touchedPalettes", runtime.lastReport.touchedPalettes);
	writer.endObject();

	writer.endObject();
	std::string detail;
	uni2::fs::writeFile(joinPath(runtime.addonDir, "status.json"), writer.str(), &detail);
}

bool applyCurrent(Runtime& runtime, const std::map<std::string, std::string>& selection, bool enabled)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
	{
		HostLog(uni2::addon::LogLevel::Error, "host did not provide modRootDir; add-on idle");
		return false;
	}

	uni2::addon::ApplyOptions options;
	options.modRoot = runtime.host->modRootDir;
	options.addonDir = runtime.addonDir;
	options.enabled = enabled;
	options.selectedPalettes = selection;
	// The legacy Variation selector settings key is intentionally ignored:
	// the active variation is bridged from the local in-game palette choice.

	uni2::addon::ApplyReport report;
	std::string error;
	const bool ok = uni2::addon::applyVariations(options, &HostLog, &HostToast, &report, &error);
	runtime.lastReport = report;
	runtime.lastApplyOk = ok;
	runtime.lastError = ok ? std::string() : error;
	if (!ok)
		HostLog(uni2::addon::LogLevel::Error, "apply failed: " + error);
	updateHookPalettes(runtime);
	return ok;
}

// ---------------------------------------------------------------------------
// Selection hooks. PaletteChoice::Apply, RememberFor, ForgetFor and
// ColourSlotMemory::Remember all use the same x86 convention observed in
// UNI2-IM 1.1.4: ecx=player/side, edx=chara, the palette file name at
// [esp+4] (when present), and the caller cleans the stack argument. The
// naked detours call the original trampoline with the exact same arguments,
// record the latest selection and raise a reconciliation signal.
// ---------------------------------------------------------------------------
void recordSelectionEvent(Runtime* runtime, int player, int chara, const char* file)
{
	if (runtime == nullptr || player < 0 || player > 1 || chara < 0 || chara >= 28)
		return;
	EnterCriticalSection(&runtime->applyEventLock);
	PendingApply& event = runtime->applyEvents[player];
	event.valid = true;
	event.chara = chara;
	size_t length = 0;
	if (file != nullptr)
	{
		while (length + 1 < sizeof(event.file) && file[length] != '\0')
		{
			event.file[length] = file[length];
			++length;
		}
	}
	event.file[length] = '\0';
	LeaveCriticalSection(&runtime->applyEventLock);
	InterlockedExchange(&runtime->applySignal, 1);
}

void recordPickEvent(Runtime* runtime, int side, int chara, const char* file)
{
	if (runtime == nullptr || side < 0 || side > 1 || chara < 0 || chara >= 28)
		return;
	char value[128] = {};
	if (file != nullptr)
	{
		size_t length = 0;
		while (length + 1 < sizeof(value) && file[length] != '\0')
		{
			value[length] = file[length];
			++length;
		}
		value[length] = '\0';
	}
	EnterCriticalSection(&runtime->applyEventLock);
	PendingPick& pick = runtime->pickEvents[side][chara];
	if (!pick.valid || std::strcmp(pick.file, value) != 0)
	{
		pick.valid = true;
		pick.sequence = ++runtime->pickSequence;
		std::memcpy(pick.file, value, sizeof(pick.file));
	}
	LeaveCriticalSection(&runtime->applyEventLock);
	InterlockedExchange(&runtime->applySignal, 1);
}

// Cheap fallback for builds where slotRemember hook is unavailable: snapshot
// LastP1.<Display>/LastP2.<Display> from Data/Palettes.ini and turn any
// change (including a removed key, which is a stock pick) into a pick event.
bool readSlotIniValues(Runtime& runtime, std::string out[2][28])
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
		return false;
	std::vector<IniEntry> dataIni;
	if (!readIniFile(joinPath(joinPath(runtime.host->modRootDir, "Data"), "Palettes.ini"), dataIni))
		return false;
	for (int chara = 0; chara < 28; ++chara)
	{
		const std::string display = characterDisplayName(chara);
		for (int side = 0; side < 2; ++side)
		{
			out[side][chara].clear();
			if (display.empty())
				continue;
			const std::string key = std::string(side == 0 ? "lastp1." : "lastp2.") + display;
			const IniEntry* const entry = findIniEntry(dataIni, "paletteslots", key);
			if (entry != nullptr)
				out[side][chara] = trim(entry->value);
		}
	}
	return true;
}

void baselineIniSlotSnapshot(Runtime& runtime)
{
	std::string values[2][28];
	if (!readSlotIniValues(runtime, values))
		return;
	for (int side = 0; side < 2; ++side)
		for (int chara = 0; chara < 28; ++chara)
			runtime.iniSlots.values[side][chara] = values[side][chara];
	runtime.iniSlots.ready = true;
}

void updateIniSlotSnapshot(Runtime& runtime)
{
	std::string values[2][28];
	if (!readSlotIniValues(runtime, values))
		return;
	if (!runtime.iniSlots.ready)
	{
		for (int side = 0; side < 2; ++side)
			for (int chara = 0; chara < 28; ++chara)
				runtime.iniSlots.values[side][chara] = values[side][chara];
		runtime.iniSlots.ready = true;
		return;
	}
	for (int side = 0; side < 2; ++side)
	{
		for (int chara = 0; chara < 28; ++chara)
		{
			if (values[side][chara] == runtime.iniSlots.values[side][chara])
				continue;
			runtime.iniSlots.values[side][chara] = values[side][chara];
			recordPickEvent(&runtime, side, chara,
				values[side][chara].empty() ? nullptr : values[side][chara].c_str());
		}
	}
}

extern "C" void OnApplyReturned(int player, int chara, const char* file, int ok)
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr || ok == 0 || player < 0 || player > 1 || chara < 0 || chara >= 28 ||
		file == nullptr || file[0] == '\0')
		return;
	try
	{
		InterlockedIncrement(&runtime->applyHookCalls);
		recordSelectionEvent(runtime, player, chara, file);
	}
	catch (...)
	{
	}
}

extern "C" void OnRememberRemembered(int player, int chara, const char* file)
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr || player < 0 || player > 1 || chara < 0 || chara >= 28 ||
		file == nullptr || file[0] == '\0')
		return;
	try
	{
		InterlockedIncrement(&runtime->rememberHookCalls);
		recordSelectionEvent(runtime, player, chara, file);
		if (!hostIsOnline(*runtime))
			recordPickEvent(runtime, player, chara, file);
	}
	catch (...)
	{
	}
}

extern "C" void OnSelectionForgotten(int player, int chara)
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr || player < 0 || player > 1 || chara < 0 || chara >= 28)
		return;
	try
	{
		InterlockedIncrement(&runtime->forgetHookCalls);
		recordSelectionEvent(runtime, player, chara, "");
		if (!hostIsOnline(*runtime))
			recordPickEvent(runtime, player, chara, "");
	}
	catch (...)
	{
	}
}

extern "C" void OnSlotRemembered(int side, int chara, const char* file)
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr || side < 0 || side > 1 || chara < 0 || chara >= 28)
		return;
	try
	{
		InterlockedIncrement(&runtime->slotRememberHookCalls);
		if (!hostIsOnline(*runtime))
			recordPickEvent(runtime, side, chara, file);
	}
	catch (...)
	{
	}
}

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86))
extern "C" __attribute__((naked)) void ApplyDetour()
{
	__asm__ volatile(
		"pushl %ebx\n\t"
		"pushl %esi\n\t"
		"pushl %edi\n\t"
		"movl %ecx, %ebx\n\t"
		"movl %edx, %esi\n\t"
		"movl 16(%esp), %edi\n\t"
		"subl $16, %esp\n\t"
		"movl %edi, 0(%esp)\n\t"
		"movl %ebx, %ecx\n\t"
		"movl %esi, %edx\n\t"
		"call *_g_applyOriginal\n\t"
		"movzbl %al, %eax\n\t"
		"movl %ebx, 0(%esp)\n\t"
		"movl %esi, 4(%esp)\n\t"
		"movl %edi, 8(%esp)\n\t"
		"movl %eax, 12(%esp)\n\t"
		"call _OnApplyReturned\n\t"
		"movl 12(%esp), %eax\n\t"
		"addl $16, %esp\n\t"
		"popl %edi\n\t"
		"popl %esi\n\t"
		"popl %ebx\n\t"
		"ret\n\t"
	);
}
#elif defined(_MSC_VER) && defined(_M_IX86)
extern "C" __declspec(naked) void ApplyDetour()
{
	__asm
	{
		push ebx
		push esi
		push edi
		mov ebx, ecx
		mov esi, edx
		mov edi, [esp + 16]
		sub esp, 16
		mov [esp], edi
		mov ecx, ebx
		mov edx, esi
		call dword ptr [g_applyOriginal]
		movzx eax, al
		mov [esp], ebx
		mov [esp + 4], esi
		mov [esp + 8], edi
		mov [esp + 12], eax
		call OnApplyReturned
		mov eax, [esp + 12]
		add esp, 16
		pop edi
		pop esi
		pop ebx
		ret
	}
}
#endif

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86))
extern "C" __attribute__((naked)) void RememberDetour()
{
	__asm__ volatile(
		"pushl %ebx\n\t"
		"pushl %esi\n\t"
		"pushl %edi\n\t"
		"movl %ecx, %ebx\n\t"
		"movl %edx, %esi\n\t"
		"movl 16(%esp), %edi\n\t"
		"subl $16, %esp\n\t"
		"movl %edi, 0(%esp)\n\t"
		"movl %ebx, %ecx\n\t"
		"movl %esi, %edx\n\t"
		"call *_g_rememberOriginal\n\t"
		"movl %ebx, 0(%esp)\n\t"
		"movl %esi, 4(%esp)\n\t"
		"movl %edi, 8(%esp)\n\t"
		"call _OnRememberRemembered\n\t"
		"addl $16, %esp\n\t"
		"popl %edi\n\t"
		"popl %esi\n\t"
		"popl %ebx\n\t"
		"ret\n\t"
	);
}

extern "C" __attribute__((naked)) void ForgetDetour()
{
	__asm__ volatile(
		"pushl %ebx\n\t"
		"pushl %esi\n\t"
		"pushl %edi\n\t"
		"movl %ecx, %ebx\n\t"
		"movl %edx, %esi\n\t"
		"movl %ebx, %ecx\n\t"
		"movl %esi, %edx\n\t"
		"call *_g_forgetOriginal\n\t"
		"subl $8, %esp\n\t"
		"movl %ebx, 0(%esp)\n\t"
		"movl %esi, 4(%esp)\n\t"
		"call _OnSelectionForgotten\n\t"
		"addl $8, %esp\n\t"
		"popl %edi\n\t"
		"popl %esi\n\t"
		"popl %ebx\n\t"
		"ret\n\t"
	);
}

extern "C" __attribute__((naked)) void SlotRememberDetour()
{
	__asm__ volatile(
		"pushl %ebx\n\t"
		"pushl %esi\n\t"
		"pushl %edi\n\t"
		"movl %ecx, %ebx\n\t"
		"movl %edx, %esi\n\t"
		"movl 16(%esp), %edi\n\t"
		"subl $16, %esp\n\t"
		"movl %edi, 0(%esp)\n\t"
		"movl %ebx, %ecx\n\t"
		"movl %esi, %edx\n\t"
		"call *_g_slotRememberOriginal\n\t"
		"movl %ebx, 0(%esp)\n\t"
		"movl %esi, 4(%esp)\n\t"
		"movl %edi, 8(%esp)\n\t"
		"call _OnSlotRemembered\n\t"
		"addl $16, %esp\n\t"
		"popl %edi\n\t"
		"popl %esi\n\t"
		"popl %ebx\n\t"
		"ret\n\t"
	);
}
#elif defined(_MSC_VER) && defined(_M_IX86)
extern "C" __declspec(naked) void RememberDetour()
{
	__asm
	{
		push ebx
		push esi
		push edi
		mov ebx, ecx
		mov esi, edx
		mov edi, [esp + 16]
		sub esp, 16
		mov [esp], edi
		mov ecx, ebx
		mov edx, esi
		call dword ptr [g_rememberOriginal]
		mov [esp], ebx
		mov [esp + 4], esi
		mov [esp + 8], edi
		call OnRememberRemembered
		add esp, 16
		pop edi
		pop esi
		pop ebx
		ret
	}
}

extern "C" __declspec(naked) void ForgetDetour()
{
	__asm
	{
		push ebx
		push esi
		push edi
		mov ebx, ecx
		mov esi, edx
		mov ecx, ebx
		mov edx, esi
		call dword ptr [g_forgetOriginal]
		sub esp, 8
		mov [esp], ebx
		mov [esp + 4], esi
		call OnSelectionForgotten
		add esp, 8
		pop edi
		pop esi
		pop ebx
		ret
	}
}

extern "C" __declspec(naked) void SlotRememberDetour()
{
	__asm
	{
		push ebx
		push esi
		push edi
		mov ebx, ecx
		mov esi, edx
		mov edi, [esp + 16]
		sub esp, 16
		mov [esp], edi
		mov ecx, ebx
		mov edx, esi
		call dword ptr [g_slotRememberOriginal]
		mov [esp], ebx
		mov [esp + 4], esi
		mov [esp + 8], edi
		call OnSlotRemembered
		add esp, 16
		pop edi
		pop esi
		pop ebx
		ret
	}
}
#endif

// PaletteShare::BuildLocal hook: suppresses outbound palette sharing when the
// local worn palette is one of our generated variation palettes.
bool __fastcall BuildLocalDetour(int local, void* packet)
{
	if (g_buildLocalOriginal == nullptr)
		return false;
	const bool result = g_buildLocalOriginal(local, packet);
	if (!result || packet == nullptr)
		return result;
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr)
		return result;
	try
	{
		if (shouldSuppressPacket(*runtime, packet))
		{
			InterlockedIncrement(&runtime->suppressedPackets);
			return false;
		}
	}
	catch (...)
	{
	}
	return result;
}

// LobbyAvatar::Publish hook: clears g_local.shared around the original call so
// the lobby palette publication is emptied while a generated palette is worn.
void __cdecl PublishDetour()
{
	PublishFn original = g_publishOriginal;
	if (original == nullptr)
		return;
	Runtime* const runtime = g_runtime;
	bool suppress = false;
	if (runtime != nullptr)
	{
		try
		{
			suppress = shouldSuppressLobby(*runtime);
		}
		catch (...)
		{
			suppress = false;
		}
	}
	if (!suppress || runtime == nullptr || runtime->gLocalSharedAddress == 0)
	{
		original();
		return;
	}
	volatile uint8_t* const shared = reinterpret_cast<volatile uint8_t*>(runtime->gLocalSharedAddress);
	const uint8_t saved = *shared;
	*shared = 0;
	InterlockedIncrement(&runtime->suppressedLobbyPublishes);
	original();
	*shared = saved;
}

// ---------------------------------------------------------------------------
// PE image scan and hook installation.
// ---------------------------------------------------------------------------
std::vector<int> parseSignature(const char* text)
{
	std::vector<int> out;
	const char* at = text;
	while (*at != '\0')
	{
		while (*at == ' ' || *at == '\t' || *at == '\n' || *at == '\r')
			++at;
		if (*at == '\0')
			break;
		if (*at == '?')
		{
			out.push_back(-1);
			++at;
		}
		else
		{
			int value = 0;
			int digits = 0;
			while (*at != '\0' && *at != ' ')
			{
				const char c = *at;
				int nibble = -1;
				if (c >= '0' && c <= '9')
					nibble = c - '0';
				else if (c >= 'a' && c <= 'f')
					nibble = c - 'a' + 10;
				else if (c >= 'A' && c <= 'F')
					nibble = c - 'A' + 10;
				else
					break;
				value = (value << 4) | nibble;
				++digits;
				++at;
			}
			if (digits == 0)
				break;
			out.push_back(value & 0xff);
		}
	}
	return out;
}

struct PeSection
{
	uintptr_t begin = 0;
	size_t size = 0;
};

bool parsePeSections(uintptr_t base, std::vector<PeSection>& sections, size_t& imageSize)
{
	sections.clear();
	imageSize = 0;
	if (base == 0)
		return false;
	const IMAGE_DOS_HEADER* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0)
		return false;
	const IMAGE_NT_HEADERS32* const nt =
		reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + static_cast<uintptr_t>(dos->e_lfanew));
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
		return false;
	imageSize = nt->OptionalHeader.SizeOfImage;
	const IMAGE_SECTION_HEADER* const section = IMAGE_FIRST_SECTION(nt);
	for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i)
	{
		const IMAGE_SECTION_HEADER& header = section[i];
		if ((header.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0)
			continue;
		size_t size = header.Misc.VirtualSize;
		if (size == 0)
			size = header.SizeOfRawData;
		if (size == 0)
			continue;
		sections.push_back(PeSection{ base + header.VirtualAddress, size });
	}
	return !sections.empty();
}

uintptr_t findSignature(const std::vector<PeSection>& sections, const std::vector<int>& signature, int& hits)
{
	hits = 0;
	uintptr_t found = 0;
	if (signature.empty())
		return 0;
	const size_t length = signature.size();
	for (const PeSection& section : sections)
	{
		if (section.size < length)
			continue;
		const uint8_t* const data = reinterpret_cast<const uint8_t*>(section.begin);
		const size_t limit = section.size - length;
		for (size_t offset = 0; offset <= limit; ++offset)
		{
			if (signature[0] >= 0 && data[offset] != static_cast<uint8_t>(signature[0]))
				continue;
			bool matched = true;
			for (size_t j = 1; j < length; ++j)
			{
				if (signature[j] >= 0 && data[offset + j] != static_cast<uint8_t>(signature[j]))
				{
					matched = false;
					break;
				}
			}
			if (matched)
			{
				++hits;
				if (hits == 1)
					found = section.begin + offset;
				if (hits >= 2)
					return found;
			}
		}
	}
	return found;
}

uintptr_t findGPlayersFromApply(uintptr_t applyAddress, uintptr_t moduleBase, size_t moduleSize)
{
	const uint8_t* const code = reinterpret_cast<const uint8_t*>(applyAddress);
	for (size_t i = 0; i + 10 < 0x320; ++i)
	{
		// lea eax, [esi + disp32]  (NoteWorn's g_players[player].worn)
		if (code[i] != 0x8d || code[i + 1] != 0x86)
			continue;
		int32_t disp = 0;
		std::memcpy(&disp, code + i + 2, sizeof(disp));
		const uintptr_t address = static_cast<uintptr_t>(static_cast<uint32_t>(disp));
		if (address >= moduleBase && address < moduleBase + moduleSize)
			return address - kPlayerWornOffset;
	}
	return 0;
}

uintptr_t findLocalFromPublish(uintptr_t publishAddress, uintptr_t moduleBase, size_t moduleSize)
{
	const uint8_t* const code = reinterpret_cast<const uint8_t*>(publishAddress);
	for (size_t i = 0; i + 6 < 0x200; ++i)
	{
		// cmp byte ptr [disp32], 0
		if (code[i] != 0x80 || code[i + 1] != 0x3d || code[i + 6] != 0x00)
			continue;
		int32_t disp = 0;
		std::memcpy(&disp, code + i + 2, sizeof(disp));
		const uintptr_t address = static_cast<uintptr_t>(static_cast<uint32_t>(disp));
		if (address >= moduleBase && address < moduleBase + moduleSize)
			return address;
	}
	return 0;
}

bool installInlineHook(InlineHook& hook, HookStatus& status, uintptr_t target, void* detour,
	size_t patchLength, const uint8_t* expectedPrologue, void** outOriginal)
{
	if (target == 0 || detour == nullptr || expectedPrologue == nullptr || outOriginal == nullptr ||
		patchLength < 6 || patchLength > 16)
	{
		status.detail = "invalid hook arguments";
		return false;
	}

	const uint8_t* const code = reinterpret_cast<const uint8_t*>(target);
	if (std::memcmp(code, expectedPrologue, patchLength) != 0)
	{
		status.detail = "unexpected function prologue";
		return false;
	}

	uint8_t* const trampoline = static_cast<uint8_t*>(
		VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (trampoline == nullptr)
	{
		status.detail = "VirtualAlloc failed for trampoline";
		return false;
	}

	std::memcpy(trampoline, code, patchLength);
	uint8_t* cursor = trampoline + patchLength;
	// Absolute resume jump: push target+patchLength; ret. Safe at any address.
	*cursor++ = 0x68;
	const uint32_t resume = static_cast<uint32_t>(target + patchLength);
	std::memcpy(cursor, &resume, sizeof(resume));
	cursor += sizeof(resume);
	*cursor++ = 0xc3;
	FlushInstructionCache(GetCurrentProcess(), trampoline,
		static_cast<SIZE_T>(cursor - trampoline));

	hook.target = reinterpret_cast<void*>(target);
	hook.detour = detour;
	hook.trampoline = trampoline;
	hook.original.assign(code, code + patchLength);
	hook.installed = false;
	*outOriginal = trampoline;

	// Absolute indirect jump through the (stable) hook.detour field:
	// ff 25 <address of pointer>, padded with NOPs to the copied prologue.
	uint8_t patch[16] = {};
	patch[0] = 0xff;
	patch[1] = 0x25;
	const uint32_t slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook.detour));
	std::memcpy(patch + 2, &slot, sizeof(slot));
	std::memset(patch + 6, 0x90, patchLength - 6);

	DWORD oldProtect = 0;
	if (!VirtualProtect(hook.target, patchLength, PAGE_EXECUTE_READWRITE, &oldProtect))
	{
		status.detail = "VirtualProtect failed";
		VirtualFree(trampoline, 0, MEM_RELEASE);
		hook = InlineHook();
		*outOriginal = nullptr;
		return false;
	}
	std::memcpy(hook.target, patch, patchLength);
	FlushInstructionCache(GetCurrentProcess(), hook.target, patchLength);
	DWORD ignored = 0;
	VirtualProtect(hook.target, patchLength, oldProtect, &ignored);

	hook.installed = true;
	status.installed = true;
	status.detail = "ok (inline)";
	return true;
}

void removeInlineHook(InlineHook& hook)
{
	if (!hook.installed || hook.target == nullptr || hook.original.empty())
		return;
	DWORD oldProtect = 0;
	if (VirtualProtect(hook.target, hook.original.size(), PAGE_EXECUTE_READWRITE, &oldProtect))
	{
		std::memcpy(hook.target, hook.original.data(), hook.original.size());
		FlushInstructionCache(GetCurrentProcess(), hook.target, hook.original.size());
		DWORD ignored = 0;
		VirtualProtect(hook.target, hook.original.size(), oldProtect, &ignored);
	}
	hook.installed = false;
	// The trampoline itself is intentionally left mapped: a thread that
	// entered the detour just before restoration may still finish through it.
}

void installHooks(Runtime& runtime)
{
	namespace addon = uni2::addon;
	HMODULE module = GetModuleHandleA("dinput8.dll");
	if (module == nullptr)
	{
		runtime.applyHook.detail = "dinput8.dll not loaded";
		runtime.rememberHook.detail = runtime.applyHook.detail;
		runtime.forgetHook.detail = runtime.applyHook.detail;
		runtime.slotRememberHook.detail = runtime.applyHook.detail;
		runtime.buildLocalHook.detail = runtime.applyHook.detail;
		runtime.publishHook.detail = runtime.applyHook.detail;
		HostLog(addon::LogLevel::Warn, "dinput8.dll not loaded; in-game palette bridge disabled");
		return;
	}
	runtime.moduleBase = reinterpret_cast<uintptr_t>(module);
	std::vector<PeSection> sections;
	if (!parsePeSections(runtime.moduleBase, sections, runtime.moduleSize))
	{
		runtime.applyHook.detail = "cannot parse dinput8.dll PE headers";
		runtime.rememberHook.detail = runtime.applyHook.detail;
		runtime.forgetHook.detail = runtime.applyHook.detail;
		runtime.slotRememberHook.detail = runtime.applyHook.detail;
		runtime.buildLocalHook.detail = runtime.applyHook.detail;
		runtime.publishHook.detail = runtime.applyHook.detail;
		HostLog(addon::LogLevel::Warn, runtime.applyHook.detail + "; in-game palette bridge disabled");
		return;
	}

	const std::vector<int> applySignature = parseSignature(kApplyPattern);
	const std::vector<int> rememberSignature = parseSignature(kRememberPattern);
	const std::vector<int> forgetSignature = parseSignature(kForgetPattern);
	const std::vector<int> slotRememberSignature = parseSignature(kSlotRememberPattern);
	const std::vector<int> buildLocalSignature = parseSignature(kBuildLocalPattern);
	const std::vector<int> publishSignature = parseSignature(kPublishPattern);

	static const uint8_t kApplyPrologue[6] = { 0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08 };
	static const uint8_t kRememberPrologue[9] = { 0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x51, 0x53,
		0x56 };
	static const uint8_t kForgetPrologue[9] = { 0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x56, 0x8b, 0xf2 };
	static const uint8_t kSlotRememberPrologue[6] = { 0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08 };
	static const uint8_t kBuildLocalPrologue[9] = { 0x55, 0x8b, 0xec, 0x81, 0xec, 0x6c, 0x0c, 0x00,
		0x00 };
	static const uint8_t kPublishPrologue[8] = { 0x55, 0x8b, 0xec, 0xb8, 0x9c, 0x11, 0x00, 0x00 };

	// --- PaletteChoice::Apply ------------------------------------------------
	runtime.applyHook.attempted = true;
	int applyHits = 0;
	const uintptr_t applyAddress = findSignature(sections, applySignature, applyHits);
	if (applyHits != 1)
	{
		runtime.applyHook.detail = applyHits == 0 ? "apply signature not found" : "apply signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"Apply hook unavailable (" + runtime.applyHook.detail + "); falling back to state/INI polling");
	}
	else
	{
		runtime.gPlayersAddress = findGPlayersFromApply(applyAddress, runtime.moduleBase, runtime.moduleSize);
		if (runtime.gPlayersAddress == 0)
		{
			runtime.applyHook.detail = "g_players address not found in Apply";
			HostLog(addon::LogLevel::Warn, "Apply hook unavailable (" + runtime.applyHook.detail + ")");
		}
		else
		{
			runtime.applyTarget = reinterpret_cast<void*>(applyAddress);
			if (!installInlineHook(runtime.applyInlineHook, runtime.applyHook, applyAddress,
					reinterpret_cast<void*>(&ApplyDetour), sizeof(kApplyPrologue), kApplyPrologue,
					reinterpret_cast<void**>(&g_applyOriginal)))
			{
				runtime.applyTarget = nullptr;
				HostLog(addon::LogLevel::Warn,
					"Apply hook unavailable (" + runtime.applyHook.detail + "); falling back to state/INI polling");
			}
		}
	}

	// --- PaletteChoice::RememberFor ------------------------------------------
	runtime.rememberHook.attempted = true;
	int rememberHits = 0;
	const uintptr_t rememberAddress = findSignature(sections, rememberSignature, rememberHits);
	if (rememberHits != 1)
	{
		runtime.rememberHook.detail =
			rememberHits == 0 ? "remember signature not found" : "remember signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"RememberFor hook unavailable (" + runtime.rememberHook.detail +
			"); relying on worn polling for saved palettes");
	}
	else
	{
		runtime.rememberTarget = reinterpret_cast<void*>(rememberAddress);
		if (!installInlineHook(runtime.rememberInlineHook, runtime.rememberHook, rememberAddress,
				reinterpret_cast<void*>(&RememberDetour), sizeof(kRememberPrologue), kRememberPrologue,
				reinterpret_cast<void**>(&g_rememberOriginal)))
		{
			runtime.rememberTarget = nullptr;
			HostLog(addon::LogLevel::Warn,
				"RememberFor hook unavailable (" + runtime.rememberHook.detail +
				"); relying on worn polling for saved palettes");
		}
	}

	// --- PaletteChoice::ForgetFor ---------------------------------------------
	runtime.forgetHook.attempted = true;
	int forgetHits = 0;
	const uintptr_t forgetAddress = findSignature(sections, forgetSignature, forgetHits);
	if (forgetHits != 1)
	{
		runtime.forgetHook.detail =
			forgetHits == 0 ? "forget signature not found" : "forget signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"ForgetFor hook unavailable (" + runtime.forgetHook.detail +
			"); relying on worn polling for cleared palettes");
	}
	else
	{
		runtime.forgetTarget = reinterpret_cast<void*>(forgetAddress);
		if (!installInlineHook(runtime.forgetInlineHook, runtime.forgetHook, forgetAddress,
				reinterpret_cast<void*>(&ForgetDetour), sizeof(kForgetPrologue), kForgetPrologue,
				reinterpret_cast<void**>(&g_forgetOriginal)))
		{
			runtime.forgetTarget = nullptr;
			HostLog(addon::LogLevel::Warn,
				"ForgetFor hook unavailable (" + runtime.forgetHook.detail +
				"); relying on worn polling for cleared palettes");
		}
	}

	// --- ColourSlotMemory::Remember ------------------------------------------
	runtime.slotRememberHook.attempted = true;
	int slotRememberHits = 0;
	const uintptr_t slotRememberAddress =
		findSignature(sections, slotRememberSignature, slotRememberHits);
	if (slotRememberHits != 1)
	{
		runtime.slotRememberHook.detail = slotRememberHits == 0 ?
			"slot remember signature not found" : "slot remember signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"SlotRemember hook unavailable (" + runtime.slotRememberHook.detail +
			"); relying on Palettes.ini polling for colour picks");
	}
	else
	{
		runtime.slotRememberTarget = reinterpret_cast<void*>(slotRememberAddress);
		if (!installInlineHook(runtime.slotRememberInlineHook, runtime.slotRememberHook,
				slotRememberAddress, reinterpret_cast<void*>(&SlotRememberDetour),
				sizeof(kSlotRememberPrologue), kSlotRememberPrologue,
				reinterpret_cast<void**>(&g_slotRememberOriginal)))
		{
			runtime.slotRememberTarget = nullptr;
			HostLog(addon::LogLevel::Warn,
				"SlotRemember hook unavailable (" + runtime.slotRememberHook.detail +
				"); relying on Palettes.ini polling for colour picks");
		}
	}

	// --- PaletteShare::BuildLocal -------------------------------------------
	runtime.buildLocalHook.attempted = true;
	int buildLocalHits = 0;
	const uintptr_t buildLocalAddress = findSignature(sections, buildLocalSignature, buildLocalHits);
	if (buildLocalHits != 1)
	{
		runtime.buildLocalHook.detail =
			buildLocalHits == 0 ? "buildLocal signature not found" : "buildLocal signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"BuildLocal hook unavailable (" + runtime.buildLocalHook.detail +
			"); generated palette packets cannot be suppressed");
	}
	else
	{
		runtime.buildLocalTarget = reinterpret_cast<void*>(buildLocalAddress);
		if (!installInlineHook(runtime.buildLocalInlineHook, runtime.buildLocalHook, buildLocalAddress,
				reinterpret_cast<void*>(&BuildLocalDetour), sizeof(kBuildLocalPrologue), kBuildLocalPrologue,
				reinterpret_cast<void**>(&g_buildLocalOriginal)))
		{
			runtime.buildLocalTarget = nullptr;
			HostLog(addon::LogLevel::Warn,
				"BuildLocal hook unavailable (" + runtime.buildLocalHook.detail +
				"); generated palette packets cannot be suppressed");
		}
	}

	// --- LobbyAvatar::Publish ------------------------------------------------
	runtime.publishHook.attempted = true;
	int publishHits = 0;
	const uintptr_t publishAddress = findSignature(sections, publishSignature, publishHits);
	if (publishHits != 1)
	{
		runtime.publishHook.detail =
			publishHits == 0 ? "publish signature not found" : "publish signature ambiguous";
		HostLog(addon::LogLevel::Warn,
			"Publish hook unavailable (" + runtime.publishHook.detail +
			"); lobby publication cannot be suppressed");
	}
	else
	{
		runtime.gLocalSharedAddress = findLocalFromPublish(publishAddress, runtime.moduleBase, runtime.moduleSize);
		if (runtime.gLocalSharedAddress == 0)
		{
			runtime.publishHook.detail = "g_local.shared address not found in Publish";
			HostLog(addon::LogLevel::Warn, "Publish hook unavailable (" + runtime.publishHook.detail + ")");
		}
		else
		{
			runtime.gLocalAddress = runtime.gLocalSharedAddress - kLocalSharedOffset;
			runtime.publishTarget = reinterpret_cast<void*>(publishAddress);
			if (!installInlineHook(runtime.publishInlineHook, runtime.publishHook, publishAddress,
					reinterpret_cast<void*>(&PublishDetour), sizeof(kPublishPrologue), kPublishPrologue,
					reinterpret_cast<void**>(&g_publishOriginal)))
			{
				runtime.publishTarget = nullptr;
				HostLog(addon::LogLevel::Warn,
					"Publish hook unavailable (" + runtime.publishHook.detail +
					"); lobby publication cannot be suppressed");
			}
		}
	}

	HostLog(addon::LogLevel::Info,
		"bridge hooks: apply=" + statusHookText(runtime.applyHook) + ", remember=" +
		statusHookText(runtime.rememberHook) + ", forget=" + statusHookText(runtime.forgetHook) +
		", slotRemember=" + statusHookText(runtime.slotRememberHook) + ", buildLocal=" +
		statusHookText(runtime.buildLocalHook) + ", publish=" +
		statusHookText(runtime.publishHook));
}

void disableHooks(Runtime& runtime)
{
	removeInlineHook(runtime.publishInlineHook);
	removeInlineHook(runtime.buildLocalInlineHook);
	removeInlineHook(runtime.forgetInlineHook);
	removeInlineHook(runtime.slotRememberInlineHook);
	removeInlineHook(runtime.rememberInlineHook);
	removeInlineHook(runtime.applyInlineHook);
}

// ---------------------------------------------------------------------------
// Diagnostics worker (unchanged contract: never calls host APIs off-thread).
// ---------------------------------------------------------------------------
std::string leafOfPath(const std::string& path)
{
	size_t end = path.size();
	while (end > 1 && (path[end - 1] == '\\' || path[end - 1] == '/'))
		--end;
	const size_t slash = path.find_last_of("\\/", end == 0 ? 0 : end - 1);
	if (slash == std::string::npos || slash + 1 >= end)
		return path.substr(0, end);
	return path.substr(slash + 1, end - slash - 1);
}

DWORD WINAPI DiagnosticsWorkerProc(LPVOID parameter)
{
	DiagnosticsWorkerJob* const job = static_cast<DiagnosticsWorkerJob*>(parameter);
	if (job == nullptr || job->runtime == nullptr)
		return 0;
	Runtime* const runtime = job->runtime;

	uni2::addon::DiagnosticsExportReport report;
	std::string error;
	bool ok = false;
	try
	{
		ok = uni2::addon::exportVariationDiagnostics(job->modRoot, runtime->addonDir,
			job->selector, job->language, &report, nullptr, nullptr, &error);
	}
	catch (...)
	{
		ok = false;
		error = "unexpected diagnostics export failure";
	}

	EnterCriticalSection(&runtime->diagnosticsLock);
	runtime->diagnosticsOk = ok;
	runtime->diagnosticsReport = report;
	runtime->diagnosticsError = error;
	runtime->diagnosticsSelector = job->selector;
	runtime->diagnosticsCompleted = true;
	LeaveCriticalSection(&runtime->diagnosticsLock);

	delete job;
	return 0;
}

void startDiagnosticsExport(Runtime& runtime, const std::string& selector, const std::string& language)
{
	EnterCriticalSection(&runtime.diagnosticsLock);
	const bool busy = runtime.diagnosticsRunning;
	if (!busy)
		runtime.diagnosticsRunning = true;
	LeaveCriticalSection(&runtime.diagnosticsLock);

	if (busy)
	{
		HostLog(uni2::addon::LogLevel::Warn,
			"diagnostics export already running; request for '" + selector + "' ignored");
		HostToast(2, kToastTitle, "Diagnostics export is already running.");
		return;
	}

	DiagnosticsWorkerJob* const job = new (std::nothrow) DiagnosticsWorkerJob();
	if (job == nullptr)
	{
		EnterCriticalSection(&runtime.diagnosticsLock);
		runtime.diagnosticsRunning = false;
		LeaveCriticalSection(&runtime.diagnosticsLock);
		HostLog(uni2::addon::LogLevel::Error, "diagnostics export failed: out of memory");
		HostToast(3, kToastTitle, "Diagnostics export failed: out of memory");
		return;
	}
	job->runtime = &runtime;
	job->modRoot = runtime.host->modRootDir;
	job->selector = selector;
	job->language = language;

	HANDLE thread = CreateThread(nullptr, 0, &DiagnosticsWorkerProc, job, 0, nullptr);
	if (thread == nullptr)
	{
		delete job;
		EnterCriticalSection(&runtime.diagnosticsLock);
		runtime.diagnosticsRunning = false;
		LeaveCriticalSection(&runtime.diagnosticsLock);
		HostLog(uni2::addon::LogLevel::Error, "diagnostics export failed: cannot start worker thread");
		HostToast(3, kToastTitle, "Diagnostics export failed: cannot start worker thread");
		return;
	}
	SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);

	EnterCriticalSection(&runtime.diagnosticsLock);
	runtime.diagnosticsThread = thread;
	LeaveCriticalSection(&runtime.diagnosticsLock);

	HostLog(uni2::addon::LogLevel::Info,
		"diagnostics export started in background for '" + selector + "'");
	HostToast(1, kToastTitle, ("Diagnostics export started: " + selector).c_str());
}

void drainDiagnosticsResult(Runtime& runtime)
{
	bool completed = false;
	bool ok = false;
	std::string selector;
	std::string error;
	uni2::addon::DiagnosticsExportReport report;
	HANDLE thread = nullptr;

	EnterCriticalSection(&runtime.diagnosticsLock);
	if (runtime.diagnosticsCompleted)
	{
		completed = true;
		ok = runtime.diagnosticsOk;
		selector = runtime.diagnosticsSelector;
		error = runtime.diagnosticsError;
		report = runtime.diagnosticsReport;
		runtime.diagnosticsCompleted = false;
		runtime.diagnosticsRunning = false;
		runtime.diagnosticsOk = false;
		runtime.diagnosticsSelector.clear();
		runtime.diagnosticsError.clear();
		runtime.diagnosticsReport = uni2::addon::DiagnosticsExportReport{};
		thread = runtime.diagnosticsThread;
		runtime.diagnosticsThread = nullptr;
	}
	LeaveCriticalSection(&runtime.diagnosticsLock);

	if (!completed)
		return;

	if (thread != nullptr)
	{
		WaitForSingleObject(thread, INFINITE);
		CloseHandle(thread);
	}

	if (!ok)
	{
		const std::string message = "diagnostics export failed for " + selector + ": " + error;
		HostLog(uni2::addon::LogLevel::Error, message);
		HostToast(3, kToastTitle, ("Diagnostics export failed: " + error).c_str());
		return;
	}

	HostLog(uni2::addon::LogLevel::Info,
		"exported diagnostics for " + selector + " to " + report.outputDir + " (" +
		std::to_string(report.spriteCount) + " sprites, " + std::to_string(report.maskCount) + " masks)");
	const std::string folder = leafOfPath(report.outputDir);
	HostToast(1, kToastTitle,
		("Diagnostics exported: " + selector + " -> diagnostics/" + folder).c_str());
}

// Reconciles selection/enabled changes; called from OnFrame.
void applyAndRefresh(Runtime& runtime, const std::map<std::string, std::string>& selection, bool enabled,
	bool refreshCatalogAfter)
{
	runtime.lastSelection = selection;
	runtime.lastEnabled = enabled;
	const bool ok = applyCurrent(runtime, selection, enabled);
	if (refreshCatalogAfter || ok)
		refreshCatalog(runtime);
	writeStatus(runtime);
}

void __stdcall OnFrame(void* user)
{
	Runtime* const runtime = static_cast<Runtime*>(user);
	if (runtime == nullptr || runtime->host == nullptr)
		return;

	try
	{
		drainDiagnosticsResult(*runtime);

		const DWORD now = GetTickCount();
		const bool hookSignaled = InterlockedExchange(&runtime->applySignal, 0) != 0;
		const bool pollDue = runtime->lastPollMs == 0 || now - runtime->lastPollMs >= 250;
		if (!hookSignaled && !pollDue)
			return;

		bool askedApply = false;
		bool askedRescan = false;
		if (pollDue)
		{
			runtime->lastPollMs = now;
			askedApply = DeleteFileA(joinPath(runtime->addonDir, "apply.request").c_str()) != 0;
			askedRescan = DeleteFileA(joinPath(runtime->addonDir, "rescan.request").c_str()) != 0;
			if (!hostIsOnline(*runtime))
				updateIniSlotSnapshot(*runtime);

			uni2::addon::DiagnosticsRequest diagnosticsRequest;
			std::string diagnosticsError;
			if (uni2::addon::takeDiagnosticsRequest(runtime->addonDir, diagnosticsRequest, &diagnosticsError))
			{
				startDiagnosticsExport(*runtime, diagnosticsRequest.selector, diagnosticsRequest.language);
			}
			else if (!diagnosticsError.empty())
			{
				HostLog(uni2::addon::LogLevel::Error, "diagnostics request failed: " + diagnosticsError);
				HostToast(3, kToastTitle, ("Diagnostics request failed: " + diagnosticsError).c_str());
			}
		}

		const bool enabled = readEnabled(*runtime);
		const std::map<std::string, std::string> selection = computeSelection(*runtime);
		const bool selectionChanged = selection != runtime->lastSelection;
		const bool enabledChanged = enabled != runtime->lastEnabled;
		// A hook signal wakes the frame callback so selection can be recomputed
		// immediately, but it must not by itself force a re-apply (the signal
		// can be raised by an unchanged duplicate event, and re-running apply
		// on every hook call would stall the game). Apply only when a request
		// or the reconciled selection/enabled state actually changed.
		const bool needApply = askedApply || askedRescan || selectionChanged || enabledChanged;
		if (!needApply)
			return;

		// A rescan also reconciles overrides; a selection change refreshes the
		// catalog only when generated palettes themselves changed.
		applyAndRefresh(*runtime, selection, enabled, askedRescan || askedApply || enabledChanged);
	}
	catch (...)
	{
		HostLog(uni2::addon::LogLevel::Error, "unexpected frame callback failure");
	}
}

} // namespace

#if defined(_MSC_VER) && defined(_M_IX86)
// 32-bit MSVC exports undecorated names through Uni2ModSpritesAddon.def,
// which aliases them to the x86 stdcall symbols. Other targets use
// __declspec(dllexport): x64 already has undecorated symbol names and
// MinGW strips the @N suffixes with --kill-at.
#define UNI2_ADDON_EXPORT
#else
#define UNI2_ADDON_EXPORT __declspec(dllexport)
#endif

extern "C" UNI2_ADDON_EXPORT bool __stdcall UNI2_AddonInit(const Uni2AddonHost* host, const char* addonDir)
{
	if (host == nullptr || addonDir == nullptr || addonDir[0] == '\0')
		return false;

	if (host->apiVersion != UNI2_ADDON_API_VERSION)
	{
		if (host->log != nullptr)
		{
			const std::string message = std::string("Uni2-ModSprites-Addon: requires UNI2-IM add-on API ") +
				std::to_string(UNI2_ADDON_API_VERSION) + " (found " + std::to_string(host->apiVersion) +
				"); add-on not loaded";
			host->log(2, message.c_str());
		}
		return false;
	}

	Runtime* const runtime = new (std::nothrow) Runtime();
	if (runtime == nullptr)
		return false;

	InitializeCriticalSection(&runtime->diagnosticsLock);
	InitializeCriticalSection(&runtime->hookLock);
	InitializeCriticalSection(&runtime->applyEventLock);
	g_runtime = runtime;
	runtime->host = host;
	runtime->addonDir = addonDir;

	try
	{
		if (host->modRootDir == nullptr || host->modRootDir[0] == '\0')
		{
			HostLog(uni2::addon::LogLevel::Error, "host did not provide modRootDir; add-on idle");
			return true;
		}

		HostLog(uni2::addon::LogLevel::Info,
			std::string("initializing ") + uni2::kProjectName + " " + uni2::kVersion + " (host API " +
			std::to_string(UNI2_ADDON_API_VERSION) + ", IM " +
			(host->imVersion != nullptr ? host->imVersion : "unknown") + ")");

		runtime->lastEnabled = readEnabled(*runtime);
		installHooks(*runtime);
		baselineIniSlotSnapshot(*runtime);

		const std::map<std::string, std::string> selection = computeSelection(*runtime);
		runtime->lastSelection = selection;
		applyCurrent(*runtime, selection, runtime->lastEnabled);
		refreshCatalog(*runtime);
		writeStatus(*runtime);

		runtime->lastPollMs = GetTickCount();
		if (host->registerFrameCallback != nullptr)
			host->registerFrameCallback(&OnFrame, runtime);
	}
	catch (...)
	{
		HostLog(uni2::addon::LogLevel::Error, "unexpected initialization failure; add-on idle");
	}

	return true;
}

extern "C" UNI2_ADDON_EXPORT void __stdcall UNI2_AddonShutdown()
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr)
		return;

	// Detach hooks first so unloading this DLL cannot leave a live detour.
	disableHooks(*runtime);
	g_runtime = nullptr;

	// The worker uses runtime fields and code from this DLL; wait for it
	// before unloading even if the game is closing during an export.
	EnterCriticalSection(&runtime->diagnosticsLock);
	HANDLE thread = runtime->diagnosticsThread;
	runtime->diagnosticsThread = nullptr;
	LeaveCriticalSection(&runtime->diagnosticsLock);
	if (thread != nullptr)
	{
		WaitForSingleObject(thread, INFINITE);
		CloseHandle(thread);
	}

	try
	{
		// Keep generated selectable palettes, but remove the managed sprite
		// override so a disabled/removed add-on never leaves a variation .cg
		// paired with a stock palette.
		std::string detail;
		if (runtime->host != nullptr && runtime->host->modRootDir != nullptr &&
			runtime->host->modRootDir[0] != '\0')
		{
			if (uni2::addon::removeManagedOverrides(runtime->host->modRootDir, runtime->addonDir,
					nullptr, &detail))
				HostLog(uni2::addon::LogLevel::Info,
					"shutdown: removed managed sprite overrides; generated palettes and state records kept");
			else
				HostLog(uni2::addon::LogLevel::Warn,
					"shutdown: could not remove managed sprite overrides: " + detail);
		}
	}
	catch (...)
	{
	}

	DeleteCriticalSection(&runtime->applyEventLock);
	DeleteCriticalSection(&runtime->hookLock);
	DeleteCriticalSection(&runtime->diagnosticsLock);
	delete runtime;
}
