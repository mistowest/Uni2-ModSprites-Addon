#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {
namespace addon {

// Log levels match the UNI2-IM add-on API values.
enum class LogLevel
{
	Info = 0,
	Warn = 1,
	Error = 2,
	Debug = 3,
};

using LogFn = void (*)(LogLevel level, const std::string& message);
// Toast kinds match the UNI2-IM add-on API values (0 info, 1 success, 2 warning, 3 error).
using ToastFn = void (*)(int kind, const std::string& title, const std::string& text);

struct ApplyOptions
{
	std::string modRoot;     // UNI2-IM folder (contains Palettes/, Mods/, Addons/, ...)
	std::string addonDir;    // installed add-on folder (stores state.json)
	bool enabled = true;
	std::string variationSelector; // optional comma/semicolon/pipe-separated selectors
};

struct ApplyReport
{
	size_t installed = 0;
	size_t alreadyCurrent = 0;
	size_t removed = 0;
	size_t skipped = 0;
	bool touchedMods = false;
	std::vector<std::string> activeVariations;
};

// Scans UNI2-IM/Palettes/<Character>/<Variation>/ for validated Type B
// variation packages and materialises the selected .cg assets into
// UNI2-IM/Mods/data/<chrNNN>/<chrNNN>.cg, where UNI2-IM's own override layer
// picks them up. Only .cg files previously installed by this add-on are ever
// replaced or removed; pre-existing files and gameplay data are untouched.
bool applyVariations(const ApplyOptions& options, LogFn log, ToastFn toast,
	ApplyReport* report = nullptr, std::string* error = nullptr);

// Scans the installed Type B packages under UNI2-IM/Palettes/ (including
// invalid candidates, with their validation problem) and writes catalog.json
// into the add-on folder so the bundled menu.lua interface can list every
// character and variation available to choose from.
bool writeVariationCatalog(const std::string& modRoot, const std::string& addonDir,
	LogFn log = nullptr, std::string* error = nullptr);

struct DiagnosticsExportReport
{
	std::string outputDir;
	std::string label;
	std::string language;
	size_t spriteCount = 0;
	size_t usedIndexCount = 0;
	size_t maskCount = 0;
	uint64_t totalBytes = 0;
};

// Exports the generic AI-oriented diagnostics of one installed, validated
// variation package into <addonDir>/diagnostics/<Character>_<Variation>/.
// The export is folder-only (no zip) and never modifies the package or the
// game data; repeated exports replace only that add-on diagnostics folder.
bool exportVariationDiagnostics(const std::string& modRoot, const std::string& addonDir,
	const std::string& variationSelector, const std::string& language = "en",
	DiagnosticsExportReport* report = nullptr, LogFn log = nullptr, ToastFn toast = nullptr,
	std::string* error = nullptr);

struct DiagnosticsRequest
{
	std::string selector;
	std::string language = "en";
};

// Reads and deletes a pending diagnostics.request file written by menu.lua
// ("variationSelector|language"). Returns true when a request was consumed
// (the file was removed) and fills selector/language; returns false when
// there was no request or on an I/O error (error describes the failure).
// The export itself is not run here so Win32 callers can offload it to a
// worker thread without blocking the game's frame callback.
bool takeDiagnosticsRequest(const std::string& addonDir, DiagnosticsRequest& request,
	std::string* error = nullptr);

// Handles a pending diagnostics.request file written by menu.lua
// ("variationSelector|language"), exports it synchronously and deletes the
// request. Returns true when a request was present, false when there was
// nothing to do. The Windows add-on uses takeDiagnosticsRequest + a worker
// thread instead so the game never blocks while diagnostics are generated.
bool processDiagnosticsRequest(const std::string& modRoot, const std::string& addonDir,
	LogFn log = nullptr, ToastFn toast = nullptr, std::string* error = nullptr);

} // namespace addon
} // namespace uni2
