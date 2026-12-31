// Automated, per-character audit of the real sprite pipeline.
//
// This tool never writes into the assets folder: originals are copied into a
// disposable project under --work, extracted, compared and reconstructed.
// It is intentionally free of GUI dependencies so it can run headless on
// Linux and Windows.

#include "sprite/Catalog.h"
#include "sprite/CgFile.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Json.h"
#include "sprite/Project.h"
#include "sprite/Reconstructor.h"
#include "sprite/Sha256.h"
#include "sprite/VariantPackage.h"
#include "sprite/Version.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace uni2;

namespace {

struct AuditOptions
{
	std::string assetsRoot;
	std::string workRoot;
	std::string reportPath;
	std::string only;
	bool keep = false;
	bool skipExtraction = false;
};

struct CharAudit
{
	std::string id;
	std::string name;
	std::string folder;
	bool present = false;
	bool pipelineOk = false;
	bool packageOk = false;
	bool editOk = false;
	std::string status;
	std::string error;

	bool cgPresent = false;
	bool palPresent = false;
	bool patPresent = false;
	bool ha6Present = false;
	uint64_t cgSize = 0;
	uint64_t palSize = 0;
	uint64_t patSize = 0;
	uint64_t ha6Size = 0;
	std::string cgSha;
	std::string palSha;
	std::string patSha;
	std::string ha6Sha;

	uint32_t images = 0;
	uint32_t editable = 0;
	uint32_t unsupported = 0;
	uint32_t unused = 0;
	uint32_t referenced = 0;
	uint32_t referencedEditable = 0;
	uint32_t sequences = 0;
	uint32_t patLayerUses = 0;
	uint32_t invalidCgRefs = 0;
	uint32_t paletteRows = 0;
	uint32_t stockMenus = 0;
	uint64_t fileBytes = 0;
	uint64_t pixelBytes = 0;
	uint32_t overlaps = 0;
	uint32_t outOfBounds = 0;
	bool inPlaceSafe = false;

	size_t extracted = 0;
	size_t alreadyPresent = 0;
	size_t skippedUnsupported = 0;
	bool integrityOk = false;
	bool noEditRoundTrip = false;
	bool noEditByteIdentical = false;
	std::string noEditSha;

	bool createOk = false;
	bool extractOk = false;
	bool unchangedImportOk = false;
	bool unchangedImportChanged = false;

	int editSpriteId = -1;
	std::string editSpriteName;
	bool editImportOk = false;
	size_t editChangedPixels = 0;
	size_t editCount = 0;
	bool editsIndexOk = false;
	bool reconstructOk = false;
	bool validateRebuiltOk = false;
	bool reconstructRoundTripOk = false;
	uint64_t changedBytes = 0;
	std::string rebuiltSha;
	bool dimensionRejected = false;
	bool revertOk = false;
	bool revertClean = false;
	bool packageBuilt = false;
	bool packageValid = false;
	std::string packageSha;
	size_t packageSpriteCount = 0;
	int packageManifestFormat = 0;
	std::string errorStage;
	std::vector<std::string> warnings;

	double seconds = 0.0;
};

bool startsWith(const std::string& text, const std::string& prefix)
{
	return text.compare(0, prefix.size(), prefix) == 0;
}

std::string joinErrors(const std::string& a, const std::string& b)
{
	if (a.empty())
		return b;
	if (b.empty())
		return a;
	return a + "; " + b;
}

void fail(CharAudit& audit, const std::string& stage, const std::string& message)
{
	audit.errorStage = stage;
	audit.error = joinErrors(audit.error, stage + ": " + message);
}

bool fileDigest(const std::string& path, uint64_t& size, std::string& sha, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(path, bytes, error))
		return false;
	size = bytes.size();
	sha = sha256Hex(bytes);
	return true;
}

void auditCharacter(const AuditOptions& options, const std::string& id, CharAudit& out)
{
	const auto started = std::chrono::steady_clock::now();
	out.id = id;
	out.present = true;

	const std::string assetDir = fs::join(options.assetsRoot, id);
	const std::string cgPath = fs::join(assetDir, id + ".cg");
	const std::string palPath = fs::join(assetDir, id + ".pal");
	const std::string patPath = fs::join(assetDir, id + ".pat");
	const std::string ha6Path = fs::join(assetDir, id + ".ha6");
	const bool hasCg = fs::exists(cgPath);
	const bool hasPal = fs::exists(palPath);
	const bool hasPat = fs::exists(patPath);
	const bool hasHa6 = fs::exists(ha6Path);

	int number = -1;
	std::string display;
	if (!describeCharacterId(id, number, display, nullptr))
		display = id;
	out.name = display;
	out.folder = display;
	for (char& c : out.folder)
		if (c == ' ')
			c = '_';

	// ---------------------------------------------------------------- catalog
	std::vector<uint8_t> cgBytes, palBytes, patBytes, ha6Bytes;
	std::string error;
	if (hasCg && !fs::readFile(cgPath, cgBytes, &error))
		fail(out, "catalog", error);
	if (hasPal && !fs::readFile(palPath, palBytes, &error))
		fail(out, "catalog", error);
	if (hasPat && !fs::readFile(patPath, patBytes, &error))
		fail(out, "catalog", error);
	if (hasHa6 && !fs::readFile(ha6Path, ha6Bytes, &error))
		fail(out, "catalog", error);

	out.cgPresent = hasCg;
	out.palPresent = hasPal;
	out.patPresent = hasPat;
	out.ha6Present = hasHa6;
	out.cgSize = cgBytes.size();
	out.palSize = palBytes.size();
	out.patSize = patBytes.size();
	out.ha6Size = ha6Bytes.size();
	out.cgSha = sha256Hex(cgBytes);
	out.palSha = palBytes.empty() ? std::string() : sha256Hex(palBytes);
	out.patSha = patBytes.empty() ? std::string() : sha256Hex(patBytes);
	out.ha6Sha = ha6Bytes.empty() ? std::string() : sha256Hex(ha6Bytes);

	if (!hasCg)
	{
		fail(out, "catalog", "missing " + id + ".cg");
		out.status = "nao testado";
		return;
	}

	CharacterCatalog catalog;
	if (!buildCatalogFromData(id, cgBytes, palBytes.empty() ? nullptr : &palBytes,
		patBytes.empty() ? nullptr : &patBytes, ha6Bytes.empty() ? nullptr : &ha6Bytes, catalog, &error))
	{
		fail(out, "catalog", error);
		out.status = "em investigacao";
		return;
	}

	const CgFormatStats& stats = catalog.cgStats;
	out.images = static_cast<uint32_t>(catalog.sprites.size());
	out.sequences = static_cast<uint32_t>(catalog.sequences.size());
	out.patLayerUses = catalog.patLayerUses;
	out.invalidCgRefs = catalog.invalidCgReferences;
	out.paletteRows = static_cast<uint32_t>(catalog.stockPaletteRows);
	out.fileBytes = stats.fileBytes;
	out.pixelBytes = stats.pixelBytes;
	out.overlaps = stats.overlappingSpans;
	out.outOfBounds = stats.outOfBoundsSpans;
	out.inPlaceSafe = stats.inPlaceSafe;
	for (const SpriteEntry& entry : catalog.sprites)
	{
		if (entry.editable)
			++out.editable;
		else
			++out.unsupported;
		if (entry.unused)
			++out.unused;
		if (entry.referenced)
		{
			++out.referenced;
			if (entry.editable)
				++out.referencedEditable;
		}
	}

	if (!stats.inPlaceSafe)
		fail(out, "catalog", "cg is not in-place safe (overlaps=" + std::to_string(out.overlaps) +
			", outOfBounds=" + std::to_string(out.outOfBounds) + ", unsupportedUsed=" +
			std::to_string(stats.unsupportedImages) + ")");

	// -------------------------------------------------------------- project
	const std::string projectDir = fs::join(options.workRoot, id);
	if (fs::exists(projectDir))
		fs::removeDirectoryRecursive(projectDir);
	// One package root per character so parallel audits never delete each
	// other's package while it is being validated.
	const std::string packageRoot = fs::join(options.workRoot, "audit-packages-" + id);
	if (fs::exists(packageRoot))
		fs::removeDirectoryRecursive(packageRoot);

	CreateProjectOptions create;
	create.name = "Audit " + display;
	create.projectDir = projectDir;
	create.cgPath = cgPath;
	create.palPath = hasPal ? palPath : std::string();
	create.patPath = hasPat ? patPath : std::string();
	create.ha6Path = hasHa6 ? ha6Path : std::string();

	Project project;
	error.clear();
	if (!createProject(create, project, &error))
	{
		// Grava o motivo mais específico: createProject exige in-place safety.
		fail(out, "create", error);
		if (!stats.inPlaceSafe)
		{
			out.status = "em investigacao";
			out.pipelineOk = false;
			const auto ended = std::chrono::steady_clock::now();
			out.seconds = std::chrono::duration<double>(ended - started).count();
			if (!options.keep && fs::exists(projectDir))
				fs::removeDirectoryRecursive(projectDir);
			return;
		}
		out.status = "parcialmente suportado";
		out.pipelineOk = false;
		const auto ended = std::chrono::steady_clock::now();
		out.seconds = std::chrono::duration<double>(ended - started).count();
		if (!options.keep && fs::exists(projectDir))
			fs::removeDirectoryRecursive(projectDir);
		return;
	}
	out.createOk = true;

	if (!options.skipExtraction)
	{
		ExtractionReport report;
		error.clear();
		if (!extractAll(project, false, report, &error))
		{
			fail(out, "extract", error);
		}
		else
		{
			out.extractOk = true;
			out.extracted = report.extracted;
			out.alreadyPresent = report.alreadyPresent;
			out.skippedUnsupported = report.skippedUnsupported;
		}
	}
	else
	{
		out.extractOk = true;
	}

	error.clear();
	out.integrityOk = integrityCheck(project, &error);
	if (!out.integrityOk)
		fail(out, "integrity", error);

	// ------------------------------------------------ no-edit reconstruction
	{
		std::vector<uint8_t> rebuilt;
		ReconstructReport report;
		error.clear();
		if (reconstructProjectCg(project, rebuilt, report, &error) &&
			verifyProjectRoundTrip(project, &error))
		{
			out.noEditRoundTrip = true;
			out.noEditSha = sha256Hex(rebuilt);
			out.noEditByteIdentical = out.noEditSha == out.cgSha && report.changedBytes == 0;
			if (!out.noEditByteIdentical)
			{
				out.warnings.push_back("no-edit reconstruction is not byte-identical");
				out.noEditRoundTrip = false;
			}
		}
		else
		{
			fail(out, "no-edit round-trip", error);
		}
	}

	// Pick an editable referenced sprite (prefer meaningful size).
	int editId = -1;
	for (const SpriteEntry& entry : project.catalog.sprites)
	{
		if (!entry.editable || entry.unused)
			continue;
		if (entry.referenced && entry.width > 0 && entry.height > 0)
		{
			if (editId < 0 || entry.width * entry.height > project.catalog.sprites[static_cast<size_t>(editId)].width * project.catalog.sprites[static_cast<size_t>(editId)].height)
				editId = entry.id;
		}
	}
	if (editId < 0)
	{
		for (const SpriteEntry& entry : project.catalog.sprites)
		{
			if (entry.editable && entry.width > 0 && entry.height > 0)
			{
				editId = entry.id;
				break;
			}
		}
	}
	out.editSpriteId = editId;

	if (editId >= 0)
	{
		const SpriteEntry& entry = project.catalog.sprites[static_cast<size_t>(editId)];
		out.editSpriteName = entry.name;

		// 1. Unchanged PNG import must be a no-op on disk.
		{
			ImportResult result;
			error.clear();
			if (importSpriteFile(project, editId, extractedSpritePath(project, editId), false, result, &error))
			{
				out.unchangedImportOk = !result.changed && !result.changedPixels;
				out.unchangedImportChanged = result.changed;
				if (result.changed)
					out.warnings.push_back("unchanged PNG import reported a change");
			}
			else
			{
				fail(out, "unchanged-import", error);
			}
			if (isModified(project, editId))
			{
				out.unchangedImportOk = false;
				out.warnings.push_back("unchanged PNG import left an edit behind");
				revertSprite(project, editId, out.revertOk, nullptr);
			}
		}

		// 2. Representative edit: transparent index 0 + a different non-zero index.
		IndexedImage original;
		error.clear();
		if (!loadOriginalSprite(project, editId, original, &error))
		{
			fail(out, "load-original", error);
		}
		else
		{
			IndexedImage edited = original;
			edited.palette = workingPngPalette(project);
			size_t zeroed = 0;
			size_t recoloured = 0;
			// Make the first non-zero pixel transparent and recolour another.
			for (size_t i = 0; i < edited.indices.size(); ++i)
			{
				if (zeroed == 0 && edited.indices[i] != 0)
				{
					edited.indices[i] = 0;
					zeroed = 1;
				}
				else if (recoloured == 0 && edited.indices[i] != 0 && edited.indices[i] != 255)
				{
					edited.indices[i] = static_cast<uint8_t>(edited.indices[i] == 1 ? 2 : 1);
					recoloured = 1;
				}
				if (zeroed != 0 && recoloured != 0)
					break;
			}
			if (recoloured == 0 && edited.indices.size() > 0)
			{
				// Fallback for degenerate single-colour images: pick any index
				// different from its current value after the transparency edit.
				for (size_t i = 0; i < edited.indices.size(); ++i)
				{
					if (edited.indices[i] != 0)
					{
						edited.indices[i] = static_cast<uint8_t>((edited.indices[i] + 1) & 0xff);
						recoloured = 1;
						break;
					}
				}
			}

			ImportResult result;
			error.clear();
			if (importSpriteImage(project, editId, edited, result, &error))
			{
				out.editImportOk = result.changed;
				out.editChangedPixels = result.changedPixels;
				out.editOk = result.changed && result.changedPixels == 2;
				if (!result.changed || result.changedPixels != 2)
					out.warnings.push_back("representative edit expected 2 changed pixels, got " +
						std::to_string(result.changedPixels));
			}
			else
			{
				fail(out, "representative-edit", error);
			}

			// 3. Dimension changes are rejected.
			{
				IndexedImage wrong = original;
				wrong.width = original.width + 1;
				wrong.indices.resize(static_cast<size_t>(wrong.width) * static_cast<size_t>(wrong.height), 0);
				ImportResult bad;
				std::string badError;
				const bool accepted = importSpriteImage(project, editId, wrong, bad, &badError);
				out.dimensionRejected = !accepted;
				if (accepted)
					out.warnings.push_back("dimension-changing import was not rejected");
			}

			// 4. Reconstruct, validate, round-trip and compare hashes.
			std::vector<SpriteEdit> edits;
			error.clear();
			if (!collectSpriteEdits(project, edits, &error))
				fail(out, "collect-edits", error);
			out.editCount = edits.size();
			out.editsIndexOk = fs::exists(fs::join(project.root, "edits/edits.json"));
			if (out.editsIndexOk && edits.size() == 1)
			{
				std::vector<uint8_t> rebuilt;
				ReconstructReport report;
				error.clear();
				if (reconstructProjectCg(project, rebuilt, report, &error))
				{
					out.reconstructOk = report.totalSprites == out.images && report.editedSpriteIds.size() == 1;
					out.changedBytes = report.changedBytes;
					out.rebuiltSha = report.rebuiltSha256;
					error.clear();
					out.validateRebuiltOk = validateRebuiltCg(project.cgFile, edits, rebuilt, &error);
					if (!out.validateRebuiltOk)
						fail(out, "validate-rebuilt", error);
					error.clear();
					out.reconstructRoundTripOk = verifyRoundTrip(project.cgFile, edits, &error);
					if (!out.reconstructRoundTripOk)
						fail(out, "reconstruct-round-trip", error);
					if (out.rebuiltSha == out.cgSha)
						out.warnings.push_back("edited reconstruction has the original hash");
					if (!out.reconstructOk)
						out.reconstructOk = report.totalSprites == out.images && report.editedSpriteIds.size() == 1;
					if (out.reconstructOk && out.validateRebuiltOk && out.reconstructRoundTripOk && out.changedBytes > 0)
						out.editOk = out.editOk && true;
				}
				else
				{
					fail(out, "reconstruct", error);
				}
			}
			else if (!out.editsIndexOk)
			{
				fail(out, "edits-index", "edits/edits.json was not written");
			}

			// 5. Build and validate a Type B package with the representative edit.
			if (out.editImportOk)
			{
				VariantPackageOptions packageOptions;
				packageOptions.outputRoot = packageRoot;
				packageOptions.id = "audit-" + id;
				packageOptions.name = "Audit " + display;
				packageOptions.version = "1.0.0";
				packageOptions.author = "uni2-sprite-audit";
				packageOptions.description = "Automated compatibility audit package";
				packageOptions.overwrite = true;
				VariantBuildResult build;
				error.clear();
				if (buildVariantPackage(project, packageOptions, build, &error))
				{
					out.packageBuilt = true;
					out.packageSpriteCount = build.spriteCount;
					out.packageManifestFormat = build.manifestFormat;
					out.packageSha = build.cgSha256;
					VariantValidation validation;
					error.clear();
					if (validateVariantPackage(build.packageDir, validation, &error))
					{
						bool targetsOk = !validation.targetPaths.empty() &&
							validation.targetPaths[0] == "data/" + id + "/" + id + ".cg" &&
							validation.targetPaths.size() == validation.assets.size();
						for (size_t t = 1; targetsOk && t < validation.targetPaths.size(); ++t)
						{
							const std::string& target = validation.targetPaths[t];
							if (target != "data/_csel/csel_" + id + ".cg" &&
								target != "grpdat/Network/new/avater/ava_" + id + ".cg")
								targetsOk = false;
						}
						out.packageValid = validation.spriteIds.size() == 1 &&
							validation.cgSha256 == build.cgSha256 && validation.hasPalette == false &&
							targetsOk;
						if (!out.packageValid)
							out.warnings.push_back("package validation returned unexpected metadata");
					}
					else
					{
						fail(out, "package-validate", error);
					}
					if (!options.keep && fs::exists(build.packageDir))
						fs::removeDirectoryRecursive(build.packageDir);
				}
				else
				{
					fail(out, "package-build", error);
				}
			}

			// 6. Revert must restore a clean project (no edits left).
			if (out.editImportOk)
			{
				bool reverted = false;
				error.clear();
				if (!revertSprite(project, editId, reverted, &error))
					fail(out, "revert", error);
				out.revertOk = reverted && modifiedSpriteIds(project).empty() &&
					!fs::exists(editedSpritePath(project, editId));
				out.revertClean = out.revertOk;
				if (!out.revertOk)
					out.warnings.push_back("revert did not leave the project clean");
			}
		}
	}
	else
	{
		out.warnings.push_back("no editable sprite with non-empty bounds");
		fail(out, "select-edit-sprite", "no editable sprite");
	}

	// Original files under assets must be byte-identical after the audit.
	{
		std::string after;
		uint64_t afterSize = 0;
		if (fileDigest(cgPath, afterSize, after, nullptr) && after != out.cgSha)
			fail(out, "preservation", "source cg hash changed");
	}

	out.pipelineOk = out.createOk && out.extractOk && out.integrityOk && out.noEditRoundTrip &&
		out.editsIndexOk && out.reconstructOk && out.validateRebuiltOk && out.reconstructRoundTripOk &&
		out.editOk && out.dimensionRejected && out.revertOk && out.unchangedImportOk && out.packageValid;

	if (out.pipelineOk)
		out.status = "suportado";
	else if (out.createOk && out.extractOk && out.editImportOk)
		out.status = "parcialmente suportado";
	else
		out.status = "em investigacao";

	if (!options.keep && fs::exists(projectDir))
		fs::removeDirectoryRecursive(projectDir);
	if (!options.keep && fs::exists(packageRoot))
		fs::removeDirectoryRecursive(packageRoot);

	const auto ended = std::chrono::steady_clock::now();
	out.seconds = std::chrono::duration<double>(ended - started).count();
}

void writeAuditJson(const std::vector<CharAudit>& audits, const AuditOptions& options, std::ostream& outStream)
{
	JsonWriter w;
	w.beginObject();
	w.field("generator", kGenerator);
	w.field("tool", "uni2-sprite-audit");
	w.field("assets_root", options.assetsRoot);
	w.field("work_root", options.workRoot);
	w.field("skip_extraction", options.skipExtraction);
	w.key("characters");
	w.beginArray();
	size_t supported = 0, partial = 0, investigation = 0, notTested = 0;
	for (const CharAudit& a : audits)
	{
		if (a.status == "suportado") ++supported;
		else if (a.status == "parcialmente suportado") ++partial;
		else if (a.status == "em investigacao") ++investigation;
		else ++notTested;

		w.beginObject();
		w.field("character", a.id);
		w.field("name", a.name);
		w.field("folder", a.folder);
		w.field("status", a.status);
		w.field("pipeline_ok", a.pipelineOk);
		w.field("package_ok", a.packageValid);
		w.field("edit_ok", a.editOk);
		w.field("error", a.error);
		w.field("error_stage", a.errorStage);
		w.field("seconds", a.seconds, 2);
		w.key("files");
		w.beginObject();
		w.key("cg"); w.beginObject();
		w.field("present", a.cgPresent); w.field("size", a.cgSize); w.field("sha256", a.cgSha);
		w.endObject();
		w.key("pal"); w.beginObject();
		w.field("present", a.palPresent); w.field("size", a.palSize); w.field("sha256", a.palSha);
		w.endObject();
		w.key("pat"); w.beginObject();
		w.field("present", a.patPresent); w.field("size", a.patSize); w.field("sha256", a.patSha);
		w.endObject();
		w.key("ha6"); w.beginObject();
		w.field("present", a.ha6Present); w.field("size", a.ha6Size); w.field("sha256", a.ha6Sha);
		w.endObject();
		w.endObject();

		w.key("catalog");
		w.beginObject();
		w.field("images", a.images);
		w.field("editable", a.editable);
		w.field("unsupported", a.unsupported);
		w.field("unused", a.unused);
		w.field("referenced", a.referenced);
		w.field("referenced_editable", a.referencedEditable);
		w.field("sequences", a.sequences);
		w.field("pat_layer_uses", a.patLayerUses);
		w.field("invalid_cg_references", a.invalidCgRefs);
		w.field("palette_rows", a.paletteRows);
		w.field("file_bytes", a.fileBytes);
		w.field("pixel_bytes", a.pixelBytes);
		w.field("overlapping_spans", a.overlaps);
		w.field("out_of_bounds_spans", a.outOfBounds);
		w.field("in_place_safe", a.inPlaceSafe);
		w.endObject();

		w.key("pipeline");
		w.beginObject();
		w.field("create_ok", a.createOk);
		w.field("extract_ok", a.extractOk);
		w.field("extracted", static_cast<uint64_t>(a.extracted));
		w.field("already_present", static_cast<uint64_t>(a.alreadyPresent));
		w.field("skipped_unsupported", static_cast<uint64_t>(a.skippedUnsupported));
		w.field("integrity_ok", a.integrityOk);
		w.field("no_edit_round_trip", a.noEditRoundTrip);
		w.field("no_edit_byte_identical", a.noEditByteIdentical);
		w.field("unchanged_import_ok", a.unchangedImportOk);
		w.field("unchanged_import_changed", a.unchangedImportChanged);
		w.field("edit_sprite_id", a.editSpriteId);
		w.field("edit_sprite_name", a.editSpriteName);
		w.field("edit_import_ok", a.editImportOk);
		w.field("edit_changed_pixels", static_cast<uint64_t>(a.editChangedPixels));
		w.field("edit_count", static_cast<uint64_t>(a.editCount));
		w.field("edits_index_ok", a.editsIndexOk);
		w.field("reconstruct_ok", a.reconstructOk);
		w.field("validate_rebuilt_ok", a.validateRebuiltOk);
		w.field("reconstruct_round_trip_ok", a.reconstructRoundTripOk);
		w.field("changed_bytes", a.changedBytes);
		w.field("rebuilt_sha256", a.rebuiltSha);
		w.field("dimension_change_rejected", a.dimensionRejected);
		w.field("revert_ok", a.revertOk);
		w.field("revert_clean", a.revertClean);
		w.field("package_built", a.packageBuilt);
		w.field("package_valid", a.packageValid);
		w.field("package_manifest_format", a.packageManifestFormat);
		w.field("package_sprite_count", static_cast<uint64_t>(a.packageSpriteCount));
		w.field("package_cg_sha256", a.packageSha);
		w.endObject();

		w.key("warnings");
		w.beginArray();
		for (const std::string& warning : a.warnings)
			w.value(warning);
		w.endArray();
		w.endObject();
	}
	w.endArray();
	w.key("summary");
	w.beginObject();
	w.field("total", static_cast<uint64_t>(audits.size()));
	w.field("supported", static_cast<uint64_t>(supported));
	w.field("partially_supported", static_cast<uint64_t>(partial));
	w.field("under_investigation", static_cast<uint64_t>(investigation));
	w.field("not_tested", static_cast<uint64_t>(notTested));
	w.endObject();
	w.endObject();
	outStream << w.str();
	outStream << "\n";
}

void printUsage(std::ostream& out)
{
	out << "usage: uni2-sprite-audit --assets DIR --work DIR [--report FILE] [--only chrNNN]\n"
		"                        [--keep] [--skip-extraction]\n";
}

} // namespace

int main(int argc, char** argv)
{
	AuditOptions options;
	for (int i = 1; i < argc; ++i)
	{
		const std::string arg = argv[i];
		auto next = [&](std::string& target) -> bool
		{
			if (i + 1 >= argc)
				return false;
			target = argv[++i];
			return true;
		};
		if (arg == "--assets") { if (!next(options.assetsRoot)) { printUsage(std::cerr); return 2; } }
		else if (arg == "--work") { if (!next(options.workRoot)) { printUsage(std::cerr); return 2; } }
		else if (arg == "--report") { if (!next(options.reportPath)) { printUsage(std::cerr); return 2; } }
		else if (arg == "--only") { if (!next(options.only)) { printUsage(std::cerr); return 2; } }
		else if (arg == "--keep") options.keep = true;
		else if (arg == "--skip-extraction") options.skipExtraction = true;
		else if (arg == "--help" || arg == "-h") { printUsage(std::cout); return 0; }
		else { std::cerr << "unknown option: " << arg << "\n"; printUsage(std::cerr); return 2; }
	}
	if (options.assetsRoot.empty() || options.workRoot.empty())
	{
		printUsage(std::cerr);
		return 2;
	}
	if (!fs::isDirectory(options.assetsRoot))
	{
		std::cerr << "error: assets root is not a directory: " << options.assetsRoot << "\n";
		return 2;
	}
	if (!fs::createDirectories(options.workRoot))
	{
		std::cerr << "error: cannot create work root: " << options.workRoot << "\n";
		return 2;
	}

	std::vector<std::string> entries;
	std::string error;
	if (!fs::listSubdirectories(options.assetsRoot, entries, &error))
	{
		std::cerr << "error: " << error << "\n";
		return 2;
	}
	std::vector<std::string> candidateDirs;
	// listSubdirectories returns names; re-join to inspect for chrNNN.cg.
	for (const std::string& name : entries)
	{
		if (!startsWith(name, "chr") || name.size() != 6 || !fs::isDirectory(fs::join(options.assetsRoot, name)))
			continue;
		if (!options.only.empty() && name != options.only)
			continue;
		candidateDirs.push_back(name);
	}
	if (candidateDirs.empty())
	{
		// Try direct directory listing in case the platform helper differs.
		std::vector<std::string> files;
		for (int n = 0; n < 1000; ++n)
		{
			char id[16] = {};
			std::snprintf(id, sizeof(id), "chr%03d", n);
			const std::string dir = fs::join(options.assetsRoot, id);
			if (!fs::isDirectory(dir))
				continue;
			if (!options.only.empty() && options.only != id)
				continue;
			if (fs::exists(fs::join(dir, std::string(id) + ".cg")))
				candidateDirs.push_back(id);
		}
	}
	std::sort(candidateDirs.begin(), candidateDirs.end());
	if (candidateDirs.empty())
	{
		std::cerr << "error: no character folders found under " << options.assetsRoot << "\n";
		return 1;
	}

	std::vector<CharAudit> audits;
	for (const std::string& id : candidateDirs)
	{
		CharAudit audit;
		std::cerr << "[audit] " << id << " ..." << std::flush;
		auditCharacter(options, id, audit);
		std::cerr << " " << audit.status << " (" << audit.seconds << "s)";
		if (!audit.error.empty())
			std::cerr << " - " << audit.error;
		std::cerr << "\n";
		audits.push_back(std::move(audit));
	}

	if (!options.reportPath.empty())
	{
		if (!fs::createDirectories(fs::parent(fs::absolute(options.reportPath)), &error))
		{
			std::cerr << "error: cannot create report directory: " << error << "\n";
			return 1;
		}
		std::string json;
		{
			std::ostringstream buffer;
			writeAuditJson(audits, options, buffer);
			json = buffer.str();
		}
		if (!fs::writeFile(options.reportPath, json, &error))
		{
			std::cerr << "error: cannot write report: " << error << "\n";
			return 1;
		}
	}
	writeAuditJson(audits, options, std::cout);

	bool anyFailed = false;
	for (const CharAudit& audit : audits)
		if (!audit.pipelineOk)
			anyFailed = true;
	return anyFailed ? 1 : 0;
}
