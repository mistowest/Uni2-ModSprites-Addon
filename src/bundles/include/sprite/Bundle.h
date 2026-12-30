#pragma once

#include "sprite/Project.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uni2 {

// Editable sprite transfer bundles. A bundle is either a directory or an
// archive (.zip, .tar, .tar.gz/.tgz) containing:
//   manifest.json          metadata, hashes and sprite table
//   sprites/NNNN.png       8-bit indexed PNGs preserving palette indices
//   palette/palette.pal    optional custom project palette
// Exporting never writes into the game folder; importing only updates the
// project's edits/ folder after every entry has been validated.

struct BundleExportOptions
{
	std::string outputPath;
	std::string format; // empty = infer, or directory, zip, tar, tar.gz, tgz
	std::vector<int> ids; // empty = every editable sprite
	bool onlyModified = false;
	bool overwrite = false;
	bool includePalette = true;
};

struct BundleExportResult
{
	std::string path;
	std::string format;
	std::string manifestSha256;
	size_t spriteCount = 0;
	size_t modifiedCount = 0;
	size_t pngEntries = 0;
	uint64_t archiveBytes = 0;
	bool paletteIncluded = false;
	std::vector<int> spriteIds;
};

struct BundleImportOptions
{
	std::string bundlePath;
	std::string format; // empty = infer from path
	bool acceptRgba = false;
	bool overwriteExistingEdits = false;
	bool dryRun = false;
};

struct BundleImportResult
{
	std::string bundlePath;
	std::string format;
	std::string characterId;
	size_t entries = 0;
	size_t edited = 0;
	size_t reverted = 0;
	size_t unchanged = 0;
	uint64_t changedPixels = 0;
	bool dryRun = false;
	bool palettePresent = false;
	bool paletteApplied = false;
	std::vector<int> editedIds;
	std::vector<int> revertedIds;
	std::vector<int> unchangedIds;
};

struct BundleManifestEntry
{
	int id = -1;
	std::string name;
	int width = 0;
	int height = 0;
	bool modified = false;
	std::string file;
	uint64_t size = 0;
	std::string sha256;
};

struct BundleManifest
{
	int format = 1;
	std::string kind;
	std::string generator;
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	std::string projectName;
	std::string sourceCgSha256;
	bool customPalette = false;
	std::string paletteName;
	std::string paletteFile;
	std::vector<BundleManifestEntry> sprites;
};

struct BundleEntrySummary
{
	std::string path;
	std::string kind; // manifest, sprite, palette
	uint64_t size = 0;
	std::string sha256;
	int id = -1;
	int width = 0;
	int height = 0;
	bool manifestHashMatches = true;
};

struct BundleInspectResult
{
	std::string path;
	std::string format;
	BundleManifest manifest;
	size_t fileCount = 0;
	size_t pngCount = 0;
	uint64_t totalBytes = 0;
	bool paletteIncluded = false;
	bool modifiedSinceExport = false;
	std::vector<BundleEntrySummary> entries;
	std::vector<std::string> warnings;
};

// Structured issue produced by validateBundle. `severity` is "error" (blocks
// bundle_import) or "warning" (accepted by import, e.g. manifest hash/size
// mismatch). `scope` is "bundle", "manifest", "palette" or "sprite".
struct BundleIssue
{
	std::string code;
	std::string severity;
	std::string scope;
	int spriteId = -1;
	std::string file;
	std::string message;
};

// Per-sprite result of validateBundle. `issues` lists everything found for
// this sprite; `valid` is true when no issue has severity "error".
struct BundleSpriteValidation
{
	int id = -1;
	std::string name;
	std::string file;
	bool present = false;
	bool projectSpriteFound = false;
	int manifestWidth = 0;
	int manifestHeight = 0;
	int actualWidth = 0;
	int actualHeight = 0;
	int projectWidth = 0;
	int projectHeight = 0;
	int colorType = -1;
	int bitDepth = 0;
	bool indexed = false;
	bool mappedFromRgba = false;
	bool sizeMatches = false;
	bool hashMatches = false;
	uint64_t pixelCount = 0;
	uint64_t changedPixels = 0;
	uint64_t outsideSpanNonZero = 0;
	uint64_t semiTransparentPixels = 0;
	uint64_t unmatchedColors = 0;
	uint64_t unmatchedPixels = 0;
	uint64_t ambiguousColors = 0;
	uint64_t ambiguousPixels = 0;
	bool representable = false;
	bool valid = false;
	std::vector<BundleIssue> issues;
};

// Read-only validation report for one bundle against a project. Bundle-level
// issues (manifest, palette, unexpected entries, archive) are in `issues`;
// per-sprite issues are in each `sprites[i].issues`. `errorCount` and
// `warningCount` cover both lists. Operational failures (missing path,
// unknown format) return false via `error`; invalid bundle content returns
// true with `valid=false` and every issue found.
struct BundleValidationResult
{
	std::string path;
	std::string format;
	std::string characterId;
	std::string projectCharacterId;
	bool acceptRgba = false;
	bool valid = false;
	size_t errorCount = 0;
	size_t warningCount = 0;
	size_t spriteCount = 0;
	size_t validSpriteCount = 0;
	size_t invalidSpriteCount = 0;
	std::vector<BundleIssue> issues;
	std::vector<BundleSpriteValidation> sprites;
};

// Normalizes/validates an archive format name or infers it from a path.
bool resolveBundleFormat(const std::string& requested, const std::string& path, std::string& format,
	std::string* error = nullptr);

bool exportBundle(const Project& project, const BundleExportOptions& options, BundleExportResult& result,
	std::string* error = nullptr);
bool importBundle(Project& project, const BundleImportOptions& options, BundleImportResult& result,
	std::string* error = nullptr);
bool inspectBundle(const std::string& bundlePath, const std::string& format, BundleInspectResult& result,
	std::string* error = nullptr);
bool validateBundle(const Project& project, const std::string& bundlePath, const std::string& format,
	bool acceptRgba, BundleValidationResult& result, std::string* error = nullptr);

// Writes a deterministic non-ZIP64 archive (fixed timestamps, deflate or store)
// from name/bytes pairs. Shared by bundle export and diagnostics export; no
// files are written to disk.
bool writeZipArchive(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& entries,
	std::vector<uint8_t>& out, std::string* error = nullptr);

} // namespace uni2
