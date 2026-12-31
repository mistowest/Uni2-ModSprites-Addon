#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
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
	std::string modRoot;     // UNI2-IM folder (contains Packs/, Palettes/, Mods/, Addons/, ...)
	std::string addonDir;    // installed add-on folder (stores state.json)
	bool enabled = true;

	// Local in-game palette selection per character. Keys may be canonical
	// character ids ("chr014") or character folders ("Akatsuki"); values are
	// the selected `.pal` file name (for example "Akatsuki Manto v5.pal"),
	// or empty/"none"/"original" when the character uses a stock palette.
	// Only a generated variation palette activates that variation's `.cg`.
	std::map<std::string, std::string> selectedPalettes;

	// Optional explicit compatibility selector (Character/Variation or
	// variation id/name, comma/semicolon/pipe separated). Used by tooling and
	// tests; an empty value never auto-activates packages.
	std::string variationSelector;
};

struct ApplyReport
{
	size_t installed = 0;
	size_t alreadyCurrent = 0;
	size_t removed = 0;
	size_t skipped = 0;
	bool touchedMods = false;
	bool touchedPalettes = false;
	std::vector<std::string> activeVariations;   // labels whose generated palette is selected
	std::vector<std::string> generatedPalettes;  // relative palette targets ready to select
	std::vector<std::string> paletteCollisions;  // labels blocked by an unrelated palette
};

// Scans UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ for validated
// variation packages and generates a selectable single-row UNI2-IM palette at
// UNI2-IM/Palettes/<Character>/<VariationFolder>.pal for every valid package
// (never overwriting unrelated palettes). The .cg archives are never copied
// into UNI2-IM/Mods: the native add-on keeps the selected variation's battle
// archive in memory and swaps it into battle rendering only while the matching
// generated palette is active, so character select/lobby and stock palettes
// always use the game's original archives. Files previously managed by the
// add-on (including legacy .cg sprite overrides and 130-row Mods .pal overrides)
// are verified by SHA-256 before removal; legacy format 1 state is migrated.
bool applyVariations(const ApplyOptions& options, LogFn log, ToastFn toast,
	ApplyReport* report = nullptr, std::string* error = nullptr);

// One generated selectable palette currently owned by the add-on, with its
// colour rows parsed from the generated `.pal` file. The native entry point
// uses this snapshot to match in-game palette selections (PaletteShare and the
// lobby avatar) without touching files from inside game hooks.
struct GeneratedPaletteInfo
{
	std::string target;          // Palettes/<Character>/<Variation>.pal
	std::string character;       // character folder (e.g. "Akatsuki")
	std::string characterId;     // canonical id (e.g. "chr014")
	std::string characterName;   // in-game display name (e.g. "Akatsuki")
	int characterNumber = -1;
	std::string variation;       // variation folder name
	std::string fileName;        // <Variation>.pal
	std::string stem;            // <Variation>
	std::string sha256;
	uint64_t size = 0;
	std::string source;          // "palette.pal" or "embedded"
	std::vector<uint8_t> colors; // 256 RGBA rows (1024 bytes)
	std::string label;           // Character/Variation
	std::string package;         // Packs/ModSprites/<Character>/<Variation> (mod-root relative)
	std::string battleTarget;    // Mods-relative battle archive target (data/chrNNN/chrNNN.cg)
	std::string battleSource;    // package-relative battle archive (sprites/chrNNN.cg)
	std::string battleSha256;
	uint64_t battleSize = 0;
	bool active = false;         // generated palette is selected and active in battle
};

// Lists generated palettes recorded in state.json whose files still match the
// recorded SHA-256 and carry valid battle-archive metadata. Returns true with
// an empty list when no state exists.
bool listGeneratedPalettes(const std::string& modRoot, const std::string& addonDir,
	std::vector<GeneratedPaletteInfo>& out, LogFn log = nullptr, std::string* error = nullptr);

// Reads state.json and removes only hash-verified .cg overrides managed by
// this add-on from Mods/ (and any legacy managed .pal override). Generated
// selectable palettes and state palette records are kept. Intended for clean
// add-on shutdown so a disabled/removed add-on never leaves a sprite override
// paired with a stock palette.
bool removeManagedOverrides(const std::string& modRoot, const std::string& addonDir,
	LogFn log = nullptr, std::string* error = nullptr);

// Scans the installed Type B packages under UNI2-IM/Packs/ModSprites/
// (including invalid candidates, with their validation problem) and writes
// catalog.json format 2 into the add-on folder so the bundled status menu can
// show packages, generated selectable palettes, collisions and active battle
// variations.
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
